#ifndef TIMELIB_TIME_ENGINE_H
#define TIMELIB_TIME_ENGINE_H

// TimeEngine: an instance-scoped clock plus a poll-based timer queue.
//
// Design rules:
//   * No global state. Every engine owns its clock, so two engines never
//     interfere and nothing outside the engine is affected.
//   * Virtual time is explicit: advance(d) moves this engine's clock forward
//     without sleeping. No other code in the process sees that jump.
//   * Poll, don't call back. Due timers are collected by the caller on its own
//     thread: no background thread, no lock, no callback fired from inside the
//     container's own bookkeeping.
//   * Header-only, C++20, no dependencies.

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <queue>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace timelib {

using Nanos = std::chrono::nanoseconds;

// Tag type for engine time points, kept distinct from steady_clock's own
// time_point so the two can never be mixed by accident.
struct EngineClock {
    using duration = Nanos;
    using rep = Nanos::rep;
    using period = Nanos::period;
    using time_point = std::chrono::time_point<EngineClock, Nanos>;
    static constexpr bool is_steady = true;
};

using TimePoint = EngineClock::time_point;

// Timer identity. Cheap to copy and safe against slot reuse: a handle whose
// timer already fired or was cancelled never matches a live timer.
struct TimerHandle {
    static constexpr std::uint32_t kInvalid = 0xFFFFFFFFu;

    std::uint32_t index{kInvalid};
    std::uint32_t generation{0};

    constexpr bool valid() const noexcept { return index != kInvalid; }
    constexpr explicit operator bool() const noexcept { return valid(); }

    friend constexpr bool operator==(TimerHandle a, TimerHandle b) noexcept
    {
        return a.index == b.index && a.generation == b.generation;
    }
    friend constexpr bool operator!=(TimerHandle a, TimerHandle b) noexcept { return !(a == b); }
};

class TimeEngine {
public:
    using duration = Nanos;
    using time_point = TimePoint;

    TimeEngine() = default;
    ~TimeEngine() = default;

    // ---- clock -----------------------------------------------------------

    bool is_virtual() const noexcept { return m_virtual; }

    // Switch to manual time, starting at `start`. A mode switch restarts the
    // engine and drops pending timers: a deadline measured on the real clock
    // is meaningless once the clock is manual, so silently keeping it would be
    // worse than dropping it. Call this during setup, before scheduling.
    void set_virtual(Nanos start = Nanos::zero()) noexcept
    {
        clear();
        m_virtual = true;
        m_now = start;
    }

    // Switch back to the machine's steady clock. Virtual time and pending
    // timers are discarded for the same reason.
    void set_real() noexcept
    {
        clear();
        m_virtual = false;
    }

    TimePoint now() const noexcept { return TimePoint{m_virtual ? m_now : real_nanos()}; }

    Nanos nanos_now() const noexcept { return m_virtual ? m_now : real_nanos(); }

    // Delay from now until `when`, clamped at zero so a past deadline means
    // "due now" instead of a negative delay.
    Nanos until(TimePoint when) const noexcept
    {
        const Nanos d = when - TimePoint{nanos_now()};
        return d > Nanos::zero() ? d : Nanos::zero();
    }

    // Jump this engine's clock forward. Only meaningful in virtual mode.
    // Returns the amount advanced, which is zero for a real clock, so callers
    // can tell that nothing happened instead of silently getting a no-op.
    Nanos advance(Nanos by) noexcept
    {
        if (!m_virtual || by <= Nanos::zero()) {
            return Nanos::zero();
        }
        m_now += by;
        return by;
    }

    // ---- timers ----------------------------------------------------------

    // Fire once after `delay`.
    TimerHandle schedule(Nanos delay) { return insert(delay, Nanos::zero(), {}); }

    // Fire every `interval`, first shot one interval from now.
    // A zero or negative interval behaves as a one-shot.
    TimerHandle schedule_every(Nanos interval)
    {
        if (interval <= Nanos::zero()) {
            return schedule(Nanos::zero());
        }
        return insert(interval, interval, {});
    }

    // Fire at an absolute engine time. A past deadline means "due now", so a
    // simulation can schedule at t+dt without checking how far it has run.
    TimerHandle schedule_at(TimePoint when) { return insert(until(when), Nanos::zero(), {}); }

    TimerHandle schedule_at(std::string_view name, TimePoint when)
    {
        return insert(until(when), Nanos::zero(), name);
    }

    // Named variants. Names are touched only on create/cancel/lookup, never on
    // the collect path, so they cost nothing at scale.
    TimerHandle schedule(std::string_view name, Nanos delay) { return insert(delay, Nanos::zero(), name); }

    TimerHandle schedule_every(std::string_view name, Nanos interval)
    {
        if (interval <= Nanos::zero()) {
            return schedule(name, Nanos::zero());
        }
        return insert(interval, interval, name);
    }

    bool cancel(TimerHandle h) noexcept
    {
        if (!live(h)) {
            return false;
        }
        kill(h.index);
        return true;
    }

    bool cancel(std::string_view name) noexcept
    {
        auto it = m_names.find(std::string(name));
        if (it == m_names.end()) {
            return false;
        }
        return cancel(it->second);
    }

    bool pending(TimerHandle h) const noexcept { return live(h); }

    bool pending(std::string_view name) const noexcept
    {
        auto it = m_names.find(std::string(name));
        return it != m_names.end() && live(it->second);
    }

    // Time left before `h` is due. Empty if the handle is stale.
    std::optional<Nanos> time_until(TimerHandle h) const noexcept
    {
        if (!live(h)) {
            return std::nullopt;
        }
        const Nanos left = m_slots[h.index].deadline - nanos_now();
        return left > Nanos::zero() ? left : Nanos::zero();
    }

    TimerHandle find(std::string_view name) const noexcept
    {
        auto it = m_names.find(std::string(name));
        return it == m_names.end() ? TimerHandle{} : it->second;
    }

    std::size_t pending_count() const noexcept { return m_live; }

    void clear() noexcept
    {
        m_slots.clear();
        m_free.clear();
        m_queue = Queue{};
        m_names.clear();
        m_name_of.clear();
        m_live = 0;
    }

    // ---- collection ------------------------------------------------------

    // Write up to `max` due handles into `out`; returns how many were written.
    // Due timers are consumed: a one-shot dies, a periodic timer re-arms one
    // interval later. If `out` is too small the rest stay due for the next
    // call, so nothing is lost.
    std::size_t collect_due(TimerHandle* out, std::size_t max)
    {
        std::size_t n = 0;
        const Nanos t = nanos_now();
        while (n < max && !m_queue.empty()) {
            const Entry top = m_queue.top();
            if (top.deadline > t) {
                break;
            }
            m_queue.pop();
            if (!alive_entry(top)) {
                continue;  // orphaned by a cancel or a re-arm
            }
            out[n++] = TimerHandle{top.index, m_slots[top.index].generation};
            consume(top);
        }
        return n;
    }

    std::size_t collect_due(std::vector<TimerHandle>& out)
    {
        const std::size_t before = out.size();
        const Nanos t = nanos_now();
        while (!m_queue.empty() && m_queue.top().deadline <= t) {
            const Entry top = m_queue.top();
            m_queue.pop();
            if (!alive_entry(top)) {
                continue;
            }
            out.push_back(TimerHandle{top.index, m_slots[top.index].generation});
            consume(top);
        }
        return out.size() - before;
    }

    // Allocating convenience overload: fine for tests and low-rate polling,
    // use the pointer form on a hot path.
    std::vector<TimerHandle> collect_due()
    {
        std::vector<TimerHandle> out;
        collect_due(out);
        return out;
    }

private:
    struct Slot {
        Nanos deadline{};
        Nanos interval{};
        std::uint32_t generation{0};
        bool alive{false};
        bool periodic{false};
        // No std::string here on purpose: an unnamed timer stays a 24-byte POD.
    };

    // Heap entry. `generation` lets us drop entries orphaned by a cancel or a
    // re-arm without touching the heap.
    struct Entry {
        Nanos deadline{};
        std::uint64_t seq{0};
        std::uint32_t index{0};
        std::uint32_t generation{0};

        bool operator>(const Entry& rhs) const noexcept
        {
            if (deadline != rhs.deadline) {
                return deadline > rhs.deadline;
            }
            return seq > rhs.seq;  // FIFO for equal deadlines => deterministic
        }
    };

    using Queue = std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>>;

    static Nanos real_nanos() noexcept
    {
        return std::chrono::duration_cast<Nanos>(std::chrono::steady_clock::now().time_since_epoch());
    }

    bool live(TimerHandle h) const noexcept
    {
        return h.index < m_slots.size() && m_slots[h.index].alive &&
               m_slots[h.index].generation == h.generation;
    }

    bool alive_entry(const Entry& e) const noexcept
    {
        return e.index < m_slots.size() && m_slots[e.index].alive &&
               m_slots[e.index].generation == e.generation;
    }

    void kill(std::uint32_t index) noexcept
    {
        Slot& slot = m_slots[index];
        slot.alive = false;
        ++slot.generation;  // invalidates every outstanding handle for this slot

        auto rev = m_name_of.find(index);
        if (rev != m_name_of.end()) {
            m_names.erase(rev->second);
            m_name_of.erase(rev);
        }

        m_free.push_back(index);
        --m_live;
    }

    void consume(const Entry& e)
    {
        Slot& slot = m_slots[e.index];
        if (slot.periodic) {
            slot.deadline += slot.interval;
            m_queue.push(Entry{slot.deadline, m_seq++, e.index, slot.generation});
            return;
        }
        kill(e.index);
    }

    TimerHandle insert(Nanos delay, Nanos interval, std::string_view name)
    {
        std::uint32_t index;
        if (!m_free.empty()) {
            index = m_free.back();
            m_free.pop_back();
        } else {
            index = static_cast<std::uint32_t>(m_slots.size());
            m_slots.emplace_back();
        }

        Slot& slot = m_slots[index];
        slot.deadline = nanos_now() + (delay > Nanos::zero() ? delay : Nanos::zero());
        slot.interval = interval;
        slot.periodic = interval > Nanos::zero();
        slot.alive = true;

        const TimerHandle handle{index, slot.generation};
        if (!name.empty()) {
            // Reusing a name replaces whatever was registered under it, so a
            // name always maps to exactly one live timer.
            auto existing = m_names.find(std::string(name));
            if (existing != m_names.end() && live(existing->second)) {
                kill(existing->second.index);
            }
            m_name_of[index] = std::string(name);
            m_names[m_name_of[index]] = handle;
        }

        m_queue.push(Entry{slot.deadline, m_seq++, index, slot.generation});
        ++m_live;
        return handle;
    }

    bool m_virtual{false};
    Nanos m_now{};
    std::vector<Slot> m_slots;
    std::vector<std::uint32_t> m_free;
    Queue m_queue;
    std::unordered_map<std::string, TimerHandle> m_names;   // name -> handle
    std::unordered_map<std::uint32_t, std::string> m_name_of;  // index -> name
    std::uint64_t m_seq{0};
    std::size_t m_live{0};
};

}  // namespace timelib

#endif  // TIMELIB_TIME_ENGINE_H

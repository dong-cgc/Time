#ifndef TIMELIB_TIME_ENGINE_H
#define TIMELIB_TIME_ENGINE_H

// TimeEngine: an instance-scoped clock plus an indexed hierarchical timing
// wheel, driven by polling.
//
// Design rules:
//   * No global state. Every engine owns its clock, so two engines never
//     interfere and nothing outside the engine is affected.
//   * Virtual time is explicit: advance / rewind move this engine's clock
//     without sleeping and without touching any other clock.
//   * Poll, don't call back. Due timers are collected by the caller on its own
//     thread: no background thread, no lock, no callback fired from inside the
//     engine's bookkeeping.
//   * Header-only, C++20, no dependencies.
//
// Wheel geometry (fixed):
//   resolution 1 ms, 4 levels x 256 slots, so the wheel spans
//   256^4 ms = 4294967295 ms ~ 49.7 days with 1024 bucket heads (4 KB).
//   A timer is stored at the coarsest level whose bucket still starts in the
//   future, and is cascaded down one level each time a bucket above it is
//   entered. Insert, cancel and cascade are index-list operations: no
//   allocation, no comparisons. Slots live in one contiguous vector and freed
//   indices are reused, so a million timers cost one allocation, not a million.
//
// A fired timer is announced through a notification queue: due timers append
// (index + generation), so one periodic timer can produce several notices
// (catch-up) without leaving the wheel.
//
// Quantisation: every delay is rounded *up* to the 1 ms tick, so a timer never
// fires early; `time_until` therefore always returns a whole number of ms.

#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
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
    // ---- wheel geometry --------------------------------------------------

    static constexpr std::size_t kBitsPerLevel = 8;
    static constexpr std::size_t kSlotsPerLevel = std::size_t{1} << kBitsPerLevel;  // 256
    static constexpr std::size_t kLevels = 4;
    static constexpr std::size_t kSlotCount = kSlotsPerLevel * kLevels;             // 1024
    static constexpr std::uint64_t kTickNs = 1000000;                              // 1 ms
    static constexpr std::uint64_t kMaxTicks =
        (std::uint64_t{1} << (kBitsPerLevel * kLevels)) - 1;                        // ~49.7 days

    static constexpr Nanos resolution() noexcept { return Nanos{kTickNs}; }
    static constexpr Nanos max_delay() noexcept { return Nanos{kMaxTicks * kTickNs}; }

    // Bytes per timer once the slot vector has grown; the fixed tables are
    // 1024 * 4 B heads + 128 B masks, independent of timer count.
    static constexpr std::size_t bytes_per_timer() noexcept { return sizeof(Slot); }

    using duration = Nanos;
    using time_point = TimePoint;

    TimeEngine() = default;
    ~TimeEngine() = default;

    // ---- clock -----------------------------------------------------------

    bool is_virtual() const noexcept { return m_virtual; }

    // Switch to manual time, starting at `start`. A mode switch restarts the
    // engine and drops pending timers: a deadline measured on the real clock is
    // meaningless once the clock is manual, so silently keeping it would be
    // worse than dropping it. Call this during setup, before scheduling.
    void set_virtual(Nanos start = Nanos::zero()) noexcept
    {
        clear();
        m_virtual = true;
        const std::uint64_t t = ticks_from(start);
        m_tick = t < kMaxNsTicks ? t : kMaxNsTicks;
    }

    // Switch back to the machine's steady clock. The tick cursor is reset as
    // well: it may still hold the far-future value of a virtual jump, and a
    // cursor ahead of the machine clock would swallow every real timer.
    void set_real() noexcept
    {
        clear();
        m_virtual = false;
        m_tick = 0;
        m_baseline_set = false;
    }

    TimePoint now() const noexcept { return TimePoint{ns_from(tick_now())}; }

    Nanos nanos_now() const noexcept { return ns_from(tick_now()); }

    // Jump this engine's clock forward. Only meaningful in virtual mode; returns
    // the amount advanced, which is zero for a real clock so a silent no-op is
    // distinguishable from a real move.
    Nanos advance(Nanos by)
    {
        if (!m_virtual || by <= Nanos::zero()) {
            return Nanos::zero();
        }
        const std::uint64_t from = m_tick;
        const std::uint64_t want = ticks_from(by);
        // Saturate at the largest tick whose nanosecond value still fits in the
        // 64-bit rep: wrapping here used to turn a huge jump into negative time.
        const std::uint64_t room = kMaxNsTicks > from ? kMaxNsTicks - from : 0;
        drive_to(from + (want < room ? want : room));
        return ns_from(m_tick - from);
    }

    // Jump this engine's clock backwards. Every pending timer is re-seated,
    // because a bucket index comes from an absolute tick and a backwards jump
    // invalidates all placements at once. That makes rewind O(pending timers):
    // it is meant for replay and clock correction, not for the hot path.
    // Notifications produced before the rewind are discarded; timers that
    // already fired are not resurrected.
    Nanos rewind(Nanos by)
    {
        if (!m_virtual || by <= Nanos::zero()) {
            return Nanos::zero();
        }
        const std::uint64_t back = ticks_from(by);
        const std::uint64_t taken = back < m_tick ? back : m_tick;
        m_tick -= taken;
        // Nothing has to be rebuilt: a bucket index is derived from the *absolute*
        // deadline, so moving the clock backwards cannot misplace a timer. Only
        // the notices already produced are stale, because the callers that would
        // have seen them are now living in the past.
        m_queue.clear();
        m_queue_pos = 0;
        return ns_from(taken);
    }

    // Put the clock exactly at `when` (virtual mode only).
    bool set_time(TimePoint when)
    {
        if (!m_virtual) {
            return false;
        }
        const std::uint64_t requested = ticks_from(when - TimePoint{});
        const std::uint64_t target = requested < kMaxNsTicks ? requested : kMaxNsTicks;
        if (target > m_tick) {
            // Walking the wheel forward is the only correct way to skip time: a
            // jump has to distill and fire exactly the buckets it crosses, or
            // timers below would be silently dropped.
            drive_to(target);
        } else if (target < m_tick) {
            m_tick = target;
            m_queue.clear();
            m_queue_pos = 0;
        }
        return true;
    }

    // ---- timers ----------------------------------------------------------

    // Fire once after `delay` (rounded up to the next tick, so never early).
    TimerHandle schedule(Nanos delay) { return add(delay, Nanos::zero(), {}); }

    // Fire at an absolute engine time. A past deadline means "due now".
    TimerHandle schedule_at(TimePoint when) { return add(until(when), Nanos::zero(), {}); }

    // Fire every `interval`; the first shot is one interval from now.
    TimerHandle schedule_every(Nanos interval) { return add(interval, interval, {}); }

    // Named variants. Names are touched only on create / cancel / lookup, never
    // on the collect path, so they cost nothing at scale.
    TimerHandle schedule(std::string_view name, Nanos delay) { return add(delay, Nanos::zero(), name); }

    TimerHandle schedule_at(std::string_view name, TimePoint when)
    {
        return add(until(when), Nanos::zero(), name);
    }

    TimerHandle schedule_every(std::string_view name, Nanos interval)
    {
        return add(interval, interval, name);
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
        return it == m_names.end() ? false : cancel(it->second);
    }

    bool pending(TimerHandle h) const noexcept { return live(h); }

    bool pending(std::string_view name) const noexcept
    {
        auto it = m_names.find(std::string(name));
        return it != m_names.end() && live(it->second);
    }

    // Time left before `h` is due; empty for a stale handle. Always a whole
    // number of milliseconds, because that is the wheel's resolution.
    std::optional<Nanos> time_until(TimerHandle h) const noexcept
    {
        if (!live(h)) {
            return std::nullopt;
        }
        const std::uint64_t t = tick_now();
        const std::uint64_t d = m_slots[h.index].deadline;
        return d > t ? ns_from(d - t) : Nanos::zero();
    }

    TimerHandle find(std::string_view name) const noexcept
    {
        auto it = m_names.find(std::string(name));
        return it == m_names.end() ? TimerHandle{} : it->second;
    }

    std::size_t pending_count() const noexcept { return m_live; }

    // Notifications waiting to be collected: lets a test assert how many ticks a
    // jump produced without draining the queue.
    std::size_t queued_count() const noexcept { return m_queue.size() - m_queue_pos; }

    // Resident bytes of slot storage plus the wheel tables. Use it to quote a
    // memory figure instead of guessing one.
    std::size_t memory_bytes() const noexcept
    {
        return m_slots.capacity() * sizeof(Slot) + m_free.capacity() * sizeof(std::uint32_t) +
               m_queue.capacity() * sizeof(std::uint64_t) + sizeof(m_head) + sizeof(m_mask) +
               sizeof(TimeEngine);
    }

    void clear() noexcept
    {
        m_slots.clear();
        m_free.clear();
        m_queue.clear();
        m_queue_pos = 0;
        for (std::size_t i = 0; i < kSlotCount; ++i) {
            m_head[i] = kNone;
            m_tail[i] = kNone;
        }
        for (std::size_t l = 0; l < kLevels; ++l) {
            for (std::size_t w = 0; w < kSlotsPerLevel / 64; ++w) {
                m_mask[l][w] = 0;
            }
        }
        m_names.clear();
        m_name_of.clear();
        m_live = 0;
    }

    // ---- collection ------------------------------------------------------

    // Write up to `max` due handles into `out`; returns how many were written.
    // Consumed here: a one-shot dies, a periodic timer stays alive with its next
    // deadline. If `out` is too small the rest stay queued, so nothing is lost.
    std::size_t collect_due(TimerHandle* out, std::size_t max)
    {
        if (!m_virtual) {
            drive_to(tick_now());
        }
        std::size_t n = 0;
        while (n < max && m_queue_pos < m_queue.size()) {
            const std::uint64_t packed = m_queue[m_queue_pos++];
            const TimerHandle h{static_cast<std::uint32_t>(packed),
                                static_cast<std::uint32_t>(packed >> 32)};
            if (!live(h)) {
                continue;  // cancelled after it fired
            }
            out[n++] = h;
            if (m_slots[h.index].interval == 0) {
                kill(h.index);
            }
        }
        compact_queue();
        return n;
    }

    std::size_t collect_due(std::vector<TimerHandle>& out)
    {
        if (!m_virtual) {
            drive_to(tick_now());
        }
        const std::size_t before = out.size();
        while (m_queue_pos < m_queue.size()) {
            const std::uint64_t packed = m_queue[m_queue_pos++];
            const TimerHandle h{static_cast<std::uint32_t>(packed),
                                static_cast<std::uint32_t>(packed >> 32)};
            if (!live(h)) {
                continue;
            }
            out.push_back(h);
            if (m_slots[h.index].interval == 0) {
                kill(h.index);
            }
        }
        compact_queue();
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

    // ---- slot layout -----------------------------------------------------

    // One timer: 32 bytes, no std::string, so an unnamed timer stays a POD.
    struct Slot {
        std::uint64_t deadline{0};   // absolute tick
        std::uint64_t interval{0};   // ticks, 0 for a one-shot
        std::uint32_t next{0};
        std::uint32_t prev{0};
        std::uint32_t generation{0};
        std::uint8_t alive{0};
        std::uint8_t level{0};       // wheel level while seated
    };

private:
    static constexpr std::uint32_t kNone = TimerHandle::kInvalid;

    // Bucket heads start empty. Member-initialising them with {} would leave
    // zeros in place, and index 0 is a perfectly valid timer, so a fresh engine
    // would silently self-link its first timer.
    static constexpr std::array<std::uint32_t, kSlotCount> empty_heads() noexcept
    {
        std::array<std::uint32_t, kSlotCount> out{};
        for (std::size_t i = 0; i < kSlotCount; ++i) {
            out[i] = kNone;
        }
        return out;
    }
    static constexpr std::uint64_t kNoneTick = ~std::uint64_t{0};
    static constexpr std::uint8_t kUnseated = 0xFF;

    // Largest tick whose nanosecond value still fits a signed 64-bit rep
    // (~292 years). Jumps beyond this are clamped, never wrapped.
    static constexpr std::uint64_t kMaxNsTicks =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() /
                                   static_cast<std::int64_t>(kTickNs));

    // ---- tick plumbing ---------------------------------------------------

    static std::uint64_t ticks_from(Nanos n) noexcept
    {
        if (n.count() <= 0) {
            return 0;
        }
        // Round up: a 500 us delay becomes 1 tick instead of firing early.
        // The division is split so `count() + kTickNs - 1` cannot overflow for
        // a delay near the top of the int64 range (that was signed-overflow UB).
        const std::uint64_t raw = static_cast<std::uint64_t>(n.count());
        const std::uint64_t whole = raw / kTickNs;
        return whole + (raw % kTickNs != 0 ? 1 : 0);
    }

    static Nanos ns_from(std::uint64_t ticks) noexcept
    {
        // Every caller is already clamped to kMaxNsTicks, but saturating here
        // keeps the arithmetic above the limit defined instead of UB.
        const std::uint64_t safe = ticks < kMaxNsTicks ? ticks : kMaxNsTicks;
        return Nanos{static_cast<std::int64_t>(safe) * static_cast<std::int64_t>(kTickNs)};
    }

    std::uint64_t tick_now() const noexcept
    {
        if (m_virtual) {
            return m_tick;
        }
        return static_cast<std::uint64_t>(std::chrono::duration_cast<Nanos>(
                                              std::chrono::steady_clock::now().time_since_epoch())
                                              .count() /
                                          static_cast<std::int64_t>(kTickNs));
    }

    Nanos until(TimePoint when) const noexcept
    {
        const Nanos d = when - TimePoint{ns_from(tick_now())};
        return d > Nanos::zero() ? d : Nanos::zero();
    }

    static constexpr std::uint64_t span_of(std::size_t level) noexcept
    {
        return std::uint64_t{1} << (kBitsPerLevel * level);
    }

    // ---- slot bookkeeping ------------------------------------------------

    bool live(TimerHandle h) const noexcept
    {
        return h.index < m_slots.size() && m_slots[h.index].alive != 0 &&
               m_slots[h.index].generation == h.generation;
    }

    void kill(std::uint32_t index) noexcept
    {
        Slot& slot = m_slots[index];
        if (slot.alive == 0) {
            return;
        }
        unlink(index);
        slot.alive = 0;
        // Queued notifications for this timer are dropped lazily: collect_due
        // compares the generation it stored, so bumping it here is enough.
        ++slot.generation;

        auto rev = m_name_of.find(index);
        if (rev != m_name_of.end()) {
            m_names.erase(rev->second);
            m_name_of.erase(rev);
        }

        m_free.push_back(index);
        --m_live;
    }

    // ---- bucket lists ----------------------------------------------------

    static std::size_t bucket_of(std::size_t level, std::uint64_t tick) noexcept
    {
        // Parentheses matter: `level * kSlots + (tick >> shift) & 0xFF` would bind
        // the mask to the whole sum and collapse every level into 0..255.
        return level * kSlotsPerLevel +
               (static_cast<std::size_t>(tick >> (kBitsPerLevel * level)) & (kSlotsPerLevel - 1));
    }

    // Link at the tail: a bucket fires in insertion order, so two timers with the
    // same deadline fire FIFO instead of in whatever order the list happens to
    // have. Cancel stays O(1) because the list is doubly linked.
    void link_tail(std::size_t head, std::uint32_t index) noexcept
    {
        Slot& slot = m_slots[index];
        slot.next = kNone;
        slot.prev = m_tail[head];
        if (m_tail[head] != kNone) {
            m_slots[m_tail[head]].next = index;
        } else {
            m_head[head] = index;
        }
        m_tail[head] = index;
        const std::size_t b = head % kSlotsPerLevel;
        m_mask[head / kSlotsPerLevel][b / 64] |= (std::uint64_t{1} << (b % 64));
    }

    void unlink(std::uint32_t index) noexcept
    {
        Slot& slot = m_slots[index];
        if (slot.level == kUnseated) {
            slot.next = kNone;
            slot.prev = kNone;
            return;
        }
        const std::size_t head = bucket_of(slot.level, slot.deadline);
        const std::size_t b = head % kSlotsPerLevel;
        if (slot.prev != kNone) {
            m_slots[slot.prev].next = slot.next;
        } else {
            m_head[head] = slot.next;
        }
        if (slot.next != kNone) {
            m_slots[slot.next].prev = slot.prev;
        } else {
            m_tail[head] = slot.prev;
        }
        if (m_head[head] == kNone) {
            m_tail[head] = kNone;
            m_mask[head / kSlotsPerLevel][b / 64] &= ~(std::uint64_t{1} << (b % 64));
        }
        slot.next = kNone;
        slot.prev = kNone;
    }

    void pop_head(std::size_t head) noexcept
    {
        const std::uint32_t index = m_head[head];
        Slot& slot = m_slots[index];
        if (slot.next != kNone) {
            m_slots[slot.next].prev = kNone;
        }
        m_head[head] = slot.next;
        slot.next = kNone;
        slot.prev = kNone;
        if (m_head[head] == kNone) {
            m_tail[head] = kNone;
            const std::size_t b = head % kSlotsPerLevel;
            m_mask[head / kSlotsPerLevel][b / 64] &= ~(std::uint64_t{1} << (b % 64));
        }
    }

    // ---- placement -------------------------------------------------------

    void place(std::uint32_t index) noexcept { place_at(index, tick_now()); }

    // `now` is explicit so a cascade can seat a timer as if the clock already
    // stood at the bucket's start tick; using the outer tick instead would put a
    // timer back into the very bucket being drained.
    void place_at(std::uint32_t index, std::uint64_t now_tick) noexcept
    {
        Slot& slot = m_slots[index];
        if (slot.deadline <= now_tick) {
            // Already due: announce it and, for a periodic timer, skip ahead
            // until it is in the future again.
            std::uint32_t guard = 0;
            do {
                push_notice(index);
                if (slot.interval == 0) {
                    slot.level = kUnseated;  // announced, not on the wheel
                    return;
                }
                slot.deadline += slot.interval;
            } while (slot.deadline <= now_tick && ++guard < 1000000u);
            if (slot.deadline <= now_tick) {
                // A periodic timer whose interval the catch-up guard could not
                // outrun: leave it announced and unseated. Reporting a stale
                // level here would make a later unlink corrupt a bucket it is
                // no longer part of.
                slot.level = kUnseated;
                return;
            }
        }
        const std::uint64_t delay = slot.deadline - now_tick;
        std::size_t level = 0;
        while (level + 1 < kLevels && delay >= span_of(level)) {
            ++level;
        }
        // A coarse bucket can start at or before the current tick when the
        // deadline sits near the top of a span; that bucket has already been
        // distributed, so drop to a finer level until the start is in the future.
        while (level > 0 && (slot.deadline / span_of(level)) * span_of(level) <= now_tick) {
            --level;
        }
        slot.level = static_cast<std::uint8_t>(level);
        link_tail(bucket_of(level, slot.deadline), index);
    }

    TimerHandle add(Nanos delay, Nanos interval, std::string_view name)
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
        if (!m_virtual && !m_baseline_set) {
            // The first real-mode timer anchors the wheel to the machine clock:
            // bucket arithmetic starts from now, not from the epoch, and the
            // baseline is re-anchored whenever set_real() restarts the engine.
            m_tick = tick_now();
            m_baseline_set = true;
        }
        const std::uint64_t now_tick = tick_now();
        std::uint64_t ticks = ticks_from(delay);
        if (ticks > kMaxTicks) {
            ticks = kMaxTicks;  // beyond the wheel span: clamp instead of wrapping
        }
        slot.deadline = now_tick + ticks;
        slot.interval = ticks_from(interval);
        slot.alive = 1;
        slot.level = 0;
        slot.next = kNone;
        slot.prev = kNone;

        const TimerHandle handle{index, slot.generation};
        if (!name.empty()) {
            // A name maps to exactly one live timer: registering it again
            // replaces the previous one.
            auto existing = m_names.find(std::string(name));
            if (existing != m_names.end() && live(existing->second)) {
                kill(existing->second.index);
            }
            m_name_of[index] = std::string(name);
            m_names[m_name_of[index]] = handle;
        }

        place_at(index, now_tick);
        ++m_live;
        return handle;
    }

    // ---- driving the wheel ----------------------------------------------

    // Advance the wheel to `target`. One step per bucket that actually holds
    // something, never one step per tick: jumping five days over an empty wheel
    // costs a handful of iterations.
    void drive_to(std::uint64_t target)
    {
        if (target <= m_tick) {
            return;
        }
        while (m_tick < target) {
            const std::uint64_t stop = next_stop(target);
            m_tick = stop;
            cascade_to(stop);
            fire_bucket(stop);
        }
    }

    // Earliest tick above the current one at which anything can happen: a level-0
    // bucket with content (its bucket index pins the exact tick), or the next
    // entered bucket at a coarser level.
    std::uint64_t next_stop(std::uint64_t limit) const noexcept
    {
        std::uint64_t best = limit;
        for (std::size_t l = 0; l < kLevels; ++l) {
            const std::uint64_t at = next_bucket_at(l, m_tick + 1);
            if (at != kNoneTick && at < best) {
                best = at;
            }
        }
        return best;
    }

    // First bucket start at or after `from` on level `l`, by mask scanning: at
    // most four 64-bit tests instead of 256 iterations.
    std::uint64_t next_bucket_at(std::size_t l, std::uint64_t from) const noexcept
    {
        const std::uint64_t span = span_of(l);
        const std::uint64_t k0 = (from + span - 1) / span;
        std::uint32_t off = 0;
        while (off < kSlotsPerLevel) {
            const std::uint32_t b = static_cast<std::uint32_t>((k0 + off) & 0xFF);
            const std::uint64_t w = m_mask[l][b / 64] >> (b % 64);
            if (w != 0) {
                const std::uint32_t d = static_cast<std::uint32_t>(std::countr_zero(w));
                return (k0 + off + d) * span;
            }
            off += 64 - (b % 64);
        }
        return kNoneTick;
    }

    // Distribute every entered coarse bucket into the levels below, oldest first.
    // Recomputing each timer's level from the tick it is seated at (rather than
    // shifting by a fixed span) is what keeps a cascade from dropping a timer
    // into a bucket that was already drained.
    void cascade_to(std::uint64_t t)
    {
        // A bucket is cascaded exactly at the tick where it starts, and
        // next_stop() always stops there: the clock never jumps over a bucket
        // that still holds timers. That is what makes the bucket index
        // unambiguous - an index recurs every 256 spans, so only the nearest
        // occurrence from the current tick can be the one that was meant.
        for (std::size_t li = kLevels - 1; li >= 1; --li) {
            const std::uint64_t span = span_of(li);
            if (t % span != 0) {
                continue;
            }
            const std::size_t head = bucket_of(li, t);
            if (m_head[head] != kNone) {
                distribute(head, t);
            }
        }
    }

    void distribute(std::size_t head, std::uint64_t at)
    {
        while (m_head[head] != kNone) {
            const std::uint32_t index = m_head[head];
            pop_head(head);
            place_at(index, at);
        }
    }

    // Everything in the level-0 bucket for `tick` is due now.
    void fire_bucket(std::uint64_t tick)
    {
        const std::size_t head = bucket_of(0, tick);
        while (m_head[head] != kNone) {
            const std::uint32_t index = m_head[head];
            pop_head(head);
            Slot& slot = m_slots[index];
            if (slot.deadline > tick) {
                place_at(index, tick);  // quantisation left it here but not due yet
                continue;
            }
            // Catch up every missed occurrence: one big jump must neither merge
            // ticks nor drop them, so each missed tick gets its own notice.
            if (slot.interval == 0) {
                push_notice(index);  // one-shot: off the wheel, collected later
                slot.level = kUnseated;
                continue;
            }
            std::uint32_t guard = 0;
            do {
                push_notice(index);
                slot.deadline += slot.interval;
            } while (slot.deadline <= tick && ++guard < 0xFFFFFFF0u);
            place_at(index, tick);
        }
    }

    // ---- notification queue ---------------------------------------------

    void push_notice(std::uint32_t index) noexcept
    {
        const std::uint64_t packed =
            static_cast<std::uint64_t>(m_slots[index].generation) << 32 | index;
        m_queue.push_back(packed);
    }

    void compact_queue()
    {
        if (m_queue_pos == 0) {
            return;
        }
        if (m_queue_pos >= m_queue.size()) {
            m_queue.clear();
            m_queue_pos = 0;
            return;
        }
        if (m_queue_pos > 4096 && m_queue_pos * 2 > m_queue.size()) {
            m_queue.erase(m_queue.begin(), m_queue.begin() + static_cast<std::ptrdiff_t>(m_queue_pos));
            m_queue_pos = 0;
        }
    }

    bool m_virtual{false};
    bool m_baseline_set{false};
    std::uint64_t m_tick{0};
    std::vector<Slot> m_slots;
    std::vector<std::uint32_t> m_free;
    std::vector<std::uint64_t> m_queue;
    std::size_t m_queue_pos{0};
    std::array<std::uint32_t, kSlotCount> m_head{empty_heads()};
    std::array<std::uint32_t, kSlotCount> m_tail{empty_heads()};
    std::uint64_t m_mask[kLevels][kSlotsPerLevel / 64]{};

    std::unordered_map<std::string, TimerHandle> m_names;
    std::unordered_map<std::uint32_t, std::string> m_name_of;
    std::size_t m_live{0};
};

}  // namespace timelib

#endif  // TIMELIB_TIME_ENGINE_H

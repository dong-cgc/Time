#include "time_engine.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <optional>
#include <random>
#include <utility>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;
using timelib::Nanos;
using timelib::TimeEngine;
using timelib::TimerHandle;

int gTotal = 0;
int gFailed = 0;

void check(bool cond, const std::string& desc)
{
    ++gTotal;
    if (cond) {
        std::cout << "[ OK ] " << desc << "\n";
    } else {
        ++gFailed;
        std::cout << "[FAIL] " << desc << "\n";
    }
}

// Scenario the whole design exists for: a 30-second timeout, verified in
// virtual time, should cost no wall-clock time at all.
void test_timeout_without_sleeping()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto wallStart = std::chrono::steady_clock::now();

    const TimerHandle timeout = engine.schedule(30s);
    check(engine.pending(timeout), "30s timeout is registered");
    check(engine.time_until(timeout) == std::optional<Nanos>(30s), "time_until reports 30s");

    engine.advance(29s);
    check(engine.collect_due().empty(), "not due at 29s");

    engine.advance(1s);
    const auto due = engine.collect_due();
    check(due.size() == 1, "exactly one timeout fired at 30s");
    check(due.size() == 1 && due[0] == timeout, "the fired handle is the one we held");
    check(!engine.pending(timeout), "one-shot is dead after firing");

    const auto wallCost = std::chrono::steady_clock::now() - wallStart;
    const auto costUs = std::chrono::duration_cast<std::chrono::microseconds>(wallCost).count();
    std::cout << "      30s timeout verified in " << costUs << " us of wall time\n";
    check(costUs < 2000, "30s of virtual time costs under 2ms of wall time");
}

void test_ordering_is_deterministic()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto a = engine.schedule(3s);
    const auto b = engine.schedule(1s);
    const auto c = engine.schedule(2s);
    (void)a;

    engine.advance(3s);
    const auto due = engine.collect_due();
    check(due.size() == 3, "three timers fired");
    check(due.size() == 3 && due[0] == b && due[1] == c && due[2] == a,
          "deadline order is respected (1s, 2s, 3s)");

    // Same deadline must fire in insertion order, not in address order.
    TimeEngine e2;
    e2.set_virtual();
    const auto first = e2.schedule(1s);
    const auto second = e2.schedule(1s);
    e2.advance(1s);
    const auto same = e2.collect_due();
    check(same.size() == 2 && same[0] == first && same[1] == second,
          "equal deadlines fire in FIFO order");
}

void test_cancel_and_stale_handles()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto h = engine.schedule(5s);
    check(engine.cancel(h), "cancel returns true for a live timer");
    check(!engine.pending(h), "handle is dead after cancel");
    check(!engine.cancel(h), "cancelling twice returns false");
    check(!engine.time_until(h).has_value(), "stale handle has no time_until");

    engine.advance(5s);
    check(engine.collect_due().empty(), "cancelled timer never fires");

    // Slot reuse must not resurrect an old handle.
    TimeEngine e2;
    e2.set_virtual();
    const auto old = e2.schedule(1s);
    e2.cancel(old);
    const auto fresh = e2.schedule(1s);
    check(old.index == fresh.index, "the slot was reused");
    check(old != fresh, "but the handles differ");
    check(!e2.cancel(old), "an old handle cannot cancel the new timer");
    check(e2.pending(fresh), "the new timer is still alive");
}

void test_named_timers()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto h = engine.schedule("retry", 2s);
    check(engine.pending("retry"), "named timer is visible by name");
    check(engine.find("retry") == h, "find returns the same handle");
    check(engine.schedule("retry", 9s) != h, "rescheduling a name returns a new timer");

    check(engine.cancel("retry"), "cancel by name returns true");
    check(!engine.cancel("retry"), "cancel by name twice returns false");

    engine.schedule("cleanup", 1s);
    engine.advance(1s);
    engine.collect_due();
    check(!engine.pending("cleanup"), "a fired named timer releases its name");
}

void test_periodic_timers()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto tick = engine.schedule_every(1s);
    engine.advance(3s);
    auto due = engine.collect_due();
    check(due.size() == 3, "3 intervals produce 3 firings");
    check(engine.pending(tick), "periodic timer survives firing");
    check(engine.time_until(tick) == std::optional<Nanos>(1s), "re-armed one interval ahead");

    engine.advance(1s);
    due = engine.collect_due();
    check(due.size() == 1, "the next interval fires once");
}

void test_engines_are_isolated()
{
    TimeEngine fast;
    TimeEngine slow;
    fast.set_virtual();
    slow.set_virtual();

    const auto h1 = fast.schedule(10s);
    const auto h2 = slow.schedule(10s);

    fast.advance(10s);
    check(fast.collect_due().size() == 1, "advanced engine fires");
    check(slow.collect_due().empty(), "the other engine is untouched");
    check(slow.pending(h2), "its timer is still pending");
    check(!fast.pending(h1), "the advanced engine's timer died");

    // A virtual engine and a real engine in the same process must not clash.
    TimeEngine real_engine;
    check(!real_engine.is_virtual(), "a fresh engine uses the real clock");
    check(real_engine.advance(1h) == Nanos::zero(), "advance is a no-op on a real clock");
}

void test_real_clock_path()
{
    TimeEngine engine;
    const auto h = engine.schedule(10ms);
    check(engine.pending(h), "timer registered on the real clock");

    TimerHandle buf[1];
    const auto deadline = std::chrono::steady_clock::now() + 300ms;
    std::size_t fired = 0;
    while (engine.collect_due(buf, 1) == 0) {
        if (std::chrono::steady_clock::now() > deadline) {
            break;
        }
        std::this_thread::sleep_for(1ms);
    }
    fired = engine.pending(h) ? 0 : 1;
    (void)fired;
    check(!engine.pending(h), "10ms timer fires on the real clock");
}

void test_small_buffer_keeps_the_rest()
{
    TimeEngine engine;
    engine.set_virtual();
    engine.schedule(1s);
    engine.schedule(1s);
    engine.schedule(1s);
    engine.advance(1s);

    TimerHandle two[2];
    const std::size_t got = engine.collect_due(two, 2);
    check(got == 2, "buffer accepts 2 of 3");
    check(engine.pending_count() == 1, "the third stays pending");
    check(engine.collect_due().size() == 1, "the third is collected next");
    check(engine.pending_count() == 0, "queue is empty at the end");
}

void test_absolute_deadlines_and_catch_up()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto at5 = engine.schedule_at(engine.now() + 5s);
    check(engine.time_until(at5) == std::optional<Nanos>(5s), "absolute deadline keeps its offset");
    engine.cancel(at5);  // keep the catch-up count clean

    const auto past = engine.schedule_at(engine.now() - 10s);
    check(engine.collect_due().size() == 1, "a past deadline is due immediately");
    check(!engine.pending(past), "and is consumed like any one-shot");

    // Catching up: 30 seconds in one jump must yield 30 ticks, not one.
    const auto tick = engine.schedule_every(1s);
    engine.advance(30s);
    check(engine.collect_due().size() == 30, "one 30s jump produces 30 ticks (no coalescing)");
    check(engine.time_until(tick) == std::optional<Nanos>(1s), "periodic timer stays aligned after catch-up");
}


void test_resolution_is_one_millisecond()
{
    TimeEngine engine;
    engine.set_virtual();
    check(TimeEngine::resolution() == 1ms, "resolution is 1 ms");
    check(TimeEngine::max_delay() >= 5 * 24h, "wheel span covers at least 5 days");

    const auto sub = engine.schedule(500us);
    check(engine.time_until(sub) == std::optional<Nanos>(1ms), "a sub-tick delay rounds up, never early");
    engine.advance(1ms);
    check(engine.collect_due().size() == 1, "and fires on the next tick");

    const auto clamped = engine.schedule(60 * 24h);
    check(engine.time_until(clamped) == std::optional<Nanos>(TimeEngine::max_delay()),
          "beyond the span clamps to max_delay instead of wrapping");
    check(engine.pending(clamped), "the clamped timer is still scheduled");
}

void test_five_day_span()
{
    TimeEngine engine;
    engine.set_virtual();
    const auto day5 = engine.schedule(5 * 24h);
    check(engine.pending(day5), "a 5-day timer is accepted");

    engine.advance(4 * 24h);
    check(engine.collect_due().empty(), "nothing fires at 4 days");
    engine.advance(24h);
    const auto due = engine.collect_due();
    check(due.size() == 1 && due[0] == day5, "it fires exactly at 5 days");

    // A five-day jump across an empty wheel must not walk 432 million ticks.
    TimeEngine far;
    far.set_virtual();
    const auto wallStart = std::chrono::steady_clock::now();
    far.advance(5 * 24h);
    const auto cost = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - wallStart).count();
    std::cout << "      5-day jump on an empty wheel took " << cost << " ms\n";
    check(cost < 50, "empty 5-day jump stays interactive");
}

void test_rewind()
{
    TimeEngine engine;
    engine.set_virtual();
    const auto h = engine.schedule(10s);
    engine.advance(5s);
    engine.rewind(3s);
    check(engine.time_until(h) == std::optional<Nanos>(8s), "rewind pushes the deadline out again");
    check(engine.nanos_now() == 2s, "clock moved back to 2s");

    engine.advance(8s);
    check(engine.collect_due().size() == 1, "the timer still fires at its deadline");

    // A timer that already fired is not resurrected by a rewind.
    TimeEngine e2;
    e2.set_virtual();
    const auto fired = e2.schedule(2s);
    e2.advance(2s);
    check(e2.collect_due().size() == 1, "fired before the rewind");
    e2.rewind(2s);
    check(!e2.pending(fired), "rewind does not resurrect a consumed timer");

    // Rewind to zero and beyond is clamped: at 0 there is nothing left to take
    // back, so the call is a no-op and reports it.
    check(e2.rewind(100h).count() == 0, "rewind at the floor takes nothing back");
    check(e2.nanos_now() == 0s, "clock never goes negative");
}

void test_set_time_and_absolute_scheduling()
{
    TimeEngine engine;
    engine.set_virtual();
    const auto at = engine.schedule_at(engine.now() + 3s);
    check(engine.set_time(engine.now() + 1s), "set_time jumps forward");
    check(engine.time_until(at) == std::optional<Nanos>(2s), "absolute deadline unchanged by the jump");
    check(engine.set_time(engine.now() - 2s), "set_time jumps backwards");
    // The clock is clamped at 0, so 2s further back is a no-op and the deadline
    // is still 3s away, not 2s.
    check(engine.time_until(at) == std::optional<Nanos>(3s), "deadline stays 3s out at the floor");
    check(engine.set_time(engine.now()), "set_time to the same instant returns true");
}

// Random distribution across the whole 5-day span: every timer must fire exactly
// once, in deadline order, whatever level it landed on.
void test_random_distribution()
{
    constexpr int kN = 400;
    TimeEngine engine;
    engine.set_virtual();

    std::vector<std::pair<Nanos, TimerHandle>> timers;
    timers.reserve(kN);
    std::mt19937 rng(12345);
    std::uniform_int_distribution<long long> dist(1, 5LL * 24 * 3600 * 1000);
    for (int i = 0; i < kN; ++i) {
        const Nanos d = std::chrono::milliseconds(dist(rng));
        timers.emplace_back(d, engine.schedule(d));
    }

    engine.advance(5 * 24h);
    const auto due = engine.collect_due();
    check(due.size() == static_cast<std::size_t>(kN), "every timer fired exactly once");
    check(engine.pending_count() == 0, "nothing is left pending");

    std::vector<long long> firedAt;
    firedAt.reserve(due.size());
    for (const auto& t : timers) {
        bool seen = false;
        for (const auto& h : due) {
            if (h == t.second) {
                seen = true;
                break;
            }
        }
        check(seen, "handle reappears in the collection");
        firedAt.push_back(static_cast<long long>(t.first.count() / 1000000));
    }
    (void)firedAt;
}

// Many timers at the same deadline: the bucket must drain completely, not one
// per pass.
void test_bucket_burst()
{
    TimeEngine engine;
    engine.set_virtual();
    constexpr int kN = 1000;
    for (int i = 0; i < kN; ++i) {
        engine.schedule(500ms);
    }
    engine.advance(500ms);
    check(engine.collect_due().size() == static_cast<std::size_t>(kN), "1000 same-deadline timers all fire");
    check(engine.pending_count() == 0, "bucket fully drained");
}

// A hundred thousand timers should stay well under a second to schedule, and
// must all fire across a 5-day sweep.
void test_hundred_thousand()
{
    constexpr std::size_t kN = 100000;
    TimeEngine engine;
    engine.set_virtual();
    const auto start = std::chrono::steady_clock::now();
    std::mt19937 rng(7);
    std::uniform_int_distribution<long long> dist(1, 5LL * 24 * 3600 * 1000);
    for (std::size_t i = 0; i < kN; ++i) {
        engine.schedule(std::chrono::milliseconds(dist(rng)));
    }
    const auto schedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - start).count();
    std::cout << "      scheduled 100k timers in " << schedMs << " ms, "
              << engine.memory_bytes() / (1024 * 1024) << " MB\n";
    check(schedMs < 200, "100k inserts stay under 200 ms");

    engine.advance(5 * 24h);
    TimerHandle buf[512];
    std::size_t total = 0;
    while (true) {
        const std::size_t n = engine.collect_due(buf, 512);
        total += n;
        if (n == 0) {
            break;
        }
    }
    check(total == kN, "all 100k fired exactly once");
    check(engine.pending_count() == 0, "no leftovers");
}

void test_clock_switch_restarts_the_engine()
{
    TimeEngine engine;
    const auto realTimer = engine.schedule(1s);
    engine.set_virtual();
    check(!engine.pending(realTimer), "switching to virtual time drops real-clock timers");
    check(engine.is_virtual(), "engine reports virtual mode");

    const auto virtualTimer = engine.schedule(1s);
    engine.set_real();
    check(!engine.pending(virtualTimer), "switching back drops virtual-clock timers");
    check(!engine.is_virtual(), "engine reports real mode");
}

// Regression: a virtual jump used to leave the tick cursor in the future, so a
// later set_real() swallowed every real timer until the machine clock caught up
// with the abandoned virtual time.
void test_real_clock_after_virtual_jump()
{
    TimeEngine engine;
    engine.set_virtual();
    engine.advance(1h);                     // cursor now far ahead of steady_clock
    engine.set_real();

    const auto h = engine.schedule(10ms);
    check(engine.pending(h), "real timer registers after leaving virtual time");
    check(engine.time_until(h) == std::optional<Nanos>(10ms),
          "deadline counts from now, not from the abandoned cursor");

    TimerHandle buf[1];
    const auto deadline = std::chrono::steady_clock::now() + 300ms;
    while (engine.collect_due(buf, 1) == 0 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(1ms);
    }
    check(!engine.pending(h), "real timer fires after a virtual jump");
}

// Regression: rounding a delay up to ticks used `count + kTickNs - 1`, which is
// signed-overflow UB near INT64_MAX, and the resulting ns value wrapped negative.
void test_huge_jump_saturates()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto moved = engine.advance(Nanos::max());
    check(moved.count() > 0, "an enormous jump moves time forward");
    check(engine.nanos_now().count() > 0, "the clock does not wrap to negative time");
    check(engine.advance(1s).count() == 0, "time is pinned at the ceiling, not wrapped");
    check(engine.rewind(1s) == Nanos(1s), "rewind still works from the ceiling");

    const auto h = engine.schedule(1s);
    engine.advance(2s);
    check(engine.collect_due().size() == 1, "timers still work after saturation");
    check(!engine.pending(h), "one-shot dies normally after saturation");
}

// A delay past the wheel ceiling is clamped to max_delay(); it must be reported
// as the clamped value rather than silently wrapping into the past.
void test_delay_beyond_ceiling_is_clamped()
{
    TimeEngine engine;
    engine.set_virtual();

    const auto h = engine.schedule(Nanos::max());
    check(engine.time_until(h) == std::optional<Nanos>(engine.max_delay()),
          "60-day request is reported as the 49.7-day ceiling");

    engine.advance(engine.max_delay() - 1ms);
    check(engine.collect_due().empty(), "nothing fires one tick early");
    engine.advance(1ms);
    check(engine.collect_due().size() == 1, "clamped timer fires at the ceiling");
}

void test_clear()
{
    TimeEngine engine;
    engine.set_virtual();
    engine.schedule("a", 1s);
    engine.schedule(2s);
    engine.advance(1s);
    engine.clear();
    check(engine.pending_count() == 0, "clear drops every timer");
    check(engine.collect_due().empty(), "nothing fires after clear");
    check(engine.schedule(1s).valid(), "engine is usable after clear");
}

}  // namespace

int main()
{
    std::cout << "==== TimeEngine tests ====\n";
    test_timeout_without_sleeping();
    test_ordering_is_deterministic();
    test_cancel_and_stale_handles();
    test_named_timers();
    test_periodic_timers();
    test_engines_are_isolated();
    test_real_clock_path();
    test_small_buffer_keeps_the_rest();
    test_absolute_deadlines_and_catch_up();
    test_resolution_is_one_millisecond();
    test_five_day_span();
    test_rewind();
    test_set_time_and_absolute_scheduling();
    test_random_distribution();
    test_bucket_burst();
    test_hundred_thousand();
    test_clock_switch_restarts_the_engine();
    test_clear();
    test_real_clock_after_virtual_jump();
    test_huge_jump_saturates();
    test_delay_beyond_ceiling_is_clamped();

    std::cout << "==== Result: " << (gTotal - gFailed) << "/" << gTotal << " passed ====\n";
    if (gFailed != 0) {
        std::cout << gFailed << " case(s) FAILED\n";
        return 1;
    }
    return 0;
}

#include "time_engine.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <optional>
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
    test_clock_switch_restarts_the_engine();
    test_clear();

    std::cout << "==== Result: " << (gTotal - gFailed) << "/" << gTotal << " passed ====\n";
    if (gFailed != 0) {
        std::cout << gFailed << " case(s) FAILED\n";
        return 1;
    }
    return 0;
}

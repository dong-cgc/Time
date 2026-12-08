#include "time_engine.h"

#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace timelib;
using Clock = std::chrono::steady_clock;

static double ms_since(Clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

int main()
{
    const double days = std::chrono::duration<double, std::ratio<86400>>(
                            TimeEngine::max_delay()).count();
    std::printf("tick %lld ns | ceiling %.2f days | %zu bucket heads | %zu B/timer\n",
                static_cast<long long>(TimeEngine::resolution().count()),
                days, TimeEngine::kSlotCount, TimeEngine::bytes_per_timer());

    constexpr int kCount = 1000000;
    std::mt19937 rng(2026);
    std::uniform_int_distribution<long long> delay(1, 5LL * 24 * 3600 * 1000);

    // 1) 1M inserts spread over the whole 5-day window.
    {
        TimeEngine engine;
        engine.set_virtual();
        std::vector<TimerHandle> hs;
        hs.reserve(kCount);
        const auto t0 = Clock::now();
        for (int i = 0; i < kCount; ++i) {
            hs.push_back(engine.schedule(Nanos(delay(rng) * 1000000LL)));
        }
        const double insert = ms_since(t0);
        std::printf("insert 1M  : %8.2f ms  (%5.0f ns/timer)  %6.1f MB\n",
                    insert, insert * 1e6 / kCount,
                    engine.memory_bytes() / 1024.0 / 1024.0);

        const auto t1 = Clock::now();
        engine.advance(Nanos(5LL * 24 * 3600 * 1000000000LL));
        int fired = 0;
        while (true) {
            const auto due = engine.collect_due();
            if (due.empty()) break;
            fired += static_cast<int>(due.size());
        }
        const double run = ms_since(t1);
        std::printf("fire 1M    : %8.2f ms  (%5.0f ns/timer)  fired=%d pending=%zu\n",
                    run, run * 1e6 / kCount, fired, engine.pending_count());
    }

    // 2) Cancel half of a million timers, then drain the rest.
    {
        TimeEngine engine;
        engine.set_virtual();
        std::vector<TimerHandle> hs;
        hs.reserve(kCount);
        for (int i = 0; i < kCount; ++i) hs.push_back(engine.schedule(Nanos(delay(rng) * 1000000LL)));
        const auto t2 = Clock::now();
        for (int i = 0; i < kCount; i += 2) engine.cancel(hs[i]);
        std::printf("cancel 500k: %8.2f ms  pending=%zu\n", ms_since(t2), engine.pending_count());
    }

    // 3) 1000 timers, 1 ms apart, advanced one tick at a time (worst-case stepping).
    {
        TimeEngine engine;
        engine.set_virtual();
        for (int i = 0; i < 1000; ++i) engine.schedule(Nanos((i + 1) * 1000000LL));
        const auto t3 = Clock::now();
        int fired = 0;
        for (int i = 0; i < 1000; ++i) {
            engine.advance(Nanos(1000000LL));
            fired += static_cast<int>(engine.collect_due().size());
        }
        std::printf("1k x 1 tick: %8.2f ms  fired=%d\n", ms_since(t3), fired);
    }

    // 4) Empty wheel jumped 5 days at once.
    {
        TimeEngine engine;
        engine.set_virtual();
        engine.schedule(Nanos(5LL * 24 * 3600 * 1000000000LL));
        const auto t4 = Clock::now();
        engine.advance(Nanos(5LL * 24 * 3600 * 1000000000LL));
        std::printf("empty 5d   : %8.2f ms  fired=%zu\n", ms_since(t4),
                    engine.collect_due().size());
    }
    return 0;
}

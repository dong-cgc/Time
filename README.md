# Time — a C++20 time engine you can freeze, fast-forward and rewind

🌐 [English](README.md) | [中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![Version](https://img.shields.io/badge/version-v2.0.1-orange)](https://github.com/dong-cgc/Time/releases)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen)](src/time_engine.h)
[![CI](https://github.com/dong-cgc/Time/actions/workflows/ci.yml/badge.svg)](https://github.com/dong-cgc/Time/actions/workflows/ci.yml)

A header-only, dependency-free C++20 library with two jobs most C++ code does badly:

1. **Testing code that depends on time.** No sleeping in tests, no flaky CI, no `LD_PRELOAD` tricks. Freeze the clock, jump it 30 seconds, or step it *backwards*.
2. **Keeping a lot of timers on time.** One million timers, 1 ms resolution, five days of range, no thread, no callback.

The v1 named-clock API is still here as `Time_Legacy`, so nothing that built before breaks.

## Why This Library

`std::chrono` tells you the time. It cannot answer "what if it were three hours later" without you waiting three hours, and it has no timer queue at all. So every project grows its own `FakeClock` and its own heap-based timer loop, then hits the same three failures: tests that sleep, timers that scale badly, and callbacks that fire into destroyed objects.

This library packages the parts that keep getting rewritten, and keeps them out of the global namespace:

- **An instance clock.** Each `TimeEngine` owns its time. Two engines never interfere and nothing outside the engine is affected — no global state, no process-wide override, no `LD_PRELOAD`.
- **A real scheduler.** 4 levels × 256 buckets, indexed, not a heap: insert, cancel and cascade are list operations with no comparisons. One million timers cost 32 MB.
- **Polling instead of callbacks.** You own the loop. No background thread, no lock, no reentrancy, and a stale `TimerHandle` is a safe no-op instead of a dangling call.
- **Absolute deadlines.** Jumping the clock never shifts a timer, only the distance to it — which is what makes rewind usable instead of decorative.

Good fit: unit tests with timeouts and deadlines, simulation loops, game loops, single-threaded event loops, and services that hold many deadlines at once.

Not a fit: making already-hardcoded `std::chrono::now()` / `::time()` calls injectable (that is `libfaketime`'s interception trick), sub-millisecond resolution, timezone or calendar arithmetic, or a background cron scheduler.

## Features

- **Virtual time** — `set_virtual()`, `advance()`, `rewind()`, `set_time()`, `now()`. A 30-second timeout is verified in microseconds of wall-clock time.
- **Real time on the same API** — `set_real()` puts the machine's `steady_clock` underneath; the engine is driven by polling.
- **Indexed timing wheel** — 1 ms tick, 1024 buckets, ceiling ≈49.7 days, 32 bytes per timer, no allocation per insert.
- **Handle-safe cancellation** — `TimerHandle{index, generation}` makes cancelling a fired or recycled timer a no-op instead of a wrong-object bug.
- **Three delivery forms** — `collect_due()` by value, into a caller buffer with zero allocation, or into a reused vector.
- **Honest numbers** — `pending_count()`, `queued_count()`, `time_until()`, `memory_bytes()`, plus compile-time `resolution()` / `max_delay()`.
- **Zero dependencies** — standard library only, header-only, CMake target `timelib::engine`.
- **Legacy intact, moved aside** — `Time_Legacy` keeps the v1 named 12/24-hour clocks and timer API, plus a `[[deprecated]]` `Time` alias, and now lives in its own `time_legacy/` folder so the engine's `src/` stays clean.

## Version Status

| Version | Status |
| --- | --- |
| `v2.0.1` (current) | Hardening: no API change — real-clock baseline fix, saturating jumps, 12 more assertions |
| `v2.0.0` | **`TimeEngine`**, header-only: instance clock, virtual time, indexed timing wheel |
| `v1.4.2` | Last release of the v1 line: English-only console output, API unchanged |
| `v1.4.1` | Patch: header renamed to `time_lib.h`, CI live |
| `v1.4.0` | First stable release, legacy API frozen |
| `v2.1.0` | Planned: catch-up policy for periodic timers, `sleep_until` with drift compensation |

Breaking between v1 and v2: the named-clock API moved to `Time_Legacy`. `using Time = Time_Legacy` is kept and marked `[[deprecated]]`, so existing translation units still compile with a warning instead of failing.

## Requirements

- **`TimeEngine`** (`src/time_engine.h`): any C++20 compiler — GCC 11+, Clang 12+, MSVC 19.29+. It does not use `<format>`.
- **`Time_Legacy`** (`time_legacy/time_lib.h` + `time_legacy/time.cpp`): a C++20 compiler with `<format>` — GCC 13+, Clang 16+, MSVC 2022 17.6+.
- CMake 3.16+ only if you use the provided build files. No package manager, no external libraries.

## Installation

### Option A — CMake (recommended)

```bash
git clone https://github.com/dong-cgc/Time.git
```

Then, in your own `CMakeLists.txt`:

```cmake
add_subdirectory(Time)
target_link_libraries(your_target PRIVATE timelib::engine)   # header-only engine
# target_link_libraries(your_target PRIVATE time_lib)        # only if you need Time_Legacy
```

`timelib::engine` is an INTERFACE target: it carries the include directory and the C++20 requirement, and links nothing.

### Option B — Copy the sources

For the engine, one header is enough:

```bash
cp src/time_engine.h your_project/
g++ -std=c++20 -Iyour_project main.cpp -o demo
```

For the legacy API, copy the whole `time_legacy/` folder and compile it alongside your code:

```bash
g++ -std=c++20 -Itime_legacy main.cpp time_legacy/time.cpp -o demo
```

## Quick Start

```cpp
#include "time_engine.h"
#include <iostream>

using namespace timelib;
using namespace std::chrono_literals;

int main() {
    TimeEngine engine;
    engine.set_virtual();                        // this engine's clock, nobody else's

    auto timeout = engine.schedule(30s);          // due at t = 30 s
    engine.advance(31s);                          // the clock jumps, nothing sleeps

    auto due = engine.collect_due();
    std::cout << due.size() << " timer fired, clock now at "
              << engine.nanos_now().count() / 1000000 << " ms\n";

    // A fired timer is not resurrected by moving the clock back.
    engine.rewind(2s);
    std::cout << "pending after rewind: " << engine.pending_count() << "\n";

    // Absolute deadlines: scheduling 5 days out needs no long-lived sleep.
    auto far = engine.schedule(5 * 24h);
    std::cout << "far timer left: " << engine.time_until(far)->count() / 1000000 << " ms\n";
}
```

### Sample Output

```text
1 timer fired, clock now at 31000 ms
pending after rewind: 0
far timer left: 432000000 ms
```

Ten lines, no thread, no `sleep_for`, and the whole program finishes in microseconds. Note `432000000`: a 5-day timer is one `schedule` call and one `time_until` read — no timers thread, no sleeping worker.

### Legacy named clocks

```cpp
#include "time_lib.h"
#include <iostream>

int main() {
    Time t;                                     // deprecated alias of Time_Legacy

    t.create24HourClock("work");
    t.setTimeTo24Hour("work", 14, 25, 30);
    t.outputNowTime("work");

    t.to12HourClock("work");
    t.outputNowTime("work");
}
```

```text
Created 24-hour clock 'work'.
'work' set to 14:25:30 (24-hour).
work (24-hour): 14:25:30
Converted 'work' to 12-hour: 02:25:30 PM
work (12-hour): 02:25:30 PM
```

## Measure Before Trusting

From `bench/bench_engine.cpp` — single thread, `-O2`, GCC. Run it yourself; numbers vary by machine.

| Workload | Result |
| --- | --- |
| Insert 1,000,000 timers spread over 5 days | **43.8 ms** total, 44 ns each, **32 MB** resident |
| Fire all 1,000,000 | **320 ms**, every timer exactly once, 0 left over |
| Cancel 500,000 | **7.0 ms** |
| Jump an empty wheel 5 days ahead | **0.0 ms** |
| 1,000 timers stepped one tick at a time | **0.04 ms** |

## API Reference

### Clock and Time — `TimeEngine`

| Method | Description |
| --- | --- |
| `set_virtual(start = 0ns)` | Switch to virtual time, starting at `start`. Clears every timer. |
| `set_real()` | Switch to the machine's `steady_clock`; the tick baseline aligns on first use. |
| `is_virtual() const` | Whether time is currently virtual. |
| `now() const` | Current engine time as a `TimePoint`. |
| `nanos_now() const` | Current engine time as `Nanos`, for cheap arithmetic. |
| `advance(by)` | Move virtual time forward and fire everything crossed. |
| `rewind(by) -> Nanos` | Move it back; returns how far it actually moved. Fired timers stay dead. |
| `set_time(t) -> bool` | Jump to any instant, forwards or backwards. Virtual mode only. |
| `clear()` | Drop every timer and every pending notice. |

### Timers

| Method | Description |
| --- | --- |
| `schedule(delay)` / `schedule(name, delay)` | One shot after `delay`, rounded **up** to 1 ms. |
| `schedule_at(when)` / `schedule_at(name, when)` | Fire at an absolute time; a past instant is due immediately. |
| `schedule_every(interval)` / `schedule_every(name, interval)` | Periodic; first shot one interval out. |
| `cancel(handle)` / `cancel(name) -> bool` | Cancel if still pending; false otherwise. |
| `pending(handle) const` | Whether this handle still refers to a live timer. |
| `time_until(handle) const` | Remaining time as `std::optional<Nanos>`; empty if gone. |
| `pending_count() const` | Timers currently on the wheel. |

### Delivery and Introspection

| Method | Description |
| --- | --- |
| `collect_due()` | Return the due handles as a `std::vector<TimerHandle>`. |
| `collect_due(TimerHandle* out, size)` | Write into your buffer, allocate nothing; returns the count. |
| `collect_due(std::vector<TimerHandle>&)` | Append into a buffer you reuse across calls. |
| `queued_count() const` | Notices produced but not yet collected (catch-up counts here). |
| `memory_bytes() const` | Resident bytes of slots, wheel tables and the notice queue. |
| `resolution()` / `max_delay()` / `bytes_per_timer()` | Compile-time constants: 1 ms, ≈49.7 days, 32. |

Delivery is a queue of `(index, generation)` pairs, so one periodic timer can produce several notices when the clock jumps far enough — each missed tick is reported, none are merged.

### Legacy API — `Time_Legacy`

The v1 named API, unchanged and still frozen.

| Method | Description |
| --- | --- |
| `create24HourClock(name)` / `create12HourClock(name)` | Create a clock in the given format. |
| `setTimeTo24Hour(name, h, m, s)` / `setTimeTo12Hour(name, isPM, h, m, s)` | Set a time; ranges are validated. |
| `outputNowTime(name) const` | Print it in its current format. |
| `to12HourClock(name)` / `to24HourClock(name)` | Convert in place. |
| `clockExists(name)` / `timerExists(name)` | Existence checks. |
| `createTimer` / `startTimer` / `stopTimer` / `resetTimer` / `deleteTimer` | Named stopwatch: start, pause, resume, reset, delete. |
| `timerElapsedSeconds(name) const` / `timerReached(name, seconds) const` | Read elapsed seconds; test a threshold. |
| `deleteClock(name)` / `deleteAllClock()` | Delete one clock, or all of them (timers untouched). |
| `help()` / `sleepSeconds(s)` | Print the built-in reference; portable sleep with a negative-value guard. |

Clocks and timers live in separate namespaces, so a clock and a timer may share a name.

## Error Handling & Return Conventions

`TimeEngine` never throws and never reports through the console: a stale handle or a cancelled timer is simply `false` / empty. Nothing is printed, because a library that logs cannot be used in a test that asserts on output.

`Time_Legacy` keeps its v1 contract: invalid usage prints a `Warning: ...` line and returns safely.

| Bad input | Behavior |
| --- | --- |
| Empty name passed to any `create*` call | Prints a warning; nothing is created. |
| Duplicate clock / timer name | Prints an "already exists" warning; the existing object is kept. |
| Out-of-range time (e.g. hour `24`, minute `60`) | Prints an "invalid time" warning; the value is rejected. |
| Operation on a missing clock / timer | Prints a "not found" warning and returns. |
| `timerElapsedSeconds()` on a missing timer | Prints a warning and returns `-1.0`. |
| `timerReached(name, negativeThreshold)` | Returns `false` without a warning. |
| `timerReached()` on a missing timer | Prints a warning and returns `false`. |
| `sleepSeconds(negative)`, `NaN` or infinite | Prints a warning and does not sleep. |
| Repeated `startTimer()` on a running timer | Prints an "already running" warning. |
| Repeated `stopTimer()` on a stopped timer | Prints a "not running" warning. |

Use `clockExists()` / `timerExists()` to tell "object missing" apart from a legitimate zero value.

## What This Is Not

- **It cannot make existing `std::chrono::now()` / `::time()` calls injectable.** That needs interception, which is what `libfaketime` does with `LD_PRELOAD`. This engine works because *your code asks the engine*. With hardcoded call sites, no header-only library helps.
- **The clock half is not unique any more.** Abseil shipped `absl::Clock`, `absl::SimulatedClock` and `absl::MockClock` in 2026, `SetTime` included, so it can go backwards too. If clock injection is all you need and you already use Abseil, use Abseil.
- **What Abseil does not give you is the scheduler** — a queue holding a million entries at 1 ms resolution — and it is not header-only. That is the actual claim here.
- **1 ms is the floor.** `schedule(500us)` rounds up to 1 ms. There is no sub-millisecond mode.
- **No callbacks, no threads.** You call `advance` and `collect_due`. A background driver is ten lines you write around it.
- **No timezones, no calendar.** No tzdata, no DST rules, no month arithmetic; use `date.h` or C++20 `tzdb`.
- **Catch-up cost is linear in missed ticks.** A 1 ms periodic timer jumped a full day queues 86.4 million notices (~690 MB); over the wheel's 49.7-day span that is 3.4 GB, and the allocation throws. Jumping days with a millisecond heartbeat is not what this is for. A catch-up policy (skip / coalesce / fire-all) is v2.1.0 work.
- **Long delays are clamped, not rejected.** `schedule(60d)` fires at the 49.7-day ceiling. Jumps past the 64-bit nanosecond range saturate instead of wrapping, and time stops moving at that ceiling.
- **`steady_clock` stops during system suspend** on Linux, so "30 seconds" excludes the time the machine slept. Inherited behaviour, stated here instead of hidden.

## Project Structure

```text
Time/
├── src/
│   └── time_engine.h        # TimeEngine: instance clock + timing wheel (header-only)
├── time_legacy/
│   ├── time_lib.h           # Time_Legacy: the v1 named-clock API
│   └── time.cpp             # Time_Legacy implementation
├── tests/
│   ├── engine_test.cpp      # 494 assertions: engine
│   ├── good_test.cpp        # 12 assertions: legacy, normal paths
│   └── bad_test.cpp         # 18 assertions: legacy, abuse paths
├── bench/
│   └── bench_engine.cpp     # the numbers quoted above
├── .github/
│   ├── ISSUE_TEMPLATE/
│   │   └── bug_report.md
│   └── workflows/
│       └── ci.yml
├── CMakeLists.txt
├── CHANGELOG.md
├── LICENSE
├── CONTRIBUTING.md
├── README.md
└── README.zh-CN.md
```

## Building & Testing

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

./build/engine_test     # engine: virtual time, rewind, 5-day range, 1M smoke
./build/good_test       # legacy: normal paths
./build/bad_test        # legacy: abuse paths
./build/bench_engine    # the table above
```

Or run all three suites through CTest, which needs no path:

```bash
ctest --test-dir build --output-on-failure
```

To skip the tests and benchmarks and build only the libraries:

```bash
cmake -S . -B build -DBUILD_TESTS=OFF
```

### What the suites cover

- **`engine_test`** — virtual-time determinism, deadline ordering, 1 ms quantisation, the 5-day ceiling, rewind semantics (no resurrection, no stale notices), `set_time` forwards and backwards, stale-handle safety, periodic re-arming, the real-clock path, engine isolation, 1,000 same-deadline bursts, a random 400-timer sweep, and a 100k-timer smoke test.
- **`good_test`** — legacy normal paths: clock creation, time setting, 12h/24h conversion, output, timer start / pause / resume / reset, elapsed reading, threshold checks, sleep and deletion.
- **`bad_test`** — legacy abuse paths: negative sleep, empty and duplicate names, out-of-range time, missing objects, repeated start/stop, negative thresholds, missing-timer queries.

All suites are assertion-based: each case prints `[ OK ]` or `[FAIL]`, and the process exits non-zero if anything fails, so CI fails loudly instead of relying on someone reading the output. They run on every pull request against GCC 14 and Clang 18.

## Roadmap

- `v1.4.0` — **shipped**: empty-name validation, CMake support, in-repo suites, timers marked stable.
- `v1.4.1` — **shipped**: header renamed to `time_lib.h` (the old name shadowed the C standard `time.h`), CI live.
- `v1.4.2` — **shipped**: every console message and `help()` rewritten in English; no API change.
- `v2.0.0` — **shipped**: `TimeEngine`, virtual/real time, indexed timing wheel, 1M timers, rewind.
- `v2.0.1` — **shipped**: real-clock baseline after a virtual jump, saturating jumps instead of signed overflow, CTest registration, docs catch-up with the code.
- `v2.1.0` — planned: a catch-up policy for periodic timers (skip / coalesce / fire-all), and `sleep_until` with drift compensation and documented suspend semantics. The existing polling API stays as-is; both are additions, not replacements.
- Out of scope by design: tzdata, calendar arithmetic, and interception of existing call sites.

## Contributing

Bug reports and pull requests are welcome — a reproducer is more useful than a description.

- **In scope:** correctness bugs, timer-path performance with before/after numbers, and documentation fixes.
- **Out of scope:** timezones, calendar arithmetic, sub-millisecond resolution, threading, callbacks, and interception of existing `chrono` call sites. These are boundaries, not gaps.
- **Before you open a PR:** `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build --output-on-failure`. CI runs GCC 14 and Clang 18; both must be green.

The full rules — commit message format, what a performance claim needs, how to report a timing-dependent bug — are in [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 dong-cgc.

# Time — Modern C++20 Clock & Timer Library

🌐 [English](README.md) | [中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![Version](https://img.shields.io/badge/version-v1.4.2-orange)](https://github.com/dong-cgc/Time/releases)
[![Status](https://img.shields.io/badge/status-stable-brightgreen)](https://github.com/dong-cgc/Time/releases)
[![CI](https://github.com/dong-cgc/Time/actions/workflows/ci.yml/badge.svg)](https://github.com/dong-cgc/Time/actions/workflows/ci.yml)

A lightweight, dependency-free C++20 library that manages **named 12-hour / 24-hour clocks** together with an **independent, callback-free timer**. Bad input never throws or crashes: the library prints a clear warning and returns safely.

> **English only:** API names, documentation and every console message are in English.

## Why This Library

Most time utilities in C++ take one of two shapes: stopwatch helpers that measure a block of code, or scheduled-task frameworks driven by callbacks and background threads. This library is deliberately neither.

- **You poll, you don't get called back.** Call `timerReached(name, seconds)` from your own main loop. No threads, no callback registration, no hidden state machines.
- **Clocks and timers are managed by name.** Create, address, convert and delete objects by string name instead of keeping pointers or handles around.
- **Two time systems, kept apart.** 12-hour and 24-hour clocks live in separate containers and never collide.
- **Predictable failure.** A wrong name or an out-of-range time produces a printed warning; it never becomes an exception or undefined behavior.

Good fit: game loops, embedded-style polling code, simulations, teaching demos, and small single-threaded utilities.

Not a fit: cron-style scheduling, background timers that must fire while your program blocks, timezone-aware calendar math (tzdata is intentionally unsupported), or multi-threaded time management (planned for v1.5.0).

## Features

- **Dual clock systems** — separate storage for 24-hour and 12-hour clocks; names are unique across both.
- **Format conversion** — `to12HourClock()` / `to24HourClock()` with correct AM/PM boundary handling at `00:xx` and `12:xx`.
- **Independent timer module** — start / pause / resume / reset, read elapsed seconds, and test a threshold; backed by `std::chrono::steady_clock`.
- **Input validation everywhere** — empty names, duplicate names, out-of-range time values and missing objects are all rejected with a prompt.
- **`sleepSeconds()` helper** — portable sleep with a negative-value guard.
- **Zero third-party dependencies** — standard library only (`<chrono>`, `<thread>`, `<format>`, `<unordered_map>`).
- **CMake ready** — build the static library and both test programs with one command.
- **Two regression suites in-repo** — `tests/good_test.cpp` (normal paths) and `tests/bad_test.cpp` (abuse paths).

## Version Status

| Version | Status |
| --- | --- |
| `v1.4.2` (current) | **English-only console output and help text**, API unchanged |
| `v1.4.1` | Patch release: header renamed to `time_lib.h`, CI live |
| `v1.4.0` | First stable release, API frozen |
| Timer module | Stable (was beta in `v1.3.0` – `v1.3.3`) |
| `v1.5.0` | Planned: optional multi-thread scheduler |

Public API is backward compatible across `v1.3.0` – `v1.4.1`. Breaking changes are not expected after `v1.4.0`.
The only integrator-visible change in `v1.4.1` is the header name: `#include "time_lib.h"` instead of `time.h`.

## Requirements

- A C++20 compiler with `<format>` support: GCC 13+, Clang 16+, or MSVC 2022 (17.6+).
- CMake 3.16+ (only if you use the provided build files).
- No external libraries, no package manager.

## Installation

### Option A — CMake (recommended)

```bash
git clone https://github.com/dong-cgc/Time.git
```

Then, in your own `CMakeLists.txt`:

```cmake
add_subdirectory(Time)
target_link_libraries(your_target PRIVATE time_lib)
```

The include directory is exported as `PUBLIC`, so `#include "time_lib.h"` works without extra flags.

### Option B — Copy the sources

Copy `src/time_lib.h` and `src/time.cpp` into your project and compile them alongside your code:

```bash
g++ -std=c++20 -Isrc main.cpp src/time.cpp -o demo
./demo
```

## Quick Start

```cpp
#include "time_lib.h"
#include <iostream>

int main() {
    Time t;

    // ---- Clocks ----
    t.create24HourClock("work");
    t.setTimeTo24Hour("work", 14, 25, 30);
    t.outputNowTime("work");

    t.to12HourClock("work");
    t.outputNowTime("work");

    // ---- Timer ----
    t.createTimer("stopwatch");
    t.startTimer("stopwatch");
    t.sleepSeconds(2.0);
    std::cout << "elapsed: " << t.timerElapsedSeconds("stopwatch") << " s\n";
    t.stopTimer("stopwatch");

    return 0;
}
```

### Sample Output

```text
Created 24-hour clock 'work'.
'work' set to 14:25:30 (24-hour).
work (24-hour): 14:25:30
Converted 'work' to 12-hour: 02:25:30 PM
work (12-hour): 02:25:30 PM
Created timer 'stopwatch'.
Timer 'stopwatch' started.
elapsed: 2.00012 s
Timer 'stopwatch' paused.
```

## API Reference

### Clock Management

| Method | Description |
| --- | --- |
| `create24HourClock(name)` | Create a 24-hour clock. |
| `create12HourClock(name)` | Create a 12-hour clock. |
| `setTimeTo24Hour(name, hour, minute, second)` | Set a 24h time (`hour` 0–23, minute/second 0–59). |
| `setTimeTo12Hour(name, isPM, hour, minute, second)` | Set a 12h time (`hour` 1–12; `isPM = true` means PM). |
| `outputNowTime(name) const` | Print the clock in its current format. |
| `to12HourClock(name)` | Convert a 24h clock to 12h; the stored type is replaced. |
| `to24HourClock(name)` | Convert a 12h clock to 24h; the stored type is replaced. |
| `clockExists(name) const` | Check whether a clock with this name exists (24h or 12h). |
| `deleteClock(name)` | Delete one clock. |
| `deleteAllClock()` | Delete **all clocks** (timers are untouched). |
| `help()` | Print the built-in command reference. |

### Timer Management

The timer subsystem is fully decoupled from clocks and uses its own namespace, so a clock and a timer may share a name.

| Method | Description |
| --- | --- |
| `createTimer(name)` | Create an independent timer. |
| `startTimer(name)` | Start or resume the timer. |
| `stopTimer(name)` | Pause the timer and accumulate elapsed time. |
| `resetTimer(name)` | Reset elapsed time to zero and stop the timer. |
| `timerElapsedSeconds(name) const` | Return elapsed seconds as `double`; a running timer keeps counting. |
| `timerReached(name, seconds) const` | Return `true` when elapsed time is `>= seconds`. |
| `timerExists(name) const` | Check whether a timer with this name exists. |
| `deleteTimer(name)` | Delete one timer. |

### Utility

| Method | Description |
| --- | --- |
| `sleepSeconds(seconds)` | Sleep for the given number of seconds; negative values are rejected. |

## Error Handling & Return Conventions

Invalid usage never throws and never crashes. The library prints a `Warning: ...` line and returns safely.

| Bad input | Behavior |
| --- | --- |
| Empty name passed to any `create*` call | Prints a warning; nothing is created. |
| Duplicate clock / timer name | Prints an "already exists" warning; the existing object is kept. |
| Out-of-range time (e.g. hour `24`, minute `60`) | Prints an "invalid time" warning; the value is rejected. |
| Operation on a missing clock / timer | Prints a "not found" warning and returns. |
| `timerElapsedSeconds()` on a missing timer | Prints a warning and returns `-1.0`. |
| `timerReached(name, negativeThreshold)` | Returns `false` without a warning. |
| `timerReached()` on a missing timer | Prints a warning and returns `false`. |
| `sleepSeconds(negative)` | Prints a warning and does not sleep. |
| Repeated `startTimer()` on a running timer | Prints an "already running" warning. |
| Repeated `stopTimer()` on a stopped timer | Prints a "not running" warning. |

Use `clockExists()` / `timerExists()` to tell "object missing" apart from a legitimate zero value.

## Project Structure

```text
Time/
├── src/
│   ├── time_lib.h
│   └── time.cpp
├── tests/
│   ├── good_test.cpp
│   └── bad_test.cpp
├── .github/
│   └── workflows/
│       └── ci.yml
├── CMakeLists.txt
├── CHANGELOG.md
├── LICENSE
├── README.md
└── README.zh-CN.md
```

## Building & Testing

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

./build/good_test
./build/bad_test
```

To skip the test programs and build only the library:

```bash
cmake -S . -B build -DBUILD_TESTS=OFF
```

### What the two suites cover

- **`good_test`** — normal paths: clock creation, time setting, 12h/24h conversion, output, timer start / pause / resume / reset, elapsed reading, threshold checks, sleep and deletion.
- **`bad_test`** — abuse paths: negative sleep, empty and duplicate names, out-of-range time, operations on missing objects, repeated start/stop, negative thresholds, missing-timer queries.

Both suites are assertion-based: each case prints `[ OK ]` or `[FAIL]`, and the process exits non-zero if anything fails, so CI fails loudly instead of relying on someone reading the output. They run on every push against GCC 14 and Clang 18.

## Roadmap

- `v1.4.0` — **shipped**: empty-name validation, CMake support, in-repo regression suites, timer marked stable.
- `v1.4.1` — **shipped**: header renamed to `time_lib.h` (the old name shadowed the C standard `time.h`), CI live on GCC 14 / Clang 18.
- `v1.4.2` — **shipped**: every console message and `help()` rewritten in English; no API change.
- `v1.5.0` — planned: an **optional** multi-thread scheduler that manages clocks and timers dynamically against local time. The existing single-threaded polling API stays as-is; the scheduler will be added on top, not replace it. Timezone database (tzdata) support is intentionally out of scope.
- Between releases: a quiet observation period, with fixes only if real issues are reported.

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 dong-cgc.

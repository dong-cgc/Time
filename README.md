# Time — Modern C++20 Clock & Timer Library

🌐 [English](README.md) | [中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![Version](https://img.shields.io/badge/version-v1.3.4-orange)](https://github.com/dong-cgc/Time/releases)
[![Status](https://img.shields.io/badge/status-not%20stable-red)](https://github.com/dong-cgc/Time/releases)

A lightweight, dependency-free C++20 library for managing **12-hour / 24-hour clocks** and an **independent stopwatch-style timer**. It validates input, prints clear warnings on misuse instead of throwing, and ships with a built-in help menu.

> **Note:** The library's console messages are currently written in **Chinese**, while the API names, identifiers and documentation are in English.

## Features

- **Dual clock systems** — 24-hour and 12-hour clocks are stored in separate containers, with globally unique names across both systems.
- **Format conversion** — convert a clock between 12h and 24h with correct AM/PM boundary handling (`00:xx` / `12:xx`).
- **Independent timer module** — a decoupled stopwatch backed by `std::chrono::steady_clock`: start / resume / pause / reset, read elapsed seconds, and check a threshold.
- **`sleepSeconds()` helper** — portable sleep with negative-value guard.
- **Defensive by design** — invalid time values, duplicate names and missing objects print a warning and return safely; the program never crashes on bad input.
- **Zero third-party dependencies** — only the C++20 standard library (`<chrono>`, `<thread>`, `<format>`, `<unordered_map>`, ...).
- **Built-in `help()`** — print the full command reference at runtime.
- Good-path and bad-path test suites both passed on **v1.3.3**.

## Version Status

| Version | Status |
| --- | --- |
| `v1.3.4` (current) | Patch release, **not marked stable** |
| Timer module (since `v1.3.0`) | **Beta** |
| `v1.4.0` (planned) | Target: the first **stable** release |

The public API is backward compatible across `v1.3.0` – `v1.3.4`.

## Requirements

- A C++20 compiler with `<format>` support, for example GCC 13+, Clang 16+ or MSVC 2022 (17.6+).
- No external libraries or package manager required.

## Installation

Copy `src/time.h` and `src/time.cpp` into your project, or compile them together with your `main.cpp`.

```bash
g++ -std=c++20 -Isrc main.cpp src/time.cpp -o demo
./demo
```

If `time.h` is already on your include path, the `-Isrc` flag can be omitted.

## Quick Start

```cpp
#include "time.h"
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
成功创建24小时制时钟 work
 work 已设置24h时间：14:25:30
 work  24H制式：14:25:30
转换成功： work 已转为12H制式 02:25:30 PM
 work  12H制式：02:25:30 PM
成功创建独立计时器 stopwatch
计时器 stopwatch 已开始
elapsed: 2.00012 s
计时器 stopwatch 已暂停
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
| `to12HourClock(name)` | Convert a 24h clock to 12h (the stored type is replaced). |
| `to24HourClock(name)` | Convert a 12h clock to 24h (the stored type is replaced). |
| `clockExists(name) const` | Check whether a clock with this name exists (24h or 12h). |
| `deleteClock(name)` | Delete one clock. |
| `deleteAllClock()` | Delete **all clocks** (timers are not affected). |
| `help()` | Print the built-in command reference. |

### Timer Management

The timer subsystem is fully decoupled from clocks and uses its own namespace. A clock and a timer may share the same name.

| Method | Description |
| --- | --- |
| `createTimer(name)` | Create an independent timer. |
| `startTimer(name)` | Start or resume the timer. |
| `stopTimer(name)` | Pause the timer and accumulate elapsed time. |
| `resetTimer(name)` | Reset elapsed time to zero and stop the timer. |
| `timerElapsedSeconds(name) const` | Return elapsed seconds (`double`); a running timer keeps counting. |
| `timerReached(name, seconds) const` | Return `true` if elapsed time is `>= seconds`. |
| `timerExists(name) const` | Check whether a timer with this name exists. |
| `deleteTimer(name)` | Delete one timer. |

### Utility

| Method | Description |
| --- | --- |
| `sleepSeconds(seconds)` | Sleep for the given number of seconds; negative values are rejected. |

## Error Handling & Return Conventions

Invalid usage never throws or crashes; the library prints a Chinese warning and returns safely.

| Bad input | Behavior |
| --- | --- |
| `sleepSeconds(-1.0)` | Prints a warning and does not sleep. |
| Duplicate clock / timer name | Prints an "already exists" warning; the existing object is kept. |
| Out-of-range time (e.g. hour `24`, minute `60`) | Prints an "invalid time" warning; the value is rejected. |
| Operation on a missing clock / timer | Prints a "not found" warning and returns. |
| `timerElapsedSeconds()` on a missing timer | Prints a warning and returns `-1.0`. |
| `timerReached(name, negativeThreshold)` | Returns `false` without a warning. |
| `timerReached()` on a missing timer | Prints a warning and returns `false`. |
| Repeated `startTimer()` on a running timer | Prints an "already running" warning. |
| Repeated `stopTimer()` on a stopped timer | Prints a "not running" warning. |

Use `clockExists()` / `timerExists()` to distinguish "object missing" from a valid zero value.

## Project Structure

```text
Time/
├── src/
│   ├── time.h
│   └── time.cpp
├── LICENSE
├── README.md
└── README.zh-CN.md
```

## Testing

Two suites were verified on `v1.3.3`:

- **Good-path suite** — clock creation, time setting, 12h/24h conversion, output, timer start / pause / resume / reset, elapsed reading, threshold check, sleep and deletion.
- **Bad-path suite** — negative sleep, duplicate names, out-of-range time, operations on missing objects, repeated start/stop, negative threshold and missing-timer queries.

Both suites completed without crashes, hangs or unexpected state corruption. A formal `tests/` directory with reproducible harnesses is planned for `v1.4.0`.

## Roadmap

- **v1.4.0 (planned first stable)**
  - Empty-name input validation.
  - Ship reproducible good-path and bad-path test suites with the repository.
  - Documentation and example cleanup.
- The timer module remains **Beta** until the stable hardening pass is complete.
- **v1.5.0** plans to add multithreading, dynamically managing clocks and timers based on your device's time. **tzdata support is not planned.**

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 dong-cgc.

# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

> **Stability note:** `v1.4.0` is the first **stable** release.
> All versions before it (`v1.0.0` – `v1.3.3`) are development / iteration releases.
> Starting from v1.4.0, all public APIs are frozen and considered stable.

## [v2.0.1] - 2026-12-09

Hardening release on top of v2.0.0: no API change, no behaviour change beyond
the fixes below, and every existing call keeps working.

### Fixed
- `set_real()` after any virtual time left the tick cursor at the abandoned
  virtual position, so real-clock timers were silently swallowed until the
  machine clock caught up (one day of virtual time meant one day of dead timers
  with no error and no output). `set_real()` now resets the cursor and re-anchors
  on the next real timer; covered by a regression test.
- Rounding a delay up to ticks added `kTickNs - 1` before dividing, which is
  signed-overflow UB for a delay near `INT64_MAX`; the resulting nanosecond value
  then wrapped `now()` to negative time. The rounding is now overflow-free and
  jumps saturate at the 64-bit nanosecond ceiling instead of wrapping.
- A periodic timer the catch-up guard could not outrun was left live but
  unlinked while still reporting a stale wheel level, so a later cancel could
  unlink it from a bucket it was no longer part of. It is now marked unseated.
- `Time_Legacy::sleepSeconds()` accepted `NaN` and `+inf` (`sec < 0` is false for
  both) and passed them to `sleep_for`; both are rejected with a warning now.
- `Time_Legacy`: removed the unused `m_timerSystemReady` member and renamed the
  generic `TIME_H` include guard, which another header could collide with.

### Added
- 12 assertions for the three engine fixes: the real clock after a virtual jump,
  a saturating `advance(Nanos::max())`, and a delay clamped at the wheel ceiling
  (494 total in `engine_test`).
- CTest registration for all three suites, so `ctest --test-dir build
  --output-on-failure` runs them without a hardcoded path.
- `CONTRIBUTING.md`, a contribution section in both READMEs, and a bug-report
  issue template.

### Changed
- `README.md` / `README.zh-CN.md`: v2.0.1 status row, CTest instructions, and two
  limits now stated instead of implied — the notice cost of catching up a fast
  periodic timer, and clamping/saturation for oversized delays and jumps.

## [v2.0.0] - 2026-12-08

### Added
- `TimeEngine` (`src/time_engine.h`, header-only, C++20, no dependencies):
  an instance-scoped clock plus a poll-based timer queue. Each engine owns its
  clock, so engines never interfere and nothing outside the engine is affected.
- Virtual time: `set_virtual()`, `advance(d)`, `now()`. A 30-second timeout can
  be verified without sleeping; the test suite does it in about 3 microseconds.
- `TimerHandle` (index + generation) as the hot-path identity: `schedule`,
  `schedule_every`, `cancel`, `pending`, `time_until`, plus named variants that
  only touch the name map on create / cancel / lookup.
- `collect_due(TimerHandle*, size)` and `collect_due(std::vector<TimerHandle>&)`:
  poll-driven, no callbacks, no background thread, no lock.
- `tests/engine_test.cpp`: 482 assertions covering virtual-time determinism,
  deadline ordering, 1 ms quantisation, the 5-day ceiling, rewind semantics,
  `set_time` in both directions, stale-handle safety, periodic re-arming,
  engine isolation, the real-clock path, a 1000-timer burst on the same
  deadline, a random 400-timer sweep and a 100k-timer smoke test.
- Storage is now an **indexed hierarchical timing wheel** (4 levels x 256
  buckets, 1 ms tick) instead of a heap: insert, cancel and cascade are constant
  time list operations, and one million timers cost 32 MB and one allocation
  family, not one allocation each.
- 1 ms resolution, 4294967295 ticks ceiling (~49.7 days), so a 5-day timer is
  measured in one tick and needs no long-lived sleep.
- `rewind(d)` / `set_time()` keep absolute deadlines intact: moving the clock
  backwards re-derives nothing (bucket indices follow the deadline, not the
  clock), and jumping forwards distills every crossed bucket before firing, so
  a skipped bucket can never swallow a timer.
- `bench/bench_engine.cpp`: measured 1M inserts in 43.8 ms (44 ns/timer, 32 MB),
  1M timers fired in 320 ms, 500k cancels in 7.0 ms, and a 5-day jump over an
  empty wheel in 0.0 ms.

### Changed
- `class Time` renamed to `Time_Legacy`; it now covers only the name-based
  clock, while timers belong to `TimeEngine`. `Time` remains as a deprecated
  alias, so existing code still compiles.
- `CMakeLists.txt`: project version `2.0.0`, a header-only `time_engine`
  target (aliased `timelib::engine`), an `engine_test` executable and a
  `bench_engine` executable.
- `README.md` / `README.zh-CN.md` rewritten for v2: the positioning moved from
  named clocks to the time engine, the measured numbers are quoted on the first
  screen, and the scope limits are stated instead of implied.
- old APIs `class Time_Legacy` moved to folder `time_legacy`; the engine stays
  header-only in `src/`, and the legacy suites (`good_test`, `bad_test`) still
  build against it and still run.

## [v1.4.2] - 2026-12-07

### Changed
- **Console output is now English-only.** All runtime messages (`Created ...`, `Warning: ...`) and the `help()` screen were rewritten from Chinese to English; the library no longer prints Chinese anywhere.
- `help()` reformatted for an English reader: English parameter names plus one-line descriptions.
- Test suites: case descriptions, section labels and log text translated to English, so CI logs are readable for every contributor.
- README files: sample output, language note and error-handling section updated to match the English messages.

### Notes
- **No API changes**: the class, all functions, signatures and behaviour are untouched. Only the printed text changed.
- Anyone matching on the exact console strings should update their expectations.

## [v1.4.1] - 2026-12-06

### Fixed
- **Public header renamed**: `src/time.h` → `src/time_lib.h`. The old name shadowed the C standard library `time.h`, so any translation unit that included `<ctime>`, `<chrono>` or `<thread>` together with the library header failed to compile with `error: 'clock' has not been declared in '::'`.
- README examples, project layout and include snippets now use the new header name.
- README testing section now describes both suites as assertion-based (non-zero exit code on failure), matching the code.

### Changed
- CI added: GCC 14 / Clang 18 matrix on ubuntu-24.04, both regression suites run on every push.

## [v1.4.0] - 2026-12-06

### Added
- Empty-name validation for `create24HourClock`, `create12HourClock` and `createTimer`; empty names will be rejected with a prompt.
- CMake build system support, C++20 enforced.
- `tests/` directory containing good-path and bad-path regression test suites, tracked in version control.

### Changed
- Timer subsystem is no longer beta; it is stable now.
- Full regression testing (good + bad) required before any future release.

### Notes
- **No breaking API changes**, fully backward compatible with v1.3.x.
- This is the baseline stable release. New feature work (multi-thread scheduler) will begin after a period of observation.

## [v1.3.4] - 2026-12-06

> Documentation update only, NOT STABLE
- Add CHANGELOG.md to repository
- Rewrite and synchronize README.md (English) and README.zh-CN.md (Chinese)
- Add repository topics for GitHub discoverability
- Refine repository short description on GitHub About panel
- No source code / API changes, fully compatible with v1.3.0 ~ v1.3.3

## [v1.3.3] - 2026-12-05

### Fixed
- Removed all `【】` bracket symbols from console output; names are now separated by plain spaces.
- Removed the redundant English remark appended to the clock creation message.
- Fixed an empty-name printing bug in `create24HourClock`, `create12HourClock` and `createTimer`: the name was printed after `std::move` transferred the string, so the log showed an empty name. The name is now printed before the move.
- Preserved all original output whitespace.

### Notes
- No API or core logic changes; fully backward compatible with `v1.3.0` – `v1.3.2`.
- Good-path and bad-path test suites both passed.

## [v1.3.2] - 2026-12-05

### Added
- `clockExists(std::string_view clockName) const` to check whether a clock is registered, paired with `timerExists()`.

### Changed
- Improved the duplicate-name collision hint for clock creation.
- Updated the built-in `help()` menu to list the existence-check APIs.

### Notes
- No new functional features; fully backward compatible with `v1.3.0` / `v1.3.1`.
- Clock and Timer subsystems remain fully decoupled.

## [v1.3.1] - 2026-12-05

### Added
- `timerExists(std::string_view timerName) const` to check whether a timer is registered.

### Fixed
- Resolved the ambiguity of `-1.0` returned by `timerElapsedSeconds()` for a missing timer: callers can now distinguish "timer does not exist" from "timer elapsed zero seconds" via `timerExists()`.

### Notes
- No breaking changes; all existing APIs remain unchanged.
- Clock and Timer subsystems remain fully decoupled.

## [v1.3.0] - 2026-12-05

### Added
- Independent, decoupled timer module with its own storage, separate from clocks:
  - `createTimer(std::string timerName)`
  - `startTimer(std::string_view timerName)`
  - `stopTimer(std::string_view timerName)`
  - `resetTimer(std::string_view timerName)`
  - `deleteTimer(std::string_view timerName)`
  - `timerElapsedSeconds(std::string_view timerName) const`
  - `timerReached(std::string_view timerName, double seconds) const`
- Timer state is backed by `std::chrono::steady_clock` and supports start / pause / resume / reset.

### Notes
- Timer and Clock are stored in separate containers and do not share names.

## [v1.2.0] - 2026-12-03

### Added
- `sleepSeconds(double sec)` to pause the program for a given number of seconds.

### Changed
- Prepared the internal architecture for the timer module and future auto-clock tick support (timer system state member introduced).

## [v1.1.0] - 2026-12-02

### Added
- `to12HourClock(std::string_view clockName)` to convert a 24-hour clock to a 12-hour clock.
- `to24HourClock(std::string_view clockName)` to convert a 12-hour clock to a 24-hour clock.
- Correct AM/PM handling, including the `00:xx` and `12:xx` boundary cases.

## [v1.0.1] - 2026-12-01

### Changed
- Restructured the project: moved `time.h` and `time.cpp` into the `src/` directory.

### Notes
- No public API changes; this is a layout-only refactor.

## [v1.0.0] - 2026-12-01

### Added
- Initial modern C++20 clock manager implementation.
- 24-hour clock: `create24HourClock`, `setTimeTo24Hour`.
- 12-hour clock: `create12HourClock`, `setTimeTo12Hour` (with AM/PM flag).
- `outputNowTime` to print a clock in its current format.
- `deleteClock` and `deleteAllClock` for clock removal.
- `help()` to print the built-in command reference.
- Separate storage for 24-hour and 12-hour clocks.

[v1.4.1]: https://github.com/dong-cgc/Time/releases/tag/v1.4.1
[v1.4.0]: https://github.com/dong-cgc/Time/releases/tag/v1.4.0
[v1.3.3]: https://github.com/dong-cgc/Time/releases/tag/v1.3.3
[v1.3.2]: https://github.com/dong-cgc/Time/releases/tag/v1.3.2
[v1.3.1]: https://github.com/dong-cgc/Time/releases/tag/v1.3.1
[v1.3.0]: https://github.com/dong-cgc/Time/releases/tag/v1.3.0
[v1.2.0]: https://github.com/dong-cgc/Time/releases/tag/v1.2.0
[v1.1.0]: https://github.com/dong-cgc/Time/releases/tag/v1.1.0
[v1.0.1]: https://github.com/dong-cgc/Time/releases/tag/v1.0.1
[v1.0.0]: https://github.com/dong-cgc/Time/releases/tag/v1.0.0

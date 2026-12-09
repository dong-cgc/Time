# Contributing to Time

Thanks for looking. This is a small library with a narrow scope, so the fastest way to get a change accepted is to keep it inside that scope.

## Scope

In scope:

- Correctness bugs in `TimeEngine` (virtual and real time, wheel behaviour, handle safety).
- Correctness bugs in `Time_Legacy` — it is frozen, but wrong output is still a bug.
- Performance work on the timer path, with before/after numbers.
- Documentation fixes: unclear wording, wrong numbers, broken links, missing behaviour.

Out of scope, and will be closed without discussion: timezones/tzdata, calendar arithmetic, sub-millisecond resolution, thread-safe or multi-threaded execution, callbacks, and anything that requires intercepting existing `std::chrono` or `::time()` call sites. These are deliberate boundaries, not gaps — see "What This Is Not" in the README.

There is no package manager packaging on purpose. Please do not send vcpkg/Conan recipes.

## Building and testing

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

ctest --test-dir build --output-on-failure
```

The three suites can also be run directly:

```bash
./build/engine_test    # TimeEngine: virtual time, rewind, 5-day range, 1M smoke
./build/good_test      # Time_Legacy: normal paths
./build/bad_test       # Time_Legacy: abuse paths
```

Benchmarks:

```bash
./build/bench_engine
```

## Requirements for a pull request

1. **It compiles and runs.** All three suites must pass, and the build must be warning-clean with `-Wall -Wextra`. CI runs GCC 14 and Clang 18 on Ubuntu 24.04; a PR that only works on one compiler will not be merged.
2. **One commit, one purpose.** Rebase away fixup commits.
3. **Commit message:** one line, English, imperative, no trailing period, matching the existing history:
   `fix: keep periodic timer in wheel after cascade` / `docs: correct the 5-day ceiling in README`.
4. **No new dependencies.** The engine is header-only and standard-library only. Tests may not add a framework either — the suites are assertion based by design.
5. **New behaviour comes with an assertion.** Extend `tests/engine_test.cpp` (or the legacy suite) so the change is covered even if nobody reads the diff.
6. **Performance claims need a reproduction.** If you claim a speedup, include the `bench_engine` output before and after, plus compiler, flags and machine.
7. **Public API changes need a reason.** The v1 API is frozen as `Time_Legacy`. Additions are welcome when they solve a stated problem; renames and removals need a v2-style breaking release, not a patch.

## How to report a bug

Open an issue with (the Bug report template asks for exactly these fields):

- compiler and version, standard library, OS;
- what you did, what you expected, what happened;
- the smallest source you can reduce it to (a full `main()` that prints wrong output is perfect);
- for timer bugs: the sequence of `schedule` / `advance` / `rewind` / `set_time` calls, and whether the engine was virtual or real.

If the bug is timing-dependent, say so — then include the values you saw, because "sometimes wrong" is not reproducible.

## Licence

By contributing you agree that your work is released under the [MIT License](LICENSE), the same terms the project already uses.

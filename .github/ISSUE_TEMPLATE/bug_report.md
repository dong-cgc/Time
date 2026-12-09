---
name: Bug report
about: Something in TimeEngine or Time_Legacy behaves wrongly
title: ""
labels: bug
assignees: ""
---

<!--
Before filing: please reduce the problem to the smallest program that shows it.
"Sometimes the timer fires late" cannot be acted on; "advance(31s) fires 0 timers
instead of 1, from this 20-line main()" can.
-->

## Environment

- Compiler and version (`g++ --version` / `clang++ --version`):
- Standard library (libstdc++ / libc++ / MSVC STL, and version):
- OS and architecture:
- Which API: `TimeEngine` / `Time_Legacy`
- Clock mode at the time of the bug: `set_virtual()` / `set_real()`
- Commit, tag or version you are on:

## What happened

<!-- The wrong behaviour you observed. Paste the actual output. -->

## What you expected

<!-- The correct behaviour, and why you expect it. -->

## Minimal reproduction

<!--
A complete, self-contained main() is ideal. If the engine header is long,
note which calls matter — the sequence is usually enough.
-->

```cpp
#include "time_engine.h"
#include <iostream>

using namespace timelib;
using namespace std::chrono_literals;

int main() {
    TimeEngine engine;
    engine.set_virtual();

    // your sequence of schedule / advance / rewind / set_time here

    return 0;
}
```

## Timer sequence (timer bugs only)

<!--
The exact calls, in order, that reproduce the bug, e.g.
schedule(5s) -> advance(5s) -> collect_due() -> cancel(h) -> advance(1s)
Include rewind/set_time steps if any: moving the clock backwards is the usual
source of wrong expectations.
-->

1.
2.
3.

## Is it timing-dependent?

- [ ] Always reproduces
- [ ] Only sometimes (state how often, e.g. 1 in 20 runs)

<!-- If "sometimes": report the values you saw. Non-deterministic reports need numbers. -->

## Anything else

<!-- Build flags, whether you used CMake or copied the header, sanitizer output, a Godbolt link. -->

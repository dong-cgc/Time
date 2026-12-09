# Time — 可冻结、可快进、可回退的 C++20 时间引擎

🌐 [English](README.md) | [中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![Version](https://img.shields.io/badge/version-v2.0.1-orange)](https://github.com/dong-cgc/Time/releases)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen)](src/time_engine.h)
[![CI](https://github.com/dong-cgc/Time/actions/workflows/ci.yml/badge.svg)](https://github.com/dong-cgc/Time/actions/workflows/ci.yml)

一个纯头文件、零依赖的 C++20 库，专门修两件大多数 C++ 代码处理得很糟的事：

1. **测试依赖时间的逻辑。** 测试里不睡觉、CI 不偶发失败、也不用 `LD_PRELOAD` 那类劫持。时钟可以冻结、可以跳 30 秒，也可以往回拨。
2. **扛住大量定时器。** 一百万个定时器、1 毫秒精度、5 天跨度，无后台线程、无回调。

v1 的具名时钟 API 仍然在，叫 `Time_Legacy`，原来能编过的代码不会坏。

## 为什么用它

`std::chrono` 能告诉你现在几点，但没法回答"如果三小时之后会怎样"——除非真的等三小时；它也完全没有定时器队列。于是每个项目都自己写一个 `FakeClock` 和一个堆实现的定时器循环，然后撞上同样三个问题：测试在睡觉、定时器一多就慢、回调打进已经析构的对象里。

这个库把那些反复被重写的东西打包，而且不往全局命名空间里塞东西：

- **实例级时钟。** 每个 `TimeEngine` 拥有自己的时间，两个引擎互不干扰，引擎之外不受影响——没有全局状态、没有进程级覆盖、不需要 `LD_PRELOAD`。
- **真正的调度器。** 4 层 × 256 桶的索引式时间轮，不是堆：插入、取消、级联都是链表操作，不做比较。一百万个定时器占 32 MB。
- **轮询而非回调。** 循环归你写。没有后台线程、没有锁、没有重入，失效的 `TimerHandle` 是安全空操作，而不是野调用。
- **截止时刻是绝对的。** 时钟怎么跳都不会移动定时器，只改变它还有多远——这也是"回退"能当功能用、而不只是摆设的原因。

适合：带超时和截止点的单元测试、仿真循环、游戏主循环、单线程事件循环、以及同时持有大量截止时间点的服务。

不适合：让已经硬编码的 `std::chrono::now()` / `::time()` 调用点变得可注入（那是 `libfaketime` 的拦截手段）、亚毫秒精度、时区与日历运算、后台 cron 式调度。

## 特性

- **虚拟时间** —— `set_virtual()`、`advance()`、`rewind()`、`set_time()`、`now()`。一个 30 秒超时用微秒级墙钟时间就能验证。
- **同一套 API 两种时间** —— `set_real()` 把机器的 `steady_clock` 换到底下，靠轮询驱动。
- **索引式时间轮** —— 1 ms 刻度、1024 个桶、上限约 49.7 天、每个定时器 32 字节、插入不分配内存。
- **handle 安全取消** —— `TimerHandle{index, generation}` 让"取消一个已触发或已被复用的定时器"变成空操作，而不是打错对象。
- **三种交付形态** —— `collect_due()` 返回值、写进调用方缓冲区（零分配）、追加到复用 vector。
- **诚实的自省接口** —— `pending_count()`、`queued_count()`、`time_until()`、`memory_bytes()`，以及编译期常量 `resolution()` / `max_delay()`。
- **零依赖** —— 只用标准库，纯头文件，CMake 目标 `timelib::engine`。
- **旧版保留但已挪开** —— `Time_Legacy` 保留 v1 的具名 12/24 小时时钟与计时器 API，并提供 `[[deprecated]]` 的 `Time` 别名，现在独立放在 `time_legacy/` 目录里，`src/` 只留引擎。

## 版本状态

| 版本 | 状态 |
| --- | --- |
| `v2.0.1`（当前） | 加固版：API 无变化——实钟基线修复、超大跳转饱和、新增 12 条断言 |
| `v2.0.0` | **`TimeEngine`**，纯头文件：实例时钟、虚拟时间、索引式时间轮 |
| `v1.4.2` | v1 线最后一个版本：输出全英文，API 未变 |
| `v1.4.1` | 补丁：头文件改名 `time_lib.h`，CI 上线 |
| `v1.4.0` | 首个 stable，旧 API 冻结 |
| `v2.1.0` | 计划：周期定时器追赶策略、带漂移补偿的 `sleep_until` |

v1 → v2 的破坏性变更：具名时钟 API 迁移为 `Time_Legacy`。`using Time = Time_Legacy` 被保留并标记 `[[deprecated]]`，所以已有代码仍然能编过，只是多一条警告，而不是直接编不过。

## 环境要求

- **`TimeEngine`**（`src/time_engine.h`）：任何 C++20 编译器——GCC 11+、Clang 12+、MSVC 19.29+。它不使用 `<format>`。
- **`Time_Legacy`**（`time_legacy/time_lib.h` + `time_legacy/time.cpp`）：需要支持 `<format>` 的 C++20 编译器——GCC 13+、Clang 16+、MSVC 2022 17.6+。
- 只有用到仓库自带的构建文件时才需要 CMake 3.16+。无包管理器、无第三方库。

## 安装

### 方案 A —— CMake（推荐）

```bash
git clone https://github.com/dong-cgc/Time.git
```

然后在你自己的 `CMakeLists.txt` 里：

```cmake
add_subdirectory(Time)
target_link_libraries(your_target PRIVATE timelib::engine)   # 纯头文件引擎
# target_link_libraries(your_target PRIVATE time_lib)        # 只有需要 Time_Legacy 时
```

`timelib::engine` 是 INTERFACE 目标：它携带 include 目录和 C++20 要求，本身不链接任何东西。

### 方案 B —— 只拷源码

引擎只要一个头文件：

```bash
cp src/time_engine.h your_project/
g++ -std=c++20 -Iyour_project main.cpp -o demo
```

要用旧 API，把整个 `time_legacy/` 目录拷过去参与编译：

```bash
g++ -std=c++20 -Itime_legacy main.cpp time_legacy/time.cpp -o demo
```

## 快速开始

```cpp
#include "time_engine.h"
#include <iostream>

using namespace timelib;
using namespace std::chrono_literals;

int main() {
    TimeEngine engine;
    engine.set_virtual();                        // 这条时钟属于我自己，不影响别人

    auto timeout = engine.schedule(30s);          // 在 t = 30 s 到期
    engine.advance(31s);                          // 时钟直接跳，没有任何 sleep

    auto due = engine.collect_due();
    std::cout << due.size() << " 个定时器触发，当前时钟 "
              << engine.nanos_now().count() / 1000000 << " ms\n";

    // 已经触发过的定时器，不会因为把时钟往回拨而复活。
    engine.rewind(2s);
    std::cout << "回退后仍是待触发状态的数量: " << engine.pending_count() << "\n";

    // 截止时刻是绝对的：排 5 天后的定时器也不需要长睡的工作线程。
    auto far = engine.schedule(5 * 24h);
    std::cout << "远处定时器还剩: " << engine.time_until(far)->count() / 1000000 << " ms\n";
}
```

### 示例输出

```text
1 个定时器触发，当前时钟 31000 ms
回退后仍是待触发状态的数量: 0
远处定时器还剩: 432000000 ms
```

十行代码，没有线程、没有 `sleep_for`，整个程序微秒级跑完。注意那个 `432000000`：5 天后的定时器只是一次 `schedule` 加一次 `time_until` 读取——不需要定时器线程，也不需要长睡的工作线程。

### 旧版具名时钟

```cpp
#include "time_lib.h"
#include <iostream>

int main() {
    Time t;                                     // Time_Legacy 的 deprecated 别名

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

## 先看数字再决定信不信

来自 `bench/bench_engine.cpp`——单线程、`-O2`、GCC。请自己跑，换台机器数字会不同。

| 场景 | 结果 |
| --- | --- |
| 插入 100 万个定时器，均匀铺满 5 天 | 总计 **43.8 ms**，每个 44 ns，常驻 **32 MB** |
| 让 100 万个全部到期 | **320 ms**，每个恰好一次，0 残留 |
| 取消 50 万个 | **7.0 ms** |
| 空轮向前跳 5 天 | **0.0 ms** |
| 1000 个定时器逐刻度推进 | **0.04 ms** |

## API 参考

### 时钟与时间 —— `TimeEngine`

| 方法 | 说明 |
| --- | --- |
| `set_virtual(start = 0ns)` | 切到虚拟时间，从 `start` 开始；会清空所有定时器。 |
| `set_real()` | 切到机器 `steady_clock`；刻度基准在首次使用时对齐。 |
| `is_virtual() const` | 当前是否虚拟时间。 |
| `now() const` | 当前引擎时间，类型 `TimePoint`。 |
| `nanos_now() const` | 当前引擎时间，类型 `Nanos`，便于廉价运算。 |
| `advance(by)` | 虚拟时间向前推进，并触发所有跨过的定时器。 |
| `rewind(by) -> Nanos` | 往回拨，返回实际回拨的距离；已触发的定时器不复活。 |
| `set_time(t) -> bool` | 跳到任意时刻，向前向后均可；仅虚拟模式。 |
| `clear()` | 丢掉所有定时器与所有待取通知。 |

### 定时器

| 方法 | 说明 |
| --- | --- |
| `schedule(delay)` / `schedule(name, delay)` | `delay` 之后触发一次，**向上**取整到 1 ms。 |
| `schedule_at(when)` / `schedule_at(name, when)` | 在绝对时刻触发；过去的时刻视为立即到期。 |
| `schedule_every(interval)` / `schedule_every(name, interval)` | 周期触发；首次触发在一个间隔之后。 |
| `cancel(handle)` / `cancel(name) -> bool` | 仍在待触发时取消；否则返回 false。 |
| `pending(handle) const` | 这个 handle 是否仍指向一个活着的定时器。 |
| `time_until(handle) const` | 剩余时间，`std::optional<Nanos>`；已消失则为空。 |
| `pending_count() const` | 当前挂在轮子上的定时器数量。 |

### 交付与观测

| 方法 | 说明 |
| --- | --- |
| `collect_due()` | 把到期 handle 作为 `std::vector<TimerHandle>` 返回。 |
| `collect_due(TimerHandle* out, size)` | 写进你的缓冲区，不分配内存；返回条数。 |
| `collect_due(std::vector<TimerHandle>&)` | 追加进你复用的缓冲区。 |
| `queued_count() const` | 已产生但还没被取走的通知数（追赶产生的都在这里）。 |
| `memory_bytes() const` | 槽位、轮子表、通知队列占用的常驻字节。 |
| `resolution()` / `max_delay()` / `bytes_per_timer()` | 编译期常量：1 ms、约 49.7 天、32。 |

交付是一条 `(index, generation)` 队列，所以时钟一下跳很远时，一个周期定时器可以产出多条通知——每个错过的刻度都会各报一条，不合并。

### 旧版 API —— `Time_Legacy`

v1 的具名 API，原样保留，仍然冻结。

| 方法 | 说明 |
| --- | --- |
| `create24HourClock(name)` / `create12HourClock(name)` | 按指定格式创建时钟。 |
| `setTimeTo24Hour(name, h, m, s)` / `setTimeTo12Hour(name, isPM, h, m, s)` | 设置时间，范围会校验。 |
| `outputNowTime(name) const` | 按当前格式打印。 |
| `to12HourClock(name)` / `to24HourClock(name)` | 就格式转换。 |
| `clockExists(name)` / `timerExists(name)` | 存在性检查。 |
| `createTimer` / `startTimer` / `stopTimer` / `resetTimer` / `deleteTimer` | 具名秒表：开始、暂停、续跑、重置、删除。 |
| `timerElapsedSeconds(name) const` / `timerReached(name, seconds) const` | 读取已过秒数；判断是否达到阈值。 |
| `deleteClock(name)` / `deleteAllClock()` | 删除单个时钟，或删除全部时钟（不影响计时器）。 |
| `help()` / `sleepSeconds(s)` | 打印内置命令说明；跨平台 sleep，拒绝负数、`NaN` 与无穷。 |

时钟与计时器分处两个命名空间，所以同一个名字可以同时用于一个时钟和一个计时器。

## 错误处理与返回约定

`TimeEngine` 不抛异常，也不往控制台打印：失效的 handle 或已取消的定时器，只会得到 `false` / 空值。因为一个会打日志的库，没法用在"断言输出内容"的测试里。

`Time_Legacy` 保持 v1 的约定：非法用法打印 `Warning: ...` 并安全返回。

| 非法输入 | 行为 |
| --- | --- |
| 任何 `create*` 传入空名字 | 打印警告，什么也不创建。 |
| 时钟 / 计时器重名 | 打印 "already exists" 警告，保留已有对象。 |
| 时间越界（如小时 `24`、分钟 `60`） | 打印 "invalid time" 警告，拒绝该值。 |
| 对不存在的时钟 / 计时器操作 | 打印 "not found" 警告并返回。 |
| 对不存在的计时器调 `timerElapsedSeconds()` | 打印警告并返回 `-1.0`。 |
| `timerReached(name, 负阈值)` | 返回 `false`，不打印警告。 |
| 对不存在的计时器调 `timerReached()` | 打印警告并返回 `false`。 |
| `sleepSeconds(负数)` / `NaN` / 无穷 | 打印警告，不睡眠。 |
| 对运行中的计时器重复 `startTimer()` | 打印 "already running" 警告。 |
| 对已停止的计时器重复 `stopTimer()` | 打印 "not running" 警告。 |

用 `clockExists()` / `timerExists()` 区分"对象不存在"和"合法地等于零"。

## 它不是什么

- **它不能让已有的 `std::chrono::now()` / `::time()` 调用点变得可注入。** 那需要拦截，也就是 `libfaketime` 用 `LD_PRELOAD` 干的活。这个引擎能用，是因为**你的代码来问引擎**。调用点硬编码的话，任何纯头文件库都救不了。
- **"可注入时钟"这一半已经不独特了。** Abseil 在 2026 年推出了 `absl::Clock`、`absl::SimulatedClock` 和 `absl::MockClock`，其中 `SetTime` 同样能往回设定。如果你只需要时钟注入、而且本来就在用 Abseil，那就用 Abseil。
- **Abseil 没有给你的是调度器**——一个能在 1 ms 精度下装下上百万条目的定时器队列——而且它不是纯头文件。这两点才是这里真正的卖点。
- **1 ms 是下限。** `schedule(500us)` 会被取整到 1 ms。没有亚毫秒模式。
- **没有回调、没有线程。** 你自己调 `advance`，自己调 `collect_due`。想要后台驱动，在外面写十行即可。
- **不管时区、不管日历。** 没有 tzdata、没有夏令时规则、不做月份运算；那些用 `date.h` 或 C++20 的 `tzdb`。
- **追赶成本与错过的刻度成正比。** 1 毫秒周期定时器快进一整天会排队 8640 万条通知（约 690 MB）；快进到时间轮 49.7 天上限则是 3.4 GB，分配会抛异常。用毫秒心跳去快进几天，不是这个库的用法。追赶策略（跳过 / 合并 / 全补）是 v2.1.0 的内容。
- **超长延迟是截断而非报错。** `schedule(60d)` 会在 49.7 天上限触发。超过 64 位纳秒范围的跳转是饱和，不会回绕；到达该上限后时间不再前进。
- **Linux 上 `steady_clock` 在系统挂起期间停走**，所以"30 秒"不含机器睡眠的那段时间。这是继承行为，写在这里而不是藏起来。

## 项目结构

```text
Time/
├── src/
│   └── time_engine.h        # TimeEngine：实例时钟 + 时间轮（纯头文件）
├── time_legacy/
│   ├── time_lib.h           # Time_Legacy：v1 具名时钟 API
│   └── time.cpp             # Time_Legacy 实现
├── tests/
│   ├── engine_test.cpp      # 494 条断言：引擎
│   ├── good_test.cpp        # 12 条断言：旧 API 正常路径
│   └── bad_test.cpp         # 18 条断言：旧 API 异常路径
├── bench/
│   └── bench_engine.cpp     # 上面那张数字表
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

## 构建与测试

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

./build/engine_test     # 引擎：虚拟时间、回退、5 天跨度、百万级冒烟
./build/good_test       # 旧 API：正常路径
./build/bad_test        # 旧 API：异常路径
./build/bench_engine    # 上面那张表
```

或者用 CTest 一次跑完三套（不需要记路径）：

```bash
ctest --test-dir build --output-on-failure
```

只想要库、跳过测试与基准：

```bash
cmake -S . -B build -DBUILD_TESTS=OFF
```

### 三套测试各覆盖什么

- **`engine_test`** —— 虚拟时间的确定性、截止顺序、1 ms 量化、5 天上限、回退语义（不复活、不残留旧通知）、`set_time` 向前与向后、失效 handle 安全、周期重新排程、真实时钟路径、引擎隔离、1000 个同刻突发、随机 400 定时器扫描，以及 10 万定时器冒烟。
- **`good_test`** —— 旧 API 的正常路径：创建时钟、设置时间、12/24 小时转换、输出、计时器开始 / 暂停 / 续跑 / 重置、读取已过时间、阈值判断、sleep 与删除。
- **`bad_test`** —— 旧 API 的异常路径：负数 sleep、空名与重名、时间越界、对象不存在、重复 start/stop、负阈值、查询不存在的计时器。

三套都是断言式：每个用例打印 `[ OK ]` 或 `[FAIL]`，任何失败都会让进程以非零码退出，所以 CI 会明确失败，而不是指望有人去读输出。每个 PR 都会在 GCC 14 与 Clang 18 上跑。

## 路线图

- `v1.4.0` —— **已发布**：空名称校验、CMake 支持、仓库内测试套件、计时器转正。
- `v1.4.1` —— **已发布**：头文件改名 `time_lib.h`（旧名遮蔽了 C 标准库的 `time.h`），CI 上线。
- `v1.4.2` —— **已发布**：所有控制台文案与 `help()` 改为英文；API 无变化。
- `v2.0.0` —— **已发布**：`TimeEngine`、虚拟/真实时间、索引式时间轮、百万级定时器、回退。
- `v2.0.1` —— **已发布**：虚拟跳转后的实钟基线、超大跳转饱和替代有符号溢出、注册 CTest、文档与代码对齐。
- `v2.1.0` —— 计划：周期定时器的追赶策略（跳过 / 合并 / 全补），以及带漂移补偿的 `sleep_until` 和明确的挂起期语义。现有轮询 API 保持不变，这两项是叠加而非替换。
- 设计上不做：tzdata、日历运算、以及拦截已有调用点。

## 参与贡献

欢迎提 issue 和 pull request——**能复现的例子比描述更有用**。

- **在范围内**：正确性缺陷、定时器路径的性能改进（须附改前改后数据）、文档修正。
- **不在范围内**：时区、日历运算、亚毫秒精度、多线程、回调、以及拦截已有的 `chrono` 调用点。这些是刻意划定的边界，不是遗漏。
- **提 PR 前请先跑**：`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build --output-on-failure`。CI 在 GCC 14 与 Clang 18 上跑，两边都必须绿。

完整规则（commit message 格式、性能声明需要什么、时序相关缺陷怎么报）见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 开源协议

采用 [MIT 协议](LICENSE)。Copyright (c) 2026 dong-cgc。

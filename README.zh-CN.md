# Time — 现代 C++20 时钟与计时器库

🌐 [English](README.md) | [中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![Version](https://img.shields.io/badge/version-v1.4.2-orange)](https://github.com/dong-cgc/Time/releases)
[![Status](https://img.shields.io/badge/status-stable-brightgreen)](https://github.com/dong-cgc/Time/releases)
[![CI](https://github.com/dong-cgc/Time/actions/workflows/ci.yml/badge.svg)](https://github.com/dong-cgc/Time/actions/workflows/ci.yml)

一个轻量、零第三方依赖的 C++20 库，用于管理**具名的 12 小时制 / 24 小时制时钟**，以及一个**独立的、无回调的计时器**。非法输入不会抛异常、不会崩溃：库会打印清晰的警告并安全返回。

> **全英文输出：** API 名称、文档与所有控制台提示均为英文。

## 为什么用它

C++ 里的时间工具大多只有两种形态：一种是测量某段代码耗时的秒表，另一种是回调驱动、依赖后台线程的定时任务框架。这个库刻意两者都不是。

- **你主动轮询，它不回调。** 在你自己的主循环里调用 `timerReached(name, seconds)`。没有线程、没有回调注册、没有隐式状态机。
- **时钟和计时器按名字管理。** 用字符串名字创建、寻址、转换、删除，不必在外面保存指针或句柄。
- **两套计时体系互不干扰。** 12 小时制与 24 小时制时钟分别存储，名称不会冲突。
- **失败可预期。** 名字写错或时间越界，只会打印一条警告，不会变成异常，也不会是未定义行为。

**适合**：游戏主循环、嵌入式风格的轮询代码、仿真、教学演示、小型单线程工具。
**不适合**：cron 式定时调度、程序阻塞时仍必须触发的后台定时、带时区日历运算（有意不支持 tzdata）、多线程时间管理（计划在 v1.5.0 提供）。

## 特性

- **双时钟体系** —— 24 小时制与 12 小时制分别存储，名称在两套体系内唯一。
- **格式互转** —— `to12HourClock()` / `to24HourClock()`，正确处理 `00:xx` 与 `12:xx` 的 AM/PM 边界。
- **独立计时器模块** —— 开始 / 暂停 / 继续 / 重置、读取已过秒数、判断阈值；底层基于 `std::chrono::steady_clock`。
- **处处输入校验** —— 空名称、重名、越界时间、对象不存在，全部拒绝并给出提示。
- **`sleepSeconds()` 工具** —— 可移植秒级休眠，并对负数做防护。
- **零第三方依赖** —— 只用标准库（`<chrono>`、`<thread>`、`<format>`、`<unordered_map>`）。
- **CMake 开箱即用** —— 一条命令同时构建静态库和两个测试程序。
- **仓库内置两套回归用例** —— `tests/good_test.cpp`（正常路径）与 `tests/bad_test.cpp`（误用路径）。

## 版本状态

| 版本 | 状态 |
| --- | --- |
| `v1.4.2`（当前） | **控制台提示与 `help()` 全部改为英文**，API 未变 |
| `v1.4.1` | 补丁版：头文件改名为 `time_lib.h`，CI 已接入 |
| `v1.4.0` | 首个 stable 版本，API 已冻结 |
| 计时器模块 | 已稳定（`v1.3.0` – `v1.3.3` 期间为 beta） |
| `v1.5.0` | 计划：可选的多线程调度器 |

`v1.3.0` – `v1.4.1` 之间公共 API 向后兼容。`v1.4.0` 之后不预期出现破坏性变更。
`v1.4.1` 中对集成方唯一可见的变化是头文件名：用 `#include "time_lib.h"`，不再用 `time.h`。

## 环境要求

- 支持 `<format>` 的 C++20 编译器：GCC 13+、Clang 16+ 或 MSVC 2022（17.6+）。
- CMake 3.16+（仅当你使用仓库提供的构建文件时）。
- 无需任何外部库或包管理器。

## 安装

### 方式 A —— CMake（推荐）

```bash
git clone https://github.com/dong-cgc/Time.git
```

然后在你自己的 `CMakeLists.txt` 中：

```cmake
add_subdirectory(Time)
target_link_libraries(your_target PRIVATE time_lib)
```

头文件目录已设为 `PUBLIC`，因此 `#include "time_lib.h"` 无需额外编译参数。

### 方式 B —— 直接拷贝源码

把 `src/time_lib.h` 与 `src/time.cpp` 复制进你的工程，与自己的代码一起编译：

```bash
g++ -std=c++20 -Isrc main.cpp src/time.cpp -o demo
./demo
```

## 快速开始

```cpp
#include "time_lib.h"
#include <iostream>

int main() {
    Time t;

    // ---- 时钟 ----
    t.create24HourClock("work");
    t.setTimeTo24Hour("work", 14, 25, 30);
    t.outputNowTime("work");

    t.to12HourClock("work");
    t.outputNowTime("work");

    // ---- 计时器 ----
    t.createTimer("stopwatch");
    t.startTimer("stopwatch");
    t.sleepSeconds(2.0);
    std::cout << "elapsed: " << t.timerElapsedSeconds("stopwatch") << " s\n";
    t.stopTimer("stopwatch");

    return 0;
}
```

### 运行输出示例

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

## API 参考

### 时钟管理

| 方法 | 说明 |
| --- | --- |
| `create24HourClock(name)` | 创建 24 小时制时钟。 |
| `create12HourClock(name)` | 创建 12 小时制时钟。 |
| `setTimeTo24Hour(name, hour, minute, second)` | 设置 24h 时间（时 0–23，分/秒 0–59）。 |
| `setTimeTo12Hour(name, isPM, hour, minute, second)` | 设置 12h 时间（时 1–12；`isPM = true` 表示下午）。 |
| `outputNowTime(name) const` | 以当前格式打印时钟。 |
| `to12HourClock(name)` | 将 24h 时钟转为 12h；存储类型会被替换。 |
| `to24HourClock(name)` | 将 12h 时钟转为 24h；存储类型会被替换。 |
| `clockExists(name) const` | 判断时钟是否存在（同时查 24h 与 12h）。 |
| `deleteClock(name)` | 删除单个时钟。 |
| `deleteAllClock()` | 删除**全部时钟**（不影响计时器）。 |
| `help()` | 打印内置命令参考。 |

### 计时器管理

计时器子系统与时钟完全解耦，使用独立命名空间，因此时钟与计时器可以同名。

| 方法 | 说明 |
| --- | --- |
| `createTimer(name)` | 创建独立计时器。 |
| `startTimer(name)` | 开始或继续计时。 |
| `stopTimer(name)` | 暂停计时并累计已过时间。 |
| `resetTimer(name)` | 已过时间清零并停止计时。 |
| `timerElapsedSeconds(name) const` | 返回已过秒数（`double`）；运行中的计时器会持续累计。 |
| `timerReached(name, seconds) const` | 已过时间 `>= seconds` 时返回 `true`。 |
| `timerExists(name) const` | 判断计时器是否存在。 |
| `deleteTimer(name)` | 删除单个计时器。 |

### 通用工具

| 方法 | 说明 |
| --- | --- |
| `sleepSeconds(seconds)` | 休眠指定秒数；负数会被拒绝。 |

## 错误处理与返回约定

非法用法不会抛异常、不会崩溃。库会打印一行 `Warning: ...` 提示并安全返回。

| 错误输入 | 行为 |
| --- | --- |
| 任意 `create*` 传入空名称 | 打印警告，不创建任何对象。 |
| 时钟 / 计时器重名创建 | 打印“已经存在”警告，保留原有对象。 |
| 时间越界（如时 `24`、分 `60`） | 打印“时间非法”警告，拒绝写入。 |
| 操作不存在的时钟 / 计时器 | 打印“找不到”警告并返回。 |
| 对不存在的计时器调用 `timerElapsedSeconds()` | 打印警告并返回 `-1.0`。 |
| `timerReached(name, 负数阈值)` | 返回 `false`，不打印警告。 |
| 对不存在的计时器调用 `timerReached()` | 打印警告并返回 `false`。 |
| `sleepSeconds(负数)` | 打印警告，不执行休眠。 |
| 对运行中的计时器重复 `startTimer()` | 打印“已经在运行”警告。 |
| 对已暂停的计时器重复 `stopTimer()` | 打印“未运行”警告。 |

可用 `clockExists()` / `timerExists()` 区分“对象不存在”与合法的零值。

## 项目结构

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

## 构建与测试

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

./build/good_test
./build/bad_test
```

只构建库、不构建测试程序：

```bash
cmake -S . -B build -DBUILD_TESTS=OFF
```

### 两套用例覆盖什么

- **`good_test`** —— 正常路径：时钟创建、时间设置、12h/24h 转换、输出、计时器开始 / 暂停 / 继续 / 重置、已过时间读取、阈值判断、休眠与删除。
- **`bad_test`** —— 误用路径：负数休眠、空名称与重名、时间越界、操作不存在对象、重复开始 / 暂停、负数阈值、查询不存在的计时器。

两套用例都是断言式：每条打印 `[ OK ]` 或 `[FAIL]`，只要有失败，进程就以非零码退出，CI 直接变红，不需要人工读输出判断。每次 push 都会在 GCC 14 与 Clang 18 上各跑一遍。

## 路线图

- `v1.4.0` —— **已发布**：空名称校验、CMake 支持、内置回归用例、计时器转为 stable。
- `v1.4.1` —— **已发布**：头文件改名为 `time_lib.h`（原名会遮蔽 C 标准库的 `time.h`），CI 在 GCC 14 / Clang 18 上全部通过。
- `v1.4.2` —— **已发布**：所有控制台提示与 `help()` 改写为英文，API 不变。
- `v1.5.0` —— 计划：一个**可选**的多线程调度器，依据本地时间动态管理时钟与计时器。现有单线程轮询 API 保持原样，调度器是叠加在上层，而不是替换它。时区数据库（tzdata）支持有意不做。
- 版本之间：进入静置观察期，只有在收到真实问题反馈时才做小修复。

## 开源协议

本项目基于 [MIT License](LICENSE) 发布，Copyright (c) 2026 dong-cgc。

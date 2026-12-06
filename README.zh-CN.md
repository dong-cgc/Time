# Time — 现代 C++20 时钟与计时器库

🌐 [English](README.md) | [中文](README.zh-CN.md)

[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![Version](https://img.shields.io/badge/version-v1.3.4-orange)](https://github.com/dong-cgc/Time/releases)
[![Status](https://img.shields.io/badge/status-not%20stable-red)](https://github.com/dong-cgc/Time/releases)

一个轻量、零第三方依赖的 C++20 库，用于管理 **12 小时制 / 24 小时制时钟**以及独立的**秒表式计时器**。库会对输入进行校验，在误用输入时打印清晰的警告而不是抛异常，并内置帮助菜单。

> **说明：** 库的控制台提示目前为**中文**，而 API 名称、标识符与文档使用英文。

## 特性

- **双时钟体系** —— 24 小时制与 12 小时制时钟分别存放在独立容器中，时钟名称在两套体系内全局唯一。
- **格式互转** —— 支持 12h 与 24h 互相转换，正确处理 `00:xx` / `12:xx` 的 AM/PM 边界。
- **独立计时器模块** —— 基于 `std::chrono::steady_clock` 的解耦秒表：开始 / 继续 / 暂停 / 重置、读取已过秒数、判断是否达到阈值。
- **`sleepSeconds()` 休眠工具** —— 可移植的秒级休眠，并对负数做防护。
- **防御式设计** —— 非法时间、重名、对象不存在等情况都会打印警告并安全返回，坏输入不会导致程序崩溃。
- **零第三方依赖** —— 仅使用 C++20 标准库（`<chrono>`、`<thread>`、`<format>`、`<unordered_map>` 等）。
- **内置 `help()`** —— 运行时打印完整命令参考。
- 在 **v1.3.3** 上，正向测试与异常（Bad）测试两套套件均已通过。

## 版本状态

| 版本 | 状态 |
| --- | --- |
| `v1.3.4`（当前） | 补丁版本，**未标记为 stable** |
| 计时器模块（自 `v1.3.0` 起） | **Beta** |
| `v1.4.0`（计划中） | 目标：首个 **stable** 版本 |

`v1.3.0` – `v1.3.4` 之间公共 API 向后兼容。

## 环境要求

- 支持 `<format>` 的 C++20 编译器，例如 GCC 13+、Clang 16+ 或 MSVC 2022（17.6+）。
- 无需任何外部库或包管理器。

## 安装

将 `src/time.h` 与 `src/time.cpp` 复制到你的项目中，或与 `main.cpp` 一起编译。

```bash
g++ -std=c++20 -Isrc main.cpp src/time.cpp -o demo
./demo
```

如果 `time.h` 已在头文件搜索路径中，可省略 `-Isrc`。

## 快速开始

```cpp
#include "time.h"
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

## API 参考

### 时钟管理

| 方法 | 说明 |
| --- | --- |
| `create24HourClock(name)` | 创建 24 小时制时钟。 |
| `create12HourClock(name)` | 创建 12 小时制时钟。 |
| `setTimeTo24Hour(name, hour, minute, second)` | 设置 24h 时间（时 0–23，分/秒 0–59）。 |
| `setTimeTo12Hour(name, isPM, hour, minute, second)` | 设置 12h 时间（时 1–12；`isPM = true` 表示下午）。 |
| `outputNowTime(name) const` | 以当前格式打印时钟。 |
| `to12HourClock(name)` | 将 24h 时钟转为 12h（存储类型会被替换）。 |
| `to24HourClock(name)` | 将 12h 时钟转为 24h（存储类型会被替换）。 |
| `clockExists(name) const` | 判断时钟是否存在（同时查 24h 与 12h）。 |
| `deleteClock(name)` | 删除单个时钟。 |
| `deleteAllClock()` | 删除**全部时钟**（不影响计时器）。 |
| `help()` | 打印内置命令参考。 |

### 计时器管理

计时器子系统与时钟完全解耦，使用独立命名空间；时钟与计时器可以同名。

| 方法 | 说明 |
| --- | --- |
| `createTimer(name)` | 创建独立计时器。 |
| `startTimer(name)` | 开始或继续计时。 |
| `stopTimer(name)` | 暂停计时并累计已过时间。 |
| `resetTimer(name)` | 已过时间清零并停止计时。 |
| `timerElapsedSeconds(name) const` | 返回已过秒数（`double`）；运行中的计时器会持续累计。 |
| `timerReached(name, seconds) const` | 当已过时间 `>= seconds` 时返回 `true`。 |
| `timerExists(name) const` | 判断计时器是否存在。 |
| `deleteTimer(name)` | 删除单个计时器。 |

### 通用工具

| 方法 | 说明 |
| --- | --- |
| `sleepSeconds(seconds)` | 休眠指定秒数；负数会被拒绝。 |

## 错误处理与返回约定

非法用法不会抛异常或导致崩溃，库会打印中文警告并安全返回。

| 错误输入 | 行为 |
| --- | --- |
| `sleepSeconds(-1.0)` | 打印警告，不执行休眠。 |
| 时钟 / 计时器重名创建 | 打印“已经存在”警告，保留原有对象。 |
| 时间越界（如时 `24`、分 `60`） | 打印“时间非法”警告，拒绝写入。 |
| 操作不存在的时钟 / 计时器 | 打印“找不到”警告并返回。 |
| 对不存在的计时器调用 `timerElapsedSeconds()` | 打印警告并返回 `-1.0`。 |
| `timerReached(name, 负数阈值)` | 返回 `false`，不打印警告。 |
| 对不存在的计时器调用 `timerReached()` | 打印警告并返回 `false`。 |
| 对运行中的计时器重复 `startTimer()` | 打印“已经在运行”警告。 |
| 对已暂停的计时器重复 `stopTimer()` | 打印“未运行”警告。 |

可使用 `clockExists()` / `timerExists()` 区分“对象不存在”与合法的零值。

## 项目结构

```text
Time/
├── src/
│   ├── time.h
│   └── time.cpp
├── LICENSE
├── README.md
└── README.zh-CN.md
```

## 测试

在 `v1.3.3` 上完成了两套测试验证：

- **正向测试（Good-path）**：时钟创建、时间设置、12h/24h 转换、输出、计时器开始 / 暂停 / 继续 / 重置、已过时间读取、阈值判断、休眠与删除。
- **异常测试（Bad-path）**：负数休眠、重名创建、时间越界、操作不存在对象、重复开始 / 暂停、负数阈值以及查询不存在的计时器。

两套套件均无崩溃、无卡死、无异常状态污染。正式的 `tests/` 目录与可复现测试脚本计划在 `v1.4.0` 提供。

## 路线图

- **v1.4.0（计划中的首个 stable）**
  - 空名称输入校验。
  - 随仓库发布可复现的正向与异常测试套件。
  - 文档与示例整理。
- 计时器模块在稳定化加固完成前仍为 **Beta**。
- **v1.5.0**计划加入多线程，依据你的设备的时间**动态管理**Clock和Timer。但是**不计划加入tzdata的支持**。

## 开源协议

本项目基于 [MIT License](LICENSE) 发布，Copyright (c) 2026 dong-cgc。

# Modern C++ Clock Manager

🌐 [中文](README.zh-CN.md) | [English](README.md)

A lightweight clock manager implemented with modern C++20.
This project separates 12-hour clocks and 24-hour clocks into independent storage, avoiding confusion between two time systems.
It supports basic management operations for clocks and provides a built-in help entry to review available operations anytime.

## Overview
This is a small utility project built for practicing modern C++.
All clock names are unique globally. You are not allowed to create two clocks with identical names, whether it is 12-hour or 24-hour type.
Every time value will be checked to ensure hour, minute and second fall within valid ranges.

## Highlights
- Independent storage: two separate unordered maps for 12-hour clocks and 24-hour clocks
- Global unique identifier for each clock
- Strict input validation for time values
- Built-in help function for operation reference
- Implemented with modern C++20 features:
  - `std::format` for formatted output
  - `std::unordered_map::contains` and `insert_or_assign`
  - If statement with initializer
  - Raw string literal

## Build
Compile with a C++20 compliant compiler.
```bash
g++ main.cpp time.cpp -o clock -std=c++20
./clock
```

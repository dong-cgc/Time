#include "time.h"
#include <iostream>
#include <format>

void Time::create24HourClock(std::string clockName) {
    if (m_clocks24.contains(clockName) || m_clocks12.contains(clockName))
    {
        std::cout << std::format("提示：时钟【{}】已经存在！\n", clockName);
        return;
    }
    m_clocks24.insert_or_assign(std::move(clockName), Clock24{});
    std::cout << std::format("成功创建24小时制时钟【{}】\n", clockName);
}

void Time::create12HourClock(std::string clockName) {
    if (m_clocks24.contains(clockName) || m_clocks12.contains(clockName))
    {
        std::cout << std::format("提示：时钟【{}】已经存在！\n", clockName);
        return;
    }
    m_clocks12.insert_or_assign(std::move(clockName), Clock12{});
    std::cout << std::format("成功创建12小时制时钟【{}】\n", clockName);
}

void Time::setTimeTo24Hour(std::string clockName, int hour, int minute, int second) {
    auto it = m_clocks24.find(clockName);
    if (it == m_clocks24.end())
    {
        std::cout << std::format("提示：找不到24小时制时钟【{}】\n", clockName);
        return;
    }

    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
    {
        std::cout << "提示：时间非法！24小时制 时:0~23，分/秒:0~59\n";
        return;
    }

    auto& clk = it->second;
    clk.hour = hour;
    clk.minute = minute;
    clk.second = second;
    std::cout << std::format("【{}】已设置24h时间：{:02d}:{:02d}:{:02d}\n", clockName, hour, minute, second);
}

void Time::setTimeTo12Hour(std::string clockName, bool is_PM, int hour, int minute, int second) {
    auto it = m_clocks12.find(clockName);
    if (it == m_clocks12.end())
    {
        std::cout << std::format("提示：找不到12小时制时钟【{}】\n", clockName);
        return;
    }

    if (hour < 1 || hour > 12 || minute < 0 || minute > 59 || second < 0 || second > 59)
    {
        std::cout << "提示：时间非法！12小时制 时:1~12，分/秒:0~59\n";
        return;
    }

    auto& clk = it->second;
    clk.hour = hour;
    clk.minute = minute;
    clk.second = second;
    clk.is_PM = is_PM;

    const auto period = is_PM ? "PM" : "AM";
    std::cout << std::format("【{}】已设置12h时间：{:02d}:{:02d}:{:02d} {}\n", clockName, hour, minute, second, period);
}

void Time::outputNowTime(std::string_view clockName) const {
    std::string name{clockName};
    if (const auto it24 = m_clocks24.find(name); it24 != m_clocks24.end())
    {
        const auto& clk = it24->second;
        std::cout << std::format("【{}】 24H制式：{:02d}:{:02d}:{:02d}\n", name, clk.hour, clk.minute, clk.second);
        return;
    }
    if (const auto it12 = m_clocks12.find(name); it12 != m_clocks12.end())
    {
        const auto& clk = it12->second;
        const auto period = clk.is_PM ? "PM" : "AM";
        std::cout << std::format("【{}】 12H制式：{:02d}:{:02d}:{:02d} {}\n", name, clk.hour, clk.minute, clk.second, period);
        return;
    }
    std::cout << std::format("提示：找不到时钟【{}】\n", name);
}

void Time::deleteClock(std::string_view clockName) {
    std::string name{clockName};
    bool erased = false;
    if (m_clocks24.erase(name)) erased = true;
    if (m_clocks12.erase(name)) erased = true;

    if (erased)
    {
        std::cout << std::format("成功删除时钟【{}】\n", name);
    }
    else
    {
        std::cout << std::format("提示：找不到时钟【{}】\n", name);
    }
}

void Time::deleteAllClock() {
    m_clocks24.clear();
    m_clocks12.clear();
    std::cout << "已清空全部时钟\n";
}

void Time::to12HourClock(std::string_view clockName)
{
    std::string name{clockName};
    auto it = m_clocks24.find(name);
    if (it == m_clocks24.end())
    {
        std::cout << std::format("提示：不存在24小时制时钟【{}】，无法转换\n", name);
        return;
    }
    auto src = it->second;
    Clock12 dst{};
    dst.minute = src.minute;
    dst.second = src.second;
    if (src.hour == 0)
    {
        dst.hour = 12;
        dst.is_PM = false;
    }
    else if (src.hour == 12)
    {
        dst.hour = 12;
        dst.is_PM = true;
    }
    else if (src.hour > 12)
    {
        dst.hour = src.hour - 12;
        dst.is_PM = true;
    }
    else
    {
        dst.hour = src.hour;
        dst.is_PM = false;
    }
    m_clocks24.erase(it);
    m_clocks12.insert_or_assign(name, dst);
    const auto period = dst.is_PM ? "PM" : "AM";
    std::cout << std::format("转换成功：【{}】已转为12H制式 {:02d}:{:02d}:{:02d} {}\n", name, dst.hour, dst.minute, dst.second, period);
}

void Time::to24HourClock(std::string_view clockName)
{
    std::string name{clockName};
    auto it = m_clocks12.find(name);
    if (it == m_clocks12.end())
    {
        std::cout << std::format("提示：不存在12小时制时钟【{}】，无法转换\n", name);
        return;
    }
    auto src = it->second;
    Clock24 dst{};
    dst.minute = src.minute;
    dst.second = src.second;
    if (!src.is_PM)
    {
        if (src.hour == 12)
            dst.hour = 0;
        else
            dst.hour = src.hour;
    }
    else
    {
        if (src.hour == 12)
            dst.hour = 12;
        else
            dst.hour = src.hour + 12;
    }
    m_clocks12.erase(it);
    m_clocks24.insert_or_assign(name, dst);
    std::cout << std::format("转换成功：【{}】已转为24H制式 {:02d}:{:02d}:{:02d}\n", name, dst.hour, dst.minute, dst.second);
}

void Time::help() {
    std::cout << R"(
===== 时钟管理帮助 =====
create24HourClock(时钟名)        创建24小时制时钟
create12HourClock(时钟名)        创建12小时制时钟
setTimeTo24Hour(时钟名,时,分,秒) 设置24h时间，时范围0~23
setTimeTo12Hour(时钟名,is_PM,时,分,秒) 设置12h时间，时1~12，is_PM=true为下午
to12HourClock(时钟名)            将24h时钟转为12h时钟
to24HourClock(时钟名)            将12h时钟转为24h时钟
outputNowTime(时钟名)            输出指定时钟
deleteClock(时钟名)              删除单个时钟
deleteAllClock()                 删除全部时钟
sleepSeconds(秒数)               休眠程序指定秒（支持小数，如 2.5 休眠2.5秒）
help()                           打印本帮助
========================
)";
}

void Time::sleepSeconds(double sec)
{
    if (sec < 0)
    {
        std::cout << "提示：休眠时长不能为负数！\n";
        return;
    }
    std::this_thread::sleep_for(std::chrono::duration<double>(sec));
}

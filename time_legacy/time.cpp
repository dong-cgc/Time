#include "time_lib.h"
#include <iostream>
#include <cmath>
#include <format>
#include <limits>

void Time_Legacy::create24HourClock(std::string clockName) {
    if (clockName.empty())
    {
        std::cout << "Warning: clock name cannot be empty, creation cancelled.\n";
        return;
    }
    if (m_clocks24.contains(clockName) || m_clocks12.contains(clockName))
    {
        std::cout << std::format("Warning: clock '{}' already exists.\n", clockName);
        return;
    }
    std::cout << std::format("Created 24-hour clock '{}'.\n", clockName);
    m_clocks24.insert_or_assign(std::move(clockName), Clock24{});
}

void Time_Legacy::create12HourClock(std::string clockName) {
    if (clockName.empty())
    {
        std::cout << "Warning: clock name cannot be empty, creation cancelled.\n";
        return;
    }
    if (m_clocks24.contains(clockName) || m_clocks12.contains(clockName))
    {
        std::cout << std::format("Warning: clock '{}' already exists.\n", clockName);
        return;
    }
    std::cout << std::format("Created 12-hour clock '{}'.\n", clockName);
    m_clocks12.insert_or_assign(std::move(clockName), Clock12{});
}

void Time_Legacy::setTimeTo24Hour(std::string clockName, int hour, int minute, int second) {
    auto it = m_clocks24.find(clockName);
    if (it == m_clocks24.end())
    {
        std::cout << std::format("Warning: 24-hour clock '{}' not found.\n", clockName);
        return;
    }

    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
    {
        std::cout << "Warning: invalid time. 24-hour format: hour 0-23, minute/second 0-59.\n";
        return;
    }

    auto& clk = it->second;
    clk.hour = hour;
    clk.minute = minute;
    clk.second = second;
    std::cout << std::format("'{}' set to {:02d}:{:02d}:{:02d} (24-hour).\n", clockName, hour, minute, second);
}

void Time_Legacy::setTimeTo12Hour(std::string clockName, bool is_PM, int hour, int minute, int second) {
    auto it = m_clocks12.find(clockName);
    if (it == m_clocks12.end())
    {
        std::cout << std::format("Warning: 12-hour clock '{}' not found.\n", clockName);
        return;
    }

    if (hour < 1 || hour > 12 || minute < 0 || minute > 59 || second < 0 || second > 59)
    {
        std::cout << "Warning: invalid time. 12-hour format: hour 1-12, minute/second 0-59.\n";
        return;
    }

    auto& clk = it->second;
    clk.hour = hour;
    clk.minute = minute;
    clk.second = second;
    clk.is_PM = is_PM;

    const auto period = is_PM ? "PM" : "AM";
    std::cout << std::format("'{}' set to {:02d}:{:02d}:{:02d} {} (12-hour).\n", clockName, hour, minute, second, period);
}

void Time_Legacy::outputNowTime(std::string_view clockName) const {
    std::string name{clockName};
    if (const auto it24 = m_clocks24.find(name); it24 != m_clocks24.end())
    {
        const auto& clk = it24->second;
        std::cout << std::format("{} (24-hour): {:02d}:{:02d}:{:02d}\n", name, clk.hour, clk.minute, clk.second);
        return;
    }
    if (const auto it12 = m_clocks12.find(name); it12 != m_clocks12.end())
    {
        const auto& clk = it12->second;
        const auto period = clk.is_PM ? "PM" : "AM";
        std::cout << std::format("{} (12-hour): {:02d}:{:02d}:{:02d} {}\n", name, clk.hour, clk.minute, clk.second, period);
        return;
    }
    std::cout << std::format("Warning: clock '{}' not found.\n", name);
}

void Time_Legacy::deleteClock(std::string_view clockName) {
    std::string name{clockName};
    bool erased = false;
    if (m_clocks24.erase(name)) erased = true;
    if (m_clocks12.erase(name)) erased = true;

    if (erased)
    {
        std::cout << std::format("Deleted clock '{}'.\n", name);
    }
    else
    {
        std::cout << std::format("Warning: clock '{}' not found.\n", name);
    }
}

void Time_Legacy::deleteAllClock() {
    m_clocks24.clear();
    m_clocks12.clear();
    std::cout << "All clocks cleared.\n";
}

void Time_Legacy::to12HourClock(std::string_view clockName)
{
    std::string name{clockName};
    auto it = m_clocks24.find(name);
    if (it == m_clocks24.end())
    {
        std::cout << std::format("Warning: no 24-hour clock '{}' to convert.\n", name);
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
    std::cout << std::format("Converted '{}' to 12-hour: {:02d}:{:02d}:{:02d} {}\n", name, dst.hour, dst.minute, dst.second, period);
}

void Time_Legacy::to24HourClock(std::string_view clockName)
{
    std::string name{clockName};
    auto it = m_clocks12.find(name);
    if (it == m_clocks12.end())
    {
        std::cout << std::format("Warning: no 12-hour clock '{}' to convert.\n", name);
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
    std::cout << std::format("Converted '{}' to 24-hour: {:02d}:{:02d}:{:02d}\n", name, dst.hour, dst.minute, dst.second);
}

void Time_Legacy::help() {
    std::cout << R"(
===== Clock and Timer Help =====
create24HourClock(name)                          create a 24-hour clock
create12HourClock(name)                          create a 12-hour clock
setTimeTo24Hour(name,hour,minute,second)         set 24-hour time, hour 0-23
setTimeTo12Hour(name,is_PM,hour,minute,second)   set 12-hour time, hour 1-12, is_PM=true for PM
to12HourClock(name)                              convert a 24-hour clock to 12-hour
to24HourClock(name)                              convert a 12-hour clock to 24-hour
outputNowTime(name)                              print the given clock
clockExists(name)                                check whether a clock exists
deleteClock(name)                                delete one clock
deleteAllClock()                                 delete all clocks
sleepSeconds(seconds)                            sleep for the given number of seconds
createTimer(name)                                create an independent timer (decoupled from clocks)
startTimer(name)                                 start or resume a timer
stopTimer(name)                                  pause a timer
resetTimer(name)                                 reset a timer to zero
timerElapsedSeconds(name)                        get elapsed seconds
timerReached(name,seconds)                       check whether the given seconds have elapsed
timerExists(name)                                check whether a timer exists
deleteTimer(name)                                delete a timer
help()                                           print this help
================================
)";
}

void Time_Legacy::sleepSeconds(double sec)
{
    // `sec < 0` alone lets NaN and +inf through: both make sleep_for's
    // internal duration conversion meaningless, and NaN would slip past the
    // comparison and sleep for an unspecified time. Reject them explicitly.
    if (!(sec >= 0) || std::isinf(sec))
    {
        std::cout << "Warning: sleep duration must be a finite, non-negative number.\n";
        return;
    }
    std::this_thread::sleep_for(std::chrono::duration<double>(sec));
}

void Time_Legacy::createTimer(std::string timerName)
{
    if (timerName.empty())
    {
        std::cout << "Warning: timer name cannot be empty, creation cancelled.\n";
        return;
    }
    if (m_timers.contains(timerName))
    {
        std::cout << std::format("Warning: timer '{}' already exists.\n", timerName);
        return;
    }
    std::cout << std::format("Created timer '{}'.\n", timerName);
    m_timers.emplace(std::move(timerName), Timer{});
}

void Time_Legacy::startTimer(std::string_view timerName)
{
    std::string name{timerName};
    auto it = m_timers.find(name);
    if (it == m_timers.end())
    {
        std::cout << std::format("Warning: timer '{}' not found.\n", name);
        return;
    }
    if (it->second.running)
    {
        std::cout << std::format("Warning: timer '{}' is already running.\n", name);
        return;
    }
    it->second.startTime = std::chrono::steady_clock::now();
    it->second.running = true;
    std::cout << std::format("Timer '{}' started.\n", name);
}

void Time_Legacy::stopTimer(std::string_view timerName)
{
    std::string name{timerName};
    auto it = m_timers.find(name);
    if (it == m_timers.end())
    {
        std::cout << std::format("Warning: timer '{}' not found.\n", name);
        return;
    }
    if (!it->second.running)
    {
        std::cout << std::format("Warning: timer '{}' is not running.\n", name);
        return;
    }
    it->second.elapsedBefore += std::chrono::steady_clock::now() - it->second.startTime;
    it->second.running = false;
    std::cout << std::format("Timer '{}' paused.\n", name);
}

void Time_Legacy::resetTimer(std::string_view timerName)
{
    std::string name{timerName};
    auto it = m_timers.find(name);
    if (it == m_timers.end())
    {
        std::cout << std::format("Warning: timer '{}' not found.\n", name);
        return;
    }
    it->second.elapsedBefore = ClockDuration::zero();
    it->second.running = false;
    it->second.startTime = ClockTimePoint{};
    std::cout << std::format("Timer '{}' reset.\n", name);
}

void Time_Legacy::deleteTimer(std::string_view timerName)
{
    std::string name{timerName};
    if (m_timers.erase(name))
    {
        std::cout << std::format("Deleted timer '{}'.\n", name);
    }
    else
    {
        std::cout << std::format("Warning: timer '{}' not found.\n", name);
    }
}

double Time_Legacy::timerElapsedSeconds(std::string_view timerName) const
{
    std::string name{timerName};
    auto it = m_timers.find(name);
    if (it == m_timers.end())
    {
        std::cout << std::format("Warning: timer '{}' not found.\n", name);
        return -1.0;
    }
    if (!it->second.running)
    {
        return it->second.elapsedBefore.count();
    }
    ClockDuration total = it->second.elapsedBefore + (std::chrono::steady_clock::now() - it->second.startTime);
    return total.count();
}

bool Time_Legacy::timerReached(std::string_view timerName, double seconds) const
{
    if (seconds < 0)
    {
        return false;
    }
    std::string name{timerName};
    auto it = m_timers.find(name);
    if (it == m_timers.end())
    {
        std::cout << std::format("Warning: timer '{}' not found.\n", name);
        return false;
    }
    double elapsed;
    if (!it->second.running)
    {
        elapsed = it->second.elapsedBefore.count();
    }
    else
    {
        elapsed = (it->second.elapsedBefore + (std::chrono::steady_clock::now() - it->second.startTime)).count();
    }
    return elapsed >= seconds;
}

bool Time_Legacy::timerExists(std::string_view timerName) const
{
    std::string name{timerName};
    return m_timers.contains(name);
}

bool Time_Legacy::clockExists(std::string_view clockName) const
{
    std::string name{clockName};
    return m_clocks24.contains(name) || m_clocks12.contains(name);
}

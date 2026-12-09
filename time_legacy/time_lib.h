#ifndef TIMELIB_TIME_LEGACY_H
#define TIMELIB_TIME_LEGACY_H

#include <string>
#include <string_view>
#include <unordered_map>
#include <chrono>
#include <thread>

class Time_Legacy {
public:
    void create24HourClock(std::string clockName);
    void create12HourClock(std::string clockName);
    void setTimeTo24Hour(std::string clockName, int hour, int minute, int second);
    void setTimeTo12Hour(std::string clockName, bool is_PM, int hour, int minute, int second);
    void outputNowTime(std::string_view clockName) const;
    void deleteClock(std::string_view clockName);
    void deleteAllClock();
    void help();
    void to12HourClock(std::string_view clockName);
    void to24HourClock(std::string_view clockName);
    void sleepSeconds(double sec);

    void createTimer(std::string timerName);
    void startTimer(std::string_view timerName);
    void stopTimer(std::string_view timerName);
    void resetTimer(std::string_view timerName);
    void deleteTimer(std::string_view timerName);
    double timerElapsedSeconds(std::string_view timerName) const;
    bool timerReached(std::string_view timerName, double seconds) const;
    bool timerExists(std::string_view timerName) const;
    bool clockExists(std::string_view clockName) const;

private:
    struct Clock24 {
        int hour{0};
        int minute{0};
        int second{0};
    };
    struct Clock12 {
        int hour{0};
        int minute{0};
        int second{0};
        bool is_PM{false};
    };
    struct Timer {
        std::chrono::steady_clock::time_point startTime{};
        std::chrono::duration<double> elapsedBefore{0.0};
        bool running{false};
    };

    std::unordered_map<std::string, Clock24> m_clocks24;
    std::unordered_map<std::string, Clock12> m_clocks12;
    std::unordered_map<std::string, Timer> m_timers;

    using ClockDuration = std::chrono::duration<double>;
    using ClockTimePoint = std::chrono::steady_clock::time_point;
};

// v2.0 renamed the clock/timer duo to Time_Legacy now that TimeEngine owns the
// clock and the timer queue. The old name still resolves so existing code keeps
// compiling, but it is on its way out.
using Time [[deprecated("v2.0: use TimeEngine for timers, or Time_Legacy for the name-based clock")]] = Time_Legacy;

#endif  // TIMELIB_TIME_LEGACY_H

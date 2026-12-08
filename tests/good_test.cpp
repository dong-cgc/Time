#include "time_lib.h"
#include <iostream>
#include <string>

namespace {
int gTotal = 0;
int gFailed = 0;

void check(bool cond, const std::string& desc)
{
    ++gTotal;
    if (cond)
    {
        std::cout << "[ OK ] " << desc << "\n";
    }
    else
    {
        ++gFailed;
        std::cout << "[FAIL] " << desc << "\n";
    }
}
} // namespace

int main()
{
    Time_Legacy t;

    std::cout << "==== print help ====\n";
    t.help();   // pure output, no assertion: read it yourself

    std::cout << "\n==== clocks ====\n";
    t.create24HourClock("c1");
    check(t.clockExists("c1"), "c1 exists");

    t.setTimeTo24Hour("c1", 14, 25, 30);
    t.outputNowTime("c1");

    t.to12HourClock("c1");
    check(t.clockExists("c1"), "c1 still exists after 12-hour conversion");
    t.outputNowTime("c1");

    std::cout << "\n==== timers ====\n";
    t.createTimer("t1");
    check(t.timerExists("t1"), "t1 exists");
    check(t.timerElapsedSeconds("t1") == 0.0, "new timer reports 0 elapsed");

    t.startTimer("t1");
    std::cout << "waiting 2 seconds...\n";
    t.sleepSeconds(2.0);

    double s = t.timerElapsedSeconds("t1");
    std::cout << "elapsed: " << s << " s\n";
    check(s >= 2.0 && s < 4.0, "elapsed after a ~2s sleep is within a sane range");
    bool reached = t.timerReached("t1", 1.5);
    std::cout << "reached 1.5s: " << (reached ? "yes" : "no") << "\n";
    check(reached, "elapsed passes the 1.5s threshold");

    t.stopTimer("t1");
    double paused = t.timerElapsedSeconds("t1");
    std::cout << "paused, waiting another 1.5s (elapsed must not grow)\n";
    t.sleepSeconds(1.5);
    s = t.timerElapsedSeconds("t1");
    std::cout << "elapsed while paused: " << s << " s\n";
    check(s == paused, "elapsed does not grow while paused");

    t.startTimer("t1");
    t.sleepSeconds(1.0);
    s = t.timerElapsedSeconds("t1");
    std::cout << "after resume: " << s << " s\n";
    check(s > paused, "elapsed keeps growing after resume");

    t.resetTimer("t1");
    std::cout << "after reset: " << t.timerElapsedSeconds("t1") << " s\n";
    check(t.timerElapsedSeconds("t1") == 0.0, "reset brings elapsed back to 0");
    check(t.timerExists("t1"), "reset does not delete the timer");

    std::cout << "\n==== cleanup ====\n";
    t.deleteTimer("t1");
    t.deleteClock("c1");
    check(!t.clockExists("c1"), "c1 is gone");
    check(!t.timerExists("t1"), "t1 is gone");

    std::cout << "\n==== RESULT: " << (gTotal - gFailed) << "/" << gTotal << " passed ====\n";
    return gFailed == 0 ? 0 : 1;
}

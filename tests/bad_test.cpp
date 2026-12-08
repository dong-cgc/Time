#include "time_lib.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <chrono>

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
    Time_Legacy lib;
    std::cout << "===== START BAD CASE TEST =====\n\n";

    // 1. negative sleepSeconds
    std::cout << "[BAD 01] sleepSeconds(-5.0)\n";
    auto begin = std::chrono::steady_clock::now();
    lib.sleepSeconds(-5.0);
    double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    check(wall < 0.5, "sleepSeconds(-5.0) returns immediately and does not sleep");
    std::cout << "\n";

    // 2. duplicate 24-hour clock
    std::cout << "[BAD 02] create duplicate clock c_bad\n";
    lib.create24HourClock("c_bad");
    lib.create24HourClock("c_bad");
    check(lib.clockExists("c_bad"), "clock still exists after duplicate creation");
    std::cout << "\n";

    // 3. duplicate timer
    std::cout << "[BAD 03] create duplicate timer t_bad\n";
    lib.createTimer("t_bad");
    lib.createTimer("t_bad");
    check(lib.timerExists("t_bad"), "timer still exists after duplicate creation");
    std::cout << "\n";

    // 4. setTimeTo24Hour with out-of-range time
    std::cout << "[BAD 04] setTimeTo24Hour c_bad, hour=24, min=0, sec=0\n";
    lib.setTimeTo24Hour("c_bad",24,0,0);

    std::cout << "[BAD 05] setTimeTo24Hour c_bad, hour=-1, min=30, sec=30\n";
    lib.setTimeTo24Hour("c_bad",-1,30,30);

    std::cout << "[BAD 06] setTimeTo24Hour c_bad, hour=10, min=60, sec=0\n";
    lib.setTimeTo24Hour("c_bad",10,60,0);

    std::cout << "[BAD 07] setTimeTo24Hour c_bad, hour=10, min=20, sec=-5\n";
    lib.setTimeTo24Hour("c_bad",10,20,-5);
    check(lib.clockExists("c_bad"), "clock object survives an out-of-range set");
    std::cout << "\n";

    // 5. setTimeTo12Hour out of range
    lib.create12HourClock("c12_bad");
    std::cout << "[BAD 08] setTimeTo12Hour c12_bad, true, 0,10,10\n";
    lib.setTimeTo12Hour("c12_bad", true,0,10,10);

    std::cout << "[BAD 09] setTimeTo12Hour c12_bad, false,13,10,10\n";
    lib.setTimeTo12Hour("c12_bad", false,13,10,10);
    check(lib.clockExists("c12_bad"), "12-hour clock object survives an out-of-range set");
    std::cout << "\n";

    // 6. convert a clock that does not exist
    std::cout << "[BAD 10] to12HourClock on non-exist clock xxx_none\n";
    lib.to12HourClock("xxx_none");

    std::cout << "[BAD 11] to24HourClock on non-exist clock xxx_none\n";
    lib.to24HourClock("xxx_none");
    check(!lib.clockExists("xxx_none"), "still absent after a failed conversion");

    // 7. same-format conversion: 24h->24h, 12h->12h
    std::cout << "[BAD 12] to24HourClock on 12h clock c12_bad (legal, not an error; also covers same-format conversion)\n";
    lib.to24HourClock("c12_bad");
    check(lib.clockExists("c12_bad"), "c12_bad still exists after 12h -> 24h");
    std::cout << "[BAD 13] to12HourClock on already 24h c_bad\n";
    lib.to12HourClock("c_bad");
    check(lib.clockExists("c_bad"), "c_bad still exists after 24h -> 12h");
    std::cout << "\n";

    // 8. outputNowTime on a missing clock
    std::cout << "[BAD 14] outputNowTime non-exist clock ghost_clock\n";
    lib.outputNowTime("ghost_clock");
    check(!lib.clockExists("ghost_clock"), "printing a missing clock does not create it");
    std::cout << "\n";

    // 9. delete a missing clock and a missing timer
    std::cout << "[BAD 15] deleteClock non-exist ghost_clock\n";
    lib.deleteClock("ghost_clock");
    std::cout << "[BAD 16] deleteTimer non-exist ghost_timer\n";
    lib.deleteTimer("ghost_timer");
    check(!lib.clockExists("ghost_clock") && !lib.timerExists("ghost_timer"),
          "still absent after delete attempts");
    std::cout << "\n";

    // 10. misusing a running timer
    std::cout << "[BAD 17] startTimer on ghost_timer\n";
    lib.startTimer("ghost_timer");

    std::cout << "[BAD 18] stopTimer on ghost_timer\n";
    lib.stopTimer("ghost_timer");

    std::cout << "[BAD 19] resetTimer on ghost_timer\n";
    lib.resetTimer("ghost_timer");
    check(!lib.timerExists("ghost_timer"), "start/stop/reset on a missing timer does not create it");

    std::cout << "[BAD 20] start already running timer t_bad\n";
    lib.startTimer("t_bad");
    lib.startTimer("t_bad");
    check(lib.timerElapsedSeconds("t_bad") >= 0.0, "duplicate start still yields a valid reading");

    std::cout << "[BAD 21] stop an already stopped timer t_bad\n";
    lib.stopTimer("t_bad");
    double e1 = lib.timerElapsedSeconds("t_bad");
    lib.stopTimer("t_bad");
    double e2 = lib.timerElapsedSeconds("t_bad");
    check(e2 == e1, "duplicate stop does not double-count elapsed time");
    std::cout << "\n";

    // 11. missing timer queries and negative threshold
    std::cout << "[BAD 22] timerElapsedSeconds ghost_timer (expect -1.0)\n";
    double ret = lib.timerElapsedSeconds("ghost_timer");
    std::cout << "return value = " << ret << "\n";
    check(ret == -1.0, "missing timer returns -1.0");

    std::cout << "[BAD 23] timerReached t_bad, -3.0 (negative threshold)\n";
    bool ok = lib.timerReached("t_bad", -3.0);
    std::cout << "return value = " << std::boolalpha << ok << "\n";
    check(!ok, "negative threshold returns false");

    std::cout << "[BAD 24] timerReached ghost_timer, 2.0\n";
    ok = lib.timerReached("ghost_timer", 2.0);
    std::cout << "return value = " << std::boolalpha << ok << "\n";
    check(!ok, "timerReached on a missing timer returns false");

    std::cout << "\n===== BAD TEST FINISHED, CHECK ALL WARNING OUTPUT =====\n";

    // cleanup
    lib.deleteAllClock();
    check(!lib.clockExists("c_bad") && !lib.clockExists("c12_bad"), "deleteAllClock clears every clock");
    lib.deleteTimer("t_bad");
    check(!lib.timerExists("t_bad"), "t_bad is gone after delete");

    std::cout << "\n==== RESULT: " << (gTotal - gFailed) << "/" << gTotal << " passed ====\n";
    return gFailed == 0 ? 0 : 1;
}

#include "time.h"
#include <iostream>
#include <iomanip>

int main()
{
    Time lib;
    std::cout << "===== START BAD CASE TEST =====\n\n";

    // 1. sleepSeconds 负数
    std::cout << "[BAD 01] sleepSeconds(-5.0)\n";
    lib.sleepSeconds(-5.0);
    std::cout << "\n";

    // 2. 重复创建同一个24h时钟
    std::cout << "[BAD 02] create duplicate clock c_bad\n";
    lib.create24HourClock("c_bad");
    lib.create24HourClock("c_bad");
    std::cout << "\n";

    // 3. 重复创建同一个计时器
    std::cout << "[BAD 03] create duplicate timer t_bad\n";
    lib.createTimer("t_bad");
    lib.createTimer("t_bad");
    std::cout << "\n";

    // 4. setTimeTo24Hour 越界时间
    std::cout << "[BAD 04] setTimeTo24Hour c_bad, hour=24, min=0, sec=0\n";
    lib.setTimeTo24Hour("c_bad",24,0,0);

    std::cout << "[BAD 05] setTimeTo24Hour c_bad, hour=-1, min=30, sec=30\n";
    lib.setTimeTo24Hour("c_bad",-1,30,30);

    std::cout << "[BAD 06] setTimeTo24Hour c_bad, hour=10, min=60, sec=0\n";
    lib.setTimeTo24Hour("c_bad",10,60,0);

    std::cout << "[BAD 07] setTimeTo24Hour c_bad, hour=10, min=20, sec=-5\n";
    lib.setTimeTo24Hour("c_bad",10,20,-5);
    std::cout << "\n";

    // 5. setTimeTo12Hour 越界
    lib.create12HourClock("c12_bad");
    std::cout << "[BAD 08] setTimeTo12Hour c12_bad, true, 0,10,10\n";
    lib.setTimeTo12Hour("c12_bad", true,0,10,10);

    std::cout << "[BAD 09] setTimeTo12Hour c12_bad, false,13,10,10\n";
    lib.setTimeTo12Hour("c12_bad", false,13,10,10);
    std::cout << "\n";

    // 6. 转换：不存在的时钟
    std::cout << "[BAD 10] to12HourClock on non-exist clock xxx_none\n";
    lib.to12HourClock("xxx_none");

    std::cout << "[BAD 11] to24HourClock on non-exist clock xxx_none\n";
    lib.to24HourClock("xxx_none");

    // 7. 反向转换：24h时钟调用转24h、12h调用转12h
    std::cout << "[BAD 12] to24HourClock on 12h clock c12_bad（合法，不是报错；再测同类型转换）\n";
    lib.to24HourClock("c12_bad");
    std::cout << "[BAD 13] to12HourClock on already 24h c_bad\n";
    lib.to12HourClock("c_bad");
    std::cout << "\n";

    // 8. output不存在时钟
    std::cout << "[BAD 14] outputNowTime non-exist clock ghost_clock\n";
    lib.outputNowTime("ghost_clock");
    std::cout << "\n";

    // 9. 删除不存在时钟、计时器
    std::cout << "[BAD 15] deleteClock non-exist ghost_clock\n";
    lib.deleteClock("ghost_clock");
    std::cout << "[BAD 16] deleteTimer non-exist ghost_timer\n";
    lib.deleteTimer("ghost_timer");
    std::cout << "\n";

    // 10. 计时器异常操作
    std::cout << "[BAD 17] startTimer on ghost_timer\n";
    lib.startTimer("ghost_timer");

    std::cout << "[BAD 18] stopTimer on ghost_timer\n";
    lib.stopTimer("ghost_timer");

    std::cout << "[BAD 19] resetTimer on ghost_timer\n";
    lib.resetTimer("ghost_timer");

    std::cout << "[BAD 20] start already running timer t_bad\n";
    lib.startTimer("t_bad");
    lib.startTimer("t_bad");

    std::cout << "[BAD 21] stop an already stopped timer t_bad\n";
    lib.stopTimer("t_bad");
    lib.stopTimer("t_bad");
    std::cout << "\n";

    // 11. 查询不存在计时器、timerReached负数
    std::cout << "[BAD 22] timerElapsedSeconds ghost_timer (expect -1.0)\n";
    double ret = lib.timerElapsedSeconds("ghost_timer");
    std::cout << "return value = " << ret << "\n";

    std::cout << "[BAD 23] timerReached t_bad, -3.0 (negative threshold)\n";
    bool ok = lib.timerReached("t_bad", -3.0);
    std::cout << "return value = " << std::boolalpha << ok << "\n";

    std::cout << "[BAD 24] timerReached ghost_timer, 2.0\n";
    ok = lib.timerReached("ghost_timer", 2.0);
    std::cout << "return value = " << std::boolalpha << ok << "\n";

    std::cout << "\n===== BAD TEST FINISHED, CHECK ALL WARNING OUTPUT =====\n";

    // 清理
    lib.deleteAllClock();
    lib.deleteTimer("t_bad");
    return 0;
}

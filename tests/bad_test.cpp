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
    Time lib;
    std::cout << "===== START BAD CASE TEST =====\n\n";

    // 1. sleepSeconds 负数
    std::cout << "[BAD 01] sleepSeconds(-5.0)\n";
    auto begin = std::chrono::steady_clock::now();
    lib.sleepSeconds(-5.0);
    double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    check(wall < 0.5, "sleepSeconds(-5.0) 立即返回，未真正休眠");
    std::cout << "\n";

    // 2. 重复创建同一个24h时钟
    std::cout << "[BAD 02] create duplicate clock c_bad\n";
    lib.create24HourClock("c_bad");
    lib.create24HourClock("c_bad");
    check(lib.clockExists("c_bad"), "重复创建后时钟仍存在");
    std::cout << "\n";

    // 3. 重复创建同一个计时器
    std::cout << "[BAD 03] create duplicate timer t_bad\n";
    lib.createTimer("t_bad");
    lib.createTimer("t_bad");
    check(lib.timerExists("t_bad"), "重复创建后计时器仍存在");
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
    check(lib.clockExists("c_bad"), "越界设置后时钟对象未被破坏");
    std::cout << "\n";

    // 5. setTimeTo12Hour 越界
    lib.create12HourClock("c12_bad");
    std::cout << "[BAD 08] setTimeTo12Hour c12_bad, true, 0,10,10\n";
    lib.setTimeTo12Hour("c12_bad", true,0,10,10);

    std::cout << "[BAD 09] setTimeTo12Hour c12_bad, false,13,10,10\n";
    lib.setTimeTo12Hour("c12_bad", false,13,10,10);
    check(lib.clockExists("c12_bad"), "12h 越界设置后时钟对象未被破坏");
    std::cout << "\n";

    // 6. 转换：不存在的时钟
    std::cout << "[BAD 10] to12HourClock on non-exist clock xxx_none\n";
    lib.to12HourClock("xxx_none");

    std::cout << "[BAD 11] to24HourClock on non-exist clock xxx_none\n";
    lib.to24HourClock("xxx_none");
    check(!lib.clockExists("xxx_none"), "对不存在时钟转换后仍不存在");

    // 7. 反向转换：24h时钟调用转24h、12h调用转12h
    std::cout << "[BAD 12] to24HourClock on 12h clock c12_bad（合法，不是报错；再测同类型转换）\n";
    lib.to24HourClock("c12_bad");
    check(lib.clockExists("c12_bad"), "12h 转 24h 后 c12_bad 仍然存在");
    std::cout << "[BAD 13] to12HourClock on already 24h c_bad\n";
    lib.to12HourClock("c_bad");
    check(lib.clockExists("c_bad"), "24h 转 12h 后 c_bad 仍然存在");
    std::cout << "\n";

    // 8. output不存在时钟
    std::cout << "[BAD 14] outputNowTime non-exist clock ghost_clock\n";
    lib.outputNowTime("ghost_clock");
    check(!lib.clockExists("ghost_clock"), "输出不存在时钟后仍未创建它");
    std::cout << "\n";

    // 9. 删除不存在时钟、计时器
    std::cout << "[BAD 15] deleteClock non-exist ghost_clock\n";
    lib.deleteClock("ghost_clock");
    std::cout << "[BAD 16] deleteTimer non-exist ghost_timer\n";
    lib.deleteTimer("ghost_timer");
    check(!lib.clockExists("ghost_clock") && !lib.timerExists("ghost_timer"),
          "删除不存在的对象后仍未存在");
    std::cout << "\n";

    // 10. 计时器异常操作
    std::cout << "[BAD 17] startTimer on ghost_timer\n";
    lib.startTimer("ghost_timer");

    std::cout << "[BAD 18] stopTimer on ghost_timer\n";
    lib.stopTimer("ghost_timer");

    std::cout << "[BAD 19] resetTimer on ghost_timer\n";
    lib.resetTimer("ghost_timer");
    check(!lib.timerExists("ghost_timer"), "对不存在计时器启停重置后不会创建它");

    std::cout << "[BAD 20] start already running timer t_bad\n";
    lib.startTimer("t_bad");
    lib.startTimer("t_bad");
    check(lib.timerElapsedSeconds("t_bad") >= 0.0, "重复 start 后计时器仍能正常读数");

    std::cout << "[BAD 21] stop an already stopped timer t_bad\n";
    lib.stopTimer("t_bad");
    double e1 = lib.timerElapsedSeconds("t_bad");
    lib.stopTimer("t_bad");
    double e2 = lib.timerElapsedSeconds("t_bad");
    check(e2 == e1, "重复 stop 不会重复累计时间");
    std::cout << "\n";

    // 11. 查询不存在计时器、timerReached负数
    std::cout << "[BAD 22] timerElapsedSeconds ghost_timer (expect -1.0)\n";
    double ret = lib.timerElapsedSeconds("ghost_timer");
    std::cout << "return value = " << ret << "\n";
    check(ret == -1.0, "不存在的计时器返回 -1.0");

    std::cout << "[BAD 23] timerReached t_bad, -3.0 (negative threshold)\n";
    bool ok = lib.timerReached("t_bad", -3.0);
    std::cout << "return value = " << std::boolalpha << ok << "\n";
    check(!ok, "负数阈值返回 false");

    std::cout << "[BAD 24] timerReached ghost_timer, 2.0\n";
    ok = lib.timerReached("ghost_timer", 2.0);
    std::cout << "return value = " << std::boolalpha << ok << "\n";
    check(!ok, "不存在的计时器 timerReached 返回 false");

    std::cout << "\n===== BAD TEST FINISHED, CHECK ALL WARNING OUTPUT =====\n";

    // 清理
    lib.deleteAllClock();
    check(!lib.clockExists("c_bad") && !lib.clockExists("c12_bad"), "deleteAllClock 清空全部时钟");
    lib.deleteTimer("t_bad");
    check(!lib.timerExists("t_bad"), "删除后 t_bad 不存在");

    std::cout << "\n==== RESULT: " << (gTotal - gFailed) << "/" << gTotal << " passed ====\n";
    return gFailed == 0 ? 0 : 1;
}

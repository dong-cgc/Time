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
    Time t;

    std::cout << "==== 打印帮助 ====\n";
    t.help();   // 纯输出，无断言，靠人眼走读

    std::cout << "\n==== 测试时钟 ====\n";
    t.create24HourClock("c1");
    check(t.clockExists("c1"), "c1 是否存在");

    t.setTimeTo24Hour("c1", 14, 25, 30);
    t.outputNowTime("c1");

    t.to12HourClock("c1");
    check(t.clockExists("c1"), "转换为 12h 后 c1 仍然存在");
    t.outputNowTime("c1");

    std::cout << "\n==== 测试计时器 ====\n";
    t.createTimer("t1");
    check(t.timerExists("t1"), "t1 是否存在");
    check(t.timerElapsedSeconds("t1") == 0.0, "新建计时器已过时间为 0");

    t.startTimer("t1");
    std::cout << "等待2秒...\n";
    t.sleepSeconds(2.0);

    double s = t.timerElapsedSeconds("t1");
    std::cout << "已过：" << s << " 秒\n";
    check(s >= 2.0 && s < 4.0, "运行约 2 秒后已过时间落在合理区间");
    bool reached = t.timerReached("t1", 1.5);
    std::cout << "是否达到1.5秒：" << (reached ? "是" : "否") << "\n";
    check(reached, "已过时间达到 1.5 秒阈值");

    t.stopTimer("t1");
    double paused = t.timerElapsedSeconds("t1");
    std::cout << "暂停后，再等1.5秒（计时器不会涨）\n";
    t.sleepSeconds(1.5);
    s = t.timerElapsedSeconds("t1");
    std::cout << "暂停后已过：" << s << " 秒\n";
    check(s == paused, "暂停后继续等待，已过时间不增长");

    t.startTimer("t1");
    t.sleepSeconds(1.0);
    s = t.timerElapsedSeconds("t1");
    std::cout << "继续计时后：" << s << " 秒\n";
    check(s > paused, "继续计时后已过时间继续增长");

    t.resetTimer("t1");
    std::cout << "重置后：" << t.timerElapsedSeconds("t1") << " 秒\n";
    check(t.timerElapsedSeconds("t1") == 0.0, "重置后已过时间归零");
    check(t.timerExists("t1"), "重置不会删除计时器");

    std::cout << "\n==== 清理 ====\n";
    t.deleteTimer("t1");
    t.deleteClock("c1");
    check(!t.clockExists("c1"), "c1 是否还存在（应为否）");
    check(!t.timerExists("t1"), "t1 是否还存在（应为否）");

    std::cout << "\n==== RESULT: " << (gTotal - gFailed) << "/" << gTotal << " passed ====\n";
    return gFailed == 0 ? 0 : 1;
}

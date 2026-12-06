#include "time.h"
#include <iostream>

int main()
{
    Time t;

    std::cout << "==== 打印帮助 ====\n";
    t.help();

    std::cout << "\n==== 测试时钟 ====\n";
    t.create24HourClock("c1");
    std::cout << "c1 是否存在：" << (t.clockExists("c1") ? "是" : "否") << "\n";
    t.setTimeTo24Hour("c1", 14, 25, 30);
    t.outputNowTime("c1");

    t.to12HourClock("c1");
    t.outputNowTime("c1");

    std::cout << "\n==== 测试计时器 ====\n";
    t.createTimer("t1");
    std::cout << "t1 是否存在：" << (t.timerExists("t1") ? "是" : "否") << "\n";

    t.startTimer("t1");
    std::cout << "等待2秒...\n";
    t.sleepSeconds(2.0);

    double s = t.timerElapsedSeconds("t1");
    std::cout << "已过：" << s << " 秒\n";
    std::cout << "是否达到1.5秒：" << (t.timerReached("t1",1.5) ? "是" : "否") << "\n";

    t.stopTimer("t1");
    std::cout << "暂停后，再等1.5秒（计时器不会涨）\n";
    t.sleepSeconds(1.5);
    s = t.timerElapsedSeconds("t1");
    std::cout << "暂停后已过：" << s << " 秒\n";

    t.startTimer("t1");
    t.sleepSeconds(1.0);
    s = t.timerElapsedSeconds("t1");
    std::cout << "继续计时后：" << s << " 秒\n";

    t.resetTimer("t1");
    std::cout << "重置后：" << t.timerElapsedSeconds("t1") << " 秒\n";

    std::cout << "\n==== 清理 ====\n";
    t.deleteTimer("t1");
    t.deleteClock("c1");
    std::cout << "c1 是否存在：" << (t.clockExists("c1") ? "是" : "否") << "\n";
    std::cout << "t1 是否存在：" << (t.timerExists("t1") ? "是" : "否") << "\n";

    return 0;
}

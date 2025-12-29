#ifndef USER_SYSTIME_H
#define USER_SYSTIME_H

struct systime {
    unsigned int ticks;    // 系统 tick 数
    unsigned int uptime;   // 系统运行时间（秒）
};

#endif
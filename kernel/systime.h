#ifndef SYSTIME_H
#define SYSTIME_H

#include "types.h"


struct systime {
    uint ticks;    // 系统 tick 数
    uint uptime;   // 系统运行时间（秒）
};
#endif
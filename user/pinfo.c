#include "user/user.h"

int main() {
    struct procinfo info;
    if(getprocinfo(&info) == 0) {
        printf("PID: %d\nPPID: %d\nState: %d\nSize: %d\nName: %s\n",
               info.pid, info.ppid, info.state, info.sz, info.name);
    } else {
        printf("getprocinfo failed\n");
    }
    exit(0);
}
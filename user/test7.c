#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define NPROC 8  // 更多进程

void run_test(int algo) {
    const char* algo_name[] = {"FCFS", "RR", "MLFQ"};
    
    setscheduler(algo);
    int start = uptime();

    // 创建极端差异的工作负载
    for(int i = 0; i < NPROC; i++) {
        if(fork() == 0) {
            volatile long x = 0;
            // 工作负载差异很大
            long iterations = 1000000L * (i + 1) * (i + 1);  // 平方增长
            
            for(long j = 0; j < iterations; j++) {
                x += j;
                // 每100次插入一些操作
                if (j % 100 == 0) {
                    asm volatile("nop");
                    asm volatile("nop");
                }
            }
            exit(0);
        }
    }

    for(int i = 0; i < NPROC; i++) {
        wait(0);
    }
    
    int end = uptime();
    printf("%s: %d ticks\n", algo_name[algo], end - start);
}

int main() {
    for (int algo = 0; algo < 3; algo++) {
        run_test(algo);
        for(long j = 0; j < 3000000; j++) asm volatile("nop");
    }
    exit(0);
}
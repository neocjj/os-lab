#include "my_semaphore.h"
#include <stdio.h>
#include <stdlib.h>

// 调试开关
#define DEBUG 1

void sem_init(semaphore_t *sem, int value, const char *name) {
    // 初始化信号量的值
    sem->value = value;
    
    // 初始化基础锁
    base_lock_init(&sem->lock, name);
    
    // 初始化条件变量
    if (pthread_cond_init(&sem->cond, NULL) != 0) {
        fprintf(stderr, "Failed to initialize condition variable for semaphore %s\n", name);
        exit(1);
    }
    
    // 初始化名称
    sem->name = name;
    
    // 初始化统计信息
    sem->wait_count = 0;
    sem->total_wait_count = 0;
    sem->total_signal_count = 0;
    
#if DEBUG
    printf("[SEM_INIT] %s: initial value=%d\n", name, value);
#endif
}

void sem_wait(semaphore_t *sem) {
    base_lock_acquire(&sem->lock);

#if DEBUG
    printf("[SEM_WAIT_ENTER] %s: before wait, value=%d, tid=%ld\n", 
           sem->name, sem->value, pthread_self());
#endif

    // 如果值小于等于0，需要等待
    while (sem->value <= 0) {
        sem->wait_count++;
        sem->total_wait_count++;
        
#if DEBUG
        printf("[SEM_WAIT_BLOCK] %s: blocking, value=%d, wait_count=%d, tid=%ld\n", 
               sem->name, sem->value, sem->wait_count, pthread_self());
#endif
        
        pthread_cond_wait(&sem->cond, &sem->lock.internal_mutex);
        
#if DEBUG
        printf("[SEM_WAIT_WAKE] %s: woke up, value=%d, tid=%ld\n", 
               sem->name, sem->value, pthread_self());
#endif
    }
    
    // 获得信号量，值减1
    sem->value--;
    
#if DEBUG
    printf("[SEM_WAIT_EXIT] %s: after wait, value=%d, tid=%ld\n", 
           sem->name, sem->value, pthread_self());
#endif
    
    base_lock_release(&sem->lock);
}

void sem_signal(semaphore_t *sem) {
    base_lock_acquire(&sem->lock);
    
#if DEBUG
    printf("[SEM_SIGNAL_ENTER] %s: before signal, value=%d, tid=%ld\n", 
           sem->name, sem->value, pthread_self());
#endif

    // 值加1
    sem->value++;
    
    // 如果有线程在等待，唤醒一个
    if (sem->value > 0) {
        sem->total_signal_count++;
        
#if DEBUG
        printf("[SEM_SIGNAL_WAKE] %s: signaling, value=%d, wait_count=%d, tid=%ld\n", 
               sem->name, sem->value, sem->wait_count, pthread_self());  // 修复：使用pthread_self()
#endif
        
        pthread_cond_signal(&sem->cond);
    }
    
#if DEBUG
    printf("[SEM_SIGNAL_EXIT] %s: after signal, value=%d, tid=%ld\n", 
           sem->name, sem->value, pthread_self());
#endif
    
    base_lock_release(&sem->lock);
}

int sem_get_value(semaphore_t *sem) {
    int value;
    base_lock_acquire(&sem->lock);
    value = sem->value;
    base_lock_release(&sem->lock);
    return value;
}

void sem_print_status(semaphore_t *sem) {
    base_lock_acquire(&sem->lock);
    printf("=== Semaphore Status: %s ===\n", sem->name);
    printf("Current value: %d\n", sem->value);
    printf("Current wait count: %d\n", sem->wait_count);
    printf("Total wait operations: %ld\n", sem->total_wait_count);
    printf("Total signal operations: %ld\n", sem->total_signal_count);
    printf("============================\n");
    base_lock_release(&sem->lock);
}

void sem_destroy(semaphore_t *sem) {
#if DEBUG
    printf("[SEM_DESTROY] %s: destroying semaphore\n", sem->name);
#endif
    
    base_lock_destroy(&sem->lock);
    pthread_cond_destroy(&sem->cond);
    
    // 清空名称指针
    sem->name = NULL;
}
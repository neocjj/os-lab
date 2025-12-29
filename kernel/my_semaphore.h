#ifndef SEMAPHORE_H 
#define SEMAPHORE_H 
 
#include "base_lock.h" 
#include <pthread.h> 
 
/** 
 * 信号量结构 
 * 
 * 设计要点： 
 * 1. value: 信号量的值，可以为负数（表示等待的线程数） 
 * 2. lock: 保护信号量结构的锁  * 3. 等待队列：需要自己设计如何让线程等待和唤醒 
 */ 
typedef struct { 
 int value; // 信号量的值 
 base_lock_t lock; // 保护信号量结构 
 pthread_cond_t cond; // 条件变量（用于线程等待/唤醒） 
 const char *name; // 信号量名称（调试用） 
 
 // 统计信息（用于实验验证） 
 int wait_count; // 当前等待的线程数 
 long total_wait_count; // 累计等待次数 
 long total_signal_count; // 累计signal次数 
} semaphore_t; 
 
/** 
 * 初始化信号量 
 * @param sem 信号量指针 
 * @param value 初始值 
 * @param name 信号量名称 
 */ 
void sem_init(semaphore_t *sem, int value, const char *name); 
 
/** 
 * P操作（wait/down） 
 * 功能：将信号量的值减1 
 * 如果结果小于0，则线程阻塞 
 * 
 * @param sem 信号量指针 
 */ 
void sem_wait(semaphore_t *sem); 
 
/** 
 * V操作（signal/up） 
 * 功能：将信号量的值加1 
 * 如果有等待的线程，则唤醒一个 
 * 
 * @param sem 信号量指针 
 */ 
void sem_signal(semaphore_t *sem); 
 
/** 
 * 获取信号量当前值（仅用于调试和显示） 
 * @param sem 信号量指针 
 * @return 当前信号量值 
 */ 
int sem_get_value(semaphore_t *sem); 
 
/** 
 * 打印信号量状态（用于调试） 
 * @param sem 信号量指针 
 */ 
void sem_print_status(semaphore_t *sem); 
 
/**  * 销毁信号量 
 * @param sem 信号量指针 
 */ 
void sem_destroy(semaphore_t *sem); 
 
#endif // SEMAPHORE_H

//任务2gcc -o pc user/producer_consumer.c kernel/base_lock.c kernel/semaphore.c -lpthread -Ikernel
//./pc
//任务1：gcc -o test_sem kernel/base_lock.c kernel/semaphore.c user/test_semaphore.c -lpthread -Ikernel
//./test_sem
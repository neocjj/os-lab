#include <stdio.h> 
#include <pthread.h> 
#include <unistd.h> 
#include "my_semaphore.h" 
 
#define NUM_THREADS 5 
 
semaphore_t test_sem; 
int shared_counter = 0; 
 
void* test_thread(void *arg) { 
 int id = *(int*)arg; 
 
 for (int i = 0; i < 10; i++) { 
 sem_wait(&test_sem); 
  int temp = shared_counter;
 // 临界区  int temp = shared_counter; 
 usleep(1000); // 模拟处理时间 
 shared_counter = temp + 1; 
 printf("[Thread %d] Counter = %d\n", id, shared_counter); 
 
 sem_signal(&test_sem); 
 usleep(500); 
 } 
 
 return NULL; 
} 
 
int main() { 
 printf("=== 测试信号量实现 ===\n"); 
 
 // 初始化信号量为1（互斥锁） 
 sem_init(&test_sem, 1, "test_mutex"); 
 
 pthread_t threads[NUM_THREADS]; 
 int ids[NUM_THREADS]; 
 
 // 创建线程 
 for (int i = 0; i < NUM_THREADS; i++) { 
 ids[i] = i; 
 pthread_create(&threads[i], NULL, test_thread, &ids[i]); 
 } 
 
 // 等待线程结束 
 for (int i = 0; i < NUM_THREADS; i++) { 
 pthread_join(threads[i], NULL); 
 } 
 
 printf("\n最终计数器值: %d (期望值: %d)\n", 
 shared_counter, NUM_THREADS * 10); 
 
 sem_print_status(&test_sem); 
 sem_destroy(&test_sem); 
 
 return 0; 
} 

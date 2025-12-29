#include <stdio.h> 
#include <stdlib.h> 
#include <pthread.h> 
#include <unistd.h> 
#include <time.h> 
#include <sys/time.h> 
#include "my_semaphore.h" 
 
// 配置参数 
#define BUFFER_SIZE 10 
#define NUM_PRODUCERS 3 
#define NUM_CONSUMERS 2 
#define ITEMS_PER_PRODUCER 20 
 
// 物品结构 
typedef struct { 
 int id; // 物品ID 
 int producer_id; // 生产者ID 
 double timestamp; // 生产时间戳 
} Item; 
 
// 有界缓冲区结构 
typedef struct { 
 Item buffer[BUFFER_SIZE]; 
 int in; // 生产者插入位置 
 int out; // 消费者取出位置 
 int count; // 当前缓冲区中的物品数 
 
 // 添加需要的信号量 
 semaphore_t empty; // 空槽位数
 semaphore_t full; // 满槽位数
 semaphore_t mutex; // 互斥访问缓冲区
 
} BoundedBuffer; 
 
// 统计信息 
typedef struct { 
 long produced[NUM_PRODUCERS]; // 每个生产者生产的数量 
 long consumed[NUM_CONSUMERS]; // 每个消费者消费的数量 
 long total_produced; 
 long total_consumed; 
 base_lock_t lock; // 保护统计信息 
} Statistics; 
 
BoundedBuffer buffer; 
Statistics stats; 
int next_item_id = 0; 
base_lock_t item_id_lock; 
 
// 获取当前时间（秒） 
double get_time() { 
 struct timeval tv; 
 gettimeofday(&tv, NULL); 
 return tv.tv_sec + tv.tv_usec / 1000000.0; 
} 
 
// 实现初始化函数 
void buffer_init() { 
 // 初始化缓冲区
 buffer.in = 0;
 buffer.out = 0;
 buffer.count = 0;
 
 // 初始化信号量
 sem_init(&buffer.empty, BUFFER_SIZE, "empty_slots");  // 初始值 = BUFFER_SIZE（空槽位数）
 sem_init(&buffer.full, 0, "full_slots");             // 初始值 = 0（满槽位数）
 sem_init(&buffer.mutex, 1, "buffer_mutex");          // 初始值 = 1（互斥锁）
} 
 
// 实现生产函数 
void produce(Item item) { 
 // 1. 等待空槽位
 sem_wait(&buffer.empty);
 // 2. 获取互斥锁
 sem_wait(&buffer.mutex);
 
 // 3. 将物品放入缓冲区
 buffer.buffer[buffer.in] = item;
 // 4. 更新in指针
 buffer.in = (buffer.in + 1) % BUFFER_SIZE;
 buffer.count++;
 
 // 5. 释放互斥锁
 sem_signal(&buffer.mutex);
 // 6. 增加满槽位信号量
 sem_signal(&buffer.full);
 
 // 打印状态 
 printf("[%.3f] [Producer-%d] Produced item #%d, buffer count: %d\n", 
 get_time(), item.producer_id, item.id, buffer.count); 
} 
 
// 实现消费函数 
Item consume(int consumer_id) { 
 Item item; 
 
 // 1. 等待满槽位
 sem_wait(&buffer.full);
 // 2. 获取互斥锁
 sem_wait(&buffer.mutex);
 
 // 3. 从缓冲区取出物品
 item = buffer.buffer[buffer.out];
 // 4. 更新out指针
 buffer.out = (buffer.out + 1) % BUFFER_SIZE;
 buffer.count--;
 
 // 5. 释放互斥锁
 sem_signal(&buffer.mutex);
 // 6. 增加空槽位信号量
 sem_signal(&buffer.empty);
 
 // 打印状态 
 printf("[%.3f] [Consumer-%d] Consumed item #%d (from Producer-%d), buffer count: %d\n", get_time(), consumer_id, item.id, item.producer_id, buffer.count); 
 
 return item; 
} 
 
// 生产者线程 
void* producer(void *arg) { 
 int id = *(int*)arg; 
 
 for (int i = 0; i < ITEMS_PER_PRODUCER; i++) { 
 // 创建物品 
 Item item; 
 base_lock_acquire(&item_id_lock); 
 item.id = next_item_id++; 
 base_lock_release(&item_id_lock); 
 
 item.producer_id = id; 
 item.timestamp = get_time(); 
 
 // 生产物品 
 produce(item); 
 
 // 更新统计 
 base_lock_acquire(&stats.lock); 
 stats.produced[id]++; 
 stats.total_produced++; 
 base_lock_release(&stats.lock); 
 
 // 模拟生产时间 
 usleep(rand() % 50000 + 10000); // 10-60ms 
 } 
 
 printf("[Producer-%d] Finished. Total produced: %ld\n", 
 id, stats.produced[id]); 
 return NULL; 
} 
 
// 消费者线程 
void* consumer(void *arg) { 
 int id = *(int*)arg; 
 int expected_total = NUM_PRODUCERS * ITEMS_PER_PRODUCER; 
 
 while (1) { 
 // 检查是否所有物品都已生产 
 base_lock_acquire(&stats.lock); 
 int total_consumed_now = stats.total_consumed; 
 base_lock_release(&stats.lock);  
 if (total_consumed_now >= expected_total) { 
 break; 
 } 
 
 // 消费物品 
 Item item = consume(id); 
 
 // 更新统计 
 base_lock_acquire(&stats.lock); 
 stats.consumed[id]++; 
 stats.total_consumed++; 
 base_lock_release(&stats.lock); 
 
 // 模拟消费时间 
 usleep(rand() % 80000 + 20000); // 20-100ms 
 } 
 
 printf("[Consumer-%d] Finished. Total consumed: %ld\n", 
 id, stats.consumed[id]); 
 return NULL; 
} 
 
// 打印最终统计 
void print_statistics() { 
 printf("\n"); 
 printf("================== 统计信息 ==================\n"); 
 printf("生产者统计:\n"); 
 for (int i = 0; i < NUM_PRODUCERS; i++) { 
 printf(" Producer-%d: %ld items\n", i, stats.produced[i]); 
 } 
 printf(" 总计: %ld items\n", stats.total_produced); 
 
 printf("\n消费者统计:\n"); 
 for (int i = 0; i < NUM_CONSUMERS; i++) { 
 printf(" Consumer-%d: %ld items\n", i, stats.consumed[i]); 
 } 
 printf(" 总计: %ld items\n", stats.total_consumed); 
 
 printf("\n验证结果:\n"); 
 if (stats.total_produced == stats.total_consumed && 
 stats.total_produced == NUM_PRODUCERS * ITEMS_PER_PRODUCER) { 
 printf(" ✓ 生产和消费数量匹配\n"); 
 printf(" ✓ 没有物品丢失\n"); 
 } else { 
 printf(" ✗ 错误：生产=%ld, 消费=%ld, 期望=%d\n", 
 stats.total_produced, stats.total_consumed, 
 NUM_PRODUCERS * ITEMS_PER_PRODUCER); 
 } 
 
 printf("\n信号量状态:\n"); 
 // 打印信号量的统计信息
 sem_print_status(&buffer.empty);
 sem_print_status(&buffer.full);
 sem_print_status(&buffer.mutex);
 
 printf("==============================================\n"); 
} 

//状态监控函数
 void print_buffer_state() { 
 printf("\n=== 缓冲区状态 ===\n"); 
 printf("Buffer: ["); 
 for (int i = 0; i < BUFFER_SIZE; i++) { 
 if (i >= buffer.out && i < buffer.in) { 
 printf("#"); 
 } else { 
 printf("_"); 
 } 
 } 
 printf("] (%d/%d)\n", buffer.count, BUFFER_SIZE); 
 
 printf("Semaphores: empty=%d, full=%d, mutex=%d\n",  sem_get_value(&buffer.empty), 
 sem_get_value(&buffer.full), 
 sem_get_value(&buffer.mutex)); 
 printf("==================\n\n"); 
} 


int main() { 
 srand(time(NULL)); 
 
 printf("=== 生产者-消费者问题模拟 ===\n"); 
 printf("配置: %d个生产者, %d个消费者, 缓冲区大小=%d\n", 
 NUM_PRODUCERS, NUM_CONSUMERS, BUFFER_SIZE); 
 printf("每个生产者生产 %d 个物品\n\n", ITEMS_PER_PRODUCER); 
 
 // 初始化 
 buffer_init(); 
 base_lock_init(&stats.lock, "stats_lock"); 
 base_lock_init(&item_id_lock, "item_id_lock"); 
 
 // 创建线程 
 pthread_t producers[NUM_PRODUCERS]; 
 pthread_t consumers[NUM_CONSUMERS]; 
 int producer_ids[NUM_PRODUCERS]; 
 int consumer_ids[NUM_CONSUMERS]; 
 
 double start_time = get_time(); 
 
 // 启动消费者 
 for (int i = 0; i < NUM_CONSUMERS; i++) { 
 consumer_ids[i] = i; 
 pthread_create(&consumers[i], NULL, consumer, &consumer_ids[i]); 
 } 
 
 // 启动生产者 
 for (int i = 0; i < NUM_PRODUCERS; i++) { 
 producer_ids[i] = i; 
 pthread_create(&producers[i], NULL, producer, &producer_ids[i]); 
 } 
 
 // 等待生产者结束 
 for (int i = 0; i < NUM_PRODUCERS; i++) { 
 pthread_join(producers[i], NULL); 
 } 
 
 // 等待消费者结束 
 for (int i = 0; i < NUM_CONSUMERS; i++) { 
 pthread_join(consumers[i], NULL); 
 } 
 
 double end_time = get_time(); 
 
 printf("\n总运行时间: %.2f 秒\n", end_time - start_time); 
 
 print_statistics(); 
 
 // 清理 
 // 销毁信号量
 sem_destroy(&buffer.empty);
 sem_destroy(&buffer.full);
 sem_destroy(&buffer.mutex);
 base_lock_destroy(&stats.lock);  
 base_lock_destroy(&item_id_lock); 
 
 return 0; 
}
/*# 确认编译
gcc -o pc user/producer_consumer.c kernel/base_lock.c kernel/semaphore.c -lpthread -Ikernel

# 运行并保存日志
./pc > log.txt

# 查看日志
head -50 log.txt*/
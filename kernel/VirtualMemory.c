
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>
#include <math.h>

#define PAGE_SIZE 4096        // 4KB页面大小
#define DEFAULT_PAGE_COUNT 100  // 默认100个虚拟页面
#define DEFAULT_FRAME_COUNT 20  // 默认10个物理帧 增加帧数可以降低缺页率
#define ACCESS_COUNT 1000       // 1000次内存访问

// 页表项结构
typedef struct {
    int valid;      // 有效位：1-在内存，0-不在内存
    int frame_num;  // 物理帧号
    int dirty;      // 脏位：1-被修改过，0-未修改
    int referenced; // 访问位：用于LRU算法
    int timestamp;  // 访问时间戳（用于精确LRU）
} page_table_entry_t;

// 虚拟存储管理器
typedef struct {
    page_table_entry_t *page_table;  // 页表
    char *physical_memory;           // 物理内存
    int page_count;                  // 虚拟页面总数
    int frame_count;                 // 物理帧总数
    int page_faults;                 // 缺页次数统计
    int disk_io_count;               // 磁盘I/O次数统计
    int current_time;                // 当前时间（用于LRU）
    int *frame_to_page;              // 帧到页的映射
} vm_manager_t;

// ==============================
// 虚拟存储器初始化和管理
// ==============================

// 初始化虚拟存储管理器
void vm_init(vm_manager_t *vm, int page_count, int frame_count) {
    vm->page_count = page_count;
    vm->frame_count = frame_count;
    vm->page_faults = 0;
    vm->disk_io_count = 0;
    vm->current_time = 0;
    
    // 分配页表
    vm->page_table = (page_table_entry_t*)malloc(page_count * sizeof(page_table_entry_t));
    for (int i = 0; i < page_count; i++) {
        vm->page_table[i].valid = 0;
        vm->page_table[i].frame_num = -1;
        vm->page_table[i].dirty = 0;
        vm->page_table[i].referenced = 0;
        vm->page_table[i].timestamp = -1;
    }
    
    // 分配物理内存（帧数 × 页面大小）
    vm->physical_memory = (char*)malloc(frame_count * PAGE_SIZE);
    
    // 初始化帧到页的映射
    vm->frame_to_page = (int*)malloc(frame_count * sizeof(int));
    for (int i = 0; i < frame_count; i++) {
        vm->frame_to_page[i] = -1;
    }
    
    printf("虚拟存储器初始化完成：\n");
    printf("  - 虚拟页面数: %d (地址空间: %dKB)\n", page_count, page_count * 4);
    printf("  - 物理帧数: %d (物理内存: %dKB)\n", frame_count, frame_count * 4);
    printf("  - 页面大小: %d bytes\n", PAGE_SIZE);
}

// 释放虚拟存储管理器
void vm_free(vm_manager_t *vm) {
    free(vm->page_table);
    free(vm->physical_memory);
    free(vm->frame_to_page);
}

// ==============================
// LRU页面置换算法实现
// ==============================

// 查找LRU页面（时间戳最小的页面）
int find_lru_page(vm_manager_t *vm) {
    int lru_frame = 0;
    int min_timestamp = vm->page_table[vm->frame_to_page[0]].timestamp;
    
    for (int i = 1; i < vm->frame_count; i++) {
        int page = vm->frame_to_page[i];
        if (page != -1) {
            int timestamp = vm->page_table[page].timestamp;
            if (timestamp < min_timestamp) {
                min_timestamp = timestamp;
                lru_frame = i;
            }
        }
    }
    
    return lru_frame;
}

// LRU页面置换
int lru_replace(vm_manager_t *vm) {
    // 查找LRU帧
    int victim_frame = find_lru_page(vm);
    int victim_page = vm->frame_to_page[victim_frame];
    
    if (victim_page != -1) {
        // 如果页面被修改，需要写回磁盘
        if (vm->page_table[victim_page].dirty) {
            vm->disk_io_count++;  // 写回磁盘算一次I/O
        }
        
        // 清除原页表项
        vm->page_table[victim_page].valid = 0;
        vm->page_table[victim_page].frame_num = -1;
        vm->page_table[victim_page].timestamp = -1;
    }
    
    vm->frame_to_page[victim_frame] = -1;
    return victim_frame;
}

// 更新页面访问时间（用于LRU）
void lru_update_access(vm_manager_t *vm, int page_num) {
    if (vm->page_table[page_num].valid) {
        vm->page_table[page_num].timestamp = vm->current_time;
        vm->current_time++;
    }
}

// ==============================
// 缺页处理
// ==============================

void handle_page_fault(vm_manager_t *vm, int page_num, int is_write) {
    vm->page_faults++;
    
    // 查找空闲帧
    int free_frame = -1;
    for (int i = 0; i < vm->frame_count; i++) {
        if (vm->frame_to_page[i] == -1) {
            free_frame = i;
            break;
        }
    }
    
    // 如果没有空闲帧，进行LRU置换
    if (free_frame == -1) {
        free_frame = lru_replace(vm);
    }
    
    // 模拟从磁盘加载页面
    vm->disk_io_count++;  // 加载页面算一次I/O
    
    // 更新页表项
    vm->page_table[page_num].valid = 1;
    vm->page_table[page_num].frame_num = free_frame;
    vm->page_table[page_num].dirty = is_write;  // 如果是写操作，设为脏页
    vm->page_table[page_num].timestamp = vm->current_time;
    
    // 更新帧到页的映射
    vm->frame_to_page[free_frame] = page_num;
    
    // 更新时间
    vm->current_time++;
}

// ==============================
// 地址转换和内存访问
// ==============================

int vm_translate(vm_manager_t *vm, int logical_addr, int is_write) {
    // 计算页号和页内偏移
    int page_num = logical_addr / PAGE_SIZE;
    int offset = logical_addr % PAGE_SIZE;
    
    // 检查页号合法性
    if (page_num < 0 || page_num >= vm->page_count) {
        return -1;  // 地址非法
    }
    
    // 检查页表有效性
    if (!vm->page_table[page_num].valid) {
        // 处理缺页
        handle_page_fault(vm, page_num, is_write);
    } else {
        // 更新LRU访问时间
        lru_update_access(vm, page_num);
    }
    
    // 如果是写操作，设置脏位
    if (is_write) {
        vm->page_table[page_num].dirty = 1;
    }
    
    // 计算物理地址
    int frame_num = vm->page_table[page_num].frame_num;
    int physical_addr = frame_num * PAGE_SIZE + offset;
    
    return physical_addr;
}

// 模拟内存访问
void simulate_memory_access(vm_manager_t *vm, int *access_sequence, int *write_flags, int count) {
    printf("\n开始模拟内存访问...\n");
    
    for (int i = 0; i < count; i++) {
        int logical_addr = access_sequence[i];
        int is_write = write_flags[i];
        
        // 执行地址转换
        int physical_addr = vm_translate(vm, logical_addr, is_write);
        
       
    }
    
    printf("内存访问模拟完成\n");
}



// 生成具有局部性的访问序列（80/20原则）
void generate_localized_sequence(int *sequence, int *write_flags, int count, int page_count) {
    srand(time(NULL));
    
    // 局部性页面（前20%的页面）
    int locality_pages = page_count * 0.2;
    
    for (int i = 0; i < count; i++) {
        if (rand() % 100 < 80) {
            // 80%的概率访问局部性页面
            sequence[i] = (rand() % locality_pages) * PAGE_SIZE + rand() % PAGE_SIZE;
        } else {
            // 20%的概率随机访问所有页面
            sequence[i] = (rand() % page_count) * PAGE_SIZE + rand() % PAGE_SIZE;
        }
        
        // 20%的概率是写操作
        write_flags[i] = (rand() % 100 < 20) ? 1 : 0;
    }
    
    printf("生成具有局部性的访问序列：\n");
    printf("  - 80%%访问集中在20%%的页面\n");
    printf("  - 20%%为写操作\n");
}

// 生成随机访问序列
void generate_random_sequence(int *sequence, int *write_flags, int count, int page_count) {
    srand(time(NULL) + 1);  // 不同种子
    
    for (int i = 0; i < count; i++) {
        // 完全随机访问
        sequence[i] = (rand() % page_count) * PAGE_SIZE + rand() % PAGE_SIZE;
        
        // 20%的概率是写操作
        write_flags[i] = (rand() % 100 < 20) ? 1 : 0;
    }
    
    printf("生成随机访问序列：\n");
    printf("  - 完全随机分布在整个地址空间\n");
    printf("  - 20%%为写操作\n");
}

// ==============================
// 测试函数
// ==============================

void test_virtual_memory_system() {
    
    // 配置参数
    int virtual_pages = DEFAULT_PAGE_COUNT;
    int physical_frames = DEFAULT_FRAME_COUNT;
    int access_count = ACCESS_COUNT;
    
    printf("测试配置：\n");
    printf("  - 访问次数: %d\n", access_count);
    printf("  - 虚拟页面: %d\n", virtual_pages);
    printf("  - 物理帧数: %d\n", physical_frames);
    
    // 分配访问序列数组
    int *access_sequence = (int*)malloc(access_count * sizeof(int));
    int *write_flags = (int*)malloc(access_count * sizeof(int));
    

    printf("\n--- 局部性访问模式 ---\n");
    
    vm_manager_t vm_local;
    vm_init(&vm_local, virtual_pages, physical_frames);
    
    generate_localized_sequence(access_sequence, write_flags, access_count, virtual_pages);
    simulate_memory_access(&vm_local, access_sequence, write_flags, access_count);
    
    printf("\n局部性访问模式结果：\n");
    printf("  - 缺页次数: %d\n", vm_local.page_faults);
    printf("  - 磁盘I/O次数: %d\n", vm_local.disk_io_count);
    printf("  - 缺页率: %.2f%%\n", (double)vm_local.page_faults / access_count * 100);
    
    // 计算内存利用率
    int used_frames = 0;
    for (int i = 0; i < physical_frames; i++) {
        if (vm_local.frame_to_page[i] != -1) used_frames++;
    }
    printf("  - 内存利用率: %.1f%% (%d/%d帧)\n", 
           (double)used_frames / physical_frames * 100, used_frames, physical_frames);
    
    vm_free(&vm_local);
    

    printf("\n--- 随机访问模式 ---\n");
    
    vm_manager_t vm_random;
    vm_init(&vm_random, virtual_pages, physical_frames);
    
    generate_random_sequence(access_sequence, write_flags, access_count, virtual_pages);
    simulate_memory_access(&vm_random, access_sequence, write_flags, access_count);
    
    printf("\n随机访问模式结果：\n");
    printf("  - 缺页次数: %d\n", vm_random.page_faults);
    printf("  - 磁盘I/O次数: %d\n", vm_random.disk_io_count);
    printf("  - 缺页率: %.2f%%\n", (double)vm_random.page_faults / access_count * 100);
    
    used_frames = 0;
    for (int i = 0; i < physical_frames; i++) {
        if (vm_random.frame_to_page[i] != -1) used_frames++;
    }
    printf("  - 内存利用率: %.1f%% (%d/%d帧)\n", 
           (double)used_frames / physical_frames * 100, used_frames, physical_frames);
    
    vm_free(&vm_random);
    
    // ==============================
    // 结果对比分析
    // ==============================
    // printf("\n--- 性能对比分析 ---\n");
    // printf("\n局部性原理的影响：\n");
    // printf("1. 局部性访问模式下，缺页率显著降低\n");
    // printf("2. 这是因为大部分访问集中在少数页面，这些页面更容易保持在内存中\n");
    // printf("3. 随机访问模式下，缺页率较高，因为访问分散在整个地址空间\n");
    // printf("4. 磁盘I/O次数与缺页次数直接相关，缺页越多I/O越多\n");
    
    // printf("\nLRU算法的优势：\n");
    // printf("1. LRU算法能够很好地利用局部性原理\n");
    // printf("2. 最近访问的页面被保留，符合程序访问模式\n");
    // printf("3. 对于具有局部性的工作负载，性能接近OPTIMAL算法\n");
    
    // 释放内存
    free(access_sequence);
    free(write_flags);
}

// ==============================
// 主函数
// ==============================

int main() {
    printf("========== 实验四 ==========\n\n");
    
    test_virtual_memory_system();
    
    printf("\n========== 完成 ==========\n");
    return 0;
}

//gcc -o virtual_memory kernel/VirtualMemory.c
//./virtual_memory
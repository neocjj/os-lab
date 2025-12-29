#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

// 空闲分区结构
typedef struct free_area {
    int start_addr;    // 起始地址
    int size;          // 分区大小
    struct free_area *next;    // 下一个分区指针
} free_area_t;

// 内存管理器
typedef struct {
    free_area_t *free_list;    // 空闲分区链表
    int total_size;            // 总内存大小
    int allocated_count;       // 分配次数统计
    int released_count;        // 释放次数统计
} memory_manager_t;

// 性能指标记录
typedef struct {
    int algorithm_type;        // 算法类型
    int success_count;         // 成功分配次数
    int total_fragments;       // 碎片总数
    double fragmentation_rate; // 碎片率
} performance_metrics_t;

// 算法类型枚举
typedef enum {
    FF,  // 首次适应
    BF,  // 最佳适应
    WF   // 最坏适应
} algorithm_t;

// 初始化内存管理器
void init_memory_manager(memory_manager_t *mm, int total_size) {
    mm->total_size = total_size;
    mm->allocated_count = 0;
    mm->released_count = 0;
    
    // 创建初始空闲分区（覆盖整个内存空间）
    mm->free_list = (free_area_t*)malloc(sizeof(free_area_t));
    mm->free_list->start_addr = 0;
    mm->free_list->size = total_size;
    mm->free_list->next = NULL;
    
    printf("内存管理器初始化成功：总大小=%dKB\n", total_size);
}

// 打印空闲分区链表（用于调试）
void print_free_list(memory_manager_t *mm) {
    printf("空闲分区链表：");
    free_area_t *current = mm->free_list;
    while (current != NULL) {
        printf("[addr:%d, size:%dKB] -> ", current->start_addr, current->size);
        current = current->next;
    }
    printf("NULL\n");
}

// 首次适应算法（FF）
int first_fit_allocate(memory_manager_t *mm, int size) {
    free_area_t *current = mm->free_list;
    free_area_t *prev = NULL;
    
    // 遍历查找第一个足够大的分区
    while (current != NULL) {
        if (current->size >= size) {
            // 找到合适分区
            int allocated_addr = current->start_addr;
            
            if (current->size == size) {
                // 分区大小正好等于请求大小，直接移除该分区
                if (prev == NULL) {
                    mm->free_list = current->next;
                } else {
                    prev->next = current->next;
                }
                free(current);
            } else {
                // 分区大小大于请求大小，拆分分区
                current->start_addr += size;
                current->size -= size;
            }
            
            mm->allocated_count++;
            printf("FF分配成功：地址=%d, 大小=%dKB\n", allocated_addr, size);
            return allocated_addr;
        }
        
        prev = current;
        current = current->next;
    }
    
    printf("FF分配失败：无法找到%dKB的连续空间\n", size);
    return -1;
}

// 最佳适应算法（BF）
int best_fit_allocate(memory_manager_t *mm, int size) {
    free_area_t *current = mm->free_list;
    free_area_t *prev = NULL;
    free_area_t *best = NULL;
    free_area_t *best_prev = NULL;
    int min_size = mm->total_size + 1; // 初始化为比总内存大的值
    
    // 步骤1：遍历空闲链表，查找所有大小≥size的分区
    while (current != NULL) {
        if (current->size >= size && current->size < min_size) {
            // 找到更小的合适分区
            best = current;
            best_prev = prev;
            min_size = current->size;
        }
        prev = current;
        current = current->next;
    }
    
    // 步骤2：检查是否找到合适分区
    if (best == NULL) {
        printf("BF分配失败：无法找到%dKB的连续空间\n", size);
        return -1;
    }
    
    // 步骤3：分配分区
    int allocated_addr = best->start_addr;
    
    if (best->size == size) {
        // 相等：直接从链表中移除该分区
        if (best_prev == NULL) {
            mm->free_list = best->next;
        } else {
            best_prev->next = best->next;
        }
        free(best);
    } else {
        // 大于：拆分分区，保留剩余空间为新空闲分区
        best->start_addr += size;
        best->size -= size;
    }
    
    // 步骤4：更新分配次数统计，返回分配分区的起始地址
    mm->allocated_count++;
    printf("BF分配成功：地址=%d, 大小=%dKB\n", allocated_addr, size);
    return allocated_addr;
}

// 最坏适应算法（WF）
int worst_fit_allocate(memory_manager_t *mm, int size) {
    free_area_t *current = mm->free_list;
    free_area_t *prev = NULL;
    free_area_t *worst = NULL;
    free_area_t *worst_prev = NULL;
    int max_size = -1;
    
    // 步骤1: 遍历空闲链表，查找所有大小≥size的分区
    while (current != NULL) {
        if (current->size >= size && current->size > max_size) {
            // 找到更大的合适分区
            worst = current;
            worst_prev = prev;
            max_size = current->size;
        }
        prev = current;
        current = current->next;
    }
    
    // 步骤2: 检查是否找到合适分区
    if (worst == NULL) {
        printf("WF分配失败：无法找到%dKB的连续空间\n", size);
        return -1;
    }
    
    // 步骤3: 分配分区
    int allocated_addr = worst->start_addr;
    
    if (worst->size == size) {
        // 相等：直接从链表中移除该分区
        if (worst_prev == NULL) {
            mm->free_list = worst->next;
        } else {
            worst_prev->next = worst->next;
        }
        free(worst);
    } else {
        // 大于：拆分分区，保留剩余空间为新空闲分区
        worst->start_addr += size;
        worst->size -= size;
    }
    
    // 步骤4: 更新分配次数统计，返回起始地址
    mm->allocated_count++;
    printf("WF分配成功：地址=%d, 大小=%dKB\n", allocated_addr, size);
    return allocated_addr;
}

// 内存释放与分区合并
bool release_memory(memory_manager_t *mm, int addr, int size) {
    // 步骤1: 创建新的空闲分区结构体
    free_area_t *new_area = (free_area_t*)malloc(sizeof(free_area_t));
    new_area->start_addr = addr;
    new_area->size = size;
    new_area->next = NULL;
    
    // 步骤2: 将新分区插入空闲链表的合适位置（按地址有序插入）
    free_area_t *current = mm->free_list;
    free_area_t *prev = NULL;
    
    // 找到插入位置
    while (current != NULL && current->start_addr < addr) {
        prev = current;
        current = current->next;
    }
    
    // 插入新分区
    if (prev == NULL) {
        // 插入到链表头部
        new_area->next = mm->free_list;
        mm->free_list = new_area;
    } else {
        new_area->next = current;
        prev->next = new_area;
    }
    
    // 步骤3: 检查相邻分区并合并
    free_area_t *to_check = mm->free_list;
    free_area_t *check_prev = NULL;
    
    while (to_check != NULL && to_check->next != NULL) {
        free_area_t *next_area = to_check->next;
        
        // 检查是否与后一个分区相邻
        if (to_check->start_addr + to_check->size == next_area->start_addr) {
            // 合并分区
            to_check->size += next_area->size;
            to_check->next = next_area->next;
            free(next_area);
            // 继续检查，因为合并后可能与更后面的分区相邻
        } else {
            to_check = to_check->next;
        }
    }
    
    // 步骤4: 更新释放次数统计
    mm->released_count++;
    printf("内存释放成功：地址=%d, 大小=%dKB\n", addr, size);
    return true;
}

// 计算性能指标
void calculate_performance(memory_manager_t *mm, performance_metrics_t *metrics, 
                          algorithm_t algo, int total_requests) {
    metrics->algorithm_type = algo;
    metrics->success_count = mm->allocated_count;
    
    // 计算碎片信息
    int fragment_count = 0;
    int total_fragment_size = 0;
    free_area_t *current = mm->free_list;
    
    while (current != NULL) {
        fragment_count++;
        total_fragment_size += current->size;
        current = current->next;
    }
    
    metrics->total_fragments = fragment_count;
    if (fragment_count > 0) {
        metrics->fragmentation_rate = (double)total_fragment_size / fragment_count;
    } else {
        metrics->fragmentation_rate = 0.0;
    }
    
    // 打印性能报告
    const char *algo_names[] = {"FF", "BF", "WF"};
    printf("\n=== %s算法性能报告 ===\n", algo_names[algo]);
    printf("分配成功率: %.2f%% (%d/%d)\n", 
           (double)metrics->success_count / total_requests * 100,
           metrics->success_count, total_requests);
    printf("剩余空闲分区数量: %d\n", metrics->total_fragments);
    printf("平均碎片大小: %.2fKB\n", metrics->fragmentation_rate);
    printf("总分配次数: %d\n", mm->allocated_count);
    printf("总释放次数: %d\n", mm->released_count);
}
// 改进的测试函数 - 专门设计来体现算法差异
void run_test_sequence(algorithm_t algo) {
    printf("\n========== 开始测试 %s 算法 ==========\n", 
           algo == FF ? "首次适应(FF)" : algo == BF ? "最佳适应(BF)" : "最坏适应(WF)");
    
    // 使用100KB内存，这样更容易出现碎片
    memory_manager_t mm;
    init_memory_manager(&mm, 120);
    
    // 专门设计的测试序列，目的是产生不同的碎片模式
    int test_sizes[] = {30, 20, 40, 15, 25, 10, 35,25,55,50};
    int test_count = 10;
    int allocated_addresses[10];
    
    printf("初始状态: ");
    print_free_list(&mm);
    
    // 第一轮分配：创建碎片
    printf("\n--- 第一轮分配（创建碎片）---\n");
    for (int i = 0; i < 4; i++) {  // 只分配前4个
        int addr;
        switch (algo) {
            case FF: addr = first_fit_allocate(&mm, test_sizes[i]); break;
            case BF: addr = best_fit_allocate(&mm, test_sizes[i]); break;
            case WF: addr = worst_fit_allocate(&mm, test_sizes[i]); break;
        }
        allocated_addresses[i] = addr;
        printf("分配 %2dKB: ", test_sizes[i]);
        if (addr != -1) {
            printf("成功 @地址%d\n", addr);
        } else {
            printf("失败\n");
        }
        print_free_list(&mm);
    }
    
    // 第二轮释放：故意制造不连续的碎片
    printf("\n--- 释放部分内存（制造碎片）---\n");
    // 释放第1个和第3个分配的分区（如果分配成功）
    if (allocated_addresses[0] != -1) {
        release_memory(&mm, allocated_addresses[0], test_sizes[0]);
        printf("释放 地址%d (%dKB)\n", allocated_addresses[0], test_sizes[0]);
        print_free_list(&mm);
    }
    if (allocated_addresses[2] != -1) {
        release_memory(&mm, allocated_addresses[2], test_sizes[2]);
        printf("释放 地址%d (%dKB)\n", allocated_addresses[2], test_sizes[2]);
        print_free_list(&mm);
    }
    
    // 第三轮分配：测试算法在碎片环境下的表现
    printf("\n--- 第二轮分配（在碎片环境中）---\n");
    for (int i = 4; i < test_count; i++) {
        int addr;
        switch (algo) {
            case FF: addr = first_fit_allocate(&mm, test_sizes[i]); break;
            case BF: addr = best_fit_allocate(&mm, test_sizes[i]); break;
            case WF: addr = worst_fit_allocate(&mm, test_sizes[i]); break;
        }
        allocated_addresses[i] = addr;
        printf("分配 %2dKB: ", test_sizes[i]);
        if (addr != -1) {
            printf("成功 @地址%d\n", addr);
        } else {
            printf("失败 - 这里应该能看到算法差异！\n");
        }
        print_free_list(&mm);
    }
    
    // 性能统计
    performance_metrics_t metrics;
    calculate_performance(&mm, &metrics, algo, test_count);
    
    // 清理内存
    free_area_t *current = mm.free_list;
    while (current != NULL) {
        free_area_t *next = current->next;
        free(current);
        current = next;
    }
}

// 添加这个函数来专门对比算法差异
void algorithm_comparison_test() {
    printf("\n********** 算法对比专项测试 **********\n");
    printf("测试场景：100KB内存，经过多次分配释放后产生碎片\n");
    printf("目标：观察不同算法在碎片环境下的表现差异\n\n");
    
    // 分别运行三种算法
    run_test_sequence(FF);
    run_test_sequence(BF);  
    run_test_sequence(WF);
}

// 修改main函数
int main() {
    printf("========== 内存管理实验一：动态分区分配算法 ==========\n");
    
    // 运行改进的对比测试
    algorithm_comparison_test();
    
    printf("\n========== 所有测试完成 ==========\n");
    return 0;
}

//gcc -o memm_test kernel/MemM.c
//./memm_test
//init_memory_manager(&mm, xx);xx可以自行修改初始内存大小
//int test_sizes[] = {50, 30, 20, 40, 60, 10, 25,60,35,45}; // 单位：KB
 //   int test_count = 10;
   // int allocated_addresses[10]; // 记录分配成功的地址   以上都可以进行测试修改
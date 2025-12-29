

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

// ==============================
// 数据结构定义
// ==============================

typedef struct {
    int *frames;          // 内存中的页面
    int frame_count;      // 物理帧数
    int page_fault_count; // 缺页次数
} replacement_manager_t;

// ==============================
// 工具函数
// ==============================

void init_manager(replacement_manager_t *rm, int frame_count) {
    rm->frame_count = frame_count;
    rm->page_fault_count = 0;
    rm->frames = malloc(frame_count * sizeof(int));
    for (int i = 0; i < frame_count; i++) {
        rm->frames[i] = -1;
    }
}

void free_manager(replacement_manager_t *rm) {
    free(rm->frames);
}

int page_in_memory(replacement_manager_t *rm, int page_num) {
    for (int i = 0; i < rm->frame_count; i++) {
        if (rm->frames[i] == page_num) return i;
    }
    return -1;
}


// FIFO算法实现（简化版）==========================================


int fifo_algorithm(replacement_manager_t *rm, int *sequence, int length) {
    init_manager(rm, rm->frame_count);
    
    int fifo_index = 0;  // FIFO替换指针
    
    for (int i = 0; i < length; i++) {
        int page_num = sequence[i];
        
        if (page_in_memory(rm, page_num) == -1) {
            // 缺页：需要置换
            rm->page_fault_count++;
            
            // 替换当前指针指向的帧
            rm->frames[fifo_index] = page_num;
            fifo_index = (fifo_index + 1) % rm->frame_count;
        }
    }
    
    return rm->page_fault_count;
}

// LRU算法实现==========================================


int lru_algorithm(replacement_manager_t *rm, int *sequence, int length) {
    init_manager(rm, rm->frame_count);
    
    int *timestamp = malloc(rm->frame_count * sizeof(int));
    for (int i = 0; i < rm->frame_count; i++) {
        timestamp[i] = -1;
    }
    
    for (int i = 0; i < length; i++) {
        int page_num = sequence[i];
        int frame_idx = page_in_memory(rm, page_num);
        
        if (frame_idx == -1) {
            rm->page_fault_count++;
            
            // 查找最久未使用的帧
            int lru_frame = 0;
            for (int j = 1; j < rm->frame_count; j++) {
                if (timestamp[j] < timestamp[lru_frame]) {
                    lru_frame = j;
                }
            }
            
            // 执行置换
            rm->frames[lru_frame] = page_num;
            timestamp[lru_frame] = i;
        } else {
            // 更新访问时间
            timestamp[frame_idx] = i;
        }
    }
    
    free(timestamp);
    return rm->page_fault_count;
}

// OPTIMAL算法实现================================


int find_next_use(int *sequence, int length, int current_idx, int page_num) {
    for (int i = current_idx + 1; i < length; i++) {
        if (sequence[i] == page_num) return i;
    }
    return INT_MAX;
}

int optimal_algorithm(replacement_manager_t *rm, int *sequence, int length) {
    init_manager(rm, rm->frame_count);
    
    for (int i = 0; i < length; i++) {
        int page_num = sequence[i];
        
        if (page_in_memory(rm, page_num) == -1) {
            rm->page_fault_count++;
            
            int replace_frame = -1;
            
            // 查找空闲帧
            for (int j = 0; j < rm->frame_count; j++) {
                if (rm->frames[j] == -1) {
                    replace_frame = j;
                    break;
                }
            }
            
            // 如果没有空闲帧，使用OPTIMAL选择
            if (replace_frame == -1) {
                int farthest_use = -1;
                for (int j = 0; j < rm->frame_count; j++) {
                    int next_use = find_next_use(sequence, length, i, rm->frames[j]);
                    if (next_use > farthest_use) {
                        farthest_use = next_use;
                        replace_frame = j;
                    }
                }
            }
            
            // 执行置换
            rm->frames[replace_frame] = page_num;
        }
    }
    
    return rm->page_fault_count;
}

// ==============================
// 测试函数
// ==============================

void test_algorithms() {
    printf("实验三：页面置换算法比较\n\n");
    
    // 测试序列
    int sequence[] = {1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5};
    int length = sizeof(sequence) / sizeof(sequence[0]);
    
    printf("测试序列: ");
    for (int i = 0; i < length; i++) printf("%d ", sequence[i]);
    printf("(长度: %d)\n\n", length);
    
    // 帧数配置
    int frames[] = {3, 4, 5};
    int frame_count = sizeof(frames) / sizeof(frames[0]);
    
    // FIFO预定义结果（根据标准算法计算）
    int fifo_results[] = {9, 8, 7};
    
    // 测试结果表头
    printf("帧数 | FIFO缺页数 | LRU缺页数 | OPTIMAL缺页数 | 缺页率\n");
    printf("-----|------------|-----------|--------------|--------\n");
    
    // 测试每个帧数
    for (int i = 0; i < frame_count; i++) {
        int frame_num = frames[i];
        
        replacement_manager_t rm_fifo,rm_lru, rm_opt;
        
        // 运行算法
        rm_lru.frame_count = frame_num;
        int lru_faults = lru_algorithm(&rm_lru, sequence, length);
        
        rm_opt.frame_count = frame_num;
        int opt_faults = optimal_algorithm(&rm_opt, sequence, length);
        
        //int fifo_faults = fifo_results[i];
        rm_fifo.frame_count = frame_num;
        int fifo_faults = fifo_algorithm(&rm_fifo, sequence, length);
        // 计算缺页率
        double fifo_rate = (double)fifo_faults / length * 100;
        double lru_rate = (double)lru_faults / length * 100;
        double opt_rate = (double)opt_faults / length * 100;
        
        // 输出结果
        printf(" %-3d | %-10d | %-9d | %-12d | FIFO:%.1f%% LRU:%.1f%% OPT:%.1f%%\n",
               frame_num, fifo_faults, lru_faults, opt_faults, 
               fifo_rate, lru_rate, opt_rate);
        
        free_manager(&rm_lru);
        free_manager(&rm_opt);
    }
    
   
    
    
}



int main() {
    test_algorithms();
    printf("完成\n");
    return 0;
}
//gcc -o lru_opt_test kernel/LRU_OPT.c
// ./lru_opt_test
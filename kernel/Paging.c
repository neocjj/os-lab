// kernel/Paging.c - 实验二：分页系统地址转换

#include <stdio.h>
#include <stdbool.h>

// 页表项结构
typedef struct page_table_entry {
    int frame_num;        // 物理帧号
    bool valid;           // 有效位（1：页面在物理内存，0：缺页）
    bool modified;        // 修改位（1：页面被修改，需写回磁盘）
    bool referenced;      // 访问位（1：页面近期被访问）
    int protection_bits;  // 保护位（读写权限）
} pte_t;

// 分页系统管理器
typedef struct {
    pte_t page_table[256];           // 页表（支持256个页面，每页4KB）
    char physical_memory[4][4096];   // 物理内存（4个帧，每帧4KB）
    int page_fault_count;            // 缺页次数统计
    int fifo_queue[4];               // FIFO页面置换队列
    int queue_front, queue_rear;     // 队列指针
    int queue_size;                  // 队列当前大小
} paging_system_t;

// 初始化分页系统
void paging_system_init(paging_system_t *ps) {
    // 初始化页表
    for (int i = 0; i < 256; i++) {
        ps->page_table[i].frame_num = -1;
        ps->page_table[i].valid = false;
        ps->page_table[i].modified = false;
        ps->page_table[i].referenced = false;
        ps->page_table[i].protection_bits = 3; // 默认读写权限
    }
    
    // 初始化物理内存（可以清零，这里简单初始化）
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4096; j++) {
            ps->physical_memory[i][j] = 0;
        }
    }
    
    // 初始化缺页次数计数器
    ps->page_fault_count = 0;
    
    // 初始化FIFO队列
    for (int i = 0; i < 4; i++) {
        ps->fifo_queue[i] = -1; // -1表示空
    }
    ps->queue_front = 0;
    ps->queue_rear = 0;
    ps->queue_size = 0;
    
    printf("分页系统初始化成功：256个页表项，4个物理帧\n");
}

// 查找空闲物理帧
int find_free_frame(paging_system_t *ps) {
    // 直接检查每个帧是否被占用
    for (int frame = 0; frame < 4; frame++) {
        bool frame_used = false;
        
        // 检查该帧是否被任何页表项使用
        for (int i = 0; i < 256; i++) {
            if (ps->page_table[i].valid && ps->page_table[i].frame_num == frame) {
                frame_used = true;
                break;
            }
        }
        
        if (!frame_used) {
            printf("找到空闲帧: %d\n", frame);
            return frame;
        }
    }
    
    printf("没有空闲帧，需要页面置换\n");
    return -1;
}

// FIFO队列操作：入队
void enqueue_fifo(paging_system_t *ps, int page_num) {
    if (ps->queue_size >= 4) {
        printf("FIFO队列已满，无法入队页面 %d\n", page_num);
        return;
    }
    
    ps->fifo_queue[ps->queue_rear] = page_num;
    ps->queue_rear = (ps->queue_rear + 1) % 4;
    ps->queue_size++;
    printf("页面 %d 加入FIFO队列\n", page_num);
}

// FIFO队列操作：出队
int dequeue_fifo(paging_system_t *ps) {
    if (ps->queue_size <= 0) {
        printf("FIFO队列为空\n");
        return -1;
    }
    
    int page_num = ps->fifo_queue[ps->queue_front];
    ps->fifo_queue[ps->queue_front] = -1;
    ps->queue_front = (ps->queue_front + 1) % 4;
    ps->queue_size--;
    printf("从FIFO队列取出页面: %d\n", page_num);
    return page_num;
}

// FIFO页面置换算法
int fifo_replace(paging_system_t *ps) {
    // 步骤1：从FIFO队列头部取出最早进入的页面
    int victim_page = dequeue_fifo(ps);
    if (victim_page == -1) {
        printf("FIFO置换失败：队列为空\n");
        return -1;
    }
    
    // 步骤2：记录该页面对应的帧号
    int victim_frame = ps->page_table[victim_page].frame_num;
    
    // 步骤3：更新被置换页面的页表项
    if (ps->page_table[victim_page].modified) {
        printf("页面 %d 被修改，模拟写回磁盘\n", victim_page);
    }
    ps->page_table[victim_page].valid = false;
    ps->page_table[victim_page].frame_num = -1;
    ps->page_table[victim_page].referenced = false;
    
    printf("FIFO置换：页面 %d (帧 %d) 被换出\n", victim_page, victim_frame);
    return victim_frame;
}

// 缺页处理
void handle_page_fault(paging_system_t *ps, int page_num) {
    printf(">>> 发生缺页中断，页面 %d 不在内存中\n", page_num);
    
    // 步骤1: 调用find_free_frame函数查找空闲物理帧
    int frame_num = find_free_frame(ps);
    
    // 步骤2: 若无空闲帧，调用fifo_replace获取被置换的帧号
    if (frame_num == -1) {
        printf(">>> 无空闲帧，执行页面置换\n");
        frame_num = fifo_replace(ps);
        if (frame_num == -1) {
            printf("!!! 页面置换失败\n");
            return;
        }
    }
    
    // 步骤3: 模拟从磁盘加载页面到物理帧
    printf(">>> 从磁盘加载页面 %d 到帧 %d\n", page_num, frame_num);
    
    // 这里可以模拟加载数据到物理内存
    // 例如：ps->physical_memory[frame_num][0] = 'data';
    
    // 步骤4: 更新页表项
    ps->page_table[page_num].frame_num = frame_num;
    ps->page_table[page_num].valid = true;
    ps->page_table[page_num].modified = false;
    ps->page_table[page_num].referenced = true;
    
    // 步骤5: 将新页面加入FIFO队列
    enqueue_fifo(ps, page_num);
    
    // 步骤6: 缺页次数+1
    ps->page_fault_count++;
    printf(">>> 缺页处理完成\n");
}

// 地址转换函数
int translate_address(paging_system_t *ps, int logical_addr) {
    const int PAGE_SIZE = 4096; // 假设页面大小为 4KB
    
    printf("\n转换逻辑地址: %d\n", logical_addr);
    
    // 步骤1: 拆分逻辑地址
    int page_num = logical_addr / PAGE_SIZE;
    int offset = logical_addr % PAGE_SIZE;
    
    printf("  页号: %d, 页内偏移: %d\n", page_num, offset);
    
    // 检查页号有效性
    if (page_num < 0 || page_num >= 256) {
        printf("!!! 错误：页号 %d 超出范围（0-255）\n", page_num);
        return -1;
    }
    
    // 步骤2: 检查页表项的有效性
    if (!ps->page_table[page_num].valid) {
        printf("  页面 %d 不在内存中，触发缺页中断\n", page_num);
        
        // 步骤3: 处理缺页中断
        handle_page_fault(ps, page_num);
        
        // 再次检查页表项
        if (!ps->page_table[page_num].valid) {
            printf("!!! 缺页处理失败\n");
            return -1;
        }
    }
    
    // 步骤4: 获取物理帧号
    int frame_num = ps->page_table[page_num].frame_num;
    ps->page_table[page_num].referenced = true; // 标记为已访问
    
    // 步骤5: 计算物理地址
    int physical_addr = frame_num * PAGE_SIZE + offset;
    
    printf("  物理帧号: %d, 物理地址: %d\n", frame_num, physical_addr);
    
    // 步骤6: 返回物理地址
    return physical_addr;
}

// 打印页表状态（用于调试）
void print_page_table_status(paging_system_t *ps) {
    printf("\n=== 页表状态 ===\n");
    printf("有效页面: ");
    for (int i = 0; i < 256; i++) {
        if (ps->page_table[i].valid) {
            printf("[页%d->帧%d] ", i, ps->page_table[i].frame_num);
        }
    }
    printf("\n缺页次数: %d\n", ps->page_fault_count);
    
    printf("FIFO队列: ");
    for (int i = 0; i < 4; i++) {
        if (ps->fifo_queue[i] != -1) {
            printf("%d ", ps->fifo_queue[i]);
        }
    }
    printf("\n");
}

// 实验二测试函数
void test_paging_system() {
    printf("\n========== 实验二：分页系统地址转换 ==========\n");
    
    paging_system_t ps;
    paging_system_init(&ps);
    
    // 测试序列：逻辑地址序列
    int test_addresses[] = {1000, 5000, 9000, 13000, 17000, 21000, 1000};
    int test_count = 7;
    
    printf("\n测试序列: ");
    for (int i = 0; i < test_count; i++) {
        printf("%d ", test_addresses[i]);
    }
    printf("\n");
    
    // 执行地址转换测试
    for (int i = 0; i < test_count; i++) {
        printf("\n--- 测试 %d/%d ---\n", i + 1, test_count);
        int physical_addr = translate_address(&ps, test_addresses[i]);
        
        if (physical_addr != -1) {
            printf("转换成功: 逻辑地址 %d -> 物理地址 %d\n", 
                   test_addresses[i], physical_addr);
        } else {
            printf("转换失败: 逻辑地址 %d\n", test_addresses[i]);
        }
        
        print_page_table_status(&ps);
    }
    
    // 计算缺页率
    double page_fault_rate = (double)ps.page_fault_count / test_count * 100;
    printf("\n=== 测试结果统计 ===\n");
    printf("总访问次数: %d\n", test_count);
    printf("缺页次数: %d\n", ps.page_fault_count);
    printf("缺页率: %.2f%%\n", page_fault_rate);
}

int main() {
    printf("========== 分页系统地址转换 ==========\n");
    test_paging_system();
    printf("\n========== 完成 ==========\n");
    return 0;
}
//gcc -o paging_test kernel/Paging.c
//./paging_test

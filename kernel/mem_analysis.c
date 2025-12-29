// kernel/mem_analysis.c - 实验五：程序内存地址分配分析
#include <stdio.h>
#include <stdlib.h>

// 先定义结构体
struct Point {
    int x;
    int y;
};

// 全局变量定义
int global_init = 10;        // 数据段
int global_uninit;           // BSS段
static int static_var = 20;  // 数据段

// 函数声明
int add(int a, int b);
void increment_point(struct Point *p);
void print_addresses(void);
void test_heap_and_struct(void);
void analyze_stack_frame(int param1, int param2);

// 函数1：简单参数，简单返回值
int add(int a, int b) {
    int result;
    result = a + b;
    return result;
}

// 函数2：结构体指针参数（指向堆内存），无返回值
void increment_point(struct Point *p) {
    if (p == NULL) {
        printf("Error: Null pointer received!\n");
        return;
    }
    p->x += 1;
    p->y += 1;
}

// 打印各种内存区域的地址
void print_addresses() {
    int local_var = 30;               // 栈
    static int static_local = 40;     // 数据段
    int *heap_var = malloc(sizeof(int));  // 堆
    
    // 声明main函数（避免undeclared错误）
    extern int main();
    
    printf("=== 内存地址分析 ===\n");
    
    printf("1. 代码段地址（函数代码）:\n");
    printf("   - main函数: %p\n", (void*)main);
    printf("   - add函数: %p\n", (void*)add);
    printf("   - increment_point函数: %p\n", (void*)increment_point);
    printf("   - print_addresses函数: %p\n", (void*)print_addresses);
    
    printf("\n2. 数据段地址（已初始化全局/静态变量）:\n");
    printf("   - 全局初始化变量 global_init: %p (值=%d)\n", 
           (void*)&global_init, global_init);
    printf("   - 文件内静态变量 static_var: %p (值=%d)\n", 
           (void*)&static_var, static_var);
    printf("   - 函数内静态变量 static_local: %p (值=%d)\n", 
           (void*)&static_local, static_local);
    
    printf("\n3. BSS段地址（未初始化全局变量）:\n");
    printf("   - 全局未初始化变量 global_uninit: %p (初始值=%d)\n", 
           (void*)&global_uninit, global_uninit);
    
    printf("\n4. 堆地址（动态分配）:\n");
    printf("   - malloc分配的内存: %p\n", (void*)heap_var);
    
    printf("\n5. 栈地址（局部变量）:\n");
    printf("   - 局部变量 local_var: %p (值=%d)\n", 
           (void*)&local_var, local_var);
    
    // 测试函数调用
    printf("\n6. 函数调用测试:\n");
    int sum = add(5, 3);
    printf("   - add(5, 3) = %d\n", sum);
    
    free(heap_var);
}

// 测试堆内存分配和结构体
void test_heap_and_struct() {
    printf("\n=== 堆和结构体测试 ===\n");
    
    // 分配堆内存
    struct Point *heap_point = (struct Point *)malloc(sizeof(struct Point));
    if (heap_point == NULL) {
        perror("malloc failed");
        return;
    }
    
    heap_point->x = 100;
    heap_point->y = 200;
    
    printf("堆上结构体地址: %p\n", (void*)heap_point);
    printf("结构体成员地址:\n");
    printf("  - heap_point->x: %p (值=%d)\n", (void*)&(heap_point->x), heap_point->x);
    printf("  - heap_point->y: %p (值=%d)\n", (void*)&(heap_point->y), heap_point->y);
    
    printf("Before increment: x = %d, y = %d\n", heap_point->x, heap_point->y);
    increment_point(heap_point);
    printf("After increment: x = %d, y = %d\n", heap_point->x, heap_point->y);
    
    free(heap_point);
    heap_point = NULL;
}

// 分析栈帧
void analyze_stack_frame(int param1, int param2) {
    int local1 = 10;
    int local2 = 20;
    int *local_ptr = &local1;
    
    printf("\n=== 栈帧分析（函数调用时） ===\n");
    printf("函数参数地址:\n");
    printf("  - param1: %p (值=%d)\n", (void*)&param1, param1);
    printf("  - param2: %p (值=%d)\n", (void*)&param2, param2);
    
    printf("局部变量地址:\n");
    printf("  - local1: %p (值=%d)\n", (void*)&local1, local1);
    printf("  - local2: %p (值=%d)\n", (void*)&local2, local2);
    printf("  - local_ptr: %p (指向: %p)\n", (void*)&local_ptr, (void*)local_ptr);
    
    // 显示地址顺序（栈是向下增长的）
    printf("\n栈地址顺序（从高到低）:\n");
    printf("  param2 (%p) > param1 (%p) > local2 (%p) > local1 (%p)\n",
           (void*)&param2, (void*)&param1, (void*)&local2, (void*)&local1);
}

int main() {
    printf("========== 实验五：程序内存地址分配分析 ==========\n\n");
    
    // 1. 基本内存区域分析
    print_addresses();
    
    // 2. 堆和结构体测试
    test_heap_and_struct();
    
    // 3. 栈帧分析
    analyze_stack_frame(100, 200);
    
    // 4. 主函数的局部变量
    printf("\n=== main函数局部变量 ===\n");
    int main_local = 42;
    static int main_static = 100;
    int *main_heap = malloc(sizeof(int));
    
    printf("main函数中:\n");
    printf("  - 局部变量: %p (值=%d)\n", (void*)&main_local, main_local);
    printf("  - 静态局部变量: %p (值=%d)\n", (void*)&main_static, main_static);
    printf("  - 堆变量: %p\n", (void*)main_heap);
    
    free(main_heap);
    
    printf("\n========== 实验五完成 ==========\n");
    
    return 0;
}
//gcc -o mem_analysis kernel/mem_analysis.c
//./mem_analysis
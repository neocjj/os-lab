#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ========== 文件系统定义 ========== */
#define DISK_SIZE (1024 * 1024)      // 磁盘大小1MB
#define BLOCK_SIZE 512               // 块大小512字节
#define BLOCK_NUM (DISK_SIZE / BLOCK_SIZE)  // 必须先定义这个
#define MAX_FILES 32                 // 最大文件数
#define MAX_FILENAME_LEN 20

// 文件控制块（FCB）
typedef struct {
    char name[MAX_FILENAME_LEN];     // 文件名
    int size;                        // 文件大小（字节）
    int start_block;                 // 起始块号
    int is_valid;                    // 该FCB是否有效
} fcb_t;

// 简易文件系统管理器
typedef struct {
    fcb_t fcb_table[MAX_FILES];      // FCB表
    unsigned char disk[DISK_SIZE];   // 模拟磁盘空间
    int bit_map[BLOCK_NUM / 32];     // 位示图 - 现在BLOCK_NUM已经定义了
} simple_fs_t;

/* ========== 核心函数实现 ========== */

// 任务1：空闲块查找
int find_free_blocks(simple_fs_t* fs, int block_count) {
    for (int start = 0; start <= BLOCK_NUM - block_count; start++) {
        int found = 1;
        for (int i = 0; i < block_count; i++) {
            int current_block = start + i;
            int bit_index = current_block / 32;
            int bit_offset = current_block % 32;
            if ((fs->bit_map[bit_index] >> bit_offset) & 1) {
                found = 0;
                break;
            }
        }
        if (found) {
            printf("找到空闲块：起始块=%d，块数=%d\n", start, block_count);
            return start;
        }
    }
    printf("错误：找不到连续的%d个空闲块\n", block_count);
    return -1;
}

// 任务2：文件创建
int my_create(simple_fs_t* fs, const char* filename, int size) {
    // 检查文件名是否已存在
    for (int i = 0; i < MAX_FILES; i++) {
        if (fs->fcb_table[i].is_valid && strcmp(fs->fcb_table[i].name, filename) == 0) {
            printf("错误: 文件名 %s 已存在!\n", filename);
            return -1;
        }
    }

    // 查找空闲的FCB
    int fd = -1;
    for (int i = 0; i < MAX_FILES; i++) {
        if (fs->fcb_table[i].is_valid == 0) {
            fd = i;
            break;
        }
    }
    if (fd == -1) {
        printf("错误: 文件表已满!\n");
        return -1;
    }

    // 计算需要的磁盘块数量
    int block_count = (size + BLOCK_SIZE - 1) / BLOCK_SIZE;

    // 尝试分配连续的空闲块
    int start_block = find_free_blocks(fs, block_count);
    if (start_block == -1) {
        printf("错误: 磁盘空间不足!\n");
        return -1;
    }

    // 标记这些块为已使用
    for (int i = 0; i < block_count; i++) {
        int current_block = start_block + i;
        int bit_index = current_block / 32;
        int bit_offset = current_block % 32;
        fs->bit_map[bit_index] |= (1 << bit_offset);
    }

    // 初始化FCB
    strncpy(fs->fcb_table[fd].name, filename, MAX_FILENAME_LEN - 1);
    fs->fcb_table[fd].name[MAX_FILENAME_LEN - 1] = '\0';
    fs->fcb_table[fd].size = size;
    fs->fcb_table[fd].start_block = start_block;
    fs->fcb_table[fd].is_valid = 1;

    printf("文件创建成功: %s (FD=%d, 大小=%d字节)\n", filename, fd, size);
    return fd;
}

// 任务3：文件写入
int my_write(simple_fs_t* fs, int fd, const char* data) {
    if (fs == NULL) {
        printf("错误：文件系统指针为NULL\n");
        return -1;
    }
    if (fd < 0 || fd >= MAX_FILES) {
        printf("错误：无效的文件描述符 %d（有效范围：0-%d）\n", fd, MAX_FILES - 1);
        return -1;
    }
    if (fs->fcb_table[fd].is_valid == 0) {
        printf("错误：文件描述符 %d 对应的文件不存在或已被删除\n", fd);
        return -1;
    }
    if (data == NULL) {
        printf("错误：写入数据指针为NULL\n");
        return -1;
    }

    fcb_t* fcb = &fs->fcb_table[fd];
    int data_len = strlen(data);
    if (data_len > fcb->size) {
        data_len = fcb->size;
        printf("警告：数据将被截断为 %d 字节（文件大小限制）\n", data_len);
    }

    // 计算起始地址
    int start_address = fcb->start_block * BLOCK_SIZE;

    // 确保写入不会越界
    if (start_address + data_len > DISK_SIZE) {
        printf("错误：写入越界\n");
        return -1;
    }

    // 写入数据
    memcpy(fs->disk + start_address, data, data_len);

    printf("写入成功：向文件 %s 写入 %d 字节\n", fcb->name, data_len);
    return data_len;
}

// 任务4：文件读取
int my_read(simple_fs_t* fs, int fd, char* buffer, int buffer_size) {
    if (fs == NULL) {
        printf("错误: 文件系统指针为NULL\n");
        return -1;
    }
    if (fd < 0 || fd >= MAX_FILES) {
        printf("错误: 无效的文件描述符 %d (有效范围: 0-%d)\n", fd, MAX_FILES - 1);
        return -1;
    }
    if (fs->fcb_table[fd].is_valid == 0) {
        printf("错误: 文件描述符 %d 对应的文件不存在或已被删除\n", fd);
        return -1;
    }
    if (buffer == NULL) {
        printf("错误: 输出缓冲区指针为NULL\n");
        return -1;
    }
    if (buffer_size <= 0) {
        printf("错误: 缓冲区大小必须为正整数\n");
        return -1;
    }

    fcb_t* fcb = &fs->fcb_table[fd];
    int read_size = (buffer_size - 1 < fcb->size) ? buffer_size - 1 : fcb->size;

    // 计算起始地址
    int start_address = fcb->start_block * BLOCK_SIZE;

    // 确保读取不会越界
    if (start_address + read_size > DISK_SIZE) {
        printf("错误：读取越界\n");
        return -1;
    }

    // 读取数据
    memcpy(buffer, fs->disk + start_address, read_size);
    buffer[read_size] = '\0';

    printf("读取成功: 从文件 %s 读取 %d 字节\n", fcb->name, read_size);
    return read_size;
}

/* ========== 测试函数 ========== */

// 全局文件系统实例（用于测试）
simple_fs_t fs;

// 初始化文件系统
void init_test_fs() {
    memset(&fs, 0, sizeof(simple_fs_t));
    
    // 设置一些块为已使用，模拟已分配情况
    for (int i = 0; i < 3; i++) {
        int bit_index = i / 32;
        int bit_offset = i % 32;
        fs.bit_map[bit_index] |= (1 << bit_offset);
    }
}

// 测试1：空闲块查找
void test_find_free_blocks() {
    init_test_fs();
    
    int start;
    
    start = find_free_blocks(&fs, 1);
    printf("  查找1个空闲块: 起始块=%d\n", start);
    
    start = find_free_blocks(&fs, 5);
    printf("  查找5个连续空闲块: 起始块=%d\n", start);
    
    start = find_free_blocks(&fs, BLOCK_NUM);
    printf("  查找过多块: 起始块=%d (预期-1)\n", start);
}

// 测试2：文件创建和写入
void test_create_and_write() {
    init_test_fs();
    
    int fd1 = my_create(&fs, "test1.txt", 100);//100byte,可以自己修改大小
    printf("  创建文件 test1.txt: fd=%d\n", fd1);
    
    int fd2 = my_create(&fs, "test2.txt", 512);
    printf("  创建文件 test2.txt: fd=%d\n", fd2);
    
    const char* data1 = "Hello, this is test file 1!";
    int written1 = my_write(&fs, fd1, data1);
    printf("  写入文件1: %d bytes\n", written1);
    
    const char* data2 = "This is the second test file with some longer content.";
    int written2 = my_write(&fs, fd2, data2);
    printf("  写入文件2: %d bytes\n", written2);
    
    int fd_dup = my_create(&fs, "test1.txt", 50);
    printf("  创建同名文件: fd=%d (预期-1)\n", fd_dup);
}

// 测试3：文件读取和验证
void test_read_and_verify() {
    init_test_fs();
    
    int fd = my_create(&fs, "read_test.txt", 100);
    const char* original = "Test read operation data";
    my_write(&fs, fd, original);
    
    char buffer[100];
    int read_bytes = my_read(&fs, fd, buffer, sizeof(buffer));
    printf("  读取文件: %d bytes\n", read_bytes);
    
    if (strcmp(original, buffer) == 0) {
        printf("  数据验证: 成功\n");
    } else {
        printf("  数据验证: 失败\n");
        printf("    原始: %s\n", original);
        printf("    读取: %s\n", buffer);
    }
    
    char small_buf[10];
    read_bytes = my_read(&fs, fd, small_buf, sizeof(small_buf));
    printf("  小缓冲区读取: %d bytes, 内容: %s\n", read_bytes, small_buf);
}

// 测试4：错误情况处理
void test_error_cases() {
    init_test_fs();
    
    printf("  测试无效fd写入: ");
    my_write(&fs, -1, "test");
    
    printf("  测试无效fd读取: ");
    char buf[10];
    my_read(&fs, 999, buf, sizeof(buf));
    
    int fd = my_create(&fs, "temp.txt", 50);
    printf("  创建临时文件: fd=%d\n", fd);
    
    fs.fcb_table[fd].is_valid = 0;
    printf("  测试已删除文件写入: ");
    my_write(&fs, fd, "data");
    
    printf("  测试已删除文件读取: ");
    my_read(&fs, fd, buf, sizeof(buf));
    
    printf("  测试NULL fs指针: ");
    my_write(NULL, 0, "test");
    
    printf("  测试NULL数据指针: ");
    my_write(&fs, fd, NULL);
    
    printf("  测试NULL缓冲区: ");
    my_read(&fs, fd, NULL, 10);
}

/* ========== 主函数 ========== */
int main() {
    printf("=== 开始文件系统测试 ===\n\n");

    printf("测试1：空闲块查找\n");
    test_find_free_blocks();
    printf("\n");

    printf("测试2：文件创建和写入\n");
    test_create_and_write();
    printf("\n");

    printf("测试3：文件读取和验证\n");
    test_read_and_verify();
    printf("\n");

    printf("测试4：错误情况处理\n");
    test_error_cases();

    printf("\n=== 所有测试完成 ===\n");
    return 0;
}
//gcc -o disk_test kernel/disk_m.c
//./disk_test
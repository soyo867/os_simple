#include "types.h"
#include "user.h"
#include "fs.h"
#include "stat.h"
#include "fcntl.h"

#define BLOCK_SIZE 512
#define TEST_FILE "testbigfile"
#define TEST_BLOCKS 256 // 约64MB
#define NUM_FILES 5         // 测试多个大文件

// 将整数转换为字符串，结果存储在 s 中
void itoa(int n, char *s) {
    int i = 0, sign = 0;
    if(n < 0){
        sign = 1;
        n = -n;
    }
    // 处理每一位
    do {
        s[i++] = '0' + (n % 10);
        n /= 10;
    } while(n > 0);
    if(sign){
        s[i++] = '-';
    }
    s[i] = '\0';
    // 反转字符串
    int j = 0, k = i -1;
    while(j < k){
        char temp = s[j];
        s[j] = s[k];
        s[k] = temp;
        j++;
        k--;
    }
}

// 生成文件名，格式为 base_index，如 "testbigfile_0"
void format_filename(char *buffer, const char *base, int index) {
    int i = 0;
    // 复制基础名称
    while(base[i] != '\0') {
        buffer[i] = base[i];
        i++;
    }
    // 添加下划线
    buffer[i++] = '_';
    // 转换整数为字符串
    char num_str[12];
    itoa(index, num_str);
    int j = 0;
    while(num_str[j] != '\0') {
        buffer[i++] = num_str[j++];
    }
    buffer[i] = '\0';
}

int main() {
    int fd[NUM_FILES];
    char write_buf[BLOCK_SIZE];
    char read_buf[BLOCK_SIZE];
    int written, read_bytes;
    struct stat filestat;
    char filename[20];
    
    // 初始化写入缓冲区，每个字节设置为其索引值的模256
    memset(write_buf, 0, BLOCK_SIZE);
    for(int i = 0; i < BLOCK_SIZE; i++) {
        write_buf[i] = (char)(i % 256);
    }

    // 打开或创建多个大文件
    for(int f = 0; f < NUM_FILES; f++) {
        format_filename(filename, TEST_FILE, f);
        fd[f] = open(filename, O_CREATE | O_WRONLY);
        if(fd[f] < 0){
            printf(2, "Failed to open or create %s\n", filename);
            // 关闭已打开的文件
            for(int j = 0; j < f; j++) {
                close(fd[j]);
            }
            exit();
        }
    }

    // 向多个大文件写入数据
    for(int f = 0; f < NUM_FILES; f++) {
        format_filename(filename, TEST_FILE, f);
        printf(1, "Writing to %s...\n", filename);
        for(int i = 0; i < TEST_BLOCKS; i++) {
            // 修改写入缓冲区，使每个块的数据唯一
            for(int j = 0; j < BLOCK_SIZE; j++) {
                write_buf[j] = (char)((i + f * TEST_BLOCKS) % 256);
            }

            written = write(fd[f], write_buf, BLOCK_SIZE);
            if(written != BLOCK_SIZE){
                printf(2, "Write error in %s at block %d\n", filename, i);
                break;
            }
        }
        close(fd[f]);
    }

    // 检查每个大文件的大小
    for(int f = 0; f < NUM_FILES; f++) {
        format_filename(filename, TEST_FILE, f);
        if(stat(filename, &filestat) < 0){
            printf(2, "Failed to stat %s\n", filename);
            // 继续检查其他文件
            continue;
        }
        printf(1, "Size of %s: %d bytes\n", filename, filestat.size);
        if(filestat.size != (int)TEST_BLOCKS * BLOCK_SIZE){
            printf(2, "Size mismatch for %s: expected %d, got %d\n",
                   filename, TEST_BLOCKS * BLOCK_SIZE, filestat.size);
            // 继续检查其他文件
        }
    }

    // 读取并验证每个大文件的数据
    for(int f = 0; f < NUM_FILES; f++) {
        format_filename(filename, TEST_FILE, f);
        fd[f] = open(filename, O_RDONLY);
        if(fd[f] < 0){
            printf(2, "Failed to open %s for reading\n", filename);
            // 继续验证其他文件
            continue;
        }
        printf(1, "Reading and verifying %s...\n", filename);
        for(int i = 0; i < TEST_BLOCKS; i++) {
            // 预期的数据
            for(int j = 0; j < BLOCK_SIZE; j++) {
                write_buf[j] = (char)((i + f * TEST_BLOCKS) % 256);
            }

            read_bytes = read(fd[f], read_buf, BLOCK_SIZE);
            if(read_bytes != BLOCK_SIZE){
                printf(2, "Read error in %s at block %d\n", filename, i);
                break;
            }

            // 验证读取的数据
            for(int j = 0; j < BLOCK_SIZE; j++) {
                if(read_buf[j] != write_buf[j]){
                    printf(2, "Data mismatch in %s at block %d, byte %d: expected %d, got %d\n",
                           filename, i, j, write_buf[j], read_buf[j]);
                    close(fd[f]);
                    exit();
                }
            }
        }
        close(fd[f]);
    }

    // 删除所有测试的大文件
    for(int f = 0; f < NUM_FILES; f++) {
        format_filename(filename, TEST_FILE, f);
        if(unlink(filename) < 0){
            printf(2, "Failed to unlink %s\n", filename);
            // 继续删除其他文件
            continue;
        }
        printf(1, "Deleted %s\n", filename);
    }

    printf(1, "Big file test completed successfully.\n");
    exit();
}


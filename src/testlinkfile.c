/*// symlink_test.c*/
/*#include "types.h"*/
/*#include "stat.h"*/
/*#include "user.h"*/
/*#include "fcntl.h"*/

/*#define TARGET_FILE "target_file"*/
/*#define SYMLINK_FILE "symlink_file"*/
/*#define LOOP_SYMLINK "loop_symlink"*/
/*#define TEST_DATA "Hello, xv6 Symlink!\n"*/
/*#define BUFFER_SIZE 128*/

/*int main(int argc, char *argv[]) {*/
/*    int fd_target, fd_symlink;*/
/*    char buffer[BUFFER_SIZE];*/
/*    int n;*/

/*    printf(1, "=== Symlink Functionality Test Start ===\n");*/

/*    // 1. 创建目标文件并写入数据*/
/*    fd_target = open(TARGET_FILE, O_CREATE | O_WRONLY);*/
/*    if(fd_target < 0){*/
/*        printf(2, "Failed to create target file %s\n", TARGET_FILE);*/
/*        exit();*/
/*    }*/
/*    printf(1, "Created target file: %s\n", TARGET_FILE);*/

/*    n = write(fd_target, TEST_DATA, sizeof(TEST_DATA));*/
/*    if(n != sizeof(TEST_DATA)){*/
/*        printf(2, "Failed to write data to %s\n", TARGET_FILE);*/
/*        close(fd_target);*/
/*        exit();*/
/*    }*/
/*    printf(1, "Written data to target file.\n");*/
/*    close(fd_target);*/

/*    // 2. 创建符号链接指向目标文件*/
/*    if(symlink(TARGET_FILE, SYMLINK_FILE) < 0){*/
/*        printf(2, "Failed to create symlink %s -> %s\n", SYMLINK_FILE, TARGET_FILE);*/
/*        exit();*/
/*    }*/
/*    printf(1, "Created symlink: %s -> %s\n", SYMLINK_FILE, TARGET_FILE);*/

/*    // 3. 通过符号链接读取数据*/
/*    fd_symlink = open(SYMLINK_FILE, O_RDONLY);*/
/*    if(fd_symlink < 0){*/
/*        printf(2, "Failed to open symlink file %s\n", SYMLINK_FILE);*/
/*        exit();*/
/*    }*/
/*    memset(buffer, 0, sizeof(buffer));*/
/*    n = read(fd_symlink, buffer, sizeof(buffer) - 1); // 留出1个字节给 '\0'*/
/*    if(n < 0){*/
/*        printf(2, "Failed to read from symlink %s\n", SYMLINK_FILE);*/
/*        close(fd_symlink);*/
/*        exit();*/
/*    }*/
/*    buffer[n] = '\0'; // 确保字符串终止*/
/*    printf(1, "Read from symlink: %s", buffer);*/
/*    close(fd_symlink);*/

/*    // 4. 尝试以符号链接为普通文件打开（使用 O_NOFOLLOW）*/
/*    fd_symlink = open(SYMLINK_FILE, O_RDONLY | O_NOFOLLOW);*/
/*    if(fd_symlink < 0){*/
/*        printf(1, "As expected, failed to open symlink %s with O_NOFOLLOW\n", SYMLINK_FILE);*/
/*    }*/
/*    else{*/
/*        printf(2, "Unexpectedly opened symlink %s with O_NOFOLLOW\n", SYMLINK_FILE);*/
/*        close(fd_symlink);*/
/*    }*/

/*    // 5. 测试循环符号链接*/
/*    if(symlink(LOOP_SYMLINK, LOOP_SYMLINK) < 0){*/
/*        printf(2, "Failed to create loop symlink %s -> %s\n", LOOP_SYMLINK, LOOP_SYMLINK);*/
/*        exit();*/
/*    }*/
/*    printf(1, "Created loop symlink: %s -> %s\n", LOOP_SYMLINK, LOOP_SYMLINK);*/

/*    // 尝试打开循环符号链接*/
/*    fd_symlink = open(LOOP_SYMLINK, O_RDONLY);*/
/*    if(fd_symlink < 0){*/
/*        printf(1, "As expected, failed to open loop symlink %s (detected loop)\n", LOOP_SYMLINK);*/
/*    }*/
/*    else{*/
/*        printf(2, "Unexpectedly opened loop symlink %s\n", LOOP_SYMLINK);*/
/*        close(fd_symlink);*/
/*    }*/

/*    // 6. 删除符号链接和目标文件*/
/*    if(unlink(SYMLINK_FILE) < 0){*/
/*        printf(2, "Failed to unlink symlink %s\n", SYMLINK_FILE);*/
/*    }*/
/*    else{*/
/*        printf(1, "Deleted symlink: %s\n", SYMLINK_FILE);*/
/*    }*/

/*    if(unlink(TARGET_FILE) < 0){*/
/*        printf(2, "Failed to unlink target file %s\n", TARGET_FILE);*/
/*    }*/
/*    else{*/
/*        printf(1, "Deleted target file: %s\n", TARGET_FILE);*/
/*    }*/

/*    if(unlink(LOOP_SYMLINK) < 0){*/
/*        printf(2, "Failed to unlink loop symlink %s\n", LOOP_SYMLINK);*/
/*    }*/
/*    else{*/
/*        printf(1, "Deleted loop symlink: %s\n", LOOP_SYMLINK);*/
/*    }*/

/*    printf(1, "=== Symlink Functionality Test Completed ===\n");*/
/*    exit();*/
/*}*/


#include "types.h"
#include "stat.h"
#include "user.h"
#include "fcntl.h"

#define TEST_FILE "testfile.txt"
#define LINK1 "link1"
#define LINK2 "link2"
#define LINK3 "link3"
#define CONTENT "Hello, this is a test file for symlink!\n"

void create_test_file() {
    int fd = open(TEST_FILE, O_CREATE | O_WRONLY);
    if (fd < 0) {
        printf(1, "Failed to create test file\n");
        exit();
    }
    
    if (write(fd, CONTENT, strlen(CONTENT)) != strlen(CONTENT)) {
        printf(1, "Failed to write to test file\n");
        close(fd);
        exit();
    }
    
    close(fd);
}

void test_symlink_creation() {
    // 创建直接指向文件的符号链接
    if (symlink(TEST_FILE, LINK1) < 0) {
        printf(1, "Failed to create symlink %s -> %s\n", LINK1, TEST_FILE);
        exit();
    }
    
    // 创建指向另一个符号链接的符号链接
    if (symlink(LINK1, LINK2) < 0) {
        printf(1, "Failed to create symlink %s -> %s\n", LINK2, LINK1);
        exit();
    }
    
    // 创建循环链接
    if (symlink(LINK3, LINK3) < 0) {
        printf(1, "Failed to create recursive symlink %s -> %s\n", LINK3, LINK3);
    }
    
    printf(1, "Symlink creation tests passed\n");
}

void test_symlink_following() {
    char buf[256];
    int fd, n;
    
    // 测试直接符号链接
    fd = open(LINK1, O_RDONLY);
    if (fd < 0) {
        printf(1, "Failed to open symlink %s\n", LINK1);
        exit();
    }
    
    n = read(fd, buf, sizeof(buf));
    if (n != strlen(CONTENT)) {
        printf(1, "Incorrect content read from %s\n", LINK1);
        exit();
    }
    close(fd);
    
    // 测试间接符号链接
    fd = open(LINK2, O_RDONLY);
    if (fd < 0) {
        printf(1, "Failed to open symlink %s\n", LINK2);
        exit();
    }
    
    n = read(fd, buf, sizeof(buf));
    if (n != strlen(CONTENT)) {
        printf(1, "Incorrect content read from %s\n", LINK2);
        exit();
    }
    close(fd);
    
    // 测试O_NOFOLLOW标志
    fd = open(LINK1, O_RDONLY | O_NOFOLLOW);
    if (fd >= 0) {
        printf(1, "Should not be able to open symlink with O_NOFOLLOW\n");
        close(fd);
        exit();
    }
    
    printf(1, "Symlink following tests passed\n");
}

void test_recursion_limit() {
    // 测试递归深度限制
    if (open(LINK3, O_RDONLY) >= 0) {
        printf(1, "Should not be able to resolve recursive symlink\n");
        exit();
    }
    
    printf(1, "Recursion limit test passed\n");
}

int main(int argc, char *argv[]) {
    printf(1, "\nStarting symlink tests...\n");
    
    create_test_file();
    test_symlink_creation();
    test_symlink_following();
    test_recursion_limit();
    
    printf(1, "All symlink tests passed!\n");
    exit();
}

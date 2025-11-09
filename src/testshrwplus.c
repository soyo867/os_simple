#include "types.h"
#include "user.h"

#define NUM_ITER 5

int main() {
    int mutex = sem_create(1); // 创建互斥信号量

    if (fork() == 0) { // 子进程
        for (int i = 0; i < NUM_ITER; i++) {
            sem_p(mutex); // 获取信号量
            printf(1, "[Child] Iteration %d\n", i);
            sem_v(mutex); // 释放信号量
            sleep(10);    // 模拟切换
        }
        exit();
    } else { // 父进程
        for (int i = 0; i < NUM_ITER; i++) {
            sem_p(mutex); // 获取信号量
            printf(1, "[Parent] Iteration %d\n", i);
            sem_v(mutex); // 释放信号量
            sleep(10);    // 模拟切换
        }
        wait(); // 等待子进程完成
    }

    sem_free(mutex); // 释放信号量
    printf(1, "Test finished.\n");
    exit();
}


#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char* argv[]) {
    int pid;
    int data[8];

    printf(1, "This is a demo for prio-schedule!\n");

    // 获取当前进程 ID，并将其优先级设置为 19
    pid = getpid();
    chpri(pid, 19); // 如果系统默认优先级不是 19，则需先设置

    // 创建第一个子进程
    pid = fork();
    if (pid != 0) { // 父进程
        chpri(pid, 15); // 设置第一个子进程优先级为 15
        printf(1, "pid %d prio %d\n", pid, 15);

        // 创建第二个子进程
        pid = fork();
        if (pid != 0) { // 父进程
            chpri(pid, 15); // 设置第二个子进程优先级为 15
            printf(1, "pid %d prio %d\n", pid, 15);

            // 创建第三个子进程
            pid = fork();
            if (pid != 0) { // 父进程
                chpri(pid, 5); // 设置第三个子进程优先级为 5
                printf(1, "pid %d prio %d\n", pid, 5);

                // 创建第四个子进程
                pid = fork();
                if (pid != 0) { // 父进程
                    chpri(pid, 5); // 设置第四个子进程优先级为 5
                    printf(1, "pid %d prio %d\n", pid, 5);
                }
            }
        }
    }

    // 睡眠以确保所有子进程创建完成（非必要，仅为了安全）
    sleep(20);

    // 获取当前进程 ID
    pid = getpid();
    printf(1, "pid=%d started\n", pid);

    // 模拟计算任务
    int i, j, k;
    for (i = 0; i < 2; i++) {
        printf(1, "pid=%d running\n", pid);
        for (j = 0; j < 1024 * 100; j++)
            for (k = 0; k < 1024; k++)
                data[k % 8] = pid * k;
    }

    // 打印完成信息
    printf(1, "pid=%d finished %d\n", pid, data[pid]);
    exit();
}

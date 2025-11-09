/*#include "types.h"*/
/*#include "stat.h"*/
/*#include "user.h"*/
/*#include "psched.h"*/

/*#define NUM_CPU_TASKS   2   // CPU密集型任务数量*/
/*#define NUM_IO_TASKS    2   // IO密集型任务数量*/
/*#define NUM_MIXED_TASKS 2   // 混合型任务数量*/

/*// 显示调度状态*/
/*void print_sched_state() {*/
/*    struct pschedinfo psi;*/
/*    */
/*    if (getschedstate(&psi) < 0) {*/
/*        printf(2, "Failed to get scheduler state\n");*/
/*        return;*/
/*    }*/

/*    printf(1, "\n=== Scheduler State ===\n");*/
/*    printf(1, "PID\tPrio\tNice\tQueue\tTicks\tInter\tTimeLeft\n");*/
/*    printf(1, "------------------------------------------------\n");*/
/*    */
/*    for (int i = 0; i < NPROC; i++) {*/
/*        if (psi.inuse[i]) {*/
/*            printf(1, "%d\t%d\t%d\t%d\t%d\t%s\t%d\n",*/
/*                   psi.pid[i],*/
/*                   psi.priority[i],*/
/*                   psi.nice[i],*/
/*                   psi.queue[i],*/
/*                   psi.ticks[i],*/
/*                   psi.interactive[i] ? "Yes" : "No",*/
/*                   psi.time_slice[i]);*/
/*        }*/
/*    }*/
/*    printf(1, "=======================\n\n");*/
/*}*/

/*// CPU密集型任务（计算素数并计数）*/
/*void cpu_task(int id, int nice_val) {*/
/*    int i, j, prime_count = 0;*/
/*    printf(1, "CPU Task %d (nice=%d) started\n", id, nice_val);*/
/*    */
/*    // 设置nice值*/
/*    nice(nice_val);*/
/*    */
/*    for (i = 2; i < 50000; i++) {*/
/*        int is_prime = 1;*/
/*        for (j = 2; j * j <= i; j++) {*/
/*            if (i % j == 0) {*/
/*                is_prime = 0;*/
/*                break;*/
/*            }*/
/*        }*/
/*        if (is_prime) {*/
/*            prime_count++;*/
/*        }*/
/*        */
/*        // 每隔一段时间打印进度*/
/*        if (i % 10000 == 0) {*/
/*            printf(1, "CPU Task %d: processed %d numbers, found %d primes\n", */
/*                   id, i, prime_count);*/
/*        }*/
/*    }*/
/*    printf(1, "CPU Task %d finished. Total primes: %d\n", id, prime_count);*/
/*    exit();*/
/*}*/

/*// IO密集型任务（模拟用户输入）*/
/*void io_task(int id, int nice_val) {*/
/*    printf(1, "IO Task %d (nice=%d) started\n", id, nice_val);*/
/*    */
/*    // 设置nice值*/
/*    nice(nice_val);*/
/*    */
/*    for (int i = 0; i < 20; i++) {*/
/*        sleep(5);  // 模拟等待用户输入*/
/*        printf(1, "IO Task %d: received input %d\n", id, i);*/
/*    }*/
/*    printf(1, "IO Task %d finished\n", id);*/
/*    exit();*/
/*}*/

/*// 混合型任务（CPU和IO交替）*/
/*void mixed_task(int id, int nice_val) {*/
/*    printf(1, "Mixed Task %d (nice=%d) started\n", id, nice_val);*/
/*    */
/*    // 设置nice值*/
/*    nice(nice_val);*/
/*    */
/*    for (int i = 0; i < 10; i++) {*/
/*        // CPU密集型阶段*/
/*        int sum = 0;*/
/*        for (int j = 0; j < 100000; j++) {*/
/*            sum += j % 10;  // 简单计算避免被优化掉*/
/*        }*/
/*        */
/*        // IO密集型阶段*/
/*        sleep(10);*/
/*        */
/*        printf(1, "Mixed Task %d: completed phase %d (sum=%d)\n", id, i, sum);*/
/*    }*/
/*    printf(1, "Mixed Task %d finished\n", id);*/
/*    exit();*/
/*}*/

/*int main(int argc, char *argv[]) {*/
/*    int pid;*/
/*    */
/*    printf(1, "\nStarting MLFQ Scheduler Test\n");*/
/*    printf(1, "==========================\n");*/
/*    */
/*    // 初始调度状态*/
/*    print_sched_state();*/
/*    */
/*    // 创建CPU密集型任务（不同nice值）*/
/*    for (int i = 0; i < NUM_CPU_TASKS; i++) {*/
/*        pid = fork();*/
/*        if (pid == 0) {*/
/*            cpu_task(i, i * 5);  // nice值分别为0, 5*/
/*        }*/
/*    }*/
/*    */
/*    // 创建IO密集型任务（不同nice值）*/
/*    for (int i = 0; i < NUM_IO_TASKS; i++) {*/
/*        pid = fork();*/
/*        if (pid == 0) {*/
/*            io_task(i + NUM_CPU_TASKS, -i * 5);  // nice值分别为0, -5*/
/*        }*/
/*    }*/
/*    */
/*    // 创建混合型任务*/
/*    for (int i = 0; i < NUM_MIXED_TASKS; i++) {*/
/*        pid = fork();*/
/*        if (pid == 0) {*/
/*            mixed_task(i + NUM_CPU_TASKS + NUM_IO_TASKS, 0);*/
/*        }*/
/*    }*/
/*    */
/*    // 父进程定期打印调度状态*/
/*    for (int i = 0; i < 10; i++) {*/
/*        sleep(50);*/
/*        printf(1, "\nProgress Report (%d/10)\n", i + 1);*/
/*        print_sched_state();*/
/*    }*/
/*    */
/*    // 等待所有子进程结束*/
/*    while (wait() != -1);*/
/*    */
/*    printf(1, "\nFinal Scheduler State:\n");*/
/*    print_sched_state();*/
/*    */
/*    printf(1, "MLFQ Test Completed\n");*/
/*    exit();*/
/*}*/

#include "types.h"
#include "stat.h"
#include "user.h"
#include "psched.h"

#define NUM_CHILDREN 5

// 打印进程调度信息
void print_sched_info() {
    struct pschedinfo psi;
    if (getschedstate(&psi) < 0) {
        printf(1, "Failed to get scheduling info\n");
        return;
    }

    printf(1, "\nCurrent scheduling information:\n");
    printf(1, "PID\tInUse\tPriority\tNice\tTicks\n");
    printf(1, "----------------------------------------\n");
    
    for (int i = 0; i < NPROC; i++) {
        if (psi.inuse[i]) {
            printf(1, "%d\t%d\t%d\t\t%d\t%d\n", 
                   psi.pid[i], 
                   psi.inuse[i], 
                   psi.priority[i], 
                   psi.nice[i], 
                   psi.ticks[i]);
        }
    }
    printf(1, "\n");
}

// 子进程的工作函数
void child_work(int nice_val, int iterations) {
    nice(nice_val);
    printf(1, "Child %d started with nice=%d\n", getpid(), nice_val);
    
    for (int i = 0; i < iterations; i++) {
        // 做一些计算密集型工作
        for (int j = 0; j < 1000000; j++) {
            asm("nop");
        }
        
        // 偶尔打印状态
        if (i % 10 == 0) {
            printf(1, "Child %d (nice=%d) iteration %d\n", getpid(), nice_val, i);
        }
    }
    
    printf(1, "Child %d finished\n", getpid());
    exit();
}

int main(int argc, char *argv[]) {
    int iterations = 50;
    int nice_values[NUM_CHILDREN] = {0, 5, 10, 15, 20}; // 不同的nice值
    
    printf(1, "Starting MLFQ scheduler test\n");
    printf(1, "Creating %d children with different nice values\n", NUM_CHILDREN);
    
    // 创建子进程
    for (int i = 0; i < NUM_CHILDREN; i++) {
        int pid = fork();
        if (pid < 0) {
            printf(1, "Fork failed\n");
            exit();
        } else if (pid == 0) {
            // 子进程
            child_work(nice_values[i], iterations);
        }
    }
    
    // 父进程定期打印调度信息
    for (int i = 0; i < 10; i++) {
        sleep(10); // 每10个ticks打印一次
        print_sched_info();
    }
    
    // 等待所有子进程结束
    for (int i = 0; i < NUM_CHILDREN; i++) {
        wait();
    }
    
    printf(1, "All children finished. MLFQ test complete.\n");
    exit();
}

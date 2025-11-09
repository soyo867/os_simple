#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char* argv[]) {
    int pid = fork(); // 创建子进程
    int i, n;

    // 父子进程各自运行循环
    for (i = 0; i < 100000; i++) {
        n = sh_var_read();      // 读取共享变量
        sh_var_write(n + 1);    // 将共享变量加 1
    }

    // 输出共享变量的最终值
    printf(1, "sum = %d\n", sh_var_read());

    // 父进程等待子进程完成
    if (pid > 0) {
        wait();
    }

    exit();
}

#include"types.h"
#include"stat.h"
#include"user.h"

/* 测试背景
 * 测试进程的进程体大小是6M，传统fork需要至少12M的物理内存，当前内核的配置内存是14M(修改了PHYSTOP)，去除保留区间4M，只有10M的物理内存供用户进程使用。
 * 测试三种不同的fork方式，父子进程在fork后都会逐页访问此6M内存，并每隔1M区间打印地址。
 * 测试命令:
 * [testfork 1] 测试fork 结果:创建失败 并且会内存不足造成系统崩溃
 *[testfork 2] 测试cow形式的fork 结果:启动成功，但在写数据过程中崩溃，因为逐渐触发cow机制而耗尽内存。
 *[testfork 3] 测试线程 结果:成功启动 成功写完数据并退出。因为线程分享父进程除堆栈外的内存空间。
 */

#define DATA_SEG_SIZE 1024*1024*6
//#define DATA_SEG_SIZE 1024*1024*1
volatile char data_seg[DATA_SEG_SIZE];
//逐页向数据段write，以触发copy on write.
void walk_pages(){
	for(int i = 0; i < DATA_SEG_SIZE; i += 4096){
		//逐页访问内存，以触发COW
		data_seg[i] = 1;		
		//每隔1M打印一次
		if(i%(1024*1024) == 0){
			printf(1, " %dM", (i/1024/1024)+1);
		}
	}
}

int main(int argc, char *argv[]){
	if(argc <= 1 || argc >2){
		printf(1, "try command:\ntestfork [1/2/3] \n");
		exit();
	}
	int demo_i = argv[1][0]-'0';
	if(demo_i <= 0 || demo_i > 3) {
		printf(1, "wrong command option\n");
		exit();
	}
	char *demo_choose_s[] = {"classic", "cope-on-write", "thread"};
	printf(1, "\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\nTest xfork(%d)[%s]:\n", demo_i, demo_choose_s[demo_i-1]);

	sh_var_write(0);	//避免竞争打印混乱 0表示子进程等待 
	int pid = xfork(demo_i);
	if(pid != 0){
		printf(1, "\nI am parent!\n");
		walk_pages();
		sh_var_write(1);

		wait();
		printf(1, "\nparent exit\n");
	}
	else{
		while(sh_var_read() != 1) ;
		printf(1, "\nI am child!\n");

		walk_pages();		

		printf(1, "\nchild exit\n");
	}
	exit();
}

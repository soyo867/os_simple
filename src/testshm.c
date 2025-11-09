#include"types.h"
#include"stat.h"
#include"user.h"


/*  命令:testshm
 *  该程序通过xfork(1)生成父子进程。子进程调用shmcreate()
 *  创建一个key为"xiaoming"的共享内存区，大小为3个页。
 *  然后shmat绑定，在每个页首字节依次写入0x7a,0x7b,0x7c。
 *  父进程也调用shmat绑定此内存区，依次读出页首字节并打印。
 *  读写一致，说明基本功能可用。
 *  > 为了区分父子进程，父进程输出一律大写，子进程小写
 *  > 第二次运行testshm命令，子进程会报告shmcreate失败，因为重复
 *  创建导致,刚才创建的xiaoming内存区并没有随着进程推出消失。这
 *  符合共享内存区的特性。
 *  > 第二次运行testshm命令，父进程的shmat成功，不会因为
 *  子进程shmcreate失败而失败，原因同上。
 */
int main(int argc, char *argv[]){
	int err;

	printf(1, "PARENT RUNNING\n");
	int pid = xfork(1);
	
	if(pid != 0){
		wait();
		printf(1, "SHMAT ");
		//以只权限绑定共享内存区
		char *r = (char *)shmat("xiaoming", 1);
		//成功则返回4K对齐的指针
		if(((u32)r) % 4096 != 0){
			printf(1, "[failed]\n");
		}
		else{
			printf(1, "[OK] [0x%x]\n", r);
			printf(1, "READ %x %x %x\n", r[0], r[4096], r[4096*2]);
		}
		printf(1, "EXIT\n");
		exit();
	}
	else{
		printf(1, "child running\n");
		err = shmcreate("xiaoming", 4096*2+1);
		printf(1, "shmcreate ");
		if(err != 0){
			printf(1, "[failed]\n");
		}
		else{
			printf(1, "[ok]\n");
			//以读写权限绑定共享内存区
			printf(1, "shmat ");
			char *rw = (char*)shmat("xiaoming", 3);
			//成功则返回4K对齐的指针
			if((u32)rw % 4096 == 0){
				printf(1, " [ok]\n");
				rw[0] = 0x7a;
				rw[4096] = 0x7b;
				rw[4096*2] = 0x7c;
			}
			else{
				printf(1, " [failed]\n");
			}
		}
		printf(1, "exit\n");
		exit();
	}
	printf(1, "xiaoming exist:%d", shmexist("xiaoming2"));
	exit();
}

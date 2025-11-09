#include"types.h"
#include"stat.h"
#include"user.h"

int demo_choose = 1;

/* 测试相关
 * 为了方便测试换页 xv6的内核物理内存已被修改为14M(原约220M)
 * 内核换页功能默认关闭， 开启请使用命令swap on
 * 测试原理
 * 测试进程通过定义一个20M的数组，来触发进程换页，并通过逐页访问该20M内存，来验证换页细节。循环共两次，第一次逐页写入数据，第二次逐页读出数据，前后两次打印数据结果应该一致。
 */
#define DATA_SEG_SIZE 1024*1024*20

//4K对齐方便内核侧调试
unsigned char __attribute__((aligned(4096))) data_seg[DATA_SEG_SIZE];

volatile int sum = 0;
//逐页向数据段write，以触发copy on write.
void walk_pages(){
	if(((unsigned)data_seg) % 4096 != 0){
		printf(1, "must be 4K aligned!");
		while(1);
	}
	for(int i = 0; i < 2; i++){
		printf(1, "Now %s page one by one\n", i == 0 ? "write": "read");
		unsigned sum = 0;
		volatile int *p = (void*)data_seg;
		for(int j = 0; j < DATA_SEG_SIZE; j += 4096, p+=4096/4){
			if(i == 0) *p = (unsigned)p;
			sum += *p;

			if((j %(1024 * 1024)) == 0) printf(1, " 0x%x ", *p);
		}
		printf(1, "\nEnd Walk Page, %d\n", i);
	}
}

int main(int argc, char *argv[]){
#if 0
	if(osswap(3) != 1){
		printf(1, "page swap feature no enabled, try command:\nswap on\n");
		exit();
	}
#endif
	//printf(1, "Virtual memory used:%dM\n", DATA_SEG_SIZE/1024/1024);
	//printf(1, "第一遍逐页写入，第二遍逐页读出，两遍数据应该相同:\n");

	//int abc;
	//printf(1,"user stack base:%x\n", (unsigned)(&abc));
	walk_pages();		
	printf(1,"These two times should be the same.\n");
	exit();
}

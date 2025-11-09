#ifndef QQ3_GLOBAL_H
#define QQ3_GLOBAL_H
//author qq3小组

#include"types.h"
#include"defs.h"

//在main.c里关闭该选项可改善性能
int __enable_guard_global;

unsigned PHY_KERNEL_END;	//init by qq3_mm.c
int global_use_clock;
void assert_func(char*exp,char*file,char*base_file,int line);

struct bitarr{
	unsigned *ints;
	int bitnum;
	int intnum;

	//debug infomation
//	int freenum;	//空闲量  调试时遍历算出
	int setcnt;	//设1次数
	int clrcnt;	//设0次数
};

void bitarr_init(struct bitarr*, int bitnum);
int bitarr_scan_set(struct bitarr*);
void __bitarr_set(struct bitarr *arr, int bitoff, int b);
int bitarr_get(struct bitarr *arr, int bitoff);
void bitarr_info(struct bitarr *arr);
static inline void bitarr_set(struct bitarr *arr, int bitoff){
	return __bitarr_set(arr, bitoff, 1);
}

static inline void bitarr_clear(struct bitarr *arr, int bitoff){
	return __bitarr_set(arr, bitoff, 0);
}



#define STRU_CLEAR(stru) memset((stru), 0, sizeof(*stru))

//严格保留以下的if-else构造，不要用括号包裹exp以获得gcc的赋值警告
//例如手误cassert(data==1)，写成cassert(data=1);
#define cassert(exp)														\
	do{ 																\
		if(exp);\
		else assert_func(#exp,__FILE__,__BASE_FILE__,__LINE__);	\
	  } while(0)

#endif

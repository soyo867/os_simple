#include "qq3_global.h"
#include"qq3_mm.h"

//TODO 计数回绕
void bitarr_info(struct bitarr *arr){
	int freecnt=0;
	for(int i = 0; i < arr->bitnum; i++){
		int b = bitarr_get(arr, i);
		if(!b) freecnt++;
	}
	cprintf("bitarray[] :used/total %d/%d, set|clear: %d|%d\n", arr->bitnum-freecnt, arr->bitnum, arr->setcnt, arr->clrcnt);
}

void bitarr_init(struct bitarr *arr, int bitnum){
	int intnum = (bitnum/32) + !!(bitnum%32);
	arr->intnum = intnum; 
	arr->bitnum = bitnum;

	int alloc_size = intnum * 4;
	int alloc_order = page_alloc_order(alloc_size);

	arr->ints = __alloc_pages(alloc_order, 0);
	for(int i = 0; i < arr->intnum; i++){
		arr->ints[i] = 0;
	}
	cprintf("page swap bitmap size:%xB, take space:%xB\n", alloc_size, (1UL<<alloc_order)*PAGE_SIZE);
}

//找到位图中第1个bit0 返回
int bitarr_scan_set(struct bitarr *arr){
	int offset = 0;
	for (int i = 0; i < arr->intnum; i++){
		unsigned *p=arr->ints + i;
		if(*p == 0xffffffff)  continue;
		if(*p == 0){
			offset = 0;
		}
		else{
			//ffs从低位向高位找第n个1，返回n 注意从1开始所以-1
			offset = __builtin_ffs(~*p) - 1;
			//cprintf("<%d %d>",i, offset);
		}
		int retoff = i*32+offset;
		if(retoff < arr->bitnum) {
			*p |= (1<<offset);
			arr->setcnt++;
			return retoff;
		}
		else break;
	}
	return -1;
}

//返回偏移@bitoff上的bit的值 0或1
int bitarr_get(struct bitarr *arr, int offset){
	int intoff = (offset / 32) ;
	int bitoff = offset % 32;
	return !!(arr->ints[intoff] & (1UL<<bitoff));
}

//设置偏移@bitoff上的bit的值, b接受0或1
void __bitarr_set(struct bitarr *arr, int offset, int b){
	cassert(offset >= 0  && offset < arr->bitnum);
	cassert(b == 0 || b == 1);
	if(b) arr->setcnt++;
	else arr->clrcnt++;

	int intoff = (offset / 32) ;
	int bitoff = offset % 32;
	if(b) arr->ints[intoff] |=  (1UL<<bitoff);
	else arr->ints[intoff] &=  (~(1UL<<bitoff));
}



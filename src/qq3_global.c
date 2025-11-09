#include"qq3_global.h"

void assert_func(char*exp,char*file,char*base_file,int line){
	cprintf("assert failure>>>exp:%s,file:%s,base_file:%s,line:%d\n",exp,file,base_file,line);
	panic("\nASSERT SPIN !!!");
}

#ifndef QQ3_VM_H
#define QQ3_VM_H
/*author qq3小组
 */

//指示allocuvm扩张虚存空间时，从保留区申请内存(避免部分区段的页交换)
#define UVM_FLAG_NOSWAP	1

#define FORK_POLICY_MIN 0	
#define FORK_POLICY_OLD 1	//classsic way
#define FORK_POLICY_COW 2	//copy on write
#define FORK_POLICY_THREAD 3	//to make thread
#define FORK_POLICY_MAX 4	


#define MAP_FLAG_SHARE (1UL<<31)
#define MAP_FLAG_SAFE (1UL<<30)
#define MAP_FLAG_CALL_COPYUVM	(1U<<29)	//调试 标记由copyuvm发起
#define MAP_FLAG_CALL_ALLOCUVM	(1U<<28)	//调试 标记由allocuvm发起

//调试字段
#define MAP_CALLER_UNKNOWN 1
#define MAP_CALLER_COPYUVM 2
#define MAP_CALLER_ALLOCUVM 3

#endif

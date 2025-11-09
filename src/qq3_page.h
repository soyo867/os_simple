#ifndef QQ3_PAGE_H
#define QQ3_PAGE_H
/*author qq3小组
 */

#include"types.h"
#include"memlayout.h"
#include"spinlock.h"
#include"qq3_global.h"
#include"defs.h"
#include"qq3_list.h"
#include"mmu.h"

#define PAGE_PRIVATE_ALLOCED 32
#define PAGE_PRIVATE_FOLLOWEE -1

#define PAGE_SHIFT 12
#define PAGE_SIZE 0x1000
#define PAGE_MASK (~0xfff)
//#define pa_idx(paddr) (((unsigned)paddr)>>PAGE_SHIFT)
//#define pa_pg pa_idx

/*physical page descriptor
 * 页描述暂不设锁，由上层路径加锁
 */
typedef struct page{
	struct list_head lru;	//用于buddy系统的链表头
	int refcnt;	//伙伴系统所关心的引用，分配时是1，回收时也必须是1，伙伴系统才认，不然报错
	short mapcnt;	//该物理页被几个虚拟映射占用
	//int backup_refcnt;
	//代表该page作为buddy头的order,最大10，约定32为特殊值表示已被分配出buddy
	//约定负数表示作为buddy followee
	char private;
	//页面活跃度评估 0-255 初始值128
	int hot;
	int zone_id:4;	//最多8个zone
	char is_shm;	//该物理页是否用于共享内存

	//调试字段
	short alloccnt;
	short freecnt;
	unsigned magic;
	char dtm;	//0:unknown 1:page directory 2:page table 3:mapping
} page_t;
struct page *mem_map;

/*TODO cancell the following two macros, and 'vpg', 'ppg' is a good transfer*/
#define PG_H10(pg_id) (pg_id>>10)
#define PG_L10(pg_id) (pg_id&(0x400-1))



/* page table/directory entry ==> linear address of target page */



// >一个普通的整形变成了union，其实是反而隐藏了类型信息。但不妨一试。
//  毕竟pte是特殊的，常常知道pte是个unsigned。
#pragma pack(push)
#pragma pack(1)
union pte{
	int value; 		
	struct {
		unsigned present: 1;
		unsigned writable: 1;
		unsigned user: 1;
		unsigned PWT: 1;
		unsigned PCD: 1;
		unsigned accessed: 1;
		unsigned dirty: 1;
		unsigned : 2;
		unsigned avl: 3;
		unsigned physical: 20;
	};
	struct{
		unsigned flags: 12;	
		unsigned: 20;
	};
};

union linear_addr{
	unsigned long value;
	struct{
		unsigned offset: 12;
		unsigned tbl_idx: 10;
		unsigned dir_idx: 10;
	};
};

union cr3{
	int value; 		
	struct {
		unsigned : 12;
		unsigned physical: 20;
	};
};

#pragma pack(pop)

#define __pa(vaddr) V2P(vaddr)
#define __va(paddr) P2V(paddr)
#define KV __va



/*
static inline void *pte2page(union pte pte){
	return ((void *)__va((pte).value & PAGE_MASK));
}

static inline union pte *__va2pte(void *vaddr, union pte *pgdir){
	if(!pgdir) return 0;

	union linear_addr laddr ;
	laddr.value = (unsigned long)vaddr;
	union pte *table = pte2page( pgdir[laddr.dir_idx] );
	return table + laddr.tbl_idx;
}
*/



#define page2idx(pg) page_idx(pg)
#define page_idx(page_t) ((unsigned)((page_t) - mem_map))

#define idx2page(pgidx) (mem_map + (pgidx))

//pte to its target page struct 
//pte to its target page frame index
#define pte2pgidx(pte) ((pte)>>PAGE_SHIFT)
#define pte2page(pte) ( mem_map + pte2pgidx(pte))
#define pte2pa(pte) (((unsigned)(pte))>>PAGE_SHIFT<<PAGE_SHIFT)
#define pa2pgidx(pa) (((unsigned)pa)>>PAGE_SHIFT)

#define pa2page(paddr) ( mem_map + (((unsigned)paddr) >> PAGE_SHIFT))
#define page2pa(page) (page2idx(page) << PAGE_SHIFT)
#define page2va(page) __va( page2pa(page))
#define va2page(vaddr) pa2page(__pa(vaddr))

#define MAX_ORDER 10

/**physical ram management*/
typedef struct free_area_struct{
  	struct spinlock lock;
	struct list_head free_list;
	int nr_free;
	//int frees,allocs;
}free_area_t;

typedef struct zone_struct{
  	struct spinlock lock;
	//unsigned  free_pages;
	free_area_t free_area[MAX_ORDER+1];	
	struct page *zone_mem_map;	/**first page descriptor of zone*/
	unsigned  spanned_pages;
	int frees;	//free pages count
	//int op_cnt_alloc,op_cnt_free;	//counts for allocate/free operation. For Debug
	//char id;
}zone_t;

void init_zone(int zone_id, void *pa, void *end_pa);
void free_pages(struct page *page, int order);

void qq3_mm_init(unsigned va, unsigned end_va, unsigned va2, unsigned end_va2 );

/* 1, 正宗的页分配函数是alloc_pages,返回struct page结构。
 * 2, alloc_page()是单数形式，只分配一个页。
 * 3, 对应的下划线版本，功能一样，但返回linear address。
 * //4, buddy对外只提供这4对页分配/回收函数。
 * 5, 函数功能说明见C文件实现
 * 6, 任何时候优先调用dec_page_ref和try_free_page，以确认清楚自己的行为
 */
void free_page(struct page * page);
void __free_pages(void* vaddr, int order);
void __free_page(void * vaddr);
void free_pages(page_t *page, int order);

struct page *alloc_pages(int order, u32 flags);
struct page *alloc_page(u32 flags);
void * __alloc_pages(int order, u32 flags);
void * __alloc_page(u32 flags);

void free_page_force(struct page *page);
void __free_page_force(char * vaddr);

static inline int page_alloc_order(int alloc_size){
	for(int i = 0; i <= MAX_ORDER; i++){
		if((1UL<<i)*PAGE_SIZE >= alloc_size) return i;
	}
	panic("too large size!");
	return -1;
}

//计算满足>=n的最小order，以方便调用buddy接口
static inline int order_for_n(int n){
	for(int i = 0; i < 31; i++){
		if((1 << i) >= n) return i;
	}	
	panic("bad n");
	return -1;
}

static inline int order_for_size(u32 size){
	size = PGROUNDUP(size);
	int n = size/PGSIZE;
	return order_for_n(n);
}

int mappages(pde_t *pgdir, void *va, uint size, uint pa, unsigned perms, struct proc *for_proc);
#endif


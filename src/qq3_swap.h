#ifndef QQ3_SWAP
#define QQ3_SWAP
/*qq3小组
 */
#include"qq3_global.h"
#include"qq3_page.h"
#include"mmu.h"

bool __enable_os_swap;
#define SWAP_AREA_SIZE (1024*1024*256)
#define NUM_SWAP_PAGE (SWAP_AREA_SIZE/PAGE_SIZE)

#define B_PER_PG (PAGE_SIZE/BSIZE)
#define SWAP_AREA_OFFSET (1024*1024*8)
#define SWAP_AREA_PGOFF (SWAP_AREA_OFFSET/PAGE_SIZE)
#define SWAP_AREA_BOFF (OFF_PG2B(SWAP_AREA_PGOFF))
#define OFF_PG2B(pgoff) ( (pgoff)*B_PER_PG)
typedef struct page_swap{
     void *pgaddr;	//virtual address of this physical page
     void *vaddr;	//refered by vaddr
     pde_t *pgdir;
     struct proc *proc;	//refered by proc
     char in_use;	//can be allocated?
     char swapped_out;	//already swapped to outside
     char mapfunc;	//调试 最开始的mappages是哪个函数调用的
     char in_exec;	//exec新建立的用户映射，特许通过page_swap_verify
     short magic;	//for debug 2345
     u32 pgsample;	//调试 对页的前4个字节取样 要求换入时相同
}page_swap_t;

struct page_swap *page_swap_arr;
struct bitarr page_swap_bitmap;

static inline struct page_swap * get_page_swap(int i){
	//return page_swap_arr + 0;
	cassert(i >= -1 && i < NUM_SWAP_PAGE);
	if(i == -1) return 0;
	return page_swap_arr + i;
}

static inline struct page_swap * get_page_swap_safe(int i){
	//return page_swap_arr + 0;
	page_swap_t *pgswp = get_page_swap(i);
	cassert(pgswp->magic == 2345);
	cassert(pgswp->in_use == 1);
	return pgswp;
}

static inline int  get_page_swap_idx(page_swap_t * pgswp){
	return pgswp - page_swap_arr;
}


void qq3_swap_init();
void page_swap_create(struct proc *proc, void *vadddr, void *pgaddr, pde_t *pgdir, char mapfunc);
int page_swap_allow(pte_t *pte, void *pgaddr);
int swap_out(struct proc *, pte_t *);
int do_swap_out();
void page_swap_release(struct proc *proc, void *begin_va, void *end_va);
int do_swap_in(struct proc *proc, void *vaddr, pde_t *pgdir);
void page_swap_unexec(struct proc *proc);

void kfree_swapped(pte_t *pte,  pde_t *pgdir);
int __osswap(int param);	//系统调用入口
void write_swap_page(int pgoff, char *wbuf);
void read_swap_page(int pgoff, char *rbuf);
int test_rw_disk(void);


#endif

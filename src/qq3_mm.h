#ifndef QQ3_MM_H
#define QQ3_MM_H
/* author qq3小组
 **/

#include"qq3_page.h"

struct spinlock page_big_lock;

//support kalloc/kalloc2
#define ALLOC_FLAG_2 1

int pa_in_mm(void * pa);
int pa_in_buddy(void *pa);
int page_in_buddy(struct page *page);

static inline void inc_page_map(struct page *page){
	cassert(page_in_buddy(page));
	cassert(page->zone_id == 0 || page->zone_id == 1);
	page->mapcnt++;
}

static inline void dec_page_map(struct page*page){
	cassert(page_in_buddy(page));
	//cassert(page->refcnt > 1);	
	if(page->mapcnt < 1){
		panic("dec when page->mapcnt < 1");
		//cprintf("warning, dec when page->refcnt < 2\n");
		//return;
	}
	page->mapcnt--;
}

//增加/递减refcnt的接口外部没有理由在refcnt为0时递增refcnt,分配时已经是1
//这两个函数单纯的增减refcnt
//调用者必须清楚知道自己在做什么 
//内核代码释放时使用try_free_page
#if 0
static inline void inc_page_ref(struct page *page){
	cassert(page_in_buddy(page));
	cassert(page->zone_id == 0 || page->zone_id == 1);
	page->refcnt++;
}

static inline void dec_page_ref(struct page*page){
	cassert(page_in_buddy(page));
	//cassert(page->refcnt > 1);	
	if(page->refcnt < 2){
		//panic("can you see me");
		cprintf("warning, dec when page->refcnt < 2\n");
		return;
	}
	page->refcnt--;
}
#endif

//通常内核例程清楚自己应该在哪里释放页面
//例如销毁进程时 从用户空间unmap下来的一些page 此时有意识的try_free_page
//因为为了适应xv6 free_page()是直接递减refcnt的
static inline int try_free_page(struct page *page){
	cassert(page->refcnt == 1);
	if(page->mapcnt >= 1) return 0;
	free_page(page);
	return 1;
}
static inline void __try_free_page(void *vaddr){
	struct page *page = va2page(vaddr);
	try_free_page(page);
}

void info_buddy_zone(int zid);
void buddy_remove_page(struct page * pg);

static inline void page_debug_info(struct page *pg){
	cprintf("\nPAGE DEBUG INFO:\n");
	cprintf("struct at:%x dtm:%d, zid:%d va:%x pgidx:%x refcnt:%d mapcnt:%d\n",pg,  pg->dtm, pg->zone_id, (void*)pg, page2idx(pg), pg->refcnt, pg->mapcnt);
}
#endif

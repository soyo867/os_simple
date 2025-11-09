/* author qq3小组
 */

#include"qq3_mm.h"
#include"qq3_page.h"
#include"qq3_global.h"
#include"mmu.h"
#include"qq3_swap.h"


//演示free时的合并行为 屏幕打印 -表示发生一个合并 !表示不能继续合并，入链
int debug_demo_free = 0;
//演示alloc时的拆分行为 屏幕打印 %表示发生一个拆分 !表示order匹配终止拆分，摘链
int debug_demo_alloc = 0;

static int __enable_guard = 0;

#define MEMBER_OFFSET(stru_type, member_name) \
	( (unsigned)&(((stru_type *)0)->member_name) )


int is_buddy_head(struct page *page, int order);
void init_free_area(int zone_id, int start_idx);
void __free_pages_bulk(struct page *page, zone_t *zone, int order);
void cleave(free_area_t *free_area, int order);

#define PGNUM_MAX  (PHYSTOP_NORMAL/PAGE_SIZE)
//#define PGNUM_MAX  1024*16
struct page _mem_map[PGNUM_MAX];	//TODO 大数组，过大会越过xv6的4M初始内存上限


zone_t memzones[2];
//物理地址是否在内存管辖范围内
//0 false 1 true
int pa_in_mm(void * pa){
	if((pa2pgidx((unsigned)pa)) >= PGNUM_MAX) return 0;
	return 1;
}

#if 1
//检测一个buddy块是否含有强制回收页
void guard_buddy_head(struct page *head, int order){
	int pgnum = 1 << order;
	cassert(head->private == order);
	for(int i = 1; i < pgnum; i++){
		cassert(head[i].private == -order);
	}
}

void guard_buddy_cell(struct page *head, int order, 
		page_t *must_exist, page_t *must_unexist, bool *must_exist_got){
	int n = 1UL<<order;
	cassert(is_buddy_head(head, order));
	guard_buddy_head(head, order);
	for(int i = 0; i < n;i++){
		page_t *pg = head + i;
		cassert(pg >= mem_map);
		if(must_exist && pg == must_exist)
			*must_exist_got = 1;
		if(must_unexist)
			cassert(pg != must_unexist);
		cassert(pg->private == PAGE_PRIVATE_ALLOCED 
				|| pg->private < 0
				|| (pg->private >=0 && pg->private <= MAX_ORDER));
	}
}


void guard_buddy(struct page *must_exist, struct page *must_unexist){
	if(!__enable_guard && !__enable_guard_global) return;

	bool must_exist_got = 0;
	for(int zid = 0; zid < 2; zid++){
		zone_t *zone = &memzones[zid];
		for(int i = 0; i <= MAX_ORDER; i++){
			free_area_t *fa = zone->free_area + i;
			struct list_head *cur = &(fa->free_list);
			for(int j = 0; j < fa->nr_free; j++){
				cur = cur->next;
				page_t*  currpg = (page_t *)((unsigned)cur - MEMBER_OFFSET(page_t, lru));
				guard_buddy_cell(currpg, i, must_exist, must_unexist, &must_exist_got);
				//cprintf("~~~~~~~~~%d\n", j);
			}
			cassert(cur->next == &(fa->free_list));
		}
	}
	if(must_exist) cassert(must_exist_got);
}
#endif


int page_in_buddy(struct page *page){
	return pa_in_buddy((void*)page2pa(page));

}
//是否在buddy系统管辖范围内
int pa_in_buddy(void *pa){
	if((unsigned)pa < PHY_KERNEL_END) return 0;
	if(!pa_in_mm(pa)) return 0;
	struct page *pg = pa2page(pa);
	if(pg->zone_id < 0 || pg->zone_id >= 2) return 0;
	cassert(pg >= mem_map);
	cassert(pg->magic == 1234);
	return 1;	
}


/////////////////页回收数组 每次scan换出8个页从而回收8个页

void info_buddy_zone(int zid){
	zone_t *zone = memzones + zid;
	cprintf("\nbuddy total pages: %d \nbuddy quenes (4k-4M):", zone->spanned_pages);
	free_area_t *area = zone->free_area;
	for(int i = 0; i <= MAX_ORDER; i++){
		cprintf("%x ", area[i].nr_free);
	}
	cprintf("\n");
}

//@pa 内核映像结束地址 我们做一个 4K对齐(pa)+4K的操作 否则会把这个页纳入内存管理
//从而误分配出去
//内核映像的末尾页通常是数据段，而且最末尾恰巧就是page_t结构体大数组
//误分配出去的后果是pate_t大数组的末段大概4K的结构体会被擦除
//此类bug先看page_t里的magic字段是否正常(1234)，然后watch
//2024-12-24调试记录
void qq3_mm_init(unsigned pa, unsigned end_pa, unsigned pa2, unsigned end_pa2 ){
	pa = PGROUNDDOWN(pa) + PAGE_SIZE;
	mem_map = _mem_map;
	PHY_KERNEL_END = pa;
	memset(mem_map, 0, PGNUM_MAX*sizeof(page_t));
	//0到4M的页虽然不在buddy管辖，但是设置为永久引用
	for(int i = 0; i < PHY_KERNEL_END/4096; i++){
		mem_map[i].refcnt = 1;
		mem_map[i].mapcnt = 0;
		mem_map[i].is_shm = 0;
		mem_map[i].zone_id = -1;
		mem_map[i].private = PAGE_PRIVATE_ALLOCED;
		//mem_map[i].backup_refcnt = 0;
		mem_map[i].dtm = 0;

	}

	initlock(&page_big_lock, "page_big_lock");
	init_zone(0, (void *)pa, (void*)end_pa);
	init_zone(1, (void*)pa2, (void*)end_pa2);
	info_buddy_zone(0);
	info_buddy_zone(1);
	//cprintf("zone0 %x-%x\n", pa, end_pa);
	//panic("xxx");
	cprintf("Total RAM size: %dMB\n", end_pa2/1024/1024 );
	//panic("--------------");
}

void init_zone(int zone_id, void *pa, void *end_pa){
	zone_t *zone = memzones + zone_id;
	/**main initalization of buddy system:
	 * all free physical pages shall be grouped by 'order' exp and linked
	 * into buddy-system's free_list. 
	 */
	//init_free_area(ZONE_NORMAL, HEAP_SIZE>>12);
	zone->zone_mem_map = mem_map + pa2pgidx(pa);
	unsigned zonesize = ((unsigned)end_pa-(unsigned)pa);
	int pgnum = zonesize >> 12;
	zone->spanned_pages = pgnum;
	zone->frees = 0;
	for(int i = 0; i < pgnum ; i++){
		struct page*pg = zone->zone_mem_map + i;
		pg->zone_id = zone_id;
		pg->private = PAGE_PRIVATE_ALLOCED;
		pg->refcnt= 1;
		pg->mapcnt= 0;
		pg->is_shm = 0;
		pg->magic=1234;
		pg->dtm = 0;
		//char *pp = page2va(pg);
		//*(pp+4096-1) = 0xee;
	}
	//zone->id = zone_id;
	init_free_area(zone_id , 0);
}

/**
 * @start_idx  
 * FIXME every page's descriptor shall be inited, not yet.
 */
void init_free_area(int zone_id, int start_idx){
	zone_t *zone = memzones + zone_id;
	free_area_t *free_area = zone->free_area;
	struct page *zone_map = zone->zone_mem_map;
	for(int i = 0; i <= MAX_ORDER; i++){
		INIT_LIST_HEAD(&free_area[i].free_list); 
		free_area[i].nr_free = 0;
	}

	int linked = start_idx;		/**how many pages already linked into freelist*/

	//zone->frees =0;
	while(linked < zone->spanned_pages){
	 	//暂时略过加速代码
		//zone_map[linked].private = 8;
		//free_pages(zone_map + linked, 8);
		free_pages(zone_map + linked, 0);
		linked++;
		//linked += 1 << 8;	/* 按M来初始化 */
	}
}

//buddy followee 设为-order
void set_buddy_range(struct page *page, int order){
	page->private = order;
	int pgnum = 1 << order;
	page->freecnt++;
	for(int i = 1; i < pgnum; i++){
		//这里变成-1就可以 表示slave
		page[i].private = -order;
		page->freecnt++;
	}
}


//private设为32表示已被分配
void clear_buddy_range(struct page*page, int order){
	int pgnum = 1 << order;
	for(int i = 0; i < pgnum; i++){
		page[i].private = PAGE_PRIVATE_ALLOCED;	
		page[i].refcnt= 1;
		page[i].mapcnt = 0;
		page[i].is_shm = 0;
		page[i].alloccnt++;
		page[i].dtm=0;
	}
}

/**
 * @zone	this argument is not needed, it can be referred using page->zid.
 */
void __free_pages_bulk(struct page *page, zone_t *zone, int order){
	free_area_t * free_area = zone->free_area;
	struct page *orphan = page;
	struct page *assume_head = 0;	/**the assume head of the new double size
									  block*/
	struct page *phy_neighbor = 0;
	int curr_order=order;
	//对于强制回收页不合并
	//if(!page->backup_refcnt)
	for(; curr_order < MAX_ORDER; curr_order++){
		int block_pgs = 1<<curr_order;
		/*locate the the block-header-page bordered on, which is the suspicious buddy */
		if(page_idx(orphan) / block_pgs % 2 == 0){
			phy_neighbor = orphan + block_pgs;
			assume_head = orphan;	
		}
		else{
			phy_neighbor = orphan - block_pgs;
			assume_head = phy_neighbor;
		}

		if(phy_neighbor < zone->zone_mem_map || \
			phy_neighbor >= zone->zone_mem_map + zone->spanned_pages){
			break;
		} 

		//强制回收页不参与合并
		//if(phy_neighbor->backup_refcnt != 0) break;
		if(!is_buddy_head(phy_neighbor, curr_order)){
			//cprintf(" ?%x ", curr_order);
			if(debug_demo_free) cprintf("-");
		       	break;
		}
		else {
			if(debug_demo_free) cprintf("!");
			//cprintf(" >%x ", curr_order);
		}

		/**pick up the buddy page from free_list*/
		list_del(&phy_neighbor->lru); 
		free_area[curr_order].nr_free--;
		/**grow up by double, search buddy again*/
		orphan = assume_head;		
	}
	/**insert orphan to free_list*/
	INIT_LIST_HEAD(&orphan->lru);
	list_add(&orphan->lru, &free_area[curr_order].free_list);
	set_buddy_range(orphan, curr_order);
	free_area[curr_order].nr_free++;
	//info_zone(memzones + 1);
/*	oprintf("free a block");*/
}


int is_buddy_head(struct page *page, int order){
	//在buddy系统内且是buddy头
	if(page->refcnt!= 0){
		if(page->private != PAGE_PRIVATE_ALLOCED)
			panic("page->private shall be 32");
	       	return 0;	//已经分配出去
	}
	if(page->private != order){
		cassert(page->private != 32);
	      	return 0;//在buddy系统内 但无法合并
	}
	return 1;
}

struct page *__rmquene(zone_t *zone , int order){
	//TODO 关中断
	free_area_t *free_area = zone->free_area;
	int i = order;
	while(free_area[i].nr_free == 0){
		i++;
		//if(i == MAX_ORDER + 1) panic("page frame reclaming required");
		if(i == MAX_ORDER + 1) return (page_t*)0;
	}
	while(i > order){
		cleave(zone->free_area, i);
		i--;
	}
	if(free_area[i].nr_free <= 0){
		panic("bad nr_free");
	}
	if(debug_demo_alloc) cprintf("!");
	//order匹配了，摘链
	struct list_head *lru = free_area[i].free_list.next;
	list_del_init(lru);		free_area[i].nr_free--;

	struct page *it =  (page_t *)((unsigned)lru - MEMBER_OFFSET(page_t, lru));
	cassert(it > mem_map);
	clear_buddy_range(it, order);	

	//TODO 开中断
	return it;
}


/**split a block into two half
 */
void cleave(free_area_t *free_area, int order){
	cassert(order >= 1);
	cassert(free_area[order].nr_free > 0);
	struct list_head *free_list = &free_area[order].free_list;		
	/**pick up the first linked page_t, and split the block it indicates*/	
	struct list_head *lru = free_list->next;
	list_del_init(lru);	
	free_area[order].nr_free--;

	page_t *mother = (page_t *)((unsigned)lru - MEMBER_OFFSET(page_t, lru));
	cassert(mother->private == order);
	page_t *child1 = mother;
	child1->private--;
	page_t *child2 = child1 + (1<<child1->private);

	child2->private = child1->private;
	INIT_LIST_HEAD(&child2->lru);

	list_add(&child1->lru, &free_area[order - 1].free_list);
	list_add(&child2->lru, &free_area[order - 1].free_list);
	set_buddy_range(child1, order-1);
	set_buddy_range(child2, order-1);

	free_area[order - 1].nr_free += 2;

	if(debug_demo_alloc) cprintf("%%");
}

#if 0
//when a page inside buddy but needs to be swapped in
void buddy_remove_page(struct page * pg){
	//TODO acquire lock
	//cassert(pg->backup_refcnt != 0 && pg->private == 0);
	cassert(pg->private == 0);
	cassert(pg->refcnt == 0);
	cassert(pg->zone_id == 1);
	if(global_use_clock){
	       	acquire(&page_big_lock);
		guard_buddy(pg, 0);
	}
	list_del_init(&(pg->lru)); 
	int zid = pg->zone_id;
	cassert(zid >=0 && zid <=1);
	memzones[zid].frees--;
	memzones[zid].free_area[0].nr_free--;
	pg->private = 32;
	pg->refcnt = pg->backup_refcnt;
	pg->backup_refcnt = 0;
	if(global_use_clock) release(&page_big_lock);
}
#endif

//TODO here we may have bug...	
void free_pages(page_t *page, int order){
	//TODO 关中断

	cassert(pa_in_buddy((void*)(page2pa(page))));
	if(global_use_clock){
	       	acquire(&page_big_lock);
		guard_buddy(0, page);
	}
	zone_t *zone = memzones + page->zone_id;
	//TODO 这里增加过早了，应该真正free的时候
	page->refcnt--;
	//page_debug_info(page);
	if(page->refcnt != 0) {
		page_debug_info(page);
		panic("page->refcnt must be 0");
	}
	if(page->mapcnt != 0){
		page_debug_info(page);
	       	panic("page->mapcnt must be 0");
	}
	//TODO
	if(page->refcnt <= 0){
		__free_pages_bulk(page, zone, order); 
		zone->frees += (1UL<<order);
	}
	if(global_use_clock) release(&page_big_lock);
	//TODO 开中断
}

//申请2^order个连续物理页 返回首页的描述子
struct page *alloc_pages(int order, u32 flags){
	struct page *page;
	int i;
	bool is_alloc2 = flags&ALLOC_FLAG_2;


	guard_buddy(0,0);
	for(i = 0; i < 2; i++){
		if(global_use_clock) acquire(&page_big_lock);	
		page = 0;
		int zid = is_alloc2 ? 1 : 0;
		page = (void *)__rmquene(memzones + zid, order);
		//if(!page) page = (void *)__rmquene(memzones + 1, order);

		if(global_use_clock) release(&page_big_lock);
		if(page) break;
		//cassert(is_alloc2);

		if(i == 0){
			//info_buddy_zone(0);
			//info_buddy_zone(1);
			//panic("!!!");
			if(__enable_os_swap) do_swap_out();
			else break;
		}
		else break;	//这个break没必要
	}
	
	if(page == 0){
		cprintf("\nwarning: alloc_pages() returns 0 !!!!!!!!!!\n");
		info_buddy_zone(0);
		info_buddy_zone(1);
		panic("memory used out\n");
	}

	else if(is_alloc2){
		//分配前恢复特殊页的refcnt. page swap相关
		//if(i == 2 && page->backup_refcnt){
#if 0
		if( page->backup_refcnt){
			//static int outcnt=0;
			page->refcnt = page->backup_refcnt;			
			page->backup_refcnt = 0;
			//cprintf(" %d ", outcnt++);
		}
#endif
		//更新统计数
		int zid = page->zone_id;
		cassert(zid >= 0 && zid <=1);
		memzones[zid].frees -= (1UL<<order);
	}	
	cassert(page->magic == 1234);
	//if(global_use_clock) release(&page_big_lock);
	cassert(page->mapcnt == 0);
	cassert(page->refcnt == 1);
	cassert(page->dtm == 0);
	cassert(page->is_shm == 0);

	return page;
}

//申请2^order个连续物理页，返回分配首页的虚拟地址
void * __alloc_pages(int order, u32 flags){
	unsigned ppg = page_idx(alloc_pages(order, flags));
	//cprintf("page idx:%x  }}\n", ppg);
	//panic("in __alloc_pages");
	return (void *)KV(ppg<<12);
}

//申请1个物理页,返回首页的描述子
struct page *alloc_page(u32 flags)
{
	return alloc_pages(0, flags);
}

//申请1个物理页，返回首页的虚拟地址
void * __alloc_page(u32 flags)
{
	return __alloc_pages( 0, flags);
}

//释放物理页 order指定原先申请时的order
//@frame_addr 物理页的虚拟地址
void __free_pages(void* frame_addr, int order){
	unsigned ppg = __pa(frame_addr) >> 12;	
	free_pages(mem_map + ppg, order);
}

//释放一个物理页
//@frame_addr 物理页的虚拟地址
void __free_page(void * frame_addr){
	__free_pages(frame_addr, 0);
}

//释放一个物理页
//@page 物理页的描述子
void free_page(struct page * page){
	free_pages(page, 0);
}


#if 0
作废代码 不再提供此缺口
//强制回收页面 由swap机制调用
void free_page_force(struct page *page){
	//cprintf("freepage force run\n");
	cassert(page->zone_id == 1);
	page->backup_refcnt = page->refcnt;
	page->refcnt = 1;
	free_page(page);
}


void __free_page_force(char * vaddr){
	free_page_force(va2page(vaddr));
}

#endif



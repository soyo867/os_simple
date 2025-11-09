#include "qq3_swap.h"
#include "param.h"
#include"sleeplock.h"
#include"fs.h"
#include"buf.h"
#include"qq3_mm.h"
#include"proc.h"
#include"qq3_vm.h"
#include"qq3_ramdisk.h"


#define __RAMDISK 1

static bool __enable_guard = 0;
static bool __enable_debug = 0;



//1 开启屏幕打印演示字符 <表示划入 >表示换出
//2 关闭演示
static int debug_demo = 0;

//支持系统调用swap
//@param  传入0关闭换页 1开启 传入-1查询返回当前开关状态
int __osswap(int param){
	if(param == 0) __enable_os_swap = 0;
	else if(param == 1) __enable_os_swap = 1;
	else if(param == -1) return __enable_os_swap;
	else return -1;
	return 0;
}

static struct spinlock swap_big_lock;
pte_t *page_swap_get_pte(struct page_swap *pgswp);
void free_page_swap_slot(int i);

static int total_vrfdel_cnt;	//verify delete count
static int total_create_cnt;
//for gdb script
static void disk_data_error(page_swap_t *swp, u32*sample){
	cprintf("{E:%x, R:%x}", swp->pgsample, *sample);
	//cprintf("disk data error\n");
}
static void debug_info_cnt(){
	cprintf("created:%d, verify deleted:%d\n", total_create_cnt, total_vrfdel_cnt);
}

//是否在buddy组织中 false表示已分配
#if 0
static bool page_inside_buddy(struct page *page){
	return page->private != PAGE_PRIVATE_ALLOCED;
}
#endif

//TODO 确认一个page swap结构体是否还有效 进程已退出 exec改映射等
//如果失效则删除并返回false 反则返回成功。
static pte_t * page_swap_verify(struct page_swap *pgswp){
	pte_t *pte = 0;
	//cassert(pgswp->vaddr != (void *)0x658000);
	if(pgswp->pgdir != pgswp->proc->pgdir && !pgswp->in_exec){
		//cassert(pgswp->vaddr != (void*)0x658000);
		int i = get_page_swap_idx(pgswp);	
		free_page_swap_slot(i);		
		total_vrfdel_cnt++;
		//cprintf(">>>>page swap verify delete caller:%d\n", pgswp->mapfunc);
		return 0;		
	}
	pte = page_swap_get_pte(pgswp);
	return pte;
}

/////////////////////非活跃页面数组//////////////////
//存储每次do_swap_out扫描出的8个最冷(不活跃)页面
#define NUM_MOST_COLD 8
struct page_swap * cold_swaps[NUM_MOST_COLD];
void cold_swaps_clear(){
	for(int i = 0; i < NUM_MOST_COLD; i++){
		cold_swaps[i] = 0;
	}
}

//比较testswp是否更冷(hot字段) 如果是则替换存入
int cold_swaps_put(struct page_swap *testswp, int testhot){
	int maxhot = -0x0fffffff;
	int maxi = -1;
	//cprintf("put from slot %d, hot:%d", get_page_swap_idx(testswp), testhot);
	struct page *pg ;
	for(int i = 0; i< NUM_MOST_COLD; i++){
		struct page_swap *pgswp = cold_swaps[i];
		if(pgswp == 0 || !page_swap_verify(pgswp)){
			cold_swaps[i] = testswp;
			//cprintf("%%%%%%%%%%%%%%%%%%%%%\n");
			return 1;
		}
		pg = va2page(pgswp->pgaddr);
		if(pg->hot > maxhot){
			maxhot = pg->hot;
			maxi = i;
		}
	}
	cassert(maxi != -1);
	if(maxi == -1){
		cprintf("%x", pg);
		panic("maxi != -1");
	}
	struct page *testpg = va2page(testswp->pgaddr);
	if(testpg->hot != testhot)
		cassert(testpg->hot == testhot);
	if(testpg->hot < maxhot){	
		cold_swaps[maxi] = testswp;
		return 1;
	}
	return 0;
}
///////////////////////END//////////////

//调用前要确保该pgswp有效
//已经换出则不能再使用了
int pgswp_is_out(struct page_swap *pgswp){
	//if(!page_swap_verify(pgswp)) return 0;
	pte_t *pte = page_swap_get_pte(pgswp);
	if(pgswp->swapped_out){
		if((*pte &PTE_P)){
			cprintf("error: %x:%x ",pte, *pte);
			panic("bad pte");
		}
		return 1;
	}
	else{
		cassert(*pte & PTE_P);
	}
	return 0;
	//return !(*pte & PTE_P);
}

static bool pgswp_is_mapping(page_swap_t *pgswp){
		pte_t *pte = page_swap_verify(pgswp);
		if(!pte) return 0;
		if(pgswp->swapped_out) return 0;
		cassert(*pte & PTE_P);
		return 1;
}

//用于调试
//不能出现两个映射同时指向一个物理页 即任意两个未swapped_out的跟踪项不能指向
//同一个物理页
static void guard_swap_dmap(page_swap_t *putswp){
	if(!pgswp_is_mapping(putswp)) return;
	void *pgaddr_put = putswp->pgaddr;
	for(int i = 0; i < NUM_SWAP_PAGE; i++){
		if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
			continue;
		}
		struct page_swap *tmpswp = get_page_swap_safe(i);
		if(tmpswp == putswp) continue;
		if(!pgswp_is_mapping(tmpswp)) continue;
		if(tmpswp->pgaddr == pgaddr_put){
			panic("dual map");	
		}
	}
}


//low level read disk page at @pgoff to @rbuf
void read_swap_page(int pgoff, char *rbuf){
#ifndef __RAMDISK
	int bnr = SWAP_AREA_BOFF + OFF_PG2B(pgoff);
	char *p = rbuf;
	for(int i = 0; i < B_PER_PG; i++){
		struct buf *bbuf = bread(ROOTDEV, bnr + i);
		memmove(p, bbuf->data, BSIZE);
		brelse(bbuf);
		p += BSIZE;
	}
#else
	return ramdisk_read_page(pgoff, rbuf);
#endif
}


//low level write data in @wbuf to disk page at @pgoff
void write_swap_page(int pgoff, char *wbuf){
#ifndef __RAMDISK
	int bnr = SWAP_AREA_BOFF + OFF_PG2B(pgoff);
	char *p = wbuf;
	for(int i = 0; i < B_PER_PG; i++){
		//bget未导出?
		struct buf *bbuf = bread(ROOTDEV, bnr + i);
		memmove(bbuf->data, p, BSIZE);
		bwrite(bbuf);
		brelse(bbuf);
		p += BSIZE;
	}
#else
	ramdisk_write_page(pgoff, wbuf);
#endif
}


int test_rw_disk(void){
	char wchar = 0xcc;
	//int blknr = 100;
	int blknr = SWAP_AREA_BOFF + OFF_PG2B(0);
	cprintf("rw blknr at %x\n", blknr);
	struct buf * buf = bread(ROOTDEV, blknr);
	//bread(ROOTDEV, 1024*1024);

	for(int i = 0; i < 100; i++ ){
	       	cprintf("%x", ((char*)(buf->data))[i]);
		buf->data[i]=wchar;
	}
	cprintf("\n>>>>>>>>>>>>\n");
	bwrite(buf);
	brelse(buf);


	struct buf * buf2 = bread(ROOTDEV, blknr);
	for(int i = 0; i < 100; i++ ){
	       	cprintf("%x", ((unsigned char*)(buf2->data))[i]);
	}
	brelse(buf);

	panic("\ntest bread\n");
	//return 0;
}


void page_swap_write(int pgswp_idx){
	struct page_swap *pgswp = get_page_swap_safe(pgswp_idx);
	char * pgaddr = pgswp->pgaddr;
	write_swap_page(pgswp_idx, pgaddr);
}

void page_swap_read(int pgswp_idx, char *pgaddr){
	//struct page_swap *pgswp = get_page_swap_safe(pgswp_idx);
	//char * pgaddr = pgswp->pgaddr;
	read_swap_page(pgswp_idx, pgaddr);
}


static page_swap_t * clear_page_swap_slot(int i){
	struct page_swap *pgswp = get_page_swap(i);
	STRU_CLEAR(pgswp);
	pgswp->in_use = 0;
	pgswp->swapped_out = 0;
	pgswp->pgaddr = 0;
	pgswp->vaddr = 0;
	pgswp->magic = 2345;
	pgswp->proc = 0;
	pgswp->in_exec = 0;
	pgswp->pgsample = 0x12345678;
	return pgswp;
}

int alloc_page_swap_slot(){
	//scan bitmap for bit zero and return offset
	int bit0off = bitarr_scan_set(&page_swap_bitmap);
	//cprintf("(%d)", bit0off);
	if(bit0off != -1){
		page_swap_t *pgswp = clear_page_swap_slot(bit0off);
		pgswp->in_use = 1;
	}
	return bit0off;
}

page_swap_t *alloc_page_swap(){
	return get_page_swap(alloc_page_swap_slot());
}


#if 0
void page_swap_exit(struct page_swap *pgswp){
	//递减页引用
	struct page *pg = va2page(pgswp->pgaddr);
	if(page_inside_buddy(pg)){
		//是强制回收页，直接递减引用
		if(pg->backup_refcnt <= 0){
			//cprintf("\nmemeory leak\n!");
			return;
		}
		pg->backup_refcnt--;
		//转为普通空闲页
		if(pg->backup_refcnt == 1){
			pg->backup_refcnt = 0;	
		}
	}
	else{
		cassert(pg->backup_refcnt == 0);
		dec_page_ref(pg);
		try_free_page(pg);
	}
}
#endif

void free_page_swap_slot(int i){
	struct page_swap *pgswp = get_page_swap(i);
	if(!pgswp->in_use){
		cassert(pgswp->in_use);
	}
#if 0
	交换项过期则直接回首，页的解映射工作不在这里做
	page_swap_exit(pgswp);	
#endif
	clear_page_swap_slot(i);
	bitarr_clear(&page_swap_bitmap, i);
}


pte_t *page_swap_get_pte(struct page_swap *pgswp){
	pte_t *pte = 0;
	if(pgswp->in_exec){
	 	pte = walkpgdir(pgswp->pgdir, pgswp->vaddr, 0);
		cassert(pgswp->pgdir != pgswp->proc->pgdir);
	}
	else{
	 	pte = walkpgdir(pgswp->proc->pgdir, pgswp->vaddr, 0);
	}
	//cassert(pte && *pte);
	return pte;
}

int page_swap_out(int pgswp_idx){
	page_swap_t *pgswp = get_page_swap_safe(pgswp_idx);
	cassert(!pgswp->swapped_out);

	pte_t *pte = page_swap_verify(pgswp);
	if(!pte) return 0;

	pgswp->pgsample = *((u32*)pgswp->pgaddr);
	page_swap_write(pgswp_idx);
	//pgswp->pgsample = *((u32*)pgswp->pgaddr) = 0xabcdabcd;
	//cprintf("#%x#", pgswp->pgsample);

	if(debug_demo) cprintf("!%x#%x>", pgswp->vaddr, pgswp_idx);
	//cprintf(">");
	int flags = PTE_FLAGS(*pte);
	int high20 = (pgswp_idx<<PAGE_SHIFT);
	flags &= (~PTE_P);
	*pte = flags | high20;
	pgswp->swapped_out = 1;

	struct page *pg = va2page(pgswp->pgaddr);
	//free_page_force(pg);
	dec_page_map(pg);
	//不一定释放的掉 这个由上层先识别和处理
	free_page(pg);
	pgswp->pgaddr = 0;	//没有物理页了
	//info_buddy_zone(0);	
	//info_buddy_zone(1);	
	if(__enable_guard) guard_swap_dmap(pgswp);
	return 0;
}


//给定一个pgswp项，把它指示的磁盘块读入一个新物理页
//然后把新物理页的地址填入它指示的pte
int page_swap_in(int pgswp_idx){
	page_swap_t *_pgswp = get_page_swap_safe(pgswp_idx);
	pte_t *pte = page_swap_verify(_pgswp);
	if(!pte) return 0;
		
#if 0
	作废代码 换入总是换入到新分配来的空白物理页
	void *_pgaddr = _pgswp->pgaddr;
	struct page *_pg = va2page(_pgaddr);
	//in use, swap out current mapping
	if(_pg->refcnt > 0){
		// 查找正在使用这个页的映射，换出
		int outidx = -1;
		for(int i = 0; i < NUM_SWAP_PAGE; i++){
			if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
				continue;
			}
			struct page_swap *curswp = get_page_swap_safe(i) ;
			if(curswp->swapped_out) continue;
			pte_t *pte = page_swap_verify(curswp);
			if(curswp->pgaddr == _pgaddr){
				cassert(pte);
 				if(!(*pte&PTE_P)) continue;
				cassert(outidx == -1);
				outidx = i;	
			}
		}
		//cassert(outidx != -1);
		if(outidx != -1) page_swap_out(outidx);
					
	}

	//in buddy now, remove from buddy
	if(_pg->refcnt == 0){
		cassert(_pg->private == 0 );
		buddy_remove_page(_pg);
	}
	else{
		panic("bad refcnt");
	}
#endif
	//if(!pte) return 0;
	void *pgaddr = (void*)kalloc2();
	cassert(pgaddr != 0);
	page_swap_read(pgswp_idx, pgaddr);
	_pgswp->pgaddr = pgaddr;		//记录
	//*(int*)(_pgswp->pgaddr) = (int)_pgswp->vaddr;
	//memset(_pgswp->pgaddr, 0xee, PAGE_SIZE);
	if(_pgswp->pgsample != 0x12345678){
		u32 *sample = (u32*)(_pgswp->pgaddr);
		if(*sample != _pgswp->pgsample){
			disk_data_error(_pgswp, sample);	
		}
		//cprintf("{%x}", _pgswp->pgsample);
	}
	int perm = PTE_FLAGS(*pte);
	*pte = __pa(_pgswp->pgaddr) | perm | PTE_P;	//建立映射并擦除换出硬标记
	_pgswp->swapped_out = 0;		//擦除换出软标记
	inc_page_map(va2page(pgaddr));		//增加引用计数
	//cprintf("<<<<<<<<<<<<<<swap in %x", *pte);
	//if(debug_demo)cprintf("<(%x:%x)", pte, *pte);
	if(__enable_guard) guard_swap_dmap(_pgswp);
	if(debug_demo)cprintf("<%x#%x!", _pgswp->vaddr, pgswp_idx );
	return 1;
}

//页换入主入口
//存在更简易的模型，pte直接存储磁盘块的index，但是这里我们用了一个中间表，记录了proc,vaddr和index的对应关系
//所以要先遍历交换项表，找到对应的表项，才能知道index
int do_swap_in(struct proc *proc, void *vaddr, pde_t *pgdir){
	cassert(proc->pgdir == pgdir);
	 pte_t *pte = walkpgdir(pgdir, vaddr, 0);
	 int _pgswp_idx= (*pte)>>PAGE_SHIFT;

	for(int i = 0; i < NUM_SWAP_PAGE; i++){
		if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
			continue;
		}
		struct page_swap *pgswp = get_page_swap_safe(i);
		if(pgswp->proc == proc ){
			if( pgswp->vaddr == vaddr && pgswp->pgdir == pgdir){
				
				cassert(_pgswp_idx == i);
				return page_swap_in(i);
			}
		}
	}
	return 0;
}

//关闭跟踪表里交换项的exec标志 exec()里弃用的pgdir不再受保护，相关交换项将被作废
void page_swap_unexec(struct proc *proc){
	for(int i = 0; i < NUM_SWAP_PAGE; i++){
		if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
			continue;
		}
		struct page_swap *pgswp = get_page_swap_safe(i) ;
		if(pgswp->proc == proc){
			if(pgswp->in_exec){
				//cprintf("-------------------undo in_exec\n");
			       	pgswp->in_exec = 0;
			}
		}
	}
}

//实现简单的页面活跃度评估算法
//每次扫描uvm空间的pte，发现access位被设置，hot字段加1 否则减1
//得到最不活跃的8个页面，释放
void page_swap_scan(){
	//计数信息用于调试
	int putcnt=0;
	int opcnt=0;
	int getcnt=0;
	int vrfcnt=0;
	//调试 统计建立页映射的各个caller数量
	#define MAP_FUNC_MAX 16
	int callercnts[MAP_FUNC_MAX]={0,0,0,0};
	cold_swaps_clear();
	//扫描整个交换项数组
	for(int i = 0; i < NUM_SWAP_PAGE; i++){
		if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
			continue;
		}
		getcnt++;
		struct page_swap *pgswp = get_page_swap_safe(i) ;
		int mapfn = (int)(pgswp->mapfunc);
		cassert(mapfn>=0 && mapfn<MAP_FUNC_MAX);
		callercnts[mapfn] ++;

		//如果映射记录已经失效
		pte_t *pte = page_swap_verify(pgswp);
		if(!pte) continue;
		if(va2page(pgswp->pgaddr) != pte2page(*pte)){
			//cprintf("%x", pte);
			//panic("not right");
		}
		vrfcnt++;
		if(pgswp_is_out(pgswp)) continue;	//页已经换出了
		if(!page_swap_allow(pte, pgswp->pgaddr)) continue;


		int accessed = *pte & PTE_A;
		cassert(*pte & PTE_P);	//即将获取page,再次确认PTE_P位
		struct page *pg = pte2page(*pte);
		if(!accessed) pg->hot--;
		if(va2page(pgswp->pgaddr) != pte2page(*pte)){
			cprintf("INCONSIST pgaddr pte pte_va:%x %x %x\n", pgswp->pgaddr, *pte, page2va(pte2page(*pte)));
			panic("not right");
		}
		putcnt += cold_swaps_put(pgswp, pg->hot);
		opcnt++;
	}
	//cprintf(")))))))))))))))))))))))FINISH SCAN, %d/%d/%d/%d put/op/vrf/get\n", putcnt, opcnt, vrfcnt, getcnt);
	//cprintf("count of map caller-0/1/2/3: %d/%d/%d/%d\n", callercnts[0], callercnts[1], callercnts[2], callercnts[3]);
	if(__enable_debug) debug_info_cnt();
	if(__enable_debug) bitarr_info(&page_swap_bitmap);
}

void pte_check(pte_t *pte){
	cassert(*pte != 0);			
}

//判断pte表项是否需要被忽略 
//一些映射不允许参与交换，例如指向非buddy区的页映射
bool page_swap_allow(pte_t *pte, void *pgaddr){
	//if(!(*pte & PTE_W)) return 0;
	//if(!(*pte & PTE_P)) return 0;
	pte_check(pte);
	cassert(*pte & PTE_P);
	if(*pte & PTE_NOSWAP){
		//cprintf("swap-create: skip pte  by noswap policy\n");
		return 0;
	}
	//pte的映射目标和提供的pgaddr都要在buddy管理区内
	if(!pa_in_buddy((void*)pte2pa(*pte))) return 0;
	if(!pa_in_buddy((void*)__pa(pgaddr))) return 0;

	//struct page *pg = pte2page(*pte);
	//exec创建页映射时会触发该条件 暂不过滤
	//if(pg->refcnt < 2) return 0;

	return 1;
}



//创建映射跟踪表
void page_swap_create(struct proc *proc, void *vaddr, void *pgaddr, pde_t *pgdir, char mapfunc){
	//cprintf("$");
	if((((unsigned)vaddr) >> PAGE_SHIFT ) == 0) return;
	page_swap_t *pgswp = alloc_page_swap();
	if(pgswp){
		pgswp->proc = proc;
		pgswp->vaddr = vaddr;
		pgswp->pgaddr = pgaddr;
		pgswp->pgdir = pgdir;
		pgswp->mapfunc = mapfunc;
		//TODO 识别是exec调用
		if(proc->pgdir != pgdir){
			if(mapfunc == MAP_CALLER_ALLOCUVM){
				//cprintf("page_swap_create() good caller %d\n", mapfunc);
				pgswp->in_exec = 1;
			}
			else{
				//cprintf("page_swap_create() bad caller %d\n", mapfunc);
			}
		}
		else{
			pgswp->in_exec = 0;
		}
		total_create_cnt ++;
	}
}


//执行页面换出
int do_swap_out(){
	page_swap_scan();	
	for(int i = 0; i< NUM_MOST_COLD; i++){
		page_swap_t *pgswp = cold_swaps[i];
		if(!pgswp){
			//panic("warning, no memory page can be swapped out!");
			continue;
		}
		int pgswp_idx = get_page_swap_idx(pgswp);
		page_swap_out(pgswp_idx);
		//cprintf("out %x %x %x\n", pgswp->proc, pgswp->vaddr, pgswp->pgdir);
	}
	return 0;
}

#if 0
//用户进程在解除映射时调用 以清除相应的page swap数据
void page_swap_release(struct proc *proc, void *begin_va, void *end_va){
	for(int i = 0; i < NUM_SWAP_PAGE; i++){
		if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
			continue;
		}
		struct page_swap *pgswp = get_page_swap_safe(i);
		if(pgswp->proc != proc) continue;
		//TODO check bug on equal =
		if(pgswp->vaddr >= begin_va && pgswp->vaddr <= end_va){
			cprintf("release addr:%x\n", pgswp->vaddr);
			panic("hello");
			free_page_swap_slot(i);
		}
	}
}
#endif

//进程退出时删除所有页映射跟踪项
//@pgdir 用于二次确认
//这个函数用于清空残存的映射记录(有些意外的映射在unmappages时没解除，原因未知) 后期逐渐取消
#if 0
void page_swap_deletes(struct proc *proc, pde_t *pgdir){
	if(global_use_clock) acquire(&page_big_lock);
	for(int i = 0; i < NUM_SWAP_PAGE; i++){
		if(bitarr_get(&page_swap_bitmap, i) == 0){	//empty slot
			continue;
		}
		struct page_swap *pgswp = get_page_swap_safe(i) ;
		if(pgswp->proc != proc) continue;
		if(pgswp->pgdir != pgdir) continue;
		free_page_swap_slot(i);
	}
	if(global_use_clock) release(&page_big_lock);
}

//kfree换出页
//@proc @pgdir用于二次核对
//根据pte存储的index找到pgswp找到page结构体递减页引用并尝试回收
//释放映射记录槽
void kfree_swapped(pte_t *pte, pde_t *pgdir){
	cassert(!(*pte & PTE_P));
	cassert(!(*pte & PTE_NOSWAP));
	if(global_use_clock){
		acquire(&swap_big_lock);
		acquire(&page_big_lock);
	}

	u32 pgswp_idx = (*pte)>>PAGE_SHIFT;
	page_swap_t *pgswp = get_page_swap_safe(pgswp_idx);
	cassert( pgswp->pgdir == pgdir);
		
	struct page *pg = va2page(pgswp->pgaddr);
	if(page_inside_buddy(pg)){
		//是强制回收页，直接递减引用
		cassert(pg->backup_refcnt > 0);
		pg->backup_refcnt--;
		//转为普通空闲页
		if(pg->backup_refcnt == 1){
			pg->backup_refcnt = 0;	
		}
	}
	else{
		cassert(pg->backup_refcnt == 0);
		dec_page_ref(pg);
		try_free_page(pg);
	}

	free_page_swap_slot(pgswp_idx);

	if(global_use_clock){
		release(&swap_big_lock);
		release(&page_big_lock);
	}
}
#endif


void qq3_swap_init(){
	if(__enable_guard_global != -1) __enable_guard = __enable_guard_global;
	__enable_os_swap = 0;
	initlock(&swap_big_lock, "swap_big_lock");

	int pgnum = NUM_SWAP_PAGE;
	bitarr_init(&page_swap_bitmap, pgnum);
	cold_swaps_clear();

	int alloc_size = sizeof(struct page_swap) * pgnum;
	int alloc_order = page_alloc_order(alloc_size);
	//buddy系统比较稳定了 放在2区
	page_swap_arr = __alloc_pages(alloc_order, ALLOC_FLAG_2);
	for(int i = 0; i < pgnum; i++){
		clear_page_swap_slot(i);
	}

	//初始化调试信息
	total_vrfdel_cnt=0;
	total_create_cnt=0;
}


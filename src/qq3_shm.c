#include"qq3_shm.h"
#include"qq3_page.h"
#include"mmu.h"
#include"param.h"
#include"proc.h"
#include"errno.h"

static shm_t shmtbl[LEN_SHM_TBL];


//清零shm结构体
static void clear_shm_struct(shm_t *shm){
	shm->key[0] = 0;
	shm->buf = 0;
	shm->len = 0;
	for(int i = 0; i < MAX_SHM_USER; i++){
		shm->users[i].proc = 0;
		shm->users[i].va = 0;
	}
}

void qq3_shm_init(){
	initlock(&shm_big_lock, "shm_big_lock");
	for(int i = 0; i < LEN_SHM_TBL; i++){
		clear_shm_struct(shmtbl+i);
	}
}

static void debug_info_shm(){
	cprintf(">>>>>>>>>>SHM INFO BEGIN>>>>>>>>>>>>\n");
	for(int i = 0; i < LEN_SHM_TBL; i++){
		shm_t *shm = shmtbl +i;
		cprintf("[%d] ", i);
		if(shm->key[0] == 0){
			cprintf("empty\n");
			continue;
		}
		cprintf("%s 0x%x 0x%x\n", shm->key, shm->buf, shm->len);
	}
	cprintf("<<<<<<<<<<SHM INFO END<<<<<<<<<<<<<\n");
}

//检查当前进程是否是某个shm的用户
//是则返回shm_user_t索引 不是返回-1
static int shm_user_find(shm_t *shm){
	struct proc * curproc = myproc();
	for(int i = 0; i < MAX_SHM_USER; i++){
		shm_user_t *user = shm->users + i;
		if(user->proc == curproc) return i;
	}
	return -1;
}

//遍历shm结构体内的user数组，找到第一个空闲项返回
//失败返回-1
static int shm_user_alloc(shm_t *shm){
	//struct proc * curproc = myproc();
	for(int i = 0; i < MAX_SHM_USER; i++){
		shm_user_t *user = shm->users + i;
		if(user->proc == 0) return i;
	}
	return -1;
}

//根据key返回相应shm的偏移，找不到返回-1
static int shmfind(char *key){
	shm_t * cur = 0;
	for(int i = 0; i < LEN_SHM_TBL; i++){
		cur = shmtbl + i;
		if(strncmp(cur->key, key, LEN_SHM_KEY) == 0) return i;
	}	
	return -1;
}

//创建一个共享内存区
//成功返回0 失败返回-错误码
//新建的内存区可以直接用key指定
int shmcreate(char * key, int len){
	//调整len对齐到buddy系统的分配粒度
	int order = order_for_size(len);
	len = (1UL<<order) * PGSIZE;

	acquire(&shm_big_lock);
	if(shmfind(key) != -1) {
		release(&shm_big_lock);
		return -EEXIST;	//失败，重复创建
	}

	shm_t * cur = 0;
	int i;
	for(i = 0; i < LEN_SHM_TBL; i++){
		cur = shmtbl + i;
		if(cur->key[0] == 0) break;
	}	
	if( i == LEN_SHM_TBL) {
		release(&shm_big_lock);
		return -ENFILE;	//创建上限
	}

	//分配物理内存
	char *shmbuf = __alloc_pages(order, 0);
	if(shmbuf == 0){
		release(&shm_big_lock);
	       	return -ENOMEM;
	}
	//在page结构体里标记SHM,mappages和unmappage会识别这个标记并小心处理
	for(u32 v = (u32)shmbuf; v < (u32)shmbuf + len; v += PGSIZE){
		struct page *pg = va2page(v);
		pg->is_shm = 1;	
	}

	clear_shm_struct(cur);
	strncpy(cur->key, key, LEN_SHM_KEY);
	cur->buf = shmbuf;
	cur->len = len;

	release(&shm_big_lock);
	return 0;
}

//成功返回1 未找到返回0 其它为错误码
int shmexist(char *key){
	acquire(&shm_big_lock);
	int ret;
	if(shmfind(key) == -1) ret = 0;
	else ret = 1;

	release(&shm_big_lock);
	return ret;
}


//检测start_va开始的len长度的虚存空间是否可用
//返回实际空闲的Len
//注意参数start_va和len必须4K对齐后传入
static int __find_vma(pde_t *pgdir, u32 start_va, int len){
	u32 align_start= PGROUNDDOWN(start_va);
	int align_len = PGROUNDUP(len);
	cassert((u32)start_va % PGSIZE == 0);
	cassert(len %PGSIZE == 0);
	int i;
	for(i = 0; i < align_len; i += PGSIZE){
		u32 va = align_start + i;	
		int diroff = va >> 22;
		pte_t *pde = ((pte_t *)pgdir) + diroff;
		if(!(*pde & PTE_P)) continue;
		pte_t *pgtbl = page2va(pte2page(*pde));
		int tbloff = va << 10 >> 22;
		pte_t *pte = pgtbl + tbloff;
		//TODO 这里要考虑换页，检测是否因为换页而缺P位
		if(!(*pte & PTE_P)) continue;
		break;
	}
	return i;
}

//从虚存0往后找一直到2G(KERNBASE)停止，找到满足len大小的虚存空间
//start_va和len必须4K对齐
//失败返回KERNBASE
static u32 find_vma(pde_t *pgdir, u32 start_va, int len){
	//每次失败，从失败处向前跳过一个page
	for(u32 va = 0; va + len < KERNBASE; va += PGSIZE){
		int rlen = __find_vma(pgdir, va, len);
		if(rlen == len) return va;
		else va += rlen;
	}
	return KERNBASE;	
}

//删除进程Proc相关的绑定，若未指定key，则清除所有的绑定
void _shmdt(struct proc *proc, char *key){
	for(int i = 0; i < LEN_SHM_TBL; i++){
		shm_t *shm = shmtbl + i;
		if(key != 0 && strncmp(key, shm->key, LEN_SHM_KEY) != 0) continue;
		for(int j = 0; j < MAX_SHM_USER; j++){
			shm_user_t *u = shm->users + j;			
			if(u->proc != proc) continue;
			u->proc = 0;
			u->flags = 0;
			u->va = 0;
		}
	}
}

//将一个共享内存区映射到当前进程的徐村空间
//成功返回4K对齐的虚存地址 失败返回1-255之间的错误码
//检测返回值是否是4K倍数区分
u32 shmat(char *key, int flags){
	acquire(&shm_big_lock);
	if(0) debug_info_shm();

	int idx = shmfind(key);
	if(idx == -1){
		release(&shm_big_lock);
		return 3;	//失败，无此key
	}

	shm_t *shm = shmtbl + idx;
	int uidx = shm_user_find(shm) ;
	if(uidx != -1){
		release(&shm_big_lock);
		return 1;	//失败，重复attach
	}
	uidx = shm_user_alloc(shm);
	if(uidx == -1){
		release(&shm_big_lock);
		return 5;	//失败，attach用户数量上限
	}
	shm_user_t *shmuser = shm->users + uidx;

	struct proc * curproc = myproc();
	u32 start_va = find_vma(curproc->pgdir, 0, shm->len); 
	if(start_va == KERNBASE){
		release(&shm_big_lock);
		return 2;	//失败，无可用虚存空间
	}
	//接下来建立映射
	int perms = PTE_U;
	if(flags == 3) perms |= PTE_W;
	//cprintf("mmap perms:%x", perms);
	//cprintf("mappages %x %x %x\n", start_va, shm->len, __pa(shm->buf));
	mappages(curproc->pgdir, (void *)start_va, shm->len, __pa(shm->buf), perms, 0);
	
	//确认成功后再写入shmuser结构体,设置Proc表示被占用
	shmuser->proc = curproc;
	shmuser->va = start_va;
	shmuser->flags = flags;

	//注意共享内存区在进程退出时不会销毁，必须进程主动调用shmdt
	release(&shm_big_lock);
	return shmuser->va;	//失败，无可用虚存空间
}






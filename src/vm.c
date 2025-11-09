#include "param.h"
#include "types.h"
#include "defs.h"
#include "x86.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "elf.h"
#include "qq3_mm.h"
#include "qq3_vm.h"
#include "qq3_swap.h"


extern char data[];  // defined by kernel.ld
pde_t *kpgdir;  // for use in scheduler()

// Set up CPU's kernel segment descriptors.
// Run once on entry on each CPU.
void
seginit(void)
{
  struct cpu *c;

  // Map "logical" addresses to virtual addresses using identity map.
  // Cannot share a CODE descriptor for both kernel and user
  // because it would have to have DPL_USR, but the CPU forbids
  // an interrupt from CPL=0 to DPL=3.
  c = &cpus[cpuid()];
  c->gdt[SEG_KCODE] = SEG(STA_X|STA_R, 0, 0xffffffff, 0);
  c->gdt[SEG_KDATA] = SEG(STA_W, 0, 0xffffffff, 0);
  c->gdt[SEG_UCODE] = SEG(STA_X|STA_R, 0, 0xffffffff, DPL_USER);
  c->gdt[SEG_UDATA] = SEG(STA_W, 0, 0xffffffff, DPL_USER);
  lgdt(c->gdt, sizeof(c->gdt));
}

// Return the address of the PTE in page table pgdir
// that corresponds to virtual address va.  If alloc!=0,
// create any required page table pages.
pte_t *
walkpgdir(pde_t *pgdir, const void *va, int alloc)
{
  pde_t *pde;
  pte_t *pgtab;

  pde = &pgdir[PDX(va)];
  if(*pde & PTE_P){
    pgtab = (pte_t*)P2V(PTE_ADDR(*pde));
  } else {
    if(!alloc || (pgtab = (pte_t*)kalloc()) == 0)
      return 0;
	//set debug information
	struct page *tabpg = va2page(pgtab);	
	tabpg->dtm = 2;	//mark as table
    // Make sure all those PTE_P bits are zero.
    memset(pgtab, 0, PGSIZE);
    // The permissions here are overly generous, but they can
    // be further restricted by the permissions in the page table
    // entries, if necessary.
    *pde = V2P(pgtab) | PTE_P | PTE_W | PTE_U;
  }
  return &pgtab[PTX(va)];
}


// Create PTEs for virtual addresses starting at va that refer to
// physical addresses starting at pa. va and size might not
// be page-aligned.
// 改动:利用perm字段的高位存储更多flags，以支持page share
// 小心!这个函数会被映射一些mm管理范围外的页!转page_t时要小心检查。
//改动: 增加MAP_FLAG_SAFE 旧的xv6代码调用此函数按旧的mappages工作，
//只有检测到MAP_LAG_SAFE时，才启用添加的功能。
//否则会崩溃。
int
mappages(pde_t *pgdir, void *va, uint size, uint pa, unsigned perms, struct proc *for_proc)
{
  unsigned perm = PTE_FLAGS(perms);
  unsigned flags = perms & 0xffff0000; 
  char *a, *last;
  pte_t *pte;
  struct page *pg;

  struct proc *proc = 0;
  if(flags & MAP_FLAG_SAFE){
	  proc = myproc();
	  cassert(proc);
  }
  a = (char*)PGROUNDDOWN((uint)va);
  last = (char*)PGROUNDDOWN(((uint)va) + size - 1);
  for(;;){
    if((pte = walkpgdir(pgdir, a, 1)) == 0)
      return -1;
    if(*pte & PTE_P){
	    //获取pte所在页表对应的page结构体
      cprintf("ERROR pte:value %x:%x\n", pte, *pte);
      panic("remap");
    }
  //映射往buddy物理区，则参与映射计数
  //同时虚存地址要在用户空间
  if(pa_in_buddy((void*)pa) && va < (void*)KERNBASE){
	  pg =  pa2page(pa);
	  if(!pg->is_shm){
		  inc_page_map(pg);
		  pg->dtm = 3;	//mapping
	  }
	  else{
		  //用于shm的物理页不参与引用计数，且dtm标记为4
		  pg->dtm = 4;//shm mapping
	  }
  }
   if(MAP_FLAG_SAFE){
	  //pg =  pa2page(pa);
	  //inc_page_map(pg);
	   if(flags & MAP_FLAG_SHARE){ } 
   }
    *pte = pa | perm | PTE_P;
    if(flags & MAP_FLAG_SAFE){
	  if(__enable_os_swap && page_swap_allow(pte, (void*)__va(pa))){
		char caller = 0;
		if(flags & MAP_FLAG_CALL_COPYUVM) caller = MAP_CALLER_COPYUVM;
		else if(flags & MAP_FLAG_CALL_ALLOCUVM){
		       	caller = MAP_CALLER_ALLOCUVM;
			//cprintf("3333333333333333333333333333333333333333333\n");
		}
		else caller = MAP_CALLER_UNKNOWN;

	 	page_swap_create(for_proc ? for_proc : proc, (void*)a, (void*)__va(pa), pgdir,caller); 
		if(!pa_in_buddy((void*)pa)){
			cprintf("<<%x>>!!", *pte);
			panic("bad pte");
		}
	  }
	  else{
	  }
    }
    if(a == last)
      break;
    a += PGSIZE;
    pa += PGSIZE;
  }
  return 0;
}

// There is one page table per process, plus one that's used when
// a CPU is not running any process (kpgdir). The kernel uses the
// current process's page table during system calls and interrupts;
// page protection bits prevent user code from using the kernel's
// mappings.
//
// setupkvm() and exec() set up every page table like this:
//
//   0..KERNBASE: user memory (text+data+stack+heap), mapped to
//                phys memory allocated by the kernel
//   KERNBASE..KERNBASE+EXTMEM: mapped to 0..EXTMEM (for I/O space)
//   KERNBASE+EXTMEM..data: mapped to EXTMEM..V2P(data)
//                for the kernel's instructions and r/o data
//   data..KERNBASE+PHYSTOP: mapped to V2P(data)..PHYSTOP,
//                                  rw data + free physical memory
//   0xfe000000..0: mapped direct (devices such as ioapic)
//
// The kernel allocates physical memory for its heap and for user memory
// between V2P(end) and the end of physical memory (PHYSTOP)
// (directly addressable from end..P2V(PHYSTOP)).

// This table defines the kernel's mappings, which are present in
// every process's page table.
static struct kmap {
  void *virt;
  uint phys_start;
  uint phys_end;
  int perm;
} kmap[] = {
 { (void*)KERNBASE, 0,             EXTMEM,    PTE_W}, // I/O space
 { (void*)KERNLINK, V2P(KERNLINK), V2P(data), 0},     // kern text+rodata
 { (void*)data,     V2P(data),     PHYSTOP,   PTE_W}, // kern data+memory
 { (void*)DEVSPACE, DEVSPACE,      0,         PTE_W}, // more devices
};

// Set up kernel part of a page table.
// 注意这里调用mappages保持xv6旧行为，不要加MAP_FLAG_SAFE标志。
// 这里是把内核印象映射到高地址空间，即，为每个进程保持一致的内核空间映射。
// 后续销毁进程时，解除此段映射不会调用kfree.
pde_t*
setupkvm(void)
{
  pde_t *pgdir;
  struct kmap *k;

  if((pgdir = (pde_t*)kalloc()) == 0)
    return 0;
  memset(pgdir, 0, PGSIZE);
  if (P2V(PHYSTOP) > (void*)DEVSPACE)
    panic("PHYSTOP too high");
  for(k = kmap; k < &kmap[NELEM(kmap)]; k++)
    if(mappages(pgdir, k->virt, k->phys_end - k->phys_start,
                (uint)k->phys_start, k->perm, 0) < 0) {
      freevm(pgdir);
      return 0;
    }
  return pgdir;
}

// Allocate one page table for the machine for the kernel address
// space for scheduler processes.
void
kvmalloc(void)
{
  kpgdir = setupkvm();
  switchkvm();
}

// Switch h/w page table register to the kernel-only page table,
// for when no process is running.
void
switchkvm(void)
{
  lcr3(V2P(kpgdir));   // switch to the kernel page table
}

// Switch TSS and h/w page table to correspond to process p.
void
switchuvm(struct proc *p)
{
  if(p == 0)
    panic("switchuvm: no process");
  if(p->kstack == 0)
    panic("switchuvm: no kstack");
  if(p->pgdir == 0)
    panic("switchuvm: no pgdir");

  pushcli();
  mycpu()->gdt[SEG_TSS] = SEG16(STS_T32A, &mycpu()->ts,
                                sizeof(mycpu()->ts)-1, 0);
  mycpu()->gdt[SEG_TSS].s = 0;
  mycpu()->ts.ss0 = SEG_KDATA << 3;
  mycpu()->ts.esp0 = (uint)p->kstack + KSTACKSIZE;
  // setting IOPL=0 in eflags *and* iomb beyond the tss segment limit
  // forbids I/O instructions (e.g., inb and outb) from user space
  mycpu()->ts.iomb = (ushort) 0xFFFF;
  ltr(SEG_TSS << 3);
  lcr3(V2P(p->pgdir));  // switch to process's address space
  popcli();
}

// Load the initcode into address 0 of pgdir.
// sz must be less than a page.
void
inituvm(pde_t *pgdir, char *init, uint sz)
{
  char *mem;

  if(sz >= PGSIZE)
    panic("inituvm: more than a page");
  mem = kalloc();
  memset(mem, 0, PGSIZE);
  //mappages(pgdir, 0, PGSIZE, V2P(mem), PTE_W|PTE_U|MAP_FLAG_SAFE);
  mappages(pgdir, 0, PGSIZE, V2P(mem), PTE_W|PTE_U, 0);
  memmove(mem, init, sz);
}

// Load a program segment into pgdir.  addr must be page-aligned
// and the pages from addr to addr+sz must already be mapped.
int
loaduvm(pde_t *pgdir, char *addr, struct inode *ip, uint offset, uint sz)
{
  uint i, pa, n;
  pte_t *pte;

  if((uint) addr % PGSIZE != 0)
    panic("loaduvm: addr must be page aligned");
  for(i = 0; i < sz; i += PGSIZE){
    if((pte = walkpgdir(pgdir, addr+i, 0)) == 0)
      panic("loaduvm: address should exist");
    pa = PTE_ADDR(*pte);
    if(sz - i < PGSIZE)
      n = sz - i;
    else
      n = PGSIZE;
    if(readi(ip, P2V(pa), offset+i, n) != n)
      return -1;
  }
  return 0;
}

// Allocate page tables and physical memory to grow process from oldsz to
// newsz, which need not be page aligned.  Returns new size or 0 on error.
int
allocuvm(pde_t *pgdir, uint oldsz, uint newsz, u32 flags)
{
  char *mem;
  uint a;


  if(newsz >= KERNBASE)
    return 0;
  if(newsz < oldsz)
    return oldsz;

  a = PGROUNDUP(oldsz);
  for(; a < newsz; a += PGSIZE){
  	bool noswap = flags & UVM_FLAG_NOSWAP;
	if(a <	4096*8){
		//cprintf("skip vaddr %x by noswap policy\n", a);
	       	noswap = 1;
	}
    mem = noswap ? kalloc() : kalloc2();
    if(mem == 0){
      cprintf("allocuvm out of memory\n");
      deallocuvm(pgdir, newsz, oldsz);
      return 0;
    }
    memset(mem, 0, PGSIZE);	
    u32 map_flags = PTE_W|PTE_U|MAP_FLAG_SAFE|MAP_FLAG_CALL_ALLOCUVM;
    if(noswap) map_flags |= PTE_NOSWAP;
    if(mappages(pgdir, (char*)a, PGSIZE, V2P(mem), map_flags, 0) < 0){
      cprintf("allocuvm out of memory (2)\n");
      deallocuvm(pgdir, newsz, oldsz);
      kfree(mem);
      return 0;
    }
  }
  return newsz;
}

#if 1
//成功返回1 失败返回0
void unmappage(pde_t *pde, pte_t *pte){
    struct page *page = pte2page(*pte);
	//忽略内核虚存空间(2G以上）的解映射计数
	//忽略对非buddy区物理内存页的引用计数
	int n = pte - (pte_t *)pde;
	//int ret = 0;
	if(n*PAGE_SIZE >= KERNBASE);
	else if(! page_in_buddy(page));
	else if(page->is_shm);
	else{
      	dec_page_map(page);
		try_free_page(page);
	}
	*pte = 0;
	//return ret;
}
#endif

// Deallocate user pages to bring the process size from oldsz to
// newsz.  oldsz and newsz need not be page-aligned, nor does newsz
// need to be less than oldsz.  oldsz can be larger than the actual
// process size.  Returns the new process size.
// 释放虚存空间，如果所映射的物理页不在buddy管辖区，
// 则直接跳过，不做unmap，那是内核映像区
int
deallocuvm(pde_t *pgdir, uint oldsz, uint newsz)
{
	//panic("process quit not allowed!");
  pte_t *pte;
  uint a, pa;

  if(newsz >= oldsz)
    return oldsz;

  

  a = PGROUNDUP(newsz);
  /*
  struct proc *proc = myproc();
  cprintf("releasing %x %x %x", proc, proc->pgdir, pgdir);
  panic("!!");
  if(proc && proc->pgdir == pgdir){
	 panic("releasing");
  	page_swap_release(proc, (void*)a, (void*)newsz);
  }
  */

  for(; a  < oldsz; a += PGSIZE){
    pte = walkpgdir(pgdir, (char*)a, 0);
    //发现页表项为0，直接跳到下一个页目录项?
    if(!pte)
      a = PGADDR(PDX(a) + 1, 0, 0) - PGSIZE;
    else if((*pte & PTE_P) != 0){
      pa = PTE_ADDR(*pte);
      if(pa == 0){
        cprintf("warning kfree vm.c:333\n");
	*pte = 0;
	return newsz;
        //panic("kfree vm.c:333");
      }
      struct page *pg = pa2page(pa);
      if(page_in_buddy(pg)){
	      unmappage(pgdir, pte);
	      //int x = unmappage(pte);
	      //cprintf("-----------------------%d ", x);
      }
      else{
	      //cprintf("======================!B ");
      }
	      /*
      void *va = KV(pa);
      kfree(va);
      *pte=0;
      */
    }
    else if(!(*pte & PTE_P)){
	    //kfree_swapped(pte, pgdir);
	    //缺页项和映射记录项是一一对应的，直接清0，在释放
	    //记录表槽时回收页
	    *pte = 0;
    }
  }
  //struct proc *proc = myproc();
  //page_swap_erase(proc);
  return newsz;
}

// Free a page table and all the physical memory pages
// in the user part.
void
freevm(pde_t *pgdir)
{
  uint i;

  if(pgdir == 0)
    panic("freevm: no pgdir");
  deallocuvm(pgdir, KERNBASE, 0);
  for(i = 0; i < NPDENTRIES; i++){
    if(pgdir[i] & PTE_P){
      char * v = P2V(PTE_ADDR(pgdir[i]));
      kfree(v);
    }
  }
  kfree((char*)pgdir);
}

// Clear PTE_U on a page. Used to create an inaccessible
// page beneath the user stack.
void
clearpteu(pde_t *pgdir, char *uva)
{
  pte_t *pte;

  pte = walkpgdir(pgdir, uva, 0);
  if(pte == 0)
    panic("clearpteu");
  *pte &= ~PTE_U;
}



//这个函数的policy能接受0 因为要暂时保留非ex接口 它以0调用
pde_t*
copyuvm_ex(pde_t *pgdir, uint sz, int policy, struct proc*for_proc)
{
  pde_t *pgdir2;
  pte_t *pte;
  uint pa, i, flags;
  char *mem = 0;


	struct proc *proc = myproc();
	if(!for_proc) for_proc = proc;
  //setupkvm()申请了一个页作为pgdir，并初始化了内核空间(高2G)的pde.
  if((pgdir2 = setupkvm()) == 0)
    return 0;
  for(i = 0; i < sz; i += PGSIZE){
    if((pte = walkpgdir(pgdir, (void *) i, 0)) == 0)
      panic("copyuvm: pte should exist");
    if(!(*pte & PTE_P)){
	int ok =do_swap_in(proc, (void*)i, pgdir);
	//cprintf("ok? %x %x %x", proc, i, pgdir);
	cassert(ok);
      	//panic("copyuvm: page not present");
    }
    bool noswap = (*pte & PTE_NOSWAP);
    pa = PTE_ADDR(*pte);
    flags = PTE_FLAGS(*pte) | MAP_FLAG_SAFE | MAP_FLAG_CALL_COPYUVM;
    if(*pte&PTE_NOSWAP) flags |= PTE_NOSWAP;
    //根据fork策略，选择页面拷贝方式
    //传统方式 pa不在管辖范围内强制用旧式fork
    int copying_thread_stack = 0;
    if(policy == FORK_POLICY_THREAD){
	struct proc *curproc = myproc();
	struct trapframe *tf = curproc->tf;
	unsigned ustack_vaddr = PGROUNDDOWN(tf->esp);
	if(i == ustack_vaddr){
		copying_thread_stack = 1;	
	}
    }

    //强制拷贝第一个页 否则创建出的线程会出错 暂时不清楚原因
    if(policy == 0 || policy == FORK_POLICY_OLD || copying_thread_stack\
		    ||!pa_in_mm((void*)pa) || (unsigned)i == 0){
	//申请一个新页作为
	mem = noswap ? kalloc() : kalloc2();
	if(mem == 0)
	    goto bad;
	memmove(mem, (char*)P2V(pa), PGSIZE);
	if(mappages(pgdir2, (void*)i, PGSIZE, V2P(mem), flags, for_proc) < 0) {
	      if(mem) kfree(mem);
	      goto bad;
	}
    }

    else if(policy == FORK_POLICY_COW){
	    int writeable = flags & PTE_W;
	    //只读页面直接共享
	    flags |= MAP_FLAG_SHARE;
	    if(writeable){
		    flags |= PTE_COW;	//设置硬件自定义标志位
		    flags &= ~PTE_W;	//设置硬件只读
	    }
	    //TODO 这里刷新TLB缓存?
	if(mappages(pgdir2, (void*)i, PGSIZE, pa, flags,for_proc) < 0) {
	      goto bad;
	}
    }
    else if(policy == FORK_POLICY_THREAD){
	//直接count计数形式共享堆栈以外的所有用户页面
	flags |= MAP_FLAG_SHARE;
	if(mappages(pgdir2, (void*)i, PGSIZE, pa, flags, for_proc) < 0) {
	      goto bad;
	}
    }
    else{
	    cprintf("policy value:----%d----\n", policy);
	    panic("bad policy");
    }
  }
  return pgdir2;

bad:
  freevm(pgdir2);
  return 0;
}

// Given a parent process's page table, create a copy
// of it for a child.
pde_t*
copyuvm(pde_t *pgdir, uint sz, struct proc *for_proc)
{
	return copyuvm_ex(pgdir, sz, FORK_POLICY_OLD, for_proc);
}

//PAGEBREAK!
// Map user virtual address to kernel address.
char*
uva2ka(pde_t *pgdir, char *uva)
{
  pte_t *pte;

  pte = walkpgdir(pgdir, uva, 0);
  if((*pte & PTE_P) == 0)
    return 0;
  if((*pte & PTE_U) == 0)
    return 0;
  return (char*)P2V(PTE_ADDR(*pte));
}

// Copy len bytes from p to user address va in page table pgdir.
// Most useful when pgdir is not the current page table.
// uva2ka ensures this only works for PTE_U pages.
int
copyout(pde_t *pgdir, uint va, void *p, uint len)
{
  char *buf, *pa0;
  uint n, va0;

  buf = (char*)p;
  while(len > 0){
    va0 = (uint)PGROUNDDOWN(va);
    pa0 = uva2ka(pgdir, (char*)va0);
    if(pa0 == 0)
      return -1;
    n = PGSIZE - (va - va0);
    if(n > len)
      n = len;
    memmove(pa0 + (va - va0), buf, n);
    len -= n;
    buf += n;
    va = va0 + PGSIZE;
  }
  return 0;
}

//PAGEBREAK!
// Blank page.
//PAGEBREAK!
// Blank page.
//PAGEBREAK!
// Blank page.


// Physical memory allocator, intended to allocate
// memory for user processes, kernel stacks, page table pages,
// and pipe buffers. Allocates 4096-byte pages.

#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "spinlock.h"
#include "qq3_global.h"
#include "qq3_mm.h"

void freerange(void *vstart, void *vend);
extern char end[]; // first address after kernel loaded from ELF file
                   // defined by the kernel linker script in kernel.ld

struct run {
  struct run *next;
};

//修改了它的命名 这样我才看得懂
struct {
  struct spinlock lock;
  int use_lock;
  struct run *head;
} kpglist;

// Initialization happens in two phases.
// 1. main() calls kinit1() while still using entrypgdir to place just
// the pages mapped by entrypgdir on free list.
// 2. main() calls kinit2() with the rest of the physical pages
// after installing a full page table that maps them on all cores.
void
kinit1(void *vstart, void *vend)
{
  initlock(&kpglist.lock, "kpglist");
  kpglist.use_lock = 0;
 global_use_clock = 0; 
  //freerange(vstart, vend);
}

void
kinit2(void *vstart, void *vend)
{
  //freerange(vstart, vend);
  kpglist.use_lock = 1;
  global_use_clock = 1;
}


void
freerange(void *vstart, void *vend)
{
  char *p;
  p = (char*)PGROUNDUP((uint)vstart);
  for(; p + PGSIZE <= (char*)vend; p += PGSIZE)
    kfree(p);
}
//PAGEBREAK: 21
// Free the page of physical memory pointed at by v,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(char *v)
{
  //struct run *r;

  if((uint)v % PGSIZE || v < end || V2P(v) >= PHYSTOP){
    	panic("kfree kalloc.c 71");
	return;
  }

  // Fill with junk to catch dangling refs.
  memset(v, 1, PGSIZE);

  if(kpglist.use_lock)
    acquire(&kpglist.lock);
  /*
  //就是这里 直接强转的 直接用页面存变量 写成
  //r = (struct run *)addr更直观 页面反正空闲了就用起来 可以
  r = (struct run*)v;
  r->next = kpglist.head;
  kpglist.head = r;
  */
  __free_page(v);
  if(kpglist.use_lock)
    release(&kpglist.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
static char*
kalloc_ex(u32 alloc_flags)
{
  struct run *r;

  if(kpglist.use_lock)
    acquire(&kpglist.lock);
  /*
  r = kpglist.head;
  if(r)
    kpglist.head = r->next;
    */
  r = __alloc_page( alloc_flags);
  //cprintf("hello:%x }}\n", r);
  //panic("panic");
  if(kpglist.use_lock)
    release(&kpglist.lock);
  return (char*)r;
}

char *kalloc(void ){
	return kalloc_ex(0);
}

char *kalloc2(void){
	return kalloc_ex(ALLOC_FLAG_2);
}



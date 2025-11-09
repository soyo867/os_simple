#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "x86.h"
#include "traps.h"
#include "spinlock.h"
#include"qq3_mm.h"
#include"qq3_swap.h"


// Interrupt descriptor table (shared by all CPUs).
struct gatedesc idt[256];
extern uint vectors[];  // in vectors.S: array of 256 entry pointers
struct spinlock tickslock;
uint ticks;

void
tvinit(void)
{
  int i;

  for(i = 0; i < 256; i++)
    SETGATE(idt[i], 0, SEG_KCODE<<3, vectors[i], 0);
  SETGATE(idt[T_SYSCALL], 1, SEG_KCODE<<3, vectors[T_SYSCALL], DPL_USER);

  initlock(&tickslock, "time");
}

void
idtinit(void)
{
  lidt(idt, sizeof(idt));
}

void info_tf(struct trapframe *tf){
     cprintf("PAGE FAULT:\nbecause permission:%x because write:%x because user:%x cs mode:%x\n", tf->err&X86_PF_PROT,tf->err&X86_PF_WRITE, tf->err&X86_PF_USER, tf->cs&3);
}

void info_cr2(){
	unsigned cr2 = rcr2();
	cprintf("\nerror when access virtual address:%x\n", cr2);
}

//为了方便调试 增设一个结构体 指向当前cpu当前进程
//current目前只在page fault和syscall陷入c函数trap()时更新
struct current{
	struct proc *proc;
	struct cpu *cpu;
}current;

void update_current(){
  	pushcli();
  	current.cpu = mycpu();
  	current.proc = current.cpu->proc;
  	popcli();
}

#if 0
void test_disk_data(){
	panic("ok");
	 u32 * wbuf = (u32*)kalloc();
	u32 * rbuf = (u32*)kalloc();
	//SWAP_AREA_PGOFF
	//int blknr=0x1000*32;
	int blknr=1;
	for(int i = 0; i < 1024;i++) wbuf[i]=i;
	//write_swap_page(blknr, (char*)wbuf);

	if(0) read_swap_page(blknr, (char*)rbuf);
	for(int i = 0; i < 1024;i++) cprintf("%d ", rbuf[i]);
}
#endif 

void do_no_page(void * vaddr){
		//panic("!!!!!!!!!!!!!!!!!!!!!!!!!!!");
		//test_disk_data();
		//test_rw_disk();
		struct proc *proc = myproc();
		cassert(proc);
		int ok = do_swap_in(proc, vaddr, proc->pgdir);
		cassert(ok);
}

//PAGEBREAK: 41
void
trap(struct trapframe *tf)
{
  if(tf->trapno == T_SYSCALL){
  	update_current();
    if(myproc()->killed)
      exit();
    myproc()->tf = tf;
    syscall();
    if(myproc()->killed)
      exit();
    return;
  }

  switch(tf->trapno){
  case T_IRQ0 + IRQ_TIMER:
    if(cpuid() == 0){
      acquire(&tickslock);
      ticks++;
      // Check if 100 ticks have passed
      if (ticks % 100 == 0)
      {
        update_priority();
      }

      wakeup2();
      release(&tickslock);
    }
    lapiceoi();
    break;
  case T_IRQ0 + IRQ_IDE:
    ideintr();
    lapiceoi();
    break;
  case T_IRQ0 + IRQ_IDE+1:
    // Bochs generates spurious IDE1 interrupts.
    break;
  case T_IRQ0 + IRQ_KBD:
    kbdintr();
    lapiceoi();
    break;
  case T_IRQ0 + IRQ_COM1:
    uartintr();
    lapiceoi();
    break;
  case T_IRQ0 + 7:
  case T_IRQ0 + IRQ_SPURIOUS:
    cprintf("cpu%d: spurious interrupt at %x:%x\n",
            cpuid(), tf->cs, tf->eip);
    lapiceoi();
    break;

  //PAGEBREAK: 13
  default:
  	update_current();
    if(myproc() == 0 || (tf->cs&3) == 0){
      //cprintf("myproc:%x, ring:%x\n", myproc(), tf->cs&3);
      // In kernel, it must be our mistake.
      cprintf("unexpected trap %d from cpu %d eip %x (cr2=0x%x)\n ",
              tf->trapno, cpuid(), tf->eip, rcr2());
      panic("trap");
    }

    	//page not present
	if((!(tf->err & X86_PF_PROT)) &&(tf->err & X86_PF_USER)){
		u32 cr2 = rcr2();
		do_no_page((void*)(cr2&(~0xfff)));
		break;
	}
    	//In user space 处理cow
	//is permission error,is write access,from user mode
	else if((tf->err & X86_PF_PROT) && (tf->err & X86_PF_WRITE)\
			&&(tf->err & X86_PF_USER)){
		unsigned err_va = rcr2();    
		pte_t * err_pte = walkpgdir(myproc()->pgdir, (void*)err_va, 0);
		cassert(err_pte);
		unsigned pte_flags = PTE_FLAGS(*err_pte);
		if(*err_pte & PTE_COW){
			struct page *pg = pte2page(*err_pte);
			cassert(pg->refcnt >= 1);
			//还有别的进程在引用，拷贝页面
			unsigned pte_addr = PTE_ADDR(*err_pte);
			if(pg->mapcnt >= 2){
				//先释放对该物理页的引用
				dec_page_map(pg);	

				void *newpage = kalloc2();
				memmove(newpage, (void*)PGROUNDDOWN(err_va), PGSIZE);
				pte_addr = __pa((unsigned)newpage);
			}
			//cow但是就就剩该进程自己在引用了，接着用
			else { }
			pte_flags &= ~PTE_COW;	//清除cow标记
			pte_flags |= PTE_W;	//恢复硬件可写
			*err_pte = pte_addr | pte_flags;
			//TODO 刷新TLB
			//cprintf("@");
			break;
		}
		else{
			info_tf(tf);
			info_cr2();
		}
	}


    // In user space, assume process misbehaved.
    cprintf("pid %d %s: trap %d err %d on cpu %d "
            "eip 0x%x addr 0x%x--kill proc\n",
            myproc()->pid, myproc()->name, tf->trapno,
            tf->err, cpuid(), tf->eip, rcr2());
    myproc()->killed = 1;
  }

  // Force process exit if it has been killed and is in user space.
  // (If it is still executing in the kernel, let it keep running
  // until it gets to the regular system call return.)
  if(myproc() && myproc()->killed && (tf->cs&3) == DPL_USER)
    exit();

  // Force process to give up CPU on clock tick.
  // If interrupts were on while locks held, would need to check nlock.
  if(myproc() && myproc()->state == RUNNING &&
     tf->trapno == T_IRQ0+IRQ_TIMER)
    yield();

  // Check if the process has been killed since we yielded
  if(myproc() && myproc()->killed && (tf->cs&3) == DPL_USER)
    exit();
}

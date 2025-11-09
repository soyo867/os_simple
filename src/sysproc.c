#include "types.h"
#include "x86.h"
#include "defs.h"
#include "date.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "qq3_swap.h"
#include"qq3_shm.h"
#include"qq3_mq.h"

int sys_mq_open(void){
	char *key = 0;	
	if(argstr(0, &key) < 0) return -1;

	return mq_open(key);
}

int sys_mq_send(void){
	char *key = 0;	
	ipc_msg_t *p = 0;
	if(argstr(0, &key) < 0) return -1;
	if(argint(1, (int*)&p) < 0) return -1;

	return mq_send(key, p);
}

int sys_mq_recv(void){
	char *key = 0;	
	ipc_msg_t *p = 0;
	if(argstr(0, &key) < 0) return -1;
	if(argint(1, (int*)&p) < 0) return -1;

	return mq_recv(key, p);
}


int sys_shmcreate(void){
	char *key = 0;	
	int len;
	if(argstr(0, &key) < 0) return -1;
	if(argint(1, &len) < 0) return -1;
	int errcode = shmcreate(key, len);
	return errcode;
}

int sys_shmexist(void){
	char *key = 0;	
	if(argstr(0, &key) < 0) return -1;
	return shmexist(key);
}

int sys_shmat(void){
	char *key = 0;	
	int flags;
	if(argstr(0, &key) < 0) return -1;
	if(argint(1, &flags) < 0) return -1;
	u32 ret = shmat(key, flags);
	return ret;
}

int sys_shmdt(void){
	return 0;
}

int
sys_osswap(void)
{
  int param;
  if(argint(0, &param) < 0){
	  return -1;
  }
  return __osswap(param);
}

int
sys_xfork(void)
{
  int policy;
  if(argint(0, &policy) < 0){
	  return -1;
  }
  return xfork(policy);
}

int
sys_fork(void)
{
	return fork();
}

int
sys_exit(void)
{
  exit();
  return 0;  // not reached
}

int
sys_wait(void)
{
  return wait();
}

int
sys_kill(void)
{
  int pid;

  if(argint(0, &pid) < 0)
    return -1;
  return kill(pid);
}

int
sys_getpid(void)
{
  return myproc()->pid;
}

int
sys_sbrk(void)
{
  int addr;
  int n;

  if(argint(0, &n) < 0)
    return -1;
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

int sys_sleep(void)
{
  int n;
  uint initial_ticks;

  // Retrieve the argument and check its validity.
  if (argint(0, &n) < 0)
    return -1;

  // Acquire the ticks lock.
  acquire(&tickslock);

  // Record the current tick count.
  initial_ticks = ticks;

  // Calculate and set the wakeup time for the process.
  struct proc *current_process = myproc();
  current_process->wakeuptime = initial_ticks + n;

  // Sleep until the specified wakeup time is reached.
  while (ticks < current_process->wakeuptime)
  {
    // If the process is killed, release the lock and exit.
    if (current_process->killed)
    {
      release(&tickslock);
      return -1;
    }

    // Put the process to sleep and wait for a wakeup signal.
    sleep(&ticks, &tickslock);
  }

  // Release the ticks lock.
  release(&tickslock);

  return 0;
}

// return how many clock tick interrupts have occurred
// since start.
int
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}
int  sys_chpri(void)
 {
        int pid, pr;
    
    if (argint(0, &pid) < 0)
    {
        return -1;
    }
    
    if (argint(1, &pr) < 0)
    {
        return -1;
    }
    
        return chpri(pid, pr);
     }
 int  sys_sh_var_read() {
    
        return sh_var_for_sem_demo;
  
}
 int  sys_sh_var_write() {
         int n;
         if (argint(0, &n) < 0)
         {
             return -1;
         }
     
         sh_var_for_sem_demo = n;
    
         return sh_var_for_sem_demo;
    
 }


int sys_nice(void)
{
  int n;
  if (argint(0, &n) < 0)
    return -1;

  if (n < 0 || n > 20)
    return -1;

  acquire(&tickslock);

  struct proc *curproc = myproc();
  int prev_nice_value = curproc->nice_value;

  curproc->nice_value = n;

  release(&tickslock); // Unlock process table

  return prev_nice_value;
}

int sys_getschedstate(void)
{
  struct pschedinfo *psi;
  if (argptr(0, (char **)&psi, sizeof(struct pschedinfo)) < 0)
    return -1;
  if (psi == 0) // Check for NULL pointer
    return -1;
  return getschedstate(psi);
}


// int clone(void (*fcn)(void *), void *arg, void *stack);
int sys_clone(void){
  char* a;
  char* b;
  char* c;
  argptr(0,&a,0);
  argptr(1,&b,0);
  argptr(2,&c,0);

  return clone((void (*)(void *))a,(void*)b,(void*)c);
}

// int join(void **stack);
int sys_join(void){
  char* a;
  argptr(0,&a,0);
  return join((void**)a);
}



int
sys_cps (void)
{
  return cps();
}

int
sys_login(void)
{
  char* username, *pwd;
  if(argstr(0, &username) < 0 || argstr(1,&pwd)<0)
    return -1;
  return login(username,pwd);
}

int
sys_logout(void)
{
  logout();
  return 0;
}

int
sys_getcuruid(void)
{
  return getcuruid();
}

int
sys_getloginstate(void)
{
  return getloginstate();
}

int
sys_getcurconsole(void)
{
  return getcurconsole();
}

void
sys_changshell(void)
{
   changshell();
}



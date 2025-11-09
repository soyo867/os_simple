#include "syscall.h"
#include "traps.h"

#define SYSCALL(name) \
  .globl name; \
  name: \
    movl $SYS_ ## name, %eax; \
    int $T_SYSCALL; \
    ret

SYSCALL(fork)
SYSCALL(exit)
SYSCALL(wait)
SYSCALL(pipe)
SYSCALL(read)
SYSCALL(write)
SYSCALL(close)
SYSCALL(kill)
SYSCALL(exec)
SYSCALL(open)
SYSCALL(mknod)
SYSCALL(unlink)
SYSCALL(fstat)
SYSCALL(link)
SYSCALL(mkdir)
SYSCALL(chdir)
SYSCALL(dup)
SYSCALL(getpid)
SYSCALL(sbrk)
SYSCALL(sleep)
SYSCALL(uptime)
SYSCALL(xfork)
SYSCALL(chpri)
SYSCALL(sh_var_read)
SYSCALL(sh_var_write)
SYSCALL(sem_create)
SYSCALL(sem_p)
SYSCALL(sem_v)
SYSCALL(sem_free)
SYSCALL(symlink)
SYSCALL(osswap)
SYSCALL(nice)
SYSCALL(getschedstate)

SYSCALL(clone)
SYSCALL(join)

SYSCALL(chmod)
SYSCALL(geti)
SYSCALL(recoverb)


SYSCALL(login)
SYSCALL(logout)
SYSCALL(getcuruid)
SYSCALL(getloginstate)
SYSCALL(getcurconsole)
SYSCALL(changshell)
SYSCALL(cps)

SYSCALL(shmcreate)
SYSCALL(shmexist)
SYSCALL(shmat)
SYSCALL(shmdt)

SYSCALL(arp)

SYSCALL(mq_open)
SYSCALL(mq_send)
SYSCALL(mq_recv)

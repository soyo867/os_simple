#ifndef SPINLOCK_H
#define SPINLOCK_H
#define SEM_MAX_NUM 128 // 信号量的最大总数


// Mutual exclusion lock.
struct spinlock {
  uint locked;       // Is the lock held?

  // For debugging:
  char *name;        // Name of lock.
  struct cpu *cpu;   // The cpu holding the lock.
  uint pcs[10];      // The call stack (an array of program counters)
                     // that locked the lock.
};
int sh_var_for_sem_demo;
void do_sem_v(int id);
void do_sem_p(int id);
int do_sem_create(int n_sem);
#endif

#ifndef QQ3_SHM_H
#define QQ3_SHM_H
#include"types.h"
#include"defs.h"

//#define MAX_SHM_KEY 16
#define LEN_SHM_KEY 16
#define MAX_SHM_USER 4
#define LEN_SHM_TBL 8

struct spinlock shm_big_lock;

typedef struct shm_user{
	struct proc *proc;
	u32 va;
	int flags;
}shm_user_t;

typedef struct shm{
	char key[LEN_SHM_KEY];
	u32 len;
	void *buf;
	shm_user_t users[MAX_SHM_USER];
}shm_t;



void qq3_shm_init();
u32 shmat(char *key, int flags);
int shmexist(char *key);
int shmcreate(char * key, int len);
void _shmdt(struct proc *proc, char *key);
#endif

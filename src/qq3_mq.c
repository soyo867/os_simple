#include"qq3_mq.h"
#include"errno.h"

#include"defs.h"
#include"qq3_global.h"

//模块锁
static struct spinlock mq_big_lock;

//内核暂时支持16个消息队列
#define LEN_MQ_TBL 16
static mq_t mqtbl[LEN_MQ_TBL];


#if 0
void init_mq_struct(mq_t *mq){
	mq->first = 0;
	mq->cnt = 0;
	mq->rsem = do_sem_create(0);
	mq->wsem = do_sem_create(0);
	initlock(&mq->lock, "mq_big_lock");
}
#endif

//获取标识为key的消息队列，不存在则创建
//成功返回0 失败返回错误码
int mq_open(char *key){
	acquire(&mq_big_lock);
	//先尝试查找存在的
	mq_t *mq;
	int errcode = 0;
	int i;
	for(i = 0; i < LEN_MQ_TBL; i++){
		mq = mqtbl + i;
		if(strncmp(key, mq->key, LEN_MQ_KEY) == 0) {
			errcode = 0;
			goto quit;
		}
	}
	//没找到，创建
	for(i = 0; i < LEN_MQ_TBL; i++){
		mq = mqtbl + i;
		if(mq->key[0] == 0){
			strncpy(mq->key, key, LEN_MQ_KEY);
			mq->rsem = do_sem_create(0);
			mq->wsem = do_sem_create(0);
			initlock(&mq->lock, "mqlock");
			errcode = 0;
			goto quit;
		}
	}
	//执行这里，创建失败
	errcode = -ENOMEM;
	
quit:
	release(&mq_big_lock);
	return errcode;
}

//简单根据key查找对应的消息队列
static mq_t *find_mq(char *key){
	acquire(&mq_big_lock);
	for(int i = 0; i < LEN_MQ_TBL; i++){
		mq_t *mq = mqtbl + i;
		if(strncmp(mq->key, key, LEN_MQ_KEY) == 0) {
			release(&mq_big_lock);
			return mq;
		}
	}
	release(&mq_big_lock);
	return 0;
}

//从消息队列里读取一个消息
//成功返回0 失败返回错误码
int mq_recv(char *key, ipc_msg_t *dest){
	mq_t *mq = find_mq(key);
	if(!mq) return -1;

	//等待可读信号
	while(1){
		acquire(&mq->lock);
		if(mq->cnt > 0) break;
		cprintf("?");		//调试打印,表示发生消费者等待
		release(&mq->lock);
		do_sem_p(mq->rsem);	//等待可读信号
	}

	cassert(mq->cnt != 0);

	//first指示了第一个队列首
	ipc_msg_t *src = mq->msgarr + mq->first;
	memmove(dest, src, sizeof(ipc_msg_t));

	//读取后 更新队列长度，并移动first指针
	mq->cnt--;
	mq->first ++;
	if(mq->first >= LEN_MSG_QUENE) mq->first = 0;

	release(&mq->lock);
	do_sem_v(mq->wsem);		//发送可写信号
	return 0;
}

//向队列发送一个消息
//成功返回0 失败返回-错误码
int mq_send(char *key, ipc_msg_t *src){
	mq_t *mq = find_mq(key);
	if(!mq) return -1;

	//等待可写信号
	while(1){
		acquire(&mq->lock);		//获取队列锁
		if(mq->cnt < LEN_MSG_QUENE) break;
		cprintf("!");		//调试打印,表示发生生产者等待
		release(&mq->lock);		//等待前释放队列锁
		do_sem_p(mq->wsem);		//等待可写信号
	}

	cassert(mq->cnt < LEN_MSG_QUENE);

	//first+cnt得到队列尾
	int off = (mq->first + mq->cnt) % LEN_MSG_QUENE;
	ipc_msg_t *dest = mq->msgarr + off;
	//复制进队列尾的消息体
	memmove(dest, src, sizeof(ipc_msg_t));
	//更新队列长度
	mq->cnt ++;

	release(&mq->lock);
	do_sem_v(mq->rsem);		//发送可读信号

	return 0;
	
}

void qq3_mq_init(){
	initlock(&mq_big_lock, "mq_big_lock");
	for(int i = 0; i < LEN_MQ_TBL; i++){
		mq_t *mq = mqtbl + i;
		mq->key[0] = 0;
		mq->first = 0;
		mq->cnt = 0;
	}
}

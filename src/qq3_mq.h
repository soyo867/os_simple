#ifndef QQ3_MQ_H
#define QQ3_MQ_H

#include"types.h"
#include"ipc_msg.h"
#include"spinlock.h"

//消息队列的标识的最大长度
#define LEN_MQ_KEY 16

//消息队列的最大长度
//为了方便阻塞测试 暂为8
#define LEN_MSG_QUENE 8

//消息队列
typedef struct msg_quenu{
	char key[LEN_MQ_KEY];	//标识
	//用环形数组表示队列
	ipc_msg_t msgarr[LEN_MSG_QUENE];
	int first;	//第一个消息位置索引
	int cnt;	//消息数量
	int rsem;	//队列空时，读取者在此信号等待
	int wsem;	//队列满时，发送者在此信号等待
	struct spinlock lock;	//队列锁
}mq_t;

void qq3_mq_init();
int mq_send(char *key, ipc_msg_t *src);
int mq_recv(char *key, ipc_msg_t *dest);
int mq_open(char *key);
#endif

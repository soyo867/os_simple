#ifndef IPC_MSG_H
#define IPC_MSG_H

//消息内容的最大长度
#define LEN_MQ_MSG 32

//消息队列的基本结构体
//描述一个消息
//因为用户空间也要引用，单独成一个头文件
typedef struct ipc_msg{
	int type;		//消息类型
	char buf[LEN_MQ_MSG];	//消息内容
	int len;	//消息长度
}ipc_msg_t;

#endif

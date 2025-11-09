#include"ipc_msg.h"
#include"types.h"
#include"stat.h"
#include"user.h"

/* 演示程序 
 * >命令行 testmq
 * >程序行为:
 * 通过xfork(1)生成父子进程。子进程调用mq_open()建立一个
 * 消息队列，并连续向消息队列发送26次消息，消息长度1个字节，
 * 内容依次是字母a-z.
 * 父进程调用mq_recv从消息队列中获取26此消息，并打印到屏幕上。
 * >行为分析:
 * 内核在发送者进入等待时(队列满)，会打印!，
 * 在接受者进入等待时(队列空)，会打印?
 * 26个消息超过内核消息队列的默认长度8，因此屏幕出现!，每个!
 * 表示发送被阻塞一次。
 * >在运行命令testmq时携带第二个任意参数，例如testmq,程序会
 * 延迟发送消息的速度，此时屏幕出现?，每个?表示接收方发生一次
 * 阻塞。
 * 
 */
int main(int argc, char *argv[]){
	int pid = xfork(1);
	//printf(1, "PARENT RUNNING\n");
	ipc_msg_t got;
	if(pid != 0){
		for(int I = 0; I < 26; I++){
			mq_recv("xiaoming", &got);
			printf(1, "%c", got.buf[0]);
		}
		wait();
		exit();
	}
	else{
		//printf(1, "child running\n");
		int err = mq_open("xiaoming");
		//printf(1, "mq_open ");
		if(err != 0){
			//printf(1, "[failed]\n");
		}
		//printf(1, "[ok]\n");
		//向xiaoming队列发送26次消息
		ipc_msg_t msg;
		msg.type = 0;
		msg.buf[0] = 'a';
		msg.len = 1;
		for(int i = 0; i < 26; i++){
			mq_send("xiaoming", &msg);
			msg.buf[0] += 1;
			if(argc >= 2) for(int child_delay = 1000000; child_delay > 0; child_delay--);
		}
		exit();
	}
	
}

#include "types.h"
#include "stat.h"
#include "user.h"

void exit_bad(){
		printf(1, "try command:\nswap [on/off]\n");
		exit();
}
int main(int argc, char *argv[]){
	osswap(1);	
	if(argc != 2) exit_bad();
	char*param = argv[1];
	int swap_arg;
	if(strcmp(param, "on") == 0) swap_arg = 1;
	else if(strcmp(param, "off") == 0) swap_arg = 0;
	else exit_bad();

	osswap(swap_arg);

	exit();
}

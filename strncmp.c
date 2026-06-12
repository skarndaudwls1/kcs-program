#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main (){
	
	int 	send_tps_count;
	char 	send_msg[] = "start 123";
	char	*send_msg_int;
	
	printf("send_msg : %s\n비교 결과 : %d\n", send_msg, strncmp(send_msg, "start", 5));
	
	send_msg_int = strtok(send_msg, " ");
	send_msg_int = strtok(NULL, " ");
	printf("send_msg_int: %s\n",send_msg_int);
	
	send_tps_count = atoi(send_msg_int);
	printf("int = %d\n",send_tps_count);
	
	return 0;
}
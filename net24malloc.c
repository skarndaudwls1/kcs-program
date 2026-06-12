//gcc net24malloc.c -o net24malloc
#include <sys/socket.h>
#include <unistd.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>

#define     BUFFER_SIZE 32000

struct  		sockaddr_in server_address;

int         client_socket;
char        send_msg[BUFFER_SIZE];
char* 			send_msg_malloc[BUFFER_SIZE];
int		      i = 0;


void tps_send(int count) {
	for (i = 1; i < count; i++) {
		strcpy(send_msg, "namgung");
		send_msg_malloc[i] = (char*)malloc(strlen(send_msg) + 1);
		strcpy(send_msg_malloc[i], send_msg);
		send(client_socket, send_msg_malloc[i], strlen(send_msg_malloc[i]), 0);
		usleep(60000); // 0.06초
		printf("[TPS] [보낸 메시지 : %s] [COUNT %d]\n", send_msg_malloc[i], i);
	}
	strcpy(send_msg, "tps exit");
	send_msg_malloc[i] = (char*)malloc(strlen(send_msg) + 1);
	strcpy(send_msg_malloc[i], send_msg);
	send(client_socket, send_msg_malloc[i], strlen(send_msg_malloc[i]), 0);
	printf("[TPS] [보낸 메시지 : %s] [COUNT %d]\n", send_msg_malloc[i], i);
	printf("총 보낸 건수 : %d\n", i);
	free(send_msg_malloc[i]);

	return;
}


int main(int argc, char* argv[])
{
	int 	      send_tps_count;
	char*       send_msg_strtok;
	char 	      recv_msg_station[17];

	//인자 잘못 입력 시 Error
	if (argc != 3) {
		printf("사용법 : ./net24malloc [ip] [port]\n");
		exit(0);
	}

	//client 소켓 생성
	client_socket = socket(AF_INET, SOCK_STREAM, 0);
	if (client_socket < 0) {
		perror("소켓 에러");
	}
	else {
		printf("소켓 생성 성공\n");
	}

	//서버로 부터 받은 ip. port 저장
	memset(&server_address, 0, sizeof(server_address));
	server_address.sin_family = AF_INET;
	server_address.sin_addr.s_addr = inet_addr(argv[1]);
	server_address.sin_port = htons(atoi(argv[2]));


	//서버로 연결 요청
	if (connect(client_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
		perror("연결 실패");
		exit(0);
	}
	else {
		printf("PORT %s 접속 성공\n", argv[2]);
		if (recv(client_socket, recv_msg_station, sizeof(recv_msg_station), 0) < 0) {
			perror("Failed to receive message from client");
			exit(0);
		}
		else {
			printf("%s 연결 성공\n", recv_msg_station);
		}
	}

	while (1) {
		fgets(send_msg, sizeof(send_msg), stdin);
		send_msg[strlen(send_msg) - 1] = '\0';
		send_msg_malloc[i] = (char*)malloc(strlen(send_msg) + 1);
		strcpy(send_msg_malloc[i], send_msg);
		send(client_socket, send_msg_malloc[i], strlen(send_msg_malloc[i]), 0);


		if ((strcmp(send_msg, "exit") == 0)) {
			break;
		}

		if ((strncmp(send_msg, "tps ", 4) == 0)) {
			send_msg_strtok = strtok(send_msg, " ");
			send_msg_strtok = strtok(NULL, " ");
			send_tps_count = atoi(send_msg_strtok);
			tps_send(send_tps_count);
		}
		free(send_msg_malloc[i]);
		i++;
	}

	close(client_socket);
	return 0;
}


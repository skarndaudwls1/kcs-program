#include <sys/socket.h>
#include <unistd.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int main(int argc, char* argv[])
{
	int server_socket;
	int client_socket;

	struct sockaddr_in server_address;
	struct sockaddr_in client_address;
	int client_address_size;

	int endianrecv;
	char *endian = (char*)&endianrecv;
	int i;

	//서버 소켓 생성
	server_socket = socket(AF_INET, SOCK_STREAM, 0);
	if (server_socket < 0) {
		perror("socket error");
	}
	else {
		printf("Complete Socket Creation\n");
	}

	//ip, port
	memset(&server_address, 0, sizeof(server_address));
	server_address.sin_family = AF_INET;
	server_address.sin_addr.s_addr = htonl(INADDR_ANY);
	server_address.sin_port = htonl(5149);

	//소켓에 ip와 port 저장
	if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
		perror("bind error");
		exit(0);
	}
	else {
		printf("Successfully saved server information\n");
	}

	//연결이 올 때까지 대기
	if (listen(server_socket, 5) < 0) {
		perror("listen error");
		exit(0);
	}
	else {
		printf("Waiting for request from client\n");
	}

	//Client 접속 요청 수락
	client_address_size = sizeof(client_address);
	client_socket = accept(server_socket, (struct sockaddr*)&client_address, &client_address_size);
	if (client_socket < 0) {
		perror("Client connection acceptance failed\n");
		exit(0);
	}
	else {
		printf("Connection with Client Successful\n");
	}

	//Client로부터 받은 메시지
	if (recv(client_socket, endian, sizeof(endian), 0) < 0) {
		perror("Client로 부터 메시지를 받지못함");
		exit(0);
	}
	else {
		for (i = 0; i < 4; i++) {
			printf("%x", endian[i]);
		}
		printf("\n");

		if (endian[0] == 0x12) {
			printf("Big Endian\n");
		}
		else {
			printf("Littile Endian\n");
		}
	}
	
	close(client_socket);
	close(server_socket);

	return 0;
}

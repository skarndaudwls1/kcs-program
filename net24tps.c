#include <sys/socket.h>
#include <unistd.h>
#include <sys/types.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define 		buffer_size 30

int main(int argc, char* argv[])
{
		int         client_socket;
		struct  		sockaddr_in server_address;
		char        send_msg[buffer_size];	  
	  int i;
	  int count = atoi(argv[3]);
    
    //인자 잘못 입력 시 Error
    if (argc != 4) {
        printf("사용법 : ./filename [ip] [port] [TPS COUNT]\n");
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
        printf("S1E^MJSERVER^01 연결 성공\n");
    }

    strcpy(send_msg, "start");
    send(client_socket, send_msg, sizeof(send_msg), 0);
    
    for (i = 1; i < count; i++) {
        strcpy(send_msg, "namgung");
        send(client_socket, send_msg, sizeof(send_msg), 0);
        //usleep(100000); //0.1초
        usleep(60000); // 0.06초
        printf("[TPS] [보낸 메시지 : %s] [COUNT %d]\n", send_msg, i);
    }
    strcpy(send_msg, "tps exit");
    send(client_socket, send_msg, sizeof(send_msg), 0);
    printf("[TPS] [보낸 메시지 : %s] [COUNT %d]\n", send_msg, i);
    printf("총 보낸 건수 : %d\n", i);

    close(client_socket);
    return 0;
}
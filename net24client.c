//gcc net24client.c -o net24client -lpthread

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

#define 		buffer_size 100

int         client_socket;
struct  		sockaddr_in server_address;
char 				recv_msg[buffer_size];
char        send_msg[buffer_size];

void* client_recv_thread(void* arg); //thread 함수 선언

int main(int argc, char* argv[])
{
    pthread_t		client_recv_thread_id;

		//인자 잘못 입력 시 Error
    if (argc != 3) {
        printf("사용법 : ./net24client [IP] [PORT]\n");
        exit(0);
    }

    //client 소켓 생성
    client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) {
        perror("소켓 에러");
    }
    else {
        printf("소켓 생성 완료\n");
    }

    //서버로 부터 받은 ip. port 저장
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = inet_addr(argv[1]);
    server_address.sin_port = htons(atoi(argv[2]));


    //서버로 연결 요청
    if (connect(client_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
        perror("연결 에러");
        exit(0);
    }
    else {
        printf("Station 연결 성공\n");
    }

    
    while (1) {
        pthread_create(&client_recv_thread_id, NULL, client_recv_thread, (void*)&client_socket); 	
        pthread_detach(client_recv_thread_id); 
        fgets(send_msg, sizeof(send_msg), stdin); 
        (strlen(send_msg) - 1)[send_msg]='\0';
        
        if ((strcmp(send_msg, "exit") == 0)) { 																			
					close(client_socket);
        }
                
        send(client_socket, send_msg, sizeof(send_msg), 0); 																	
    }

    close(client_socket);
    return 0;
}

void* client_recv_thread(void* arg) { //thread 구성
    while (1) {
        if (recv(client_socket, recv_msg, sizeof(recv_msg), 0) < 0) {
            perror("Station으로 부터 메시지 받기 실패");
            exit(0);
        }
        else {
            printf("[Station] : %s\n", recv_msg);
        }
    }
    return NULL;
}
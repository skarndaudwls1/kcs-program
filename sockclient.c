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

#define 		buffer_size 1024

int         client_socket;
volatile int client_running = 1;
struct  		sockaddr_in server_address;
char 				recv_msg[buffer_size];
char        send_msg[buffer_size];

void* client_recv_thread(void* arg); //thread 함수 선언

int main(int argc, char* argv[])
{
    pthread_t		client_recv_thread_id;

    //인자 잘못 입력 시 Error
    if (argc != 3) {
        printf("Usege : FILENAME [IP] [PORT]\n");
        exit(0);
    }

    //client 소켓 생성
    client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) {
        perror("socket error");
    }
    else {
        printf("Complete Socket Creation\n");
    }

    //서버로 부터 받은 ip. port 저장
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = inet_addr(argv[1]);
    server_address.sin_port = htons(atoi(argv[2]));


    //서버로 연결 요청
    if (connect(client_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
        perror("connect fail");
        exit(0);
    }
    else {
        printf("Connection with Server Successful\n");
    }


    //수신 thread는 한 번만 생성
    pthread_create(&client_recv_thread_id, NULL, client_recv_thread, (void*)&client_socket);
    pthread_detach(client_recv_thread_id);

    while (1) {
        if (fgets(send_msg, sizeof(send_msg), stdin) == NULL)
            break;
        send(client_socket, send_msg, strlen(send_msg), 0); 	//입력한 길이만큼만 전송
        if ((strcmp(send_msg, "exit\n") == 0)) {
            printf("client stop\n");
            break;
        }
    }
    client_running = 0;
    shutdown(client_socket, SHUT_RDWR);
    close(client_socket);
    return 0;
}

void* client_recv_thread(void* arg) { //thread 구성
    int n;
    while (1) {
        n = recv(client_socket, recv_msg, sizeof(recv_msg) - 1, 0);
        if (n <= 0) {
            if (!client_running)	//client가 정상 종료한 경우는 에러 아님
                break;
            if (n == 0)
                printf("Server disconnected\n");
            else
                perror("Failed to receive message from server");
            exit(0);
        }
        recv_msg[n] = '\0';	//recv는 널 종료를 보장하지 않음
        printf("[SERVER] : %s\n", recv_msg);
    }
    return NULL;
}
#include <sys/socket.h>
#include <unistd.h>
#include <sys/types.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>

#define 		buffer_size 10

int         client_socket;
struct      sockaddr_in client_address;
struct      sockaddr_in receive_client_address;
int         client_address_size = sizeof(client_address);
char 				recv_msg[buffer_size];

void tps_recv(void);

int main(int argc, char* argv[])
{
    int         server_socket;
    struct      sockaddr_in server_address;

    //인자 잘못 입력 시 Error
    if (argc != 2) {
        printf("Usege : FILENAME [PORT]\n");
        exit(0);
    }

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
    server_address.sin_port = htons(atoi(argv[1]));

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

    while (1) {
        client_socket = accept(server_socket, (struct sockaddr*)&client_address, &client_address_size);
        if (client_socket < 0) {
            perror("Client connection acceptance failed\n");
        }
        else {
            printf("Connection with Client Successful\n");
        }
        //접속 한 client 정보 가져오기
        if (getpeername(client_socket, (struct sockaddr*)&receive_client_address, &client_address_size) < 0) {
            perror("getpeername() error");
            exit(0);
        }
        printf("============================================\n");
        printf("Connect IP : %s PORT : %d\n", inet_ntoa(receive_client_address.sin_addr), ntohs(receive_client_address.sin_port));
        printf("============================================\n");

        while (1) {
            if (recv(client_socket, recv_msg, sizeof(recv_msg), 0) < 0) {
                perror("Failed to receive message from client");
                exit(0);
            }
            printf("[%s %d] : %s\n", inet_ntoa(receive_client_address.sin_addr), ntohs(receive_client_address.sin_port), recv_msg);
            if ((strcmp(recv_msg, "start") == 0)) {
                tps_recv();
            }
            if ((strcmp(recv_msg, "exit") == 0)) {
                break;
            }
        }
    }

    close(client_socket);
    close(server_socket);
    return 0;
}

void tps_recv(void) {
    int 				recv_count = 1;
    time_t			time_t;
    struct tm*  time_s;
    clock_t			start, end;
    double 			tps, processing_time;

    start = time(NULL);
    while (1) {
        if (recv(client_socket, recv_msg, sizeof(recv_msg), 0) < 0) {
            perror("Failed to receive message from client");
            exit(0);
        }
        else {
            time_t = time(NULL);
            time_s = localtime(&time_t);
            printf("[%04d-%02d-%02d  %02d:%02d:%02d] [msg : %s] [count : %d]\n",
                time_s->tm_year + 1900, time_s->tm_mon + 1, time_s->tm_mday, time_s->tm_hour, time_s->tm_min, time_s->tm_sec, recv_msg, recv_count);
            recv_count++;
            if ((strcmp(recv_msg, "tps exit") == 0)) {
                break;
            }
        }
    }
    end = time(NULL);
    processing_time = difftime(end, start);;
    tps = (double)recv_count / processing_time;
    printf("Processing time : %lf\n", processing_time);
    printf("[Processing count : %d] [Processing time : %.2lf] [TPS : %.2lf]\n", recv_count, processing_time, tps);

    return;
}
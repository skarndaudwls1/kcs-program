//gcc net24recv.c -o net24recv
#include <sys/socket.h>
#include <unistd.h>
#include <sys/types.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>

int         client_socket;
struct  		sockaddr_in server_address;
char 				recv_msg_station[17];
char 				recv_msg[1024];
clock_t			start, end;

void tps_recv(void);

int main(int argc, char* argv[])
{
    //인자 잘못 입력 시 Error
    int i;
    if (argc != 3) {
        printf("사용법 : ./net24recv [ip] [port]\n");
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
        if (recv(client_socket, recv_msg, sizeof(recv_msg), 0) < 0) {
            perror("클라이언트로부터 메시지 받기 실패");
            exit(0);
        }
        else {
            printf("%s\n", recv_msg);
            if ((strcmp(recv_msg, "exit") == 0)) {
                break;
            }
            if ((strncmp(recv_msg, "tps ", 4) == 0)) {
                tps_recv();
            }
            memset(recv_msg, 0, strlen(recv_msg));
        }
    }

    close(client_socket);
    return 0;
}

void tps_recv(void) {
    int 				recv_count = 1;
    time_t			t;
    struct tm* time_s;
    double 			tps;
    int					processing_time;

    start = time(NULL);
    while (1) {
        if (recv(client_socket, recv_msg, sizeof(recv_msg), 0) < 0) {
            perror("클라이언트로 메시지 보내기 실패");
            exit(0);
        }
        else {
            t = time(NULL);
            time_s = localtime(&t);

            printf("[%04d-%02d-%02d %02d:%02d:%02d] [받은 메시지 : %s] [COUNT : %d]\n",
                time_s->tm_year + 1900, time_s->tm_mon + 1, time_s->tm_mday, time_s->tm_hour, time_s->tm_min, time_s->tm_sec, recv_msg, recv_count);
            recv_count++;
            if ((strcmp(recv_msg, "tps exit") == 0)) {
                break;
            }
        }
    }
    end = time(NULL);
    processing_time = difftime(end, start);
    --recv_count;
    tps = (double)recv_count / processing_time;
    printf("[총 처리건수 : %d] [총 처리시간 : %d초] [TPS : %.2lf]\n", recv_count, processing_time, tps);

    return;
}
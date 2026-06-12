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
        int client_socket;
        struct sockaddr_in server_address;

        //int endian = htonl(0x12345678);
        int endiansend = 0x12345678;
        char *endian = (char*)&endiansend;

        //Client 소켓 생성
        client_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (client_socket < 0) {
                perror("socket error");
        }
        else {
                printf("Complete Socket Creation\n");
        }

        //서버로 부터 받은 ip. port
        memset(&server_address, 0, sizeof(server_address));
        server_address.sin_family = AF_INET;
        server_address.sin_addr.s_addr = inet_addr(argv[1]);
        server_address.sin_port = htons(5149);

        //서버로 연결 요청
        if (connect(client_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
                perror("connect fail");
                exit(0);
        }
        else {
                printf("Connection with Server Successful\n");
        }
/*
        //연결이 성공 되면 Server에 메시지 보내기
        if (send(client_socket, (void *)&endian, sizeof(int), 0) < 0) {
                perror("Client에서 Server로 메시지 보내기 실패");
                exit(0);
        }
        else {
                printf("Server로 message 보내기 성공\n");
        }
*/
        //연결이 성공 되면 Server에 메시지 보내기
        if (write(client_socket, endian, sizeof(endian)) < 0) {
                perror("Failed to send message from client to server");
                exit(0);
        }
        else {
                printf("Message sent to server successfully\n");
        }
        close(client_socket);

        return 0;
}

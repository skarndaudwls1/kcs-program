/*
 * Prognosis_Socket_Server.c - TCP 수신 서버 (로그 파일 기록 버전)
 *
 * 빌드: gcc -O2 -Wall -o Prognosis_Socket_Server Prognosis_Socket_Server.c
 * 사용: ./Prognosis_Socket_Server <PORT> [LOGFILE]
 * 예시: ./Prognosis_Socket_Server 5000
 *       (로그는 기본적으로 /var/log/prognosis.log 에 기록,
 *        두 번째 인자로 다른 경로 지정 가능)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define RECV_BUF_SIZE   4096
#define BACKLOG         5
#define LOG_FILE        "/var/log/prognosis.log"

static volatile sig_atomic_t g_running = 1;
static FILE *g_logfp = NULL;

static void signal_handler(int sig)
{
    (void)sig;
    g_running = 0;
}

/* stdout과 로그 파일에 동시에 출력 */
static void log_printf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);

    if (g_logfp) {
        va_start(ap, fmt);
        vfprintf(g_logfp, fmt, ap);
        va_end(ap);
    }
}

static void log_flush(void)
{
    fflush(stdout);
    if (g_logfp)
        fflush(g_logfp);
}

static void get_timestamp(char *buf, int len)
{
    time_t now;
    struct tm *tm;
    now = time(NULL);
    tm = localtime(&now);
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", tm);
}

static void print_message(const char *client_ip, int client_port,
                           const unsigned char *data, int len)
{
    char ts[32];
    int i;
    int line_start = 1;     /* 새 줄 시작 시 접두어 출력 */
    get_timestamp(ts, sizeof(ts));

    for (i = 0; i < len; i++) {
        unsigned char c = data[i];
        if (c == '\r')
            continue;
        if (c == '\n') {
            if (!line_start)
                log_printf("\n");
            line_start = 1;
            continue;
        }
        if (line_start) {
            log_printf("[%s] %s:%d TEXT: ", ts, client_ip, client_port);
            line_start = 0;
        }
        log_printf("%c", (c >= 0x20 && c <= 0x7E) ? c : '.');
    }
    if (!line_start)
        log_printf("\n");
    log_flush();
}

int main(int argc, char *argv[])
{
    int server_sock, client_sock;
    int port, optval, n;
    struct sockaddr_in saddr, caddr;
    socklen_t clen;
    unsigned char buf[RECV_BUF_SIZE];
    char client_ip[INET_ADDRSTRLEN];
    int client_port;
    char ts[32];
    struct sigaction sa;
    const char *log_path;

    if (argc != 2 && argc != 3) {
        fprintf(stderr, "Usage: %s <PORT> [LOGFILE]\n", argv[0]);
        return 1;
    }

    /* 포트 유효성 검사 */
    port = atoi(argv[1]);
    if (port <= 0 || port > 65535) {
        fprintf(stderr, "Invalid port: %s (valid range: 1~65535)\n", argv[1]);
        return 1;
    }

    /* 로그 파일 열기 (append) */
    log_path = (argc == 3) ? argv[2] : LOG_FILE;
    g_logfp = fopen(log_path, "a");
    if (g_logfp == NULL) {
        fprintf(stderr, "Cannot open log file %s: %s\n",
                log_path, strerror(errno));
        return 1;
    }

    /* signal */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    /* server socket */
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("socket");
        return 1;
    }

    optval = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

    memset(&saddr, 0, sizeof(saddr));
    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = htonl(INADDR_ANY);
    saddr.sin_port = htons(port);

    if (bind(server_sock, (struct sockaddr *)&saddr, sizeof(saddr)) < 0) {
        perror("bind");
        close(server_sock);
        return 1;
    }

    if (listen(server_sock, BACKLOG) < 0) {
        perror("listen");
        close(server_sock);
        return 1;
    }

    get_timestamp(ts, sizeof(ts));
    log_printf("[%s] Server started on port %d (log: %s)\n\n",
               ts, port, log_path);
    log_flush();

    /* main loop */
    while (g_running) {
        clen = sizeof(caddr);
        client_sock = accept(server_sock, (struct sockaddr *)&caddr, &clen);
        if (client_sock < 0) {
            if (!g_running) break;
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        inet_ntop(AF_INET, &caddr.sin_addr, client_ip, sizeof(client_ip));
        client_port = ntohs(caddr.sin_port);

        /* connected/disconnected 로그 필요시 아래 주석 해제
        get_timestamp(ts, sizeof(ts));
        log_printf("[%s] Client connected: %s:%d\n", ts, client_ip, client_port);
        */

        /* recv loop */
        while (g_running) {
            n = recv(client_sock, buf, sizeof(buf), 0);
            if (n < 0) {
                if (errno == EINTR) continue;
                perror("recv");
                break;
            }
            if (n == 0) {
                /* disconnected 로그 필요시 아래 주석 해제
                get_timestamp(ts, sizeof(ts));
                log_printf("[%s] Client disconnected: %s:%d\n\n",
                           ts, client_ip, client_port);
                */
                break;
            }
            print_message(client_ip, client_port, buf, n);
        }

        close(client_sock);
    }

    close(server_sock);
    get_timestamp(ts, sizeof(ts));
    log_printf("[%s] Server stopped\n", ts);
    log_flush();
    fclose(g_logfp);
    return 0;
}

/*
 * card_tps_bench.c - 카드 승인 시뮬레이션 부하/TPS 측정 도구 (요청→응답 왕복 + 랜덤 변동)
 *
 * 이미 떠 있는 서버에 클라이언트로 접속한 뒤,
 * "요청 1줄 전송 → 응답 1줄 수신" 을 한 건의 거래(transaction)로 처리한다.
 * 목표 TPS를 수 초마다 무작위로 바꿔 실제 카드 승인처럼 부하가 출렁이게 하고,
 * 1초 단위로 TPS를 측정하여 평균/최대/최소 TPS 와 응답지연(latency)을 집계한다.
 * Ctrl+C 를 누르면 최종 리포트를 출력하고 종료.
 *
 * 빌드:  gcc -O2 -o card_tps_bench card_tps_bench.c -lpthread
 *
 * 실행:
 *   ./card_tps_bench <서버IP> <포트> [최대TPS]
 *   예) ./card_tps_bench 127.0.0.1 9000          # 최대TPS 기본 2000
 *   예) ./card_tps_bench 127.0.0.1 9000 5000     # 목표 TPS가 500~5000 사이에서 변동
 *
 * 인자가 부족하면 IP/포트는 직접 입력받는다.
 *
 * 전제: 서버는 요청 1줄마다 응답 1줄(\n 종료)을 돌려준다고 가정한다(1:1).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <arpa/inet.h>
#include <sys/socket.h>

static volatile sig_atomic_t running = 1;   /* Ctrl+C 가 들어오면 0 */

/* ===== 공유 카운터 ===== */
static atomic_ullong completed   = 0;          /* 완료된 거래 수 */
static atomic_ullong lat_sum_us  = 0;          /* 응답지연 합(us) */
static atomic_ullong lat_max_us  = 0;          /* 최대 응답지연(us) */
static atomic_ullong lat_min_us  = ULLONG_MAX; /* 최소 응답지연(us) */

/* 통계 스레드가 채우는 TPS 집계 (단일 작성자) */
static unsigned long long peak_tps = 0;
static unsigned long long min_tps  = ULLONG_MAX;

/* ===== 유틸 ===== */
static void on_sigint(int sig)
{
    (void)sig;
    running = 0;
    const char *msg = "\n[종료 신호 감지 - 리포트 생성 중...]\n";
    ssize_t r = write(STDOUT_FILENO, msg, strlen(msg));
    (void)r;
}

static unsigned long long now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000ull + ts.tv_nsec / 1000;
}

static void atomic_max_ull(atomic_ullong *t, unsigned long long v)
{
    unsigned long long cur = atomic_load_explicit(t, memory_order_relaxed);
    while (v > cur &&
           !atomic_compare_exchange_weak_explicit(t, &cur, v,
                memory_order_relaxed, memory_order_relaxed)) { }
}

static void atomic_min_ull(atomic_ullong *t, unsigned long long v)
{
    unsigned long long cur = atomic_load_explicit(t, memory_order_relaxed);
    while (v < cur &&
           !atomic_compare_exchange_weak_explicit(t, &cur, v,
                memory_order_relaxed, memory_order_relaxed)) { }
}

/* 요청에 넣을 임의 메시지 후보 */
static const char *samples[] = {
    "APPROVE CARD=4*** AMT=12000",
    "APPROVE CARD=5*** AMT=3500",
    "APPROVE CARD=3*** AMT=99000",
    "APPROVE CARD=4*** AMT=250",
    "APPROVE CARD=6*** AMT=47800",
    "APPROVE CARD=5*** AMT=1000000",
};
static const int sample_count = sizeof(samples) / sizeof(samples[0]);

/* ===== 라인 단위 리더 (응답 1줄 수신용) ===== */
typedef struct {
    int  fd;
    char buf[8192];
    int  len;   /* 버퍼에 담긴 바이트 */
    int  pos;   /* 다음에 읽을 위치 */
} reader_t;

/* 한 줄(\n 포함)을 소비하면 1, 연결 종료/오류면 0 반환 */
static int read_line(reader_t *r)
{
    for (;;) {
        while (r->pos < r->len) {
            if (r->buf[r->pos++] == '\n')
                return 1;
        }
        ssize_t n = recv(r->fd, r->buf, sizeof(r->buf), 0);
        if (n <= 0)
            return 0;
        r->len = (int)n;
        r->pos = 0;
    }
}

/* ===== 통계 스레드: 1초마다 현재 TPS / 평균 latency 출력 ===== */
static void *stats_loop(void *arg)
{
    (void)arg;
    unsigned long long last_done = 0;
    long sec = 0;

    while (running) {
        sleep(1);
        if (!running) break;

        unsigned long long done = atomic_load_explicit(&completed, memory_order_relaxed);
        unsigned long long lsum = atomic_load_explicit(&lat_sum_us, memory_order_relaxed);

        unsigned long long tps = done - last_done;
        last_done = done;

        if (tps > peak_tps) peak_tps = tps;
        if (tps < min_tps)  min_tps  = tps;

        double avg_lat_ms = done ? (double)lsum / done / 1000.0 : 0.0;

        printf("[%lds] TPS=%llu | 누적 %llu건 | 평균지연 %.2f ms\n",
               ++sec, tps, done, avg_lat_ms);
        fflush(stdout);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    signal(SIGINT, on_sigint);
    signal(SIGPIPE, SIG_IGN);

    char ip[64] = {0};
    int  port   = 0;
    unsigned long long tps_high = 2000;   /* 목표 TPS 상한 (기본값) */

    if (argc >= 3) {
        strncpy(ip, argv[1], sizeof(ip) - 1);
        port = atoi(argv[2]);
        if (argc >= 4) {
            long h = atol(argv[3]);
            if (h > 0) tps_high = (unsigned long long)h;
        }
    } else {
        printf("접속할 서버 IP: ");
        if (scanf("%63s", ip) != 1) return 1;
        printf("포트 번호: ");
        if (scanf("%d", &port) != 1) return 1;
    }
    unsigned long long tps_low = tps_high / 10;   /* 하한 = 상한의 1/10 */
    if (tps_low < 1) tps_low = 1;

    /* 소켓 생성 & 접속 */
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); return 1; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) <= 0) {
        fprintf(stderr, "잘못된 IP 주소: %s\n", ip);
        close(sock); return 1;
    }

    printf("[%s:%d] 로 접속 시도 중...\n", ip, port);
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect"); close(sock); return 1;
    }
    printf("연결됨! 목표 TPS %llu~%llu 사이로 변동시키며 측정합니다. (종료: Ctrl+C)\n\n",
           tps_low, tps_high);

    reader_t rd = { .fd = sock, .len = 0, .pos = 0 };
    unsigned int seed = (unsigned int)now_us() ^ (unsigned int)getpid();

    pthread_t stid;
    pthread_create(&stid, NULL, stats_loop, NULL);

    unsigned long long start_us = now_us();

    /* 현재 목표 TPS와 다음 변경 시점 */
    unsigned long long target = tps_low + rand_r(&seed) % (tps_high - tps_low + 1);
    unsigned long long next_change = now_us() + (1 + rand_r(&seed) % 4) * 1000000ull;

    char out[256];
    unsigned long long n = 0;

    while (running) {
        unsigned long long t = now_us();

        /* 수 초마다 목표 TPS를 무작위로 변경 (랜덤 변동) */
        if (t >= next_change) {
            target = tps_low + rand_r(&seed) % (tps_high - tps_low + 1);
            next_change = t + (1 + rand_r(&seed) % 4) * 1000000ull;
        }

        /* 요청 전송 */
        const char *m = samples[rand_r(&seed) % sample_count];
        int len = snprintf(out, sizeof(out), "REQ#%llu %s\n", ++n, m);

        unsigned long long t0 = now_us();
        ssize_t off = 0;
        while (off < len && running) {
            ssize_t w = send(sock, out + off, len - off, 0);
            if (w < 0) { running = 0; break; }
            off += w;
        }
        if (off != len) break;

        /* 응답 1줄 수신 = 거래 완료 */
        if (!read_line(&rd)) {
            printf("\n[서버 연결 종료 또는 응답 없음]\n");
            running = 0;
            break;
        }
        unsigned long long lat = now_us() - t0;

        /* 집계 */
        atomic_fetch_add_explicit(&completed,  1,   memory_order_relaxed);
        atomic_fetch_add_explicit(&lat_sum_us, lat, memory_order_relaxed);
        atomic_max_ull(&lat_max_us, lat);
        atomic_min_ull(&lat_min_us, lat);

        /* 목표 TPS에 맞춰 페이싱 (지터 0.5~1.5배) */
        double interval_us = 1000000.0 / (double)target;
        double jitter = 0.5 + (double)rand_r(&seed) / (double)RAND_MAX;  /* 0.5~1.5 */
        long sleep_us = (long)(interval_us * jitter) - (long)lat;
        if (sleep_us > 0)
            usleep((useconds_t)sleep_us);
    }

    unsigned long long elapsed_us = now_us() - start_us;

    running = 0;
    shutdown(sock, SHUT_RDWR);
    pthread_join(stid, NULL);
    close(sock);

    /* ===== 최종 리포트 ===== */
    unsigned long long done = atomic_load(&completed);
    unsigned long long lsum = atomic_load(&lat_sum_us);
    unsigned long long lmax = atomic_load(&lat_max_us);
    unsigned long long lmin = atomic_load(&lat_min_us);
    double elapsed_s = elapsed_us / 1000000.0;

    printf("\n================ 측정 리포트 ================\n");
    printf("측정 시간    : %.2f 초\n", elapsed_s);
    printf("총 완료 거래 : %llu 건\n", done);
    if (elapsed_s > 0)
        printf("평균 TPS     : %.1f (전체 거래 / 시간)\n", done / elapsed_s);
    if (peak_tps > 0)
        printf("최대 TPS     : %llu (1초 구간 최고치)\n", peak_tps);
    if (min_tps != ULLONG_MAX)
        printf("최소 TPS     : %llu (1초 구간 최저치)\n", min_tps);
    if (done > 0) {
        printf("평균 지연    : %.3f ms\n", (double)lsum / done / 1000.0);
        printf("최대 지연    : %.3f ms\n", lmax / 1000.0);
        printf("최소 지연    : %.3f ms\n", lmin / 1000.0);
    }
    printf("=============================================\n");
    return 0;
}

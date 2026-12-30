/* probe_zellend - laesst zellend.c am PC gegen ein nachgebautes can1 laufen, mit dem Verhalten der Headunit:
 * can1 ist DOWN, bind() klappt, der erste recv() meldet einmal ENETDOWN, danach kommen die Frames eines Mitschnitts.
 * Bauen: zig cc -I<ordner von zellend.c> -DPROGRAMM='"zellend.c"' probe_zellend.c    Aufruf: probe <mitschnitt> [eff] */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

/* --- was Windows fehlt, als Attrappe ------------------------------------------------------------------------- */
#define PF_CAN 29
#define AF_CAN 29
#define CAN_RAW 1
#define SOL_CAN_RAW 101
#define CAN_RAW_FILTER 1
#define SOCK_RAW 3
#define SOCK_CLOEXEC 0
#define SOCK_NONBLOCK 0
#define POLLIN 1
#define CAN_SFF_MASK 0x7FFu
#define CAN_EFF_MASK 0x1FFFFFFFu
#define CAN_EFF_FLAG 0x80000000u
#define CAN_RTR_FLAG 0x40000000u
#undef CLOCK_BOOTTIME
#define CLOCK_BOOTTIME 7
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef SIGHUP
#define SIGHUP 1
#endif
struct can_frame { uint32_t can_id; uint8_t can_dlc, r[3]; uint8_t data[8]; };
struct can_filter { uint32_t can_id, can_mask; };
struct sockaddr { int x; };
struct sockaddr_can { int can_family, can_ifindex; };
struct pollfd { int fd; short events, revents; };
struct sigaction { void (*sa_handler)(int); };

static int64_t uhr = 1000000, schluss;
static struct { int64_t t; struct can_frame f; } *fr;
static int nfr, pos, offen, down, binds, dateien, can1, nfilter;
static struct can_filter filter[8];
static char letzte[16384];
static volatile sig_atomic_t *stopp;

static int64_t naechster_frame(void) {
    for (; pos < nfr; pos++) {
        if (fr[pos].t < uhr - 200) continue; /* solange niemand zuhoert, sind sie verloren */
        for (int i = 0; i < nfilter; i++)
            if ((fr[pos].f.can_id & filter[i].can_mask) == (filter[i].can_id & filter[i].can_mask)) return fr[pos].t;
    }
    return INT64_MAX;
}
static void weiter(int64_t ms) { uhr += ms; if (uhr >= schluss) *stopp = 1; }
static int f_clock(int c, struct timespec *t) { (void)c; t->tv_sec = uhr / 1000; t->tv_nsec = (long)(uhr % 1000) * 1000000; return 0; }
static unsigned f_index(const char *n) { return strcmp(n, "can1") == 0 ? 4 : 0; }
static int f_socket(int a, int b, int c) { (void)a; (void)b; (void)c; offen = 1; return 9; }
static int f_setsockopt(int s, int l, int o, const void *p, unsigned n) {
    (void)s; (void)l; (void)o; nfilter = (int)(n / sizeof *filter); memcpy(filter, p, n); return 0;
}
static int f_bind(int s, struct sockaddr *a, unsigned n) { (void)s; (void)a; (void)n; binds++; down = 1; return 0; }
static int f_poll(struct pollfd *p, int n, int ms) {
    (void)p; (void)n;
    if (down) return 1;
    int64_t t = naechster_frame();
    if (t <= uhr) return 1;
    if (t - uhr < ms) { weiter(t - uhr); return 1; }
    weiter(ms);
    return 0;
}
static long long f_recv(int s, void *b, size_t n, int fl) {
    (void)s; (void)fl;
    if (down) { down = 0; errno = ENETDOWN; return -1; }
    if (naechster_frame() > uhr) { errno = EAGAIN; return -1; }
    memcpy(b, &fr[pos++].f, n);
    return (long long)n;
}
/* Das Tagebuch im "Dauerspeicher": 5 = Werte, 6 = Tagebuch schreiben, 7 = Tagebuch lesen */
static char fest[400000], neu[400000];
static int gelesen, gesichert, festda, wanduhr = 1798658324; /* 30.12.2026 19:18:44 UTC */
static int f_open(const char *p, int fl, ...) {
    if (!strstr(p, "tagebuch")) return 5;
    if (fl & (O_WRONLY | O_RDWR)) return 6;
    if (!festda) { errno = ENOENT; return -1; }
    gelesen = 0;
    return 7;
}
static long long f_write(int fd, const void *b, size_t n) { char *z = fd == 5 ? letzte : neu; memcpy(z, b, n); z[n] = 0; return (long long)n; }
static long long f_read(int fd, void *b, size_t n) {
    size_t da = strlen(fest) - (size_t)gelesen;
    (void)fd;
    if (n > da) n = da;
    if (n > 100) n = 100; /* in Haeppchen */
    memcpy(b, fest + gelesen, n);
    gelesen += (int)n;
    return (long long)n;
}
static long long f_time(void *p) { (void)p; return wanduhr + (uhr - 1000000) / 1000; }
static struct tm *f_localtime(const time_t *s, struct tm *d) { time_t x = *s + 3600; *d = *gmtime(&x); return d; }
static int f_close(int fd) { if (fd == 9) offen = 0; return 0; }
static int f_rename(const char *a, const char *b) {
    (void)a;
    if (strstr(b, "/rw_data/")) { strcpy(fest, neu); festda = 1; gesichert++; return 0; }
    if (strstr(b, "tagebuch")) return 0;
    dateien++; can1 += strstr(letzte, "\"can\":1") != NULL;
    return 0;
}
static int f_ok(void) { return 0; }

#define clock_gettime f_clock
#define if_nametoindex f_index
#define socket f_socket
#define setsockopt f_setsockopt
#define bind(s, a, n) f_bind(s, a, (unsigned)(n))
#define poll f_poll
#define recv f_recv
#define open f_open
#define write f_write
#define read f_read
#define fsync(a) f_ok()
#define setenv(a, b, c) f_ok()
#define tzset() f_ok()
#define time f_time
#define localtime_r f_localtime
#define close f_close
#define rename f_rename
#define mkdir(a, b) f_ok()
#define unlink(a) f_ok()
#define umask(a) f_ok()
#define setxattr(a, b, c, d, e) f_ok()
#define sigaction(a, b, c) f_ok()
#define usleep(us) weiter((us) / 1000)
#define STICK_H /* der Export laeuft nur auf echtem Linux, siehe probe_linux.sh */
#define stick_takt(a, b, c) ((void)0)
#define main zellend_main
#include PROGRAMM
#undef main

int main(int argc, char **argv) {
    char z[256];
    int h, m, s, ms, max = 0;
    int64_t erst = -1;
    FILE *f = argc > 1 ? fopen(argv[1], "r") : NULL;
    if (!f) return 1;
    while (fgets(z, sizeof z, f)) {
        unsigned id, x[8];
        int k = sscanf(z, "%d:%d:%d.%d RX 0x%x %x %x %x %x %x %x %x %x", &h, &m, &s, &ms, &id, x, x + 1, x + 2, x + 3, x + 4, x + 5, x + 6, x + 7);
        if (k < 6) continue;
        if (nfr == max) fr = realloc(fr, (size_t)(max = max ? max * 2 : 4096) * sizeof *fr);
        int64_t t = (int64_t)((h * 60 + m) * 60 + s) * 1000 + ms;
        if (erst < 0) erst = t;
        memset(&fr[nfr], 0, sizeof *fr);
        fr[nfr].t = t - erst + uhr + 500;
        fr[nfr].f.can_id = id | (argc > 2 ? CAN_EFF_FLAG : 0);
        fr[nfr].f.can_dlc = (uint8_t)(k - 5);
        for (int i = 0; i < k - 5; i++) fr[nfr].f.data[i] = (uint8_t)x[i];
        nfr++;
    }
    fclose(f);
    schluss = fr[nfr - 1].t + 500;
    stopp = &ende;
    if (argc > 3) { strcpy(fest, "Datum;SOH %\n2026-11-02;96;4;18;3512;4101;6;19;71,5;35000\n2026-12-30;95;9;11;3900;3910;;;;\n"); festda = 1; }
    zellend_main();
    printf("Tagebuch %d-mal gesichert:\n%s", gesichert, fest);
    printf("can1 geoeffnet: %d-mal | Dateien: %d, davon mit can:1: %d\n", binds, dateien, can1);
    printf("letzter Stand: %.230s\n", letzte);
    return 0;
}

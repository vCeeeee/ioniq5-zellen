/* zellend - liest die Akku-Frames auf can1 mit und schreibt sie jede Sekunde nach /tmp/zellen/werte.json.
 * Dazu das Akku-Tagebuch: eine Zeile je Tag in /rw_data/zellen/tagebuch.csv, Kopie fuer die Seite in /tmp/zellen.
 *
 * Nur Lesen: Das Programm oeffnet can1 zum Empfangen und ruft nirgends send/write auf diesem Socket auf.
 * Der Kernel reicht dank Filter nur die gebrauchten IDs durch. Kein Netzwerk nach aussen; auf 127.0.0.1 wartet nur der
 * Knopf "Auf USB" (stick.h).
 */
#define _GNU_SOURCE
#include "tagebuch.h"
#include "stick.h"

#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>
#include <linux/can.h>
#include <linux/can/raw.h>

#define ORDNER "/tmp/zellen"
#define DATEI  ORDNER "/werte.json"
#define NEU    ORDNER "/werte.neu"
#define BUCH_ORDNER "/rw_data/zellen" /* ausserhalb von IONIQ Tools, uebersteht Updates; zellen-entfernen.sh loescht es */
#define BUCH_DATEI  BUCH_ORDNER "/tagebuch.csv"
#define BUCH_ZEIGEN ORDNER "/tagebuch.csv"

static volatile sig_atomic_t ende;
static void bei_ende(int s) { (void)s; ende = 1; }

/* Laeuft auch im Standby des Geraets weiter, sonst saehen alte Werte nach dem Aufwachen frisch aus */
static int64_t jetzt_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_BOOTTIME, &t) != 0) clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000 + 1; /* nie 0: das heisst "nie" */
}

static int can_auf(void) {
    static const uint32_t ids[] = {0x057, 0x2FB, 0x237, 0x2FC, 0x236, 0x25C, 0x364, 0x25D};
    struct can_filter f[sizeof ids / sizeof *ids];
    struct sockaddr_can a;
    unsigned nr = if_nametoindex("can1");
    if (!nr) return -1;
    int s = socket(PF_CAN, SOCK_RAW | SOCK_CLOEXEC | SOCK_NONBLOCK, CAN_RAW);
    if (s < 0) return -1;
    for (size_t i = 0; i < sizeof ids / sizeof *ids; i++) {
        f[i].can_id = ids[i];
        f[i].can_mask = CAN_EFF_MASK | CAN_RTR_FLAG; /* egal, ob der Treiber die ID als kurz oder lang markiert */
    }
    memset(&a, 0, sizeof a);
    a.can_family = AF_CAN;
    a.can_ifindex = (int)nr;
    if (setsockopt(s, SOL_CAN_RAW, CAN_RAW_FILTER, f, sizeof f) != 0 || bind(s, (struct sockaddr *)&a, sizeof a) != 0) {
        close(s);
        return -1;
    }
    return s;
}

/* Smack-Zeichen, damit die Home-App die Datei lesen darf. Ohne Smack schlaegt das fehl und ist egal. */
static void lesbar(const char *pfad) { (void)setxattr(pfad, "security.SMACK64", "_", 1, 0); }

/* Erst daneben schreiben, dann umbenennen: niemand sieht je eine halbe Datei. fest = uebersteht Stromausfall */
static int datei(const char *neu, const char *pfad, const char *b, size_t n, int fest) {
    int fd = open(neu, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd < 0) return 0;
    int ok = write(fd, b, n) == (ssize_t)n;
    if (fest && fsync(fd) != 0) ok = 0;
    close(fd);
    lesbar(neu);
    return ok && rename(neu, pfad) == 0;
}

static void schreiben(Zustand *z, int64_t t, int can_ok) {
    static char b[16384];
    size_t n = zustand_json(z, t, can_ok, b, sizeof b);
    if (!n) return;
    if (!datei(NEU, DATEI, b, n, 0) && mkdir(ORDNER, 0755) == 0) lesbar(ORDNER); /* /tmp aufgeraeumt? */
}

/* Heutiges Datum als JJJJMMTT in deutscher Zeit; 0 = Uhr nicht gestellt (das Geraet startet mit 1970) */
static int heute(void) {
    struct tm d;
    time_t s = time(NULL);
    if (s < 1798000000 || !localtime_r(&s, &d)) return 0;
    return (d.tm_year + 1900) * 10000 + (d.tm_mon + 1) * 100 + d.tm_mday;
}

static char buchtext[BUCH_TEXT];

/* Rueckgabe 0: Das Tagebuch ist da, laesst sich aber nicht lesen. Dann nichts ueberschreiben. */
static int buch_laden(Buch *b) {
    int fd = open(BUCH_DATEI, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return errno == ENOENT;
    size_t n = 0;
    ssize_t k;
    while (n < sizeof buchtext - 1 && (k = read(fd, buchtext + n, sizeof buchtext - 1 - n)) > 0) n += (size_t)k;
    close(fd);
    if (k < 0) return 0;
    buchtext[n] = 0;
    buch_lesen(b, buchtext);
    return b->n > 0 || n < sizeof BUCH_KOPF || rename(BUCH_DATEI, BUCH_ORDNER "/tagebuch.kaputt") == 0;
}

static int buch_sichern(const Buch *b, const char *neu, const char *pfad, int fest) {
    size_t n = buch_text(b, buchtext, sizeof buchtext);
    return n && datei(neu, pfad, buchtext, n, fest);
}

int main(void) {
    static Zustand z;
    static Buch buch;
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = bei_ende;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGHUP, SIG_IGN);
    umask(022);
    if (mkdir(ORDNER, 0755) == 0 || errno == EEXIST) lesbar(ORDNER);

    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); /* die Uhr des Geraets laeuft auf UTC */
    tzset();
    if (mkdir(BUCH_ORDNER, 0755) == 0) lesbar(BUCH_ORDNER);
    int buch_ok = buch_laden(&buch), gesichert = buch.stand, gezeigt = -1;
    int64_t sichern = jetzt_ms() + 90000; /* bis dahin ist die erste ruhige Minute drin */

    zustand_neu(&z);
    int s = -1;
    int64_t naechster = 0, versuch = 0;
    while (!ende) {
        int64_t t = jetzt_ms();
        if (s < 0 && t >= versuch) {
            s = can_auf();
            versuch = t + 5000;
        }
        if (t >= naechster) {
            zustand_takt(&z, t);
            schreiben(&z, t, s >= 0);
            buch_takt(&buch, &z, t, heute());
            if (gezeigt != buch.stand && buch_sichern(&buch, ORDNER "/tagebuch.neu", BUCH_ZEIGEN, 0)) gezeigt = buch.stand;
            if (buch_ok && gesichert != buch.stand && t >= sichern) {
                if (buch_sichern(&buch, BUCH_ORDNER "/tagebuch.neu", BUCH_DATEI, 1)) gesichert = buch.stand;
                sichern = t + 300000; /* schont den Speicher */
            }
            stick_takt(&buch, buchtext, sizeof buchtext);
            naechster = t + 1000;
        }
        if (s < 0) {
            usleep(500000);
            continue;
        }
        struct pollfd p = {.fd = s, .events = POLLIN};
        int warten = (int)(naechster - t);
        if (poll(&p, 1, warten < 1 ? 1 : warten) <= 0) continue;
        for (int i = 0; i < 200; i++) { /* begrenzt, damit das Schreiben nie verhungert */
            struct can_frame f;
            ssize_t n = recv(s, &f, sizeof f, 0);
            if (n == (ssize_t)sizeof f) {
                zustand_frame(&z, jetzt_ms(), f.can_id & CAN_EFF_MASK, f.can_dlc, f.data);
                continue;
            }
            /* can1 steht auf der Headunit immer auf DOWN und liefert trotzdem: ENETDOWN kommt einmal nach dem Oeffnen
             * und ist harmlos. Wer hier schliesst, oeffnet endlos neu und sieht nie einen Frame (30.12.2026 im Auto). */
            if (n < 0 && errno == ENETDOWN) continue;
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) { /* can1 weg: spaeter neu */
                close(s);
                s = -1;
                versuch = jetzt_ms() + 5000;
            }
            break;
        }
    }
    if (s >= 0) close(s);
    if (buch_ok && gesichert != buch.stand) (void)buch_sichern(&buch, BUCH_ORDNER "/tagebuch.neu", BUCH_DATEI, 1);
    unlink(DATEI);
    return 0;
}

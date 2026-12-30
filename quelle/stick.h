/* stick.h - der Knopf "Auf USB": schreibt das Akku-Tagebuch als zellen-tagebuch.csv auf den eingesteckten USB-Stick.
 *
 * Die Seite darf auf dem Geraet nur lesen. Deshalb nimmt zellend den Knopfdruck auf 127.0.0.1:8795 an, dem Weg, den
 * IONIQ Tools fuer Add-ons vorsieht. Von aussen ist der Port nicht erreichbar, und er kann nur dieses eine.
 * Geschrieben wird in einem Kindprozess: ein langsamer oder abgezogener Stick haelt das Mitlesen nicht auf.
 */
#ifndef STICK_H
#define STICK_H

#include "tagebuch.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#define STICK_PORT 8795
#define STICK_NAME "zellen-tagebuch.csv"

/* Naechster USB-Stick aus dem Text von /proc/mounts, ab *z. Leerzeichen im Namen stehen dort als \040. */
static int stick_naechster(const char **z, char *pfad, size_t platz) {
    while (**z) {
        const char *p = *z, *e = strchr(p, '\n');
        *z = e ? e + 1 : p + strlen(p);
        p = strchr(p, ' ');
        if (!p || p >= *z) continue;
        p++;
        if (strncmp(p, "/media/usb", 10) != 0 && strncmp(p, "/run/media", 10) != 0 && strncmp(p, "/mnt/usb", 8) != 0) continue;
        size_t n = 0;
        while (*p && *p != ' ' && *p != '\n' && n + 1 < platz) {
            if (p[0] == '\\' && p[1] >= '0' && p[1] <= '3' && p[2] >= '0' && p[2] <= '7' && p[3] >= '0' && p[3] <= '7') {
                pfad[n++] = (char)((p[1] - '0') * 64 + (p[2] - '0') * 8 + (p[3] - '0'));
                p += 4;
            } else pfad[n++] = *p++;
        }
        pfad[n] = 0;
        if (*p == ' ') return 1;
    }
    return 0;
}

/* 0 = geschrieben und wirklich auf dem Stick, sonst errno */
static int stick_schreiben(const char *ordner, const char *b, size_t n) {
    char neu[600], ziel[600];
    snprintf(neu, sizeof neu, "%s/zellen-tagebuch.neu", ordner);
    snprintf(ziel, sizeof ziel, "%s/" STICK_NAME, ordner);
    int fd = open(neu, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd < 0) return errno;
    size_t fertig = 0;
    int f = 0;
    while (!f && fertig < n) {
        ssize_t k = write(fd, b + fertig, n - fertig);
        if (k > 0) fertig += (size_t)k;
        else if (k == 0) f = ENOSPC;
        else if (errno != EINTR) f = errno;
    }
    if (!f && fsync(fd) != 0) f = errno;
    if (close(fd) != 0 && !f) f = errno;
    if (!f && rename(neu, ziel) != 0) f = errno;
    if (f) { unlink(neu); return f; }
    fd = open(ordner, O_RDONLY | O_DIRECTORY | O_CLOEXEC); /* auch das Verzeichnis, danach darf der Stick raus */
    if (fd >= 0) {
        if (syncfs(fd) != 0) f = errno;
        close(fd);
    }
    return f;
}

/* Das Auto bindet Sticks teils schreibgeschuetzt ein. IONIQ Tools loest das genauso. */
static void stick_oeffnen(const char *ordner) {
    pid_t k = fork();
    if (k == 0) {
        execlp("mount", "mount", "-o", "remount,rw", ordner, (char *)NULL);
        _exit(127);
    }
    if (k > 0) while (waitpid(k, NULL, 0) < 0 && errno == EINTR) {}
}

static const char *stick_export(const char *b, size_t n) {
    static char m[65536];
    char pfad[512];
    const char *z = m, *antwort = "kein-stick";
    int fd = open("/proc/mounts", O_RDONLY | O_CLOEXEC);
    size_t da = 0;
    ssize_t k;
    if (fd < 0) return "fehler";
    while (da < sizeof m - 1 && (k = read(fd, m + da, sizeof m - 1 - da)) > 0) da += (size_t)k;
    close(fd);
    m[da] = 0;
    while (stick_naechster(&z, pfad, sizeof pfad)) {
        int f = stick_schreiben(pfad, b, n);
        if (f == EROFS) {
            stick_oeffnen(pfad);
            f = stick_schreiben(pfad, b, n);
        }
        if (f == 0) return "ok";
        antwort = f == ENOSPC ? "voll" : f == EROFS || f == EACCES || f == EPERM ? "gesperrt" : "fehler";
    }
    return antwort;
}

/* Der Kopf X-Zellen haelt fremde Webseiten im Browser des Autos fern: sie duerfen ihn nicht mitschicken */
static int stick_gemeint(const char *anfrage) {
    return strncmp(anfrage, "POST /stick ", 12) == 0 && strcasestr(anfrage, "\r\nx-zellen: 1\r\n") != NULL;
}

/* Kindprozess: eine Anfrage beantworten und aufhoeren */
static void stick_antworten(int s, const char *b, size_t n) {
    char a[2048], t[256];
    size_t da = 0;
    ssize_t k;
    struct timeval zeit = {2, 0};
    alarm(20);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &zeit, sizeof zeit);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &zeit, sizeof zeit);
    a[0] = 0;
    while (da < sizeof a - 1 && !strstr(a, "\r\n\r\n") && (k = recv(s, a + da, sizeof a - 1 - da, 0)) > 0) {
        da += (size_t)k;
        a[da] = 0;
    }
    const char *was = !stick_gemeint(a) ? "unbekannt" : n ? stick_export(b, n) : "leer";
    int l = snprintf(t, sizeof t, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %d\r\n"
                     "Connection: close\r\n\r\n{\"stick\":\"%s\"}", (int)strlen(was) + 12, was);
    (void)send(s, t, (size_t)l, MSG_NOSIGNAL);
    shutdown(s, SHUT_WR);
    while (recv(s, a, sizeof a, 0) > 0) {}
    close(s);
}

static int stick_auf(void) {
    struct sockaddr_in a;
    int eins = 1, s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (s < 0) return -1;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(STICK_PORT);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &eins, sizeof eins);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 4) != 0) {
        close(s);
        return -1;
    }
    return s;
}

/* Einmal je Sekunde: Hat jemand den Knopf gedrueckt? Immer nur ein Export zur Zeit. */
static void stick_takt(const Buch *b, char *text, size_t platz) {
    static int hoeren = -1;
    static pid_t kind;
    if (kind > 0 && waitpid(kind, NULL, WNOHANG) != 0) kind = 0;
    if (hoeren < 0) hoeren = stick_auf();
    if (hoeren < 0 || kind > 0) return;
    int s = accept(hoeren, NULL, NULL);
    if (s < 0) return;
    size_t n = b->n ? buch_text(b, text, platz) : 0;
    kind = fork();
    if (kind == 0) {
        close(hoeren);
        stick_antworten(s, text, n);
        _exit(0);
    }
    close(s);
}

#endif

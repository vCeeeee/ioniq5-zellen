/* abspielen - spielt einen CAN-Mitschnitt (…-can1.txt aus IONIQ Tools) durch dieselbe Auswertung wie zellend.
 * Aufruf: abspielen <mitschnitt> [HH:MM:SS]   gibt den Stand zu dieser Uhrzeit (sonst am Ende) als JSON aus. */
#include "zellen_kern.h"

int main(int argc, char **argv) {
    static Zustand z;
    static char b[16384];
    char zeile[256];
    int h, m, s, ms, bis = 1 << 30;
    if (argc < 2) return 2;
    if (argc > 2 && sscanf(argv[2], "%d:%d:%d", &h, &m, &s) == 3) bis = ((h * 60 + m) * 60 + s) * 1000;
    FILE *f = fopen(argv[1], "r");
    if (!f) return 1;
    zustand_neu(&z);
    int64_t t = 0, takt = 0;
    int benutzt = 0;
    while (fgets(zeile, sizeof zeile, f)) {
        unsigned id, x[8];
        int k = sscanf(zeile, "%d:%d:%d.%d RX 0x%x %x %x %x %x %x %x %x %x", &h, &m, &s, &ms, &id,
                       x, x + 1, x + 2, x + 3, x + 4, x + 5, x + 6, x + 7);
        if (k < 6) continue;
        int64_t neu = (int64_t)((h * 60 + m) * 60 + s) * 1000 + ms;
        if (neu > bis) break;
        if (!takt) takt = neu;
        for (; takt <= neu; takt += 1000) zustand_takt(&z, takt);
        t = neu;
        uint8_t d[8] = {0};
        for (int i = 0; i < k - 5; i++) d[i] = (uint8_t)x[i];
        benutzt += zustand_frame(&z, t, id, k - 5, d);
    }
    fclose(f);
    zustand_takt(&z, t);
    if (!zustand_json(&z, t, 1, b, sizeof b)) return 3;
    fputs(b, stdout);
    fprintf(stderr, "%d Frames verwertet, %u Zeichen\n", benutzt, (unsigned)strlen(b));
    return 0;
}

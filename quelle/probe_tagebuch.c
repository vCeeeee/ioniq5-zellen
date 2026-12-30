/* probe_tagebuch - prueft das Akku-Tagebuch. Bau: cc -I. probe_tagebuch.c */
#include "tagebuch.h"
static Zustand z;
static Buch b, c;
static char x[BUCH_TEXT], y[BUCH_TEXT];
static int fehler;
static void soll(const char *fall, int ist, int s) { int ok = ist == s; fehler += !ok; printf("%s  %-62s %d%s\n", ok ? "ok    " : "FEHLER", fall, ist, ok ? "" : " (anders erwartet)"); }
static void sekunden(int64_t *t, int n, int tag, int diff, int ampere, int temp) {
    for (int i = 0; i < n; i++) {
        *t += 1000;
        int volt = (3970 * 2 - diff) * 144 / 200, zmax = 3970, zmin = 3970 - diff;
        uint8_t a[8] = {0, 0, 137, 0, 0, volt & 255, volt >> 8, 0}, d[8] = {zmax & 255, zmax >> 8, zmin & 255, zmin >> 8, 0, 0, 0, 95};
        uint8_t e[8] = {ampere & 255, ampere >> 8 & 255, (uint8_t)temp, (uint8_t)(temp + 3), 0, 0, 0, 159}, r[8] = {0, 0, 0, 0, 100, 64, 0, 0};
        zustand_frame(&z, *t, 0x237, 8, a); zustand_frame(&z, *t, 0x057, 8, d);
        zustand_frame(&z, *t, 0x2FC, 8, e); zustand_frame(&z, *t, 0x25C, 8, r);
        zustand_takt(&z, *t);
        buch_takt(&b, &z, *t, tag);
    }
}
int main(void) {
    int64_t t = 1000;
    zustand_neu(&z);
    sekunden(&t, 200, 0, 4, 20, 12);
    soll("Uhr nicht gestellt: kein Eintrag", b.n, 0);
    sekunden(&t, 59, 20261230, 12, -160, 12);
    soll("Laden mit 16 A: Tag angelegt", b.n, 1);
    soll("  keine Ruhe", b.t[0].ruhe, LEER);
    soll("  groesster Unterschied", b.t[0].gross, 12);
    sekunden(&t, 59, 20261230, 4, 14, 12);
    soll("59 s Ruhe reichen nicht", b.t[0].ruhe, LEER);
    sekunden(&t, 1, 20261230, 4, 14, 12);
    soll("60 s Ruhe zaehlen", b.t[0].ruhe, 4);
    soll("  mit BMS-Ladestand 68,5 %", b.t[0].bms, 137);
    soll("  und Restenergie", b.t[0].rest, 32968);
    soll("  SOH", b.t[0].soh, 95);
    sekunden(&t, 40, 20261230, 2, 14, 12); sekunden(&t, 1, 20261230, 2, 900, 12); sekunden(&t, 40, 20261230, 2, 14, 12);
    soll("Last unterbricht die ruhige Minute", b.t[0].ruhe, 4);
    sekunden(&t, 60, 20261230, 30, 1200, -7);
    soll("Fahrt mit 120 A: groesster Unterschied steigt", b.t[0].gross, 30);
    soll("  Frost: kaelteste Stelle", b.t[0].tmin, -7);
    soll("  waermste Stelle bleibt", b.t[0].tmax, 15);
    int stand = b.stand;
    buch_takt(&b, &z, t + 120000, 20261231);
    soll("Auto schlaeft: kein neuer Tag aus alten Werten", b.n, 1);
    soll("  nichts geaendert", b.stand, stand);
    sekunden(&t, 61, 20261231, 5, 14, 10);
    soll("Naechster Tag", b.n, 2);
    sekunden(&t, 2, 20260101, 5, 14, 10);
    soll("Falsche Uhr: Zeile wird einsortiert", b.t[0].tag, 20260101);
    size_t n = buch_text(&b, x, sizeof x);
    buch_lesen(&c, x);
    size_t m = buch_text(&c, y, sizeof y);
    soll("Schreiben, lesen, schreiben: gleich", n == m && !strcmp(x, y), 1);
    memset(&c, 0, sizeof c);
    buch_lesen(&c, "Datum;SOH\r\n2026-12-30;95;;12\r\nMuell\n2026-13-40;1\n2026-12-31;94;3;9;;;-5;1;50,0;1");
    soll("Fremde Datei: nur gueltige Tage", c.n, 2);
    soll("  leeres Feld bleibt leer", c.t[0].ruhe, LEER);
    soll("  Windows-Zeilenende stoert nicht", c.t[0].gross, 12);
    soll("  letzte Zeile ohne Zeilenende", c.t[1].rest, 1);
    memset(&c, 0, sizeof c);
    for (int i = 0; i < TAGE + 10; i++) { Tag *q = buch_tag(&c, 20270000 + i); *q = (Tag){20270000 + i, 100, 1000, 1000, 4000, 4000, -100, -100, 199, 60000}; }
    soll("Voll: aelteste Tage fallen heraus", c.n == TAGE && c.t[0].tag == 20270010, 1);
    n = buch_text(&c, x, sizeof x);
    soll("  passt mit den laengsten Zahlen in den Puffer", n > 0, 1);
    printf("Groesse voll: %u Bytes von %u\n%d Fehler\n", (unsigned)n, (unsigned)sizeof x, fehler);
    fwrite(x, 1, 0, stdout);
    buch_text(&b, x, sizeof x); fputs(x, stdout);
    return fehler != 0;
}

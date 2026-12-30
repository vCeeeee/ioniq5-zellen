/* probe_frisch - prueft Auswertung und Gueltigkeit der Werte. Bau: cc -DKERN='"zellen_kern.h"' -I. probe_frisch.c */
#include KERN
static Zustand z;
static char b[16384];
static int fehler;
static void can(int64_t t, uint32_t id, const char *hex) {
    unsigned x[8]; uint8_t d[8];
    sscanf(hex, "%x %x %x %x %x %x %x %x", x, x+1, x+2, x+3, x+4, x+5, x+6, x+7);
    for (int i = 0; i < 8; i++) d[i] = (uint8_t)x[i];
    zustand_frame(&z, t, id, 8, d);
}
static void soll(const char *fall, int64_t t, const char *text) {
    zustand_takt(&z, t);
    zustand_json(&z, t, 1, b, sizeof b);
    int ok = strstr(b, text) != NULL;
    fehler += !ok;
    printf("%s  %-58s %s\n", ok ? "ok    " : "FEHLER", fall, text);
}
/* 572,0 V, 1,4 A, 12/15 Grad, 79,5 % wie auf dem Foto von 21:23 */
#define VOLT "00 00 a5 00 00 58 16 00"
#define STROM(n) (n) ? "0e 00 0c 0f 00 00 00 9f" : "0f 00 0c 0f 00 00 00 9f"
#define FEIN  "88 0f 7e 0f 00 00 00 5f" /* 3976 / 3966 mV, 95 % */
int main(void) {
    int64_t t = 1000;
    zustand_neu(&z);
    soll("Start: nichts bekannt", t, "\"zmin\":null,\"zmax\":null,\"genau\":null,\"zalter\":null,\"soh\":null,\"heizt\":null");
    can(t, 0x237, VOLT); can(t, 0x2FB, "00 00 00 00 a5 08 c6 c6"); can(t, 0x236, "00 00 00 00 c4 3b c4 3b");
    soll("Nur 0x2FB da: grobe Werte", t, "\"zmin\":3960,\"zmax\":3960,\"genau\":20");
    soll("  144 Zellen erkannt", t, "\"zellen\":144");
    can(t, 0x057, FEIN);
    soll("0x057 kommt: feine Werte", t, "\"zmin\":3966,\"zmax\":3976,\"genau\":1");
    soll("  SOH", t, "\"soh\":95");
    can(t, 0x057, "00 00 00 00 00 00 00 00");
    soll("  Nullen beim Abschalten werden verworfen", t, "\"zmin\":3966,\"zmax\":3976,\"genau\":1");
    can(t + 100, 0x2FB, "00 00 00 00 a5 08 c0 c0");
    soll("  0x2FB ueberschreibt frische feine Werte nicht", t + 100, "\"zmin\":3966,\"zmax\":3976,\"genau\":1");
    for (int i = 0; i < 400; i++) { t += 5000; can(t, 0x2FC, STROM(i & 1)); zustand_takt(&z, t); }
    soll("33 Min im Stand, nichts geaendert (Fall 21:23)", t, "\"zmin\":3966,\"zmax\":3976,\"genau\":1");
    soll("  SOH bleibt", t, "\"soh\":95");
    soll("  Packspannung bleibt", t, "\"volt\":5720");
    soll("  Ladegrenze bleibt", t, "\"laden\":15300");
    can(t, 0x2FB, "00 00 00 00 a5 08 c6 c6");
    soll("0x2FB passt zu den feinen Werten: fein bleibt", t, "\"zmin\":3966,\"zmax\":3976,\"genau\":1");
    can(t, 0x2FB, "00 00 00 00 a5 08 c0 c1");
    soll("0x057 fehlt und Zellen sind weg davon: grob uebernimmt", t, "\"zmin\":3840,\"zmax\":3860,\"genau\":20");
    can(t, 0x237, "00 00 a5 00 00 98 15 00"); /* 552,8 V = 3,839 V */
    can(t, 0x057, "09 0f fe 0e 00 00 00 5f");
    soll("0x057 wieder da", t, "\"zmin\":3838,\"zmax\":3849,\"genau\":1");
    can(t + 9000, 0x237, VOLT);
    soll("Spannung springt, Zellwerte 9 s alt", t + 9000, "\"zmin\":3838");
    soll("  nach 11 s passen sie nicht mehr: weg", t + 11000, "\"zmin\":null");
    can(t, 0x364, "10 04 00 60 14 12 00 09");
    soll("Akkuheizung an (0x364)", t, "\"heizt\":1,\"heizwatt\":0");
    can(t, 0x25D, "00 c8 2e 00 06 90 90 70");
    soll("  mit Leistung (0x25D)", t, "\"heizt\":1,\"heizwatt\":4600");
    can(t, 0x364, "00 04 00 00 0a 08 00 09");
    soll("Akkuheizung aus", t, "\"heizt\":0,\"heizwatt\":0");
    can(t, 0x25D, "00 c8 00 00 06 90 90 70");
    soll("  0x25D ohne Leistung (echter Mitschnitt)  ", t, "\"heizt\":0,\"heizwatt\":0");
    t += 11000;
    soll("Auto schweigt 6 Min", t + 360000, "\"zmin\":null,\"zmax\":null,\"genau\":null,\"zalter\":null,\"soh\":null,\"heizt\":null");
    t += 3600000; can(t, 0x2FC, STROM(1));
    soll("Auto wacht nach 1 Std auf: alte Zellwerte bleiben weg", t, "\"zmin\":null");
    soll("  alte Spannung bleibt weg", t, "\"volt\":null");
    soll("  neuer Strom ist da", t, "\"ampere\":14");
    printf("%d Fehler\n", fehler);
    return fehler != 0;
}

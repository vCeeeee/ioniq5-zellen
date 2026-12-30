/* zellen_kern.h - Auswertung der Akku-Frames auf can1 (nur Rechnen, kein Betriebssystem).
 *
 * Hyundai Ioniq 5 (NE), Gen5W_L. Belegt mit dem Mitschnitt vom 30.12.2026 (Firmware 260820, 58 kWh, 144 Zellen in Reihe):
 *   0x057  B0:B1, B2:B3 LE  hoechste / niedrigste Zellspannung in mV, belegt gegen Packspannung / 144 (155 von 156)
 *          B7           SOH in % (Hyundais Signalliste nennt fuer 0x01405502 = 0x057 xEV_Bms_GDS_SOH; nicht per OBD geprueft)
 *   0x2FB  B6 / B7      niedrigste / hoechste Zellspannung, x 0,02 V (abgeschnitten), nur Ersatz, falls 0x057 fehlt
 *   0x237  B5:B6 LE     Packspannung x 0,1 V      B2 Ladestand laut BMS x 0,5 %
 *   0x2FC  B0:B1 LE s16 Packstrom x 0,1 A, + = Entladen, - = Laden
 *          B2 / B3      Akkutemperatur min / max, °C mit Vorzeichen      B7 angezeigter Ladestand x 0,5 %
 *   0x236  B4:B5, B6:B7 hoechste Lade- / Entladeleistung laut BMS x 0,01 kW
 *   0x25C  B4:B5 LE     Restenergie x 2 Wh
 *   0x364  B0 Bit 4     Akkuheizung an        0x25D  B2 Heizleistung x 100 W (beides aus FIELDS.md, hier nur "aus" gesehen)
 * Herkunft der Belegung: ioniq5-ndg, tooling/modules/can-rx/FIELDS.md
 */
#ifndef ZELLEN_KERN_H
#define ZELLEN_KERN_H

#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define RASTER_MS 10000 /* ein Punkt im Verlauf */
#define PUNKTE    180   /* 30 Minuten */
#define PAUSE_MS  300000 /* so lange gar kein Frame: das Auto schlaeft */

typedef struct {
    int32_t schnitt; /* 0,1 mV je Zelle, 0 = keine Daten */
    int32_t kw;      /* 0,1 kW */
    int32_t zmin;    /* mV, 0 = keine Daten */
    int32_t diff;    /* mV, -1 = keine Daten */
} Punkt;

typedef struct {
    int64_t t_zelle, t_fein, t_volt, t_ampere, t_grenze, t_rest, t_heiz, t_frame; /* Zeitpunkt in ms, 0 = nie */
    int64_t t_wach;           /* seit wann das Auto ohne lange Pause sendet */
    int zmin, zmax, genau;    /* mV, genau = Schrittweite 1 oder 20 mV */
    int soh;                  /* %, 0 = unbekannt */
    int heizbit, heizwatt;    /* Akkuheizung */
    int volt;                 /* 0,1 V */
    int bms;                  /* 0,5 % */
    int ampere;               /* 0,1 A */
    int tmin, tmax, soc;      /* °C, °C, 0,5 % */
    int laden, entladen;      /* 0,01 kW */
    int rest;                 /* Wh */
    int zellen;               /* in Reihe, 0 = noch unbekannt */
    Punkt p[PUNKTE];          /* Ring */
    int64_t slot;             /* Nummer des laufenden Rasters */
    uint32_t nr;              /* zaehlt jede geschriebene Datei */
} Zustand;

static void punkt_leer(Punkt *p) { p->schnitt = 0; p->kw = 0; p->zmin = 0; p->diff = -1; }

static void zustand_neu(Zustand *z) {
    memset(z, 0, sizeof *z);
    for (int i = 0; i < PUNKTE; i++) punkt_leer(&z->p[i]);
    z->slot = -1;
}

static int le16(const uint8_t *d) { return d[0] | d[1] << 8; }

/* Packspannung geteilt durch die mittlere Zellspannung: welcher der drei Ioniq-5-Akkus ist es? */
static void zellen_zaehlen(Zustand *z) {
    static const int arten[] = {144, 180, 192};
    if (!z->t_zelle || !z->t_volt) return;
    int mitte = (z->zmin + z->zmax + z->genau) / 2; /* die groben Werte sind abgeschnitten */
    for (int i = 0; i < 3; i++) {
        int soll = arten[i] * mitte, ist = z->volt * 100, ab = ist > soll ? ist - soll : soll - ist;
        if (ab < soll / 40) { z->zellen = arten[i]; return; } /* 2,5 % */
    }
}

/* Passt der feine Wert noch zum groben aus 0x2FB? */
static int nah(int mv, int grob) { int ab = mv - (grob * 20 + 10); return ab >= -20 && ab <= 20; }

/* 1 = Frame verwertet */
static int zustand_frame(Zustand *z, int64_t t, uint32_t id, int len, const uint8_t *d) {
    int v;
    if (len != 8) return 0;
    switch (id) {
    case 0x2FB:
        if (d[6] < 75 || d[7] > 225 || d[6] > d[7]) return 0; /* 1,5 .. 4,5 V */
        if (z->t_fein && (t - z->t_fein < 3000 || (z->genau == 1 && nah(z->zmin, d[6]) && nah(z->zmax, d[7])))) break;
        z->zmin = d[6] * 20; z->zmax = d[7] * 20; z->genau = 20; z->t_zelle = t;
        zellen_zaehlen(z);
        break;
    case 0x057:
        if (le16(d + 2) < 1500 || le16(d) > 4500 || le16(d + 2) > le16(d)) return 0;
        z->zmax = le16(d); z->zmin = le16(d + 2); z->genau = 1; z->t_zelle = z->t_fein = t;
        if (d[7] && d[7] <= 100) z->soh = d[7];
        zellen_zaehlen(z);
        break;
    case 0x364:
        z->heizbit = d[0] >> 4 & 1; z->t_heiz = t;
        if (!z->heizbit) z->heizwatt = 0; /* 0x25D kommt nach dem Ausschalten vielleicht nicht mehr */
        break;
    case 0x25D:
        z->heizwatt = d[2] * 100; z->t_heiz = t;
        break;
    case 0x237:
        v = le16(d + 5);
        if (v < 2500 || v > 9000) return 0;
        z->volt = v; z->t_volt = t;
        if (d[2] && d[2] <= 200) z->bms = d[2];
        if (!z->zellen) zellen_zaehlen(z);
        break;
    case 0x2FC:
        if (!d[7] || d[7] > 200) return 0; /* beim Aufwachen und Abschalten kurz alles 0 */
        v = (int16_t)le16(d);
        if (v < -5000 || v > 5000) return 0;
        z->ampere = v; z->tmin = (int8_t)d[2]; z->tmax = (int8_t)d[3]; z->soc = d[7]; z->t_ampere = t;
        break;
    case 0x236:
        if (le16(d + 4) > 50000 || le16(d + 6) > 50000 || (!le16(d + 4) && !le16(d + 6))) return 0;
        z->laden = le16(d + 4); z->entladen = le16(d + 6); z->t_grenze = t;
        break;
    case 0x25C:
        v = le16(d + 4);
        if (!v || v > 60000) return 0;
        z->rest = v * 2; z->t_rest = t;
        break;
    default:
        return 0;
    }
    if (t - z->t_frame > PAUSE_MS) z->t_wach = t; /* Auto hat geschlafen: Aelteres gilt nicht mehr */
    z->t_frame = t;
    return 1;
}

/* Das Auto reicht jede Nachricht nur weiter, wenn sich ihr Inhalt aendert (der Zaehler in 0x2FB laeuft dabei mit 10 Hz
 * weiter). Ein alter Wert ist also noch der richtige, solange ueberhaupt etwas ankommt. Bis Fassung 2.2 verfiel er nach
 * 5 Minuten: im Stand verschwanden die Zellspannungen (30.12.2026 21:23 im Auto). */
static int frisch(const Zustand *z, int64_t jetzt, int64_t t) {
    return t && t >= z->t_wach && jetzt - z->t_frame < PAUSE_MS;
}

/* Zellwerte, die laenger unveraendert sind, muessen zum Schnitt aus der Packspannung passen, sonst ging ein Frame verloren */
static int zelle_frisch(const Zustand *z, int64_t jetzt) {
    if (!frisch(z, jetzt, z->t_zelle)) return 0;
    if (jetzt - z->t_zelle < 10000 || !z->zellen || !frisch(z, jetzt, z->t_volt)) return 1;
    int schnitt = z->volt * 100 / z->zellen; /* mV */
    return schnitt >= z->zmin - 40 && schnitt <= z->zmax + z->genau + 40;
}

/* Leistung in 0,1 kW, + = Entladen */
static int leistung(const Zustand *z) {
    int64_t mw = (int64_t)z->volt * z->ampere * 10; /* 0,1 V x 0,1 A = 10 mW */
    return (int)((mw + (mw < 0 ? -50000 : 50000)) / 100000);
}

/* Schreibt den laufenden Punkt des Verlaufs fort. Nach einer Pause (Auto aus) bleiben die Punkte dazwischen leer. */
static void zustand_takt(Zustand *z, int64_t jetzt) {
    int64_t s = jetzt / RASTER_MS;
    if (z->slot < 0 || s - z->slot >= PUNKTE || s < z->slot) {
        for (int i = 0; i < PUNKTE; i++) punkt_leer(&z->p[i]);
    } else {
        for (int64_t k = z->slot + 1; k <= s; k++) punkt_leer(&z->p[k % PUNKTE]);
    }
    z->slot = s;
    /* Nur wenn der Bus lebt, sonst laeuft die Kurve bei schlafendem Auto mit alten Werten weiter */
    if (!z->t_frame || jetzt - z->t_frame > 60000) return;
    Punkt *p = &z->p[s % PUNKTE];
    if (frisch(z, jetzt, z->t_volt) && z->zellen) p->schnitt = z->volt * 1000 / z->zellen;
    if (frisch(z, jetzt, z->t_volt) && frisch(z, jetzt, z->t_ampere)) p->kw = leistung(z);
    if (zelle_frisch(z, jetzt)) {
        int d = z->zmax - z->zmin;
        if (!p->zmin || z->zmin < p->zmin) p->zmin = z->zmin;
        if (d > p->diff) p->diff = d;
    }
}

typedef struct { char *b; size_t n, max; } Text;

static void dazu(Text *t, const char *f, ...) {
    va_list a;
    if (t->n >= t->max) return;
    va_start(a, f);
    int k = vsnprintf(t->b + t->n, t->max - t->n, f, a);
    va_end(a);
    t->n = k < 0 || (size_t)k >= t->max - t->n ? t->max : t->n + (size_t)k;
}

/* Alle Zahlen ganz: die Seite teilt selbst. null = unbekannt oder zu alt. Rueckgabe: Laenge, 0 = Puffer zu klein */
static size_t zustand_json(Zustand *z, int64_t jetzt, int can_ok, char *b, size_t max) {
    Text t = {b, 0, max};
    int tiefst = 0, groesst = -1;
    dazu(&t, "{\"nr\":%u,\"can\":%d,\"alter\":%d", (unsigned)++z->nr, can_ok,
         z->t_frame ? (int)((jetzt - z->t_frame) / 1000) : -1);
    if (zelle_frisch(z, jetzt))
        dazu(&t, ",\"zmin\":%d,\"zmax\":%d,\"genau\":%d,\"zalter\":%d", z->zmin, z->zmax, z->genau, (int)((jetzt - z->t_zelle) / 1000));
    else dazu(&t, ",\"zmin\":null,\"zmax\":null,\"genau\":null,\"zalter\":null");
    if (z->soh && frisch(z, jetzt, z->t_fein)) dazu(&t, ",\"soh\":%d", z->soh);
    else dazu(&t, ",\"soh\":null");
    if (frisch(z, jetzt, z->t_heiz)) dazu(&t, ",\"heizt\":%d,\"heizwatt\":%d", z->heizbit || z->heizwatt, z->heizwatt);
    else dazu(&t, ",\"heizt\":null,\"heizwatt\":null");
    dazu(&t, ",\"zellen\":%d", z->zellen);
    if (frisch(z, jetzt, z->t_volt)) dazu(&t, ",\"volt\":%d,\"bms\":%d", z->volt, z->bms);
    else dazu(&t, ",\"volt\":null,\"bms\":null");
    if (frisch(z, jetzt, z->t_ampere))
        dazu(&t, ",\"ampere\":%d,\"tmin\":%d,\"tmax\":%d,\"soc\":%d", z->ampere, z->tmin, z->tmax, z->soc);
    else dazu(&t, ",\"ampere\":null,\"tmin\":null,\"tmax\":null,\"soc\":null");
    if (frisch(z, jetzt, z->t_volt) && frisch(z, jetzt, z->t_ampere)) dazu(&t, ",\"kw\":%d", leistung(z));
    else dazu(&t, ",\"kw\":null");
    if (frisch(z, jetzt, z->t_grenze)) dazu(&t, ",\"laden\":%d,\"entladen\":%d", z->laden, z->entladen);
    else dazu(&t, ",\"laden\":null,\"entladen\":null");
    if (frisch(z, jetzt, z->t_rest)) dazu(&t, ",\"rest\":%d", z->rest);
    else dazu(&t, ",\"rest\":null");

    /* Verlauf, aeltester Punkt zuerst: [Schnitt in 0,1 mV, Leistung in 0,1 kW], 0 = Luecke */
    dazu(&t, ",\"raster\":%d,\"verlauf\":[", RASTER_MS / 1000);
    for (int i = 1; i <= PUNKTE; i++) {
        int64_t k = z->slot - PUNKTE + i;
        const Punkt *p = &z->p[(k % PUNKTE + PUNKTE) % PUNKTE];
        if (p->schnitt) dazu(&t, "%s[%d,%d]", i > 1 ? "," : "", p->schnitt, p->kw);
        else dazu(&t, "%s0", i > 1 ? "," : "");
        if (p->zmin && (!tiefst || p->zmin < tiefst)) tiefst = p->zmin;
        if (p->diff > groesst) groesst = p->diff;
    }
    dazu(&t, "]");
    if (tiefst) dazu(&t, ",\"tiefst\":%d,\"groesst\":%d", tiefst, groesst);
    else dazu(&t, ",\"tiefst\":null,\"groesst\":null");
    dazu(&t, ",\"ende\":1}\n");
    return t.n < t.max ? t.n : 0;
}

#endif

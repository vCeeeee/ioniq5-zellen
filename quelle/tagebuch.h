/* tagebuch.h - ein Eintrag je Tag: SOH, Zellunterschied, Temperatur. Nur Rechnen und Text, kein Betriebssystem.
 *
 * "Ruhe" = der kleinste Minutenschnitt des Tages bei hoechstens 5 A. Unter Last und beim Laden gehen die Zellen immer
 * auseinander; nur in Ruhe sind Tage vergleichbar. BMS-Ladestand und Restenergie stammen aus derselben Minute.
 */
#ifndef TAGEBUCH_H
#define TAGEBUCH_H

#include "zellen_kern.h"
#include <stdlib.h>

#define TAGE 4000      /* rund 11 Jahre, danach faellt der aelteste Tag heraus */
#define LEER (-1000)
#define BUCH_TEXT (TAGE * 72 + 256)
#define BUCH_KOPF "Datum;SOH %;Unterschied Ruhe mV;Unterschied max mV;Zelle min mV;Zelle max mV;" \
                  "Akku min C;Akku max C;BMS-Ladestand %;Restenergie Wh\n"

typedef struct {
    int tag; /* JJJJMMTT */
    int soh, ruhe, gross, zmin, zmax, tmin, tmax, bms, rest; /* bms in 0,5 %, LEER = unbekannt */
} Tag;

typedef struct {
    Tag t[TAGE]; /* aufsteigend nach Datum */
    int n;
    int stand;   /* zaehlt jede Aenderung */
    int summe, anzahl; /* laufende ruhige Minute */
} Buch;

/* Zeile zu diesem Tag, bei Bedarf an der richtigen Stelle neu */
static Tag *buch_tag(Buch *b, int tag) {
    int i = b->n;
    while (i > 0 && b->t[i - 1].tag > tag) i--;
    if (i > 0 && b->t[i - 1].tag == tag) return &b->t[i - 1];
    if (b->n == TAGE) {
        if (i == 0) return NULL;
        memmove(b->t, b->t + 1, (TAGE - 1) * sizeof *b->t);
        b->n--; i--;
    }
    memmove(b->t + i + 1, b->t + i, (size_t)(b->n - i) * sizeof *b->t);
    b->n++;
    b->t[i] = (Tag){tag, LEER, LEER, LEER, LEER, LEER, LEER, LEER, LEER, LEER};
    return &b->t[i];
}

static void setze(Buch *b, int *feld, int wert) { if (*feld != wert) { *feld = wert; b->stand++; } }
static void tiefer(Buch *b, int *feld, int wert) { if (*feld == LEER || wert < *feld) setze(b, feld, wert); }
static void hoeher(Buch *b, int *feld, int wert) { if (*feld == LEER || wert > *feld) setze(b, feld, wert); }

/* Einmal je Sekunde. tag = 0: die Uhr des Geraets ist noch nicht gestellt */
static void buch_takt(Buch *b, const Zustand *z, int64_t jetzt, int tag) {
    int wach = z->t_frame && jetzt - z->t_frame < 60000;
    int zelle = wach && z->genau == 1 && zelle_frisch(z, jetzt), strom = wach && frisch(z, jetzt, z->t_ampere);
    Tag *t = tag && (zelle || strom) ? buch_tag(b, tag) : NULL;
    if (t && strom) { tiefer(b, &t->tmin, z->tmin); hoeher(b, &t->tmax, z->tmax); }
    if (t && zelle) {
        if (z->soh) setze(b, &t->soh, z->soh);
        hoeher(b, &t->gross, z->zmax - z->zmin);
        tiefer(b, &t->zmin, z->zmin);
        hoeher(b, &t->zmax, z->zmax);
    }
    if (!t || !zelle || !strom || z->ampere < -50 || z->ampere > 50) { b->summe = b->anzahl = 0; return; }
    b->summe += z->zmax - z->zmin;
    if (++b->anzahl < 60) return;
    int mittel = (b->summe + 30) / 60;
    b->summe = b->anzahl = 0;
    if (t->ruhe != LEER && mittel >= t->ruhe) return;
    setze(b, &t->ruhe, mittel);
    setze(b, &t->bms, z->bms && frisch(z, jetzt, z->t_volt) ? z->bms : LEER);
    setze(b, &t->rest, frisch(z, jetzt, z->t_rest) ? z->rest : LEER);
}

static void feld_dazu(Text *t, int wert) { if (wert == LEER) dazu(t, ";"); else dazu(t, ";%d", wert); }

/* Rueckgabe: Laenge, 0 = Puffer zu klein */
static size_t buch_text(const Buch *b, char *ziel, size_t max) {
    Text t = {ziel, 0, max};
    dazu(&t, "%s", BUCH_KOPF);
    for (int i = 0; i < b->n; i++) {
        const Tag *d = &b->t[i];
        dazu(&t, "%04d-%02d-%02d", d->tag / 10000, d->tag / 100 % 100, d->tag % 100);
        feld_dazu(&t, d->soh); feld_dazu(&t, d->ruhe); feld_dazu(&t, d->gross);
        feld_dazu(&t, d->zmin); feld_dazu(&t, d->zmax); feld_dazu(&t, d->tmin); feld_dazu(&t, d->tmax);
        if (d->bms == LEER) dazu(&t, ";"); else dazu(&t, ";%d,%d", d->bms / 2, d->bms % 2 * 5);
        feld_dazu(&t, d->rest);
        dazu(&t, "\n");
    }
    return t.n < t.max ? t.n : 0;
}

static int feld_lesen(const char **p, int halbe) {
    const char *s = *p;
    int wert = LEER;
    if (*s == '-' || (*s >= '0' && *s <= '9')) {
        char *e;
        wert = (int)strtol(s, &e, 10);
        if (halbe) wert = wert * 2 + (e[0] == ',' && e[1] == '5');
        s = e;
    }
    while (*s && *s != ';' && *s != '\n') s++;
    if (*s == ';') s++;
    *p = s;
    return wert;
}

/* Zeilen ohne Datum am Anfang werden uebergangen */
static void buch_lesen(Buch *b, const char *s) {
    while (s && *s) {
        int j, m, d, n = 0;
        if (sscanf(s, "%4d-%2d-%2d;%n", &j, &m, &d, &n) == 3 && n && j > 2000 && m > 0 && m < 13 && d > 0 && d < 32) {
            Tag *t = buch_tag(b, j * 10000 + m * 100 + d);
            const char *p = s + n;
            if (t) {
                t->soh = feld_lesen(&p, 0); t->ruhe = feld_lesen(&p, 0); t->gross = feld_lesen(&p, 0);
                t->zmin = feld_lesen(&p, 0); t->zmax = feld_lesen(&p, 0);
                t->tmin = feld_lesen(&p, 0); t->tmax = feld_lesen(&p, 0);
                t->bms = feld_lesen(&p, 1); t->rest = feld_lesen(&p, 0);
            }
        }
        s = strchr(s, '\n');
        if (s) s++;
    }
}

#endif

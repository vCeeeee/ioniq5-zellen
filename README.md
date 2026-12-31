# Zellen – Akkuwerte auf dem Bildschirm des Hyundai Ioniq 5

Eine eigene Kachel auf der Home-Seite des Autos. Sie zeigt live die niedrigste und höchste Zellspannung, den Gesundheitszustand (SOH), Leistung und Temperatur des Hochvolt-Akkus und führt ein Tagebuch darüber. Ohne OBD-Stecker und ohne Handy: Die Werte liegen im Bordnetz schon an, die Kachel liest nur mit.

![Die Zellen-Seite](bilder/zellen.png)

„Zellen“ ist ein Add-on für [IONIQ Tools (ioniqApp)](https://github.com/LocalPaperAI/ioniqApp).

## Was die Kachel zeigt

| Bereich | Werte |
|---|---|
| Links | niedrigste und höchste Zelle auf 1 mV genau, Unterschied, Schnitt je Zelle |
| Mitte | Ladestand und SOH. Der Akku im Auto füllt sich bis zum Ladestand und pulsiert, wenn Strom hineinfließt |
| Rechts | Leistung und Strom, Packspannung, Akkutemperatur, erlaubte Ladeleistung |

Läuft die Akkuheizung, wird die Temperatur rot und daneben steht die Heizleistung:

![Akkuheizung an](bilder/heizung.png)

Ein Tipp auf das Auto zeigt den Verlauf der letzten 30 Minuten:

![Verlauf](bilder/verlauf.png)

Bei Tag wechselt die Seite mit dem Auto auf hell:

![Tagansicht](bilder/tag.png)

## Akku-Tagebuch

Für jeden Tag, an dem das Auto an ist, entsteht eine Zeile. Links antippen, was rechts als Kurve erscheinen soll. *Die Werte in diesen Bildern sind erfunden.*

![Tagebuch, SOH](bilder/tagebuch.png)
![Tagebuch, Zellunterschied in Ruhe](bilder/tagebuch-ruhe.png)
![Tagebuch, Temperatur](bilder/tagebuch-temperatur.png)

- **Unterschied in Ruhe** ist der Wert zum Vergleichen: Er zählt nur, wenn höchstens 5 A fließen. Beim Fahren und Laden gehen die Zellen immer auseinander.
- **Auf USB** schreibt das ganze Tagebuch als `zellen-tagebuch.csv` auf den eingesteckten Stick. Steht dort „Gesichert“, kann der Stick heraus. Die Datei öffnet sich direkt in Excel.
- Im Auto liegt das Tagebuch in `/rw_data/zellen/tagebuch.csv`. Beim **Aktualisieren** bleibt es erhalten, beim **Entfernen** der Kachel wird es mitgelöscht. Zum Aufheben vorher „Auf USB“ drücken.
- Der Installer sichert es zusätzlich auf den Stick. Fehlt es im Auto, etwa nach einem Werksreset oder nach dem Entfernen, holt er es vom Stick zurück. Für einen leeren Neuanfang vorher `zellen-tagebuch.csv` vom Stick löschen.

## Voraussetzungen

- Hyundai Ioniq 5 mit Bildschirm Gen5W_L (Linux, 1920×720)
- IONIQ Tools mit Add-on-Unterstützung
- USB-Stick, FAT32

Entwickelt und getestet an **einem** Auto: Ioniq 5 mit 58 kWh (144 Zellen in Reihe), Firmware 260820, IONIQ Tools 2.9.0-beta4. Die Akkus mit 180 und 192 Zellen in Reihe erkennt das Programm rechnerisch, ausprobiert wurden sie nicht.

## Installieren

1. Den Stick so bespielen:

   ```
   zellen-installieren.sh        aus stick/
   zellen-entfernen.sh           aus stick/
   zellen-addon/zellen/…         der ganze Ordner zellen/
   ```
2. Im Auto: IONIQ Control → „Werkzeuge & Logs“ → „USB-Skript“ → `zellen-installieren.sh` → „Als root starten“.
3. IONIQ Control → „Einstellungen“ → ganz unten „Neustart“.

**Aktualisieren** geht genauso; ob ein Neustart nötig ist, sagt der Installer am Ende. Er prüft vorher alle Prüfsummen und stellt den alten Stand wieder her, wenn das Leseprogramm nicht startet.

**Entfernen:** `zellen-entfernen.sh` auf demselben Weg starten, danach neu starten. Das löscht die Kachel und das Tagebuch im Auto; Dateien auf dem Stick bleiben. Wird stattdessen IONIQ Tools selbst deinstalliert, bleibt das Tagebuch liegen, bis dieses Skript läuft.

## Gut zu wissen

- **Die Kachel sendet nichts ins Bordnetz.** Sie hört nur mit und verändert am Auto nichts.
- Nach dem Einschalten kann kurz „Warte auf Zellwerte“ stehen: Das Auto schickt die Werte erst, wenn sich einer ändert.
- Einzelne Zellen mit Nummer gibt es nicht. Im Bordnetz stehen nur die niedrigste und die höchste.
- **Die Akkugröße kommt nicht aus IONIQ Tools.** Das Programm teilt die Packspannung durch die Zellspannung (z. B. 572 V ÷ 3,97 V ≈ 144) und erkennt so von selbst, ob 144, 180 oder 192 Zellen in Reihe liegen — also welcher der drei Ioniq-5-Akkus verbaut ist. Alle Werte liest es direkt vom Bordnetz; IONIQ Tools stellt nur die Kachel und den Zugang bereit.
- Der SOH stammt aus dem Bordnetz und ist nicht mit einem OBD-Gerät gegengeprüft.
- Grün oder orange beim Zellunterschied (Grenze 40 mV) ist ein Faustwert, keine Vorgabe von Hyundai.
- Privates Bastelprojekt, nicht von Hyundai. Einbau auf eigene Gefahr.

## Stand

**Fassung 2.6, 31.12.2026 – im Auto bestätigt.** Installiert, das Tagebuch wird geschrieben und per „Auf USB“ auf den Stick gesichert (erste Zeile: SOH 95 %, Unterschied in Ruhe 5 mV). Noch nicht am echten Auto erprobt: die rote Temperatur bei laufender Akkuheizung und das Zurückholen des Tagebuchs nach einer Neuinstallation.

## Technik

```
Bordnetz (can1) → zellend → /tmp/zellen/werte.json, jede Sekunde → Zellen.qml (Home-App)
                          → /rw_data/zellen/tagebuch.csv
Knopf „Auf USB“ → 127.0.0.1:8795 → zellend → USB-Stick
```

`zellend` ist ein kleines C-Programm ohne Abhängigkeiten. Der Port für den USB-Knopf ist nur im Gerät selbst erreichbar und kann nur das Tagebuch auf den Stick schreiben.

| CAN-ID | Inhalt |
|---|---|
| `0x057` | B0:B1 höchste, B2:B3 niedrigste Zelle in mV; B7 SOH in % |
| `0x2FB` | B6 / B7 niedrigste / höchste Zelle × 20 mV, nur Ersatz für `0x057` |
| `0x237` | B5:B6 Packspannung × 0,1 V; B2 Ladestand laut BMS × 0,5 % |
| `0x2FC` | B0:B1 Strom × 0,1 A (+ = Entladen); B2 / B3 Akkutemperatur; B7 angezeigter Ladestand × 0,5 % |
| `0x236` | B4:B5 / B6:B7 erlaubte Lade- / Entladeleistung × 0,01 kW |
| `0x25C` | B4:B5 Restenergie × 2 Wh |
| `0x364`, `0x25D` | B0 Bit 4 Akkuheizung an; B2 Heizleistung × 100 W |

Mehrbyte-Werte: niederwertiges Byte zuerst.

| Ordner | Inhalt |
|---|---|
| `zellen/` | das fertige Add-on, wie es ins Auto kommt |
| `stick/` | Installieren und Entfernen |
| `quelle/` | Quelltext, Bildbearbeitung, Vorschau und Prüfprogramme |
| `bilder/` | Bilder für diese Seite |

### Bauen

```sh
pip install ziglang PyQt5
python -m ziglang cc -target x86_64-linux-musl -march=silvermont -mno-avx -mno-avx2 -mno-fma \
  -mno-bmi -mno-bmi2 -mno-lzcnt -O2 -s -Wall -Wextra -static quelle/zellend.c -o zellen/zellend
cd zellen && sha256sum addon.conf Zellen.qml icon.png auto.png akku.png schein.png run.sh zellend > SHA256SUMS
```

Vorschau der Seite am PC:

```sh
python quelle/vorschau.py zellen/Zellen.qml quelle/beispiel-werte.json bild.png [tag] [kurve] [buch=quelle/beispiel-tagebuch.csv]
```

### Prüfen

| Programm | prüft |
|---|---|
| `probe_frisch.c` | wann ein Wert noch gilt und wann nicht |
| `probe_tagebuch.c` | Tagebuch rechnen, schreiben, lesen |
| `probe_zellend.c` | das ganze Leseprogramm gegen einen Mitschnitt |
| `probe_abbild.py`, `probe_linux.sh` | USB-Export und Installer in einem echten Linux (QEMU) mit nachgebildeten Sticks |
| `probe_knopf.py` | den Knopf „Auf USB“ auf der Seite |

## Dank

- [IONIQ Tools](https://github.com/LocalPaperAI/ioniqApp) für die Add-on-Schnittstelle
- [ioniq5-ndg](https://github.com/Mightyjust/ioniq5-ndg) für die Belegung der meisten CAN-Nachrichten (`0x057` ist selbst gefunden)

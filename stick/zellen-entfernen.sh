#!/bin/sh
# Entfernt die Kachel "Zellen" vollstaendig, mitsamt dem Akku-Tagebuch im Auto. Danach den Bildschirm neu starten.
# Wer das Tagebuch behalten will: vorher auf der Tagebuch-Seite "Auf USB" druecken. Dateien auf dem Stick bleiben unberuehrt.
set -u
PATH=/usr/sbin:/sbin:/usr/bin:/bin:$PATH
export PATH

BASE=${ZELLEN_BASE:-/rw_data/ioniqapp}
BUCH=${ZELLEN_BUCH:-/rw_data/zellen/tagebuch.csv}
ZIEL="$BASE/addons/zellen"
BUCHORDNER=${BUCH%/*}

# Das Tagebuch kann auch allein uebrig sein, wenn IONIQ Tools samt allen Add-ons entfernt wurde
if [ ! -d "$ZIEL" ] && [ ! -d "$BUCHORDNER" ]; then
    echo "RESULT: Zellen ist nicht installiert."
    exit 0
fi
[ -f "$ZIEL/run.sh" ] && /bin/sh "$ZIEL/run.sh" stop

# Beim Beenden sichert das Leseprogramm noch das Tagebuch. Erst danach loeschen, sonst liegt es wieder da.
i=0
while pkill -0 -x zellend 2>/dev/null && [ "$i" -lt 5 ]; do sleep 1; i=$((i + 1)); done
pkill -9 -x zellend 2>/dev/null

rm -rf "$ZIEL" "$BASE/addons/.zellen.neu" "$BASE/addons/.zellen.alt" /tmp/zellen "$BUCHORDNER"
sync
if [ -d "$ZIEL" ] || [ -d "$BUCHORDNER" ]; then
    echo "RESULT: Entfernen fehlgeschlagen."
    exit 1
fi
echo "RESULT: Zellen und das Akku-Tagebuch sind entfernt. Jetzt den Bildschirm neu starten."
exit 0

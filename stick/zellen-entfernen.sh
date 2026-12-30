#!/bin/sh
# Entfernt die Kachel "Zellen" wieder vollstaendig. Nur das Akku-Tagebuch in /rw_data/zellen bleibt liegen. Danach den Bildschirm neu starten.
set -u
PATH=/usr/sbin:/sbin:/usr/bin:/bin:$PATH
export PATH

BASE=${ZELLEN_BASE:-/rw_data/ioniqapp}
ZIEL="$BASE/addons/zellen"

if [ ! -d "$ZIEL" ]; then
    echo "RESULT: Zellen ist nicht installiert."
    exit 0
fi
[ -f "$ZIEL/run.sh" ] && /bin/sh "$ZIEL/run.sh" stop
rm -rf "$ZIEL" "$BASE/addons/.zellen.neu" "$BASE/addons/.zellen.alt" /tmp/zellen
sync
if [ -d "$ZIEL" ]; then
    echo "RESULT: Entfernen fehlgeschlagen."
    exit 1
fi
echo "RESULT: Zellen ist entfernt, das Akku-Tagebuch bleibt in /rw_data/zellen. Jetzt den Bildschirm neu starten."
exit 0

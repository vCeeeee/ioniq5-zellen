#!/bin/sh
# Installiert die Kachel "Zellen" als Add-on fuer IONIQ Tools.
# Starten: IONIQ Control -> Werkzeuge & Logs -> USB-Skript -> zellen-installieren.sh -> Als root starten
# Aendert nur /rw_data/ioniqapp/addons/zellen; das Akku-Tagebuch in /rw_data/zellen bleibt dabei erhalten und wird
# als zellen-tagebuch.csv auf den Stick gesichert. Fehlt es auf dem Geraet, kommt es vom Stick zurueck.
# Entfernen, auch das Tagebuch: zellen-entfernen.sh
set -u
PATH=/usr/sbin:/sbin:/usr/bin:/bin:$PATH
export PATH

BASE=${ZELLEN_BASE:-/rw_data/ioniqapp}
WERTE=${ZELLEN_WERTE:-/tmp/zellen/werte.json}
BUCH=${ZELLEN_BUCH:-/rw_data/zellen/tagebuch.csv}
ZIEL="$BASE/addons/zellen"
NEU="$BASE/addons/.zellen.neu"
ALT="$BASE/addons/.zellen.alt"
DATEIEN="addon.conf Zellen.qml icon.png auto.png akku.png schein.png run.sh zellend SHA256SUMS"

fehler() {
    rm -rf "$NEU"
    echo "RESULT: Nicht installiert: $1"
    exit 1
}

[ -d "$BASE/bin" ] || fehler "IONIQ Tools nicht gefunden."
grep -q 'addon.conf' "$BASE/bin/ioniqapp-boot.sh" 2>/dev/null || fehler "Diese Fassung von IONIQ Tools kennt keine Add-ons."

andere=0
for a in "$BASE"/addons/*/addon.conf; do
    [ -f "$a" ] && [ "$a" != "$ZIEL/addon.conf" ] && andere=$((andere + 1))
done
[ "$andere" -lt 4 ] || fehler "Es sind schon 4 Add-ons da, mehr zeigt die Home-Seite nicht."

QUELLE=${ZELLEN_QUELLE:-}
if [ -z "$QUELLE" ]; then
    for m in $(awk '$2 ~ "^/media/usb" || $2 ~ "^/run/media" || $2 ~ "^/mnt/usb" {print $2}' /proc/mounts 2>/dev/null); do
        [ -f "$m/zellen-addon/zellen/addon.conf" ] && QUELLE="$m/zellen-addon/zellen"
    done
fi
[ -n "$QUELLE" ] || fehler "Ordner zellen-addon auf dem Stick nicht gefunden."
echo "Quelle: $QUELLE"

# Seite und Bilder der bisherigen Fassung: sind sie gleich geblieben, reicht das neue Leseprogramm
seite() { grep -v ' zellend$' "$1/SHA256SUMS" 2>/dev/null; }
VORHER=$(seite "$ZIEL")

# Erst daneben ablegen und dort pruefen, dann umbenennen: ein halber Ordner kann so nie aktiv werden
rm -rf "$NEU" "$ALT"
mkdir -p "$NEU" || fehler "Speicher nicht beschreibbar."
for d in $DATEIEN; do
    cp -f "$QUELLE/$d" "$NEU/$d" || fehler "$d laesst sich nicht kopieren."
done
SHA=""
if command -v sha256sum >/dev/null 2>&1; then
    SHA=sha256sum
else
    for b in "$BASE/bin/busybox" /bin/busybox /usr/bin/busybox; do
        [ -z "$SHA" ] && [ -x "$b" ] && "$b" sha256sum "$NEU/addon.conf" >/dev/null 2>&1 && SHA="$b sha256sum"
    done
fi
[ -n "$SHA" ] || fehler "sha256sum fehlt auf diesem Geraet."
( cd "$NEU" && $SHA -c SHA256SUMS ) || fehler "Pruefsumme falsch, Stick neu bespielen."
chmod 755 "$NEU" "$NEU/run.sh" "$NEU/zellend"
chmod 644 "$NEU/addon.conf" "$NEU/Zellen.qml" "$NEU"/*.png "$NEU/SHA256SUMS"
command -v chsmack >/dev/null 2>&1 && chsmack -a '_' "$BASE/addons" "$NEU" "$NEU"/* 2>/dev/null

[ -f "$ZIEL/run.sh" ] && /bin/sh "$ZIEL/run.sh" stop
[ -d "$ZIEL" ] && mv "$ZIEL" "$ALT"
mv "$NEU" "$ZIEL" || { [ -d "$ALT" ] && mv "$ALT" "$ZIEL"; fehler "Umbenennen fehlgeschlagen."; }

# Nach einem Werksreset fehlt das Tagebuch: vom Stick zurueckholen, bevor ein neues die Sicherung ueberschreibt
STICK=${QUELLE%/zellen-addon/zellen}
if [ ! -e "$BUCH" ] && [ "$STICK" != "$QUELLE" ] && grep -q '^20[0-9][0-9]-[0-9][0-9]-[0-9][0-9];' "$STICK/zellen-tagebuch.csv" 2>/dev/null; then
    mkdir -p "${BUCH%/*}" && cp -f "$STICK/zellen-tagebuch.csv" "$BUCH" && chmod 644 "$BUCH" && echo "Akku-Tagebuch vom Stick zurueckgeholt."
    command -v chsmack >/dev/null 2>&1 && chsmack -a '_' "${BUCH%/*}" "$BUCH" 2>/dev/null
fi

# Laeuft das Leseprogramm auf diesem Geraet? Sonst alles zurueck, die Home-Seite bleibt dann unveraendert.
rm -f "$WERTE"
/bin/sh "$ZIEL/run.sh" start
i=0
while [ ! -s "$WERTE" ] && [ "$i" -lt 8 ]; do sleep 1; i=$((i + 1)); done
if [ ! -s "$WERTE" ]; then
    /bin/sh "$ZIEL/run.sh" stop
    rm -rf "$ZIEL"
    if [ -d "$ALT" ]; then
        mv "$ALT" "$ZIEL"
        /bin/sh "$ZIEL/run.sh" start
    fi
    sync
    fehler "Das Leseprogramm startet nicht, alles ist wieder wie vorher."
fi
rm -rf "$ALT"
sync

# "alter":-1 heisst: noch kein einziger Akku-Frame vom Auto
i=0
while grep -q '"alter":-1' "$WERTE" 2>/dev/null && [ "$i" -lt 12 ]; do sleep 1; i=$((i + 1)); done
echo "Erste Werte:"
cut -c1-330 "$WERTE"
echo
if [ -s "$BUCH" ] && [ "$STICK" != "$QUELLE" ]; then
    mount -o remount,rw "$STICK" 2>/dev/null # Sticks sind teils schreibgeschuetzt eingebunden
    if cp -f "$BUCH" "$STICK/zellen-tagebuch.csv" 2>/dev/null; then
        sync
        echo "Akku-Tagebuch auf den Stick gesichert."
    else
        echo "Akku-Tagebuch NICHT gesichert: Stick nicht beschreibbar."
    fi
fi
NEUSTART="Jetzt den Bildschirm neu starten." # die Home-App merkt sich sonst die alte Seite
[ -n "$VORHER" ] && [ "$VORHER" = "$(seite "$ZIEL")" ] && NEUSTART="Ein Neustart ist nicht noetig."
if grep -q '"alter":[0-9]' "$WERTE"; then
    echo "RESULT: Zellen ist installiert, Werte vom Auto kommen an. $NEUSTART"
elif grep -q '"can":1' "$WERTE"; then
    echo "RESULT: Zellen ist installiert, das Auto sendet gerade keine Akkuwerte. $NEUSTART"
else
    echo "RESULT: Zellen ist installiert, aber der CAN-Bus ist nicht erreichbar. $NEUSTART"
fi
exit 0

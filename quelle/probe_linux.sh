#!/bin/busybox sh
# Prueft "Auf USB" und den Installer in einem echten Linux mit nachgebildeten FAT-Sticks. Laeuft als /init in QEMU,
# mit "teil=2" in der Kernelzeile der Installer statt des Knopfs:
# /zellend, /tagebuch.csv, /addon (Ordner zellen), /installieren.sh und /entfernen.sh liegen im Startabbild.
B=/bin/busybox
$B --install -s /bin
export PATH=/bin
mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; mount -t tmpfs t /tmp
echo 1 > /proc/sys/kernel/printk
ip link set lo up
for m in loop fat vfat nls_cp437 nls_iso8859-1 nls_utf8; do insmod /mod/$m.ko; done
fehler=0
ist() { if [ "$2" = "$3" ]; then echo "ok      $1: $2"; else echo "FEHLER  $1: '$2' statt '$3'"; fehler=$((fehler + 1)); fi; }
druecken() { wget -T 30 -qO- --header 'X-Zellen: 1' --post-data '' http://127.0.0.1:8795/stick 2>&1; }
gleich() { cmp -s "$1" "$2" && echo gleich || echo anders; }
neu() { dd if=/dev/zero of=/tmp/$1 bs=1024 count=$2 2>/dev/null; mkfs.vfat -n TEST /tmp/$1 >/dev/null; } # Abbild, KB
rein() { mkdir -p "$2"; mount -t vfat -o loop,iocharset=utf8,$3 /tmp/$1 "$2"; }
P=/media/usb/1/1234-ABCD

if ! grep -q teil=2 /proc/cmdline; then
mkdir -p /rw_data/zellen; cp /tagebuch.csv /rw_data/zellen/
/zellend & sleep 3
ist "kein Stick" "$(druecken)" '{"stick":"kein-stick"}'
neu a.img 8192; rein a.img $P rw
ist "Stick" "$(druecken)" '{"stick":"ok"}'
ist "Inhalt" "$(gleich /tagebuch.csv $P/zellen-tagebuch.csv)" gleich
ist "ueberschreiben" "$(druecken)" '{"stick":"ok"}'
umount $P; rein a.img $P rw; mount -o remount,ro $P
ist "nach dem Abziehen noch da" "$(gleich /tagebuch.csv $P/zellen-tagebuch.csv)" gleich
echo alt > /tmp/alt; mount -o remount,rw $P; cp /tmp/alt $P/zellen-tagebuch.csv; mount -o remount,ro $P
ist "schreibgeschuetzt eingebunden" "$(druecken)" '{"stick":"ok"}'
ist "Inhalt" "$(gleich /tagebuch.csv $P/zellen-tagebuch.csv)" gleich
ist "ohne Kennung" "$(wget -T 30 -qO- --post-data '' http://127.0.0.1:8795/stick 2>&1)" '{"stick":"unbekannt"}'
ist "GET" "$(wget -T 30 -qO- --header 'X-Zellen: 1' http://127.0.0.1:8795/stick 2>&1)" '{"stick":"unbekannt"}'
umount $P
rein a.img "/media/usb/1/MEIN STICK" rw
rm "/media/usb/1/MEIN STICK/zellen-tagebuch.csv"
ist "Leerzeichen im Namen" "$(druecken) $(gleich /tagebuch.csv '/media/usb/1/MEIN STICK/zellen-tagebuch.csv')" '{"stick":"ok"} gleich'
umount "/media/usb/1/MEIN STICK"
neu voll.img 1024; rein voll.img $P rw; cp /tmp/alt $P/zellen-tagebuch.csv; dd if=/dev/zero of=$P/fuell bs=512 2>/dev/null
ist "voll" "$(druecken)" '{"stick":"voll"}'
ist "voll: alte Datei unberuehrt" "$(gleich /tmp/alt $P/zellen-tagebuch.csv) $(ls $P | tr '\n' ' ')" 'gleich fuell zellen-tagebuch.csv '
umount $P
L=$(losetup -f); losetup -r $L /tmp/a.img; mount -t vfat -o ro,iocharset=utf8 $L $P
ist "Schreibschutz am Stick" "$(druecken)" '{"stick":"gesperrt"}'
umount $P; losetup -d $L
rein a.img $P rw
( sleep 6 | nc 127.0.0.1 8795 >/dev/null ) & sleep 1
n1=$(grep -o '"nr":[0-9]*' /tmp/zellen/werte.json); a=$(druecken); n2=$(grep -o '"nr":[0-9]*' /tmp/zellen/werte.json)
ist "haengende Verbindung davor" "$a" '{"stick":"ok"}'
[ "$n1" != "$n2" ]; ist "Werte liefen weiter ($n1, $n2)" $? 0
pkill -x zellend; /zellend & sleep 2
ist "nach Neustart des Leseprogramms" "$(druecken)" '{"stick":"ok"}'
sleep 2; ist "Reste" "$(ps | grep -c '[z]ellend')" 1
netstat -ltn | grep 8795
pkill -x zellend; sleep 1; rm -rf /rw_data/zellen; /zellend & sleep 2
ist "leeres Tagebuch" "$(druecken)" '{"stick":"leer"}'
ist "leer: Stick unberuehrt" "$(gleich /tagebuch.csv $P/zellen-tagebuch.csv)" gleich
else

echo "--- Installer, wie im Auto"
I=/rw_data/ioniqapp; mkdir -p $I/bin $I/addons; echo 'addon.conf' > $I/bin/ioniqapp-boot.sh
neu a.img 8192; rein a.img $P rw; mkdir -p $P/zellen-addon; cp /tagebuch.csv $P/zellen-tagebuch.csv; cp -r /addon $P/zellen-addon/zellen
ist "Tagebuch fehlt, Stick hat eins" "$(sh /installieren.sh | tee /tmp/i1 | grep -c -E 'zurueckgeholt|auf den Stick gesichert|RESULT: Zellen ist installiert')" 3
ist "zurueckgeholt" "$(gleich /tagebuch.csv /rw_data/zellen/tagebuch.csv)" gleich
ist "Knopf nach Installation" "$(druecken)" '{"stick":"ok"}'
rm $P/zellen-tagebuch.csv; mount -o remount,ro $P
ist "Installer mit schreibgeschuetztem Stick" "$(sh /installieren.sh | tee /tmp/i2 | grep -c 'auf den Stick gesichert') $(gleich /tagebuch.csv $P/zellen-tagebuch.csv)" '1 gleich'
grep RESULT /tmp/i1 /tmp/i2
sh /entfernen.sh
reste() { echo "$(ls -d /rw_data/zellen /tmp/zellen 2>/dev/null | wc -l) $(ls -A $I/addons | wc -l) $(ps | grep -c '[z]ellend')"; }
ist "nach dem Entfernen alles weg (Ordner, Kachel, Programm)" "$(reste)" '0 0 0'
ist "Sicherung auf dem Stick bleibt" "$(gleich /tagebuch.csv $P/zellen-tagebuch.csv)" gleich
ist "nochmal entfernen" "$(sh /entfernen.sh)" 'RESULT: Zellen ist nicht installiert.'
mkdir -p /rw_data/zellen; cp /tagebuch.csv /rw_data/zellen/
sh /entfernen.sh; ist "nur das Tagebuch war uebrig" "$(reste)" '0 0 0'
# Ein Leseprogramm, das beim Beenden erst nach 2 Sekunden sichert
sh /installieren.sh >/dev/null; pkill -x zellend; sleep 1
printf '#!/bin/busybox sh\ntrap "sleep 2; mkdir -p /rw_data/zellen; echo spaet > /rw_data/zellen/tagebuch.csv; exit" TERM\nwhile :; do sleep 1; done\n' > $I/addons/zellen/zellend
sh $I/addons/zellen/run.sh start; sleep 1; ist "langsames Leseprogramm laeuft" "$(ps | grep -c '[z]ellend')" 1
sh /entfernen.sh; sleep 3; ist "spaetes Sichern bringt nichts zurueck" "$(reste)" '0 0 0'
umount $P; rm -rf /rw_data/zellen; neu leer.img 8192; rein leer.img $P rw; mkdir $P/zellen-addon; cp -r /addon $P/zellen-addon/zellen
ist "erste Installation, nichts da" "$(sh /installieren.sh | tee /tmp/i3 | grep -c -E 'zurueckgeholt|gesichert')" 0
grep RESULT /tmp/i3
fi
echo "=== $fehler Fehler ==="
poweroff -f

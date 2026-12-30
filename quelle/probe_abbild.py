"""Baut aus Alpine-Paketen das Startabbild fuer probe_linux.sh (QEMU, aarch64) und startet beide Haelften.
Aufruf: probe_abbild.py <ordner> <qemu-system-aarch64>
Im Ordner liegen: kern/ (entpacktes linux-virt), bb/ (entpacktes busybox-static), zellend-arm
(zig cc -target aarch64-linux-musl -static zellend.c)."""
import gzip
import hashlib
import os
import subprocess
import sys

L, QEMU = sys.argv[1:3]
HIER = os.path.dirname(os.path.abspath(__file__))
ADDON = os.path.dirname(HIER)
MODULE = ("loop", "fat", "vfat", "nls_cp437", "nls_iso8859-1", "nls_utf8")
eintraege = []


def datei(name, inhalt, rechte=0o100755):
    eintraege.append((name, inhalt, rechte))


def lies(*teile):
    with open(os.path.join(*teile), "rb") as f:
        return f.read()


for o in ("bin", "dev", "proc", "sys", "tmp", "mod", "media", "media/usb", "media/usb/1", "rw_data", "addon"):
    datei(o, b"", 0o40755)
datei("bin/busybox", lies(L, "bb/bin/busybox.static"))
for ordner, _, namen in os.walk(os.path.join(L, "kern/lib/modules")):
    for n in namen:
        if n.endswith(".ko.gz") and n[:-6] in MODULE:
            datei("mod/" + n[:-3], gzip.decompress(lies(ordner, n)))
arm = lies(L, "zellend-arm")
datei("zellend", arm)
datei("tagebuch.csv", lies(HIER, "beispiel-tagebuch.csv"), 0o100644)
datei("init", lies(HIER, "probe_linux.sh"))
datei("installieren.sh", lies(ADDON, "stick/zellen-installieren.sh"))
datei("entfernen.sh", lies(ADDON, "stick/zellen-entfernen.sh"))
summen = ""
for n in "addon.conf Zellen.qml icon.png auto.png akku.png schein.png run.sh zellend".split():
    b = arm if n == "zellend" else lies(ADDON, "zellen", n)
    datei("addon/" + n, b)
    summen += hashlib.sha256(b).hexdigest() + "  " + n + "\n"
datei("addon/SHA256SUMS", summen.encode())
datei("TRAILER!!!", b"", 0)

cpio = bytearray()
for i, (name, inhalt, rechte) in enumerate(eintraege, 1):
    n = name.encode() + b"\0"
    cpio += b"070701" + b"".join(b"%08X" % x for x in (i, rechte, 0, 0, 1, 0, len(inhalt), 0, 0, 0, 0, len(n), 0)) + n
    cpio += b"\0" * (-len(cpio) % 4) + inhalt
    cpio += b"\0" * (-len(cpio) % 4)
abbild = os.path.join(L, "abbild.gz")
with open(abbild, "wb") as f:
    f.write(gzip.compress(bytes(cpio), 1))

laeufe = [subprocess.Popen(
    [QEMU, "-M", "virt", "-cpu", "cortex-a57", "-smp", "2", "-m", "512", "-nographic", "-no-reboot", "-nic", "none",
     "-kernel", os.path.join(L, "kern/boot/vmlinuz-virt"), "-initrd", abbild,
     "-append", "console=ttyAMA0 quiet loglevel=1 panic=-1 teil=%d" % t],
    stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) for t in (1, 2)]
gut = 0
for p in laeufe:
    text = p.communicate(timeout=180)[0].decode("utf-8", "replace").replace("\r", "")
    print(text)
    gut += "=== 0 Fehler ===" in text
sys.exit(0 if gut == 2 else 1)

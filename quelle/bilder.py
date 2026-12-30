"""Macht aus dem Originalbild (auto-original.png) die drei Bilder der Seite.
   auto.png    das Auto, 1100 px breit, ohne die fast unsichtbaren bunten Randpixel
   akku.png    nur die Akkuplatten, tuerkis eingefaerbt - die Seite deckt sie bis zum Ladestand auf
   schein.png  heller Schein dahinter, damit sich das dunkle Auto nachts vom Grund abhebt
Aufruf: bilder.py <auto-original.png> <zielordner>"""
import os
import sys

from PyQt5.QtCore import QPointF, QRect, Qt
from PyQt5.QtGui import QColor, QGuiApplication, QImage, QPainter, QPolygonF, QRadialGradient, qAlpha, qBlue, qGreen, qRed, qRgba

app = QGuiApplication(sys.argv)
quelle, ziel = sys.argv[1:3]
bild = QImage(quelle).convertToFormat(QImage.Format_ARGB32)

AUSSCHNITT = QRect(4, 97, 1770, 692)
BREIT = 1100
S = BREIT / AUSSCHNITT.width()
HOCH = round(AUSSCHNITT.height() * S)

# Randpixel unter 5 % Deckkraft weg (sie tragen Zufallsfarben)
z = bild.bits()
z.setsize(bild.byteCount())
roh = bytearray(bytes(z))
for i in range(3, len(roh), 4):
    if roh[i] < 13:
        roh[i - 3:i + 1] = b"\0\0\0\0"
bild = QImage(bytes(roh), bild.width(), bild.height(), bild.bytesPerLine(), QImage.Format_ARGB32).copy()


def klein(b):
    b = b.copy(AUSSCHNITT).convertToFormat(QImage.Format_ARGB32_Premultiplied)
    return b.scaled(BREIT, HOCH, Qt.IgnoreAspectRatio, Qt.SmoothTransformation).convertToFormat(QImage.Format_ARGB32)


# Weicher Schatten unter die Reifen, sonst klebt das freigestellte Auto am Tag wie ein Aufkleber auf dem Grund
boden = QImage(bild.size(), QImage.Format_ARGB32_Premultiplied)
boden.fill(Qt.transparent)
p = QPainter(boden)
for mitte, halb, hoch, deckung in ((900, 860, 34, 90), (303, 190, 20, 150), (1515, 190, 20, 150)):
    p.save()
    p.translate(mitte, 760)
    p.scale(halb, hoch)
    g = QRadialGradient(0, 0, 1)
    g.setColorAt(0, QColor(0, 0, 0, deckung))
    g.setColorAt(0.6, QColor(0, 0, 0, deckung // 2))
    g.setColorAt(1, QColor(0, 0, 0, 0))
    p.fillRect(-1, -1, 2, 2, g)
    p.restore()
p.drawImage(0, 0, bild)
p.end()
klein(boden).save(os.path.join(ziel, "auto.png"))

# Akkuplatten oben und Vorderkante, das orange Kabel dazwischen bleibt frei
maske = QImage(bild.size(), QImage.Format_ARGB32)
maske.fill(Qt.transparent)
p = QPainter(maske)
p.setRenderHint(QPainter.Antialiasing)
p.setPen(Qt.NoPen)
p.setBrush(Qt.white)
FLAECHEN = (((605, 563), (1176, 563), (1216, 613), (579, 613)),       # die sechs Module von oben
            ((574, 627), (1228, 627), (1228, 639), (574, 639)))       # Vorderkante unter dem orangen Kabel
for f in FLAECHEN:
    p.drawPolygon(QPolygonF([QPointF(x, y) for x, y in f]))
p.end()

farbe = QImage(bild.size(), QImage.Format_ARGB32)
farbe.fill(Qt.transparent)
for y in range(555, 645):
    for x in range(570, 1235):
        m = qAlpha(maske.pixel(x, y))
        if not m:
            continue
        c = bild.pixel(x, y)
        hell = min(1.0, (0.3 * qRed(c) + 0.55 * qGreen(c) + 0.15 * qBlue(c)) / 175)
        farbe.setPixel(x, y, qRgba(int(20 + 90 * hell ** 3), int(70 + 170 * hell), int(75 + 130 * hell), int(m * 0.86)))
voll = klein(farbe)
xs, ys = [], []
for y in range(HOCH):
    for x in range(BREIT):
        if qAlpha(voll.pixel(x, y)) > 8:
            xs.append(x)
            ys.append(y)
r = QRect(min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1)
voll.copy(r).save(os.path.join(ziel, "akku.png"))

schein = QImage(1100, 500, QImage.Format_ARGB32_Premultiplied)
schein.fill(Qt.transparent)
p = QPainter(schein)
p.translate(550, 250)
p.scale(550, 250)
g = QRadialGradient(0, 0, 1)
for ort, deckung in ((0, 200), (0.45, 150), (0.75, 60), (1, 0)):
    g.setColorAt(ort, QColor(58, 82, 112, deckung))
p.fillRect(-1, -1, 2, 2, g)
p.end()
schein.save(os.path.join(ziel, "schein.png"))

print("auto.png", BREIT, "x", HOCH, "| akku.png bei", r.x(), r.y(), r.width(), r.height())

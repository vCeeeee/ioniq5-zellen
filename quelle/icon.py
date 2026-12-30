"""Malt das Kachelbild 99x99 (Akku mit Zellen) im Farbverlauf der IONIQ-Tools-Kacheln. Aufruf: icon.py <ziel.png>"""
import sys
from PyQt5.QtCore import QRectF, Qt
from PyQt5.QtGui import QColor, QGuiApplication, QImage, QLinearGradient, QPainter, QPen

app = QGuiApplication(sys.argv)
bild = QImage(99, 99, QImage.Format_ARGB32)
bild.fill(Qt.transparent)
p = QPainter(bild)
p.setRenderHint(QPainter.Antialiasing)
g = QLinearGradient(20, 26, 80, 74)
g.setColorAt(0, QColor("#1FC8B4"))
g.setColorAt(1, QColor("#1E8FE8"))
stift = QPen(g, 5)
stift.setJoinStyle(Qt.RoundJoin)
p.setPen(stift)
p.drawRoundedRect(QRectF(17, 28, 60, 43), 9, 9)
p.setPen(Qt.NoPen)
p.setBrush(g)
p.drawRoundedRect(QRectF(80.5, 42, 5, 15), 2.5, 2.5)
for i, hoch in enumerate((23, 27, 19, 25)):  # vier Zellen, eine schwaechere
    p.drawRoundedRect(QRectF(26 + i * 11.4, 63 - hoch, 7.6, hoch), 2, 2)
p.end()
sys.exit(0 if bild.save(sys.argv[1]) else 1)

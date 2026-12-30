"""Zeigt Zellen.qml ohne Fenster an und speichert ein Bild. Aufruf: vorschau.py <Zellen.qml> <werte.json> <bild.png> [tag] [kurve] [buch=<tagebuch.csv>] [wahl=0..3]"""
import os
import sys

os.environ["QML_DISABLE_DISK_CACHE"] = "1"
os.environ["QT_QUICK_BACKEND"] = "software"  # der Bildabgriff stuerzt sonst im Grafiktreiber ab
from PyQt5.QtCore import QTimer, QUrl
from PyQt5.QtGui import QGuiApplication
from PyQt5.QtQuick import QQuickView

qml, werte, bild = sys.argv[1:4]
app = QGuiApplication(sys.argv)
v = QQuickView()
meldungen = []
v.engine().warnings.connect(lambda l: meldungen.extend(x.toString() for x in l))
v.setSource(QUrl.fromLocalFile(os.path.abspath(qml)))
if v.status() == QQuickView.Error:
    print("\n".join(e.toString() for e in v.errors()))
    sys.exit(1)
o = v.rootObject()
o.setProperty("quelle", QUrl.fromLocalFile(os.path.abspath(werte)).toString())
if "tag" in sys.argv[4:]:
    o.setProperty("tag", True)
if "kurve" in sys.argv[4:]:
    o.setProperty("kurveOffen", True)
for a in sys.argv[4:]:
    if a.startswith("buch="):
        o.setProperty("buchQuelle", QUrl.fromLocalFile(os.path.abspath(a[5:])).toString())
        o.setProperty("buchOffen", True)
    if a.startswith("wahl="):
        o.setProperty("buchWahl", int(a[5:]))
v.setPosition(-4000, -4000)
v.show()


def fertig():
    ok = v.grabWindow().save(bild)
    print("Lage:", o.property("lage"), "| Bild:", ok, "| Meldungen:", meldungen or "keine")
    app.exit(0 if ok else 1)


QTimer.singleShot(2500, fertig)
sys.exit(app.exec_())

"""Klickt auf "Auf USB" gegen einen nachgebauten Dienst auf Port 8795 und prueft Beschriftung, Mehrfachtippen und Rueckkehr.
Aufruf: probe_knopf.py (braucht PyQt5)"""
import os, sys, threading, time
os.environ["QML_DISABLE_DISK_CACHE"] = "1"; os.environ["QT_QUICK_BACKEND"] = "software"
from http.server import BaseHTTPRequestHandler, HTTPServer
from PyQt5.QtCore import QUrl, QPoint, Qt
from PyQt5.QtGui import QGuiApplication
from PyQt5.QtQuick import QQuickView
from PyQt5.QtTest import QTest
H_ = os.path.dirname(os.path.abspath(__file__)); antwort = ["ok"]; warten = [0.6]; anfragen = []
class H(BaseHTTPRequestHandler):
    def do_POST(self):
        anfragen.append((self.path, self.headers.get("X-Zellen"), self.headers.get("Content-Length")))
        time.sleep(warten[0]); b = b'{"stick":"%s"}' % antwort[0].encode()
        self.send_response(200); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def log_message(self, *a): pass
d = HTTPServer(("127.0.0.1", 8795), H); threading.Thread(target=d.serve_forever, daemon=True).start()
app = QGuiApplication(sys.argv); v = QQuickView(); mel = []
v.engine().warnings.connect(lambda l: mel.extend(x.toString() for x in l))
v.setSource(QUrl.fromLocalFile(os.path.join(os.path.dirname(H_), "zellen", "Zellen.qml"))); o = v.rootObject()
o.setProperty("quelle", QUrl.fromLocalFile(H_ + "/beispiel-werte.json").toString()); o.setProperty("buchQuelle", QUrl.fromLocalFile(H_ + "/beispiel-tagebuch.csv").toString())
v.setPosition(-4000, -4000); v.show(); QTest.qWait(500); f = 0
def klick(x, y): QTest.mouseClick(v, Qt.LeftButton, Qt.NoModifier, QPoint(x, y))
def ist(n, a, b):
    global f
    print("ok     " if a == b else "FEHLER ", n, a if a == b else (a, b)); f += a != b
klick(536, 135); QTest.qWait(300); ist("auf der Zellenseite ohne Wirkung", len(anfragen), 0)
klick(304, 135); QTest.qWait(300); ist("Tagebuch offen", o.property("buchOffen"), True)
klick(536, 135); QTest.qWait(250); ist("waehrenddessen", o.property("stickText"), "Moment …"); klick(536, 135); klick(536, 135)
QTest.qWait(900); ist("danach", (o.property("stickText"), o.property("stickLage")), ("Gesichert", 2))
ist("nur eine Anfrage trotz Mehrfachtippen", anfragen, [("/stick", "1", "0")])
QTest.qWait(6200); ist("Rueckkehr", (o.property("stickText"), o.property("stickLage")), ("Auf USB", 0))
warten[0] = 0
for a, t in (("kein-stick", "Kein Stick"), ("voll", "Stick ist voll"), ("gesperrt", "Schreibschutz"), ("leer", "Noch leer"), ("fehler", "Fehler"), ("quatsch", "Fehler")):
    antwort[0] = a; klick(536, 135); QTest.qWait(400); ist(a, (o.property("stickText"), o.property("stickLage")), (t, 3))
d.shutdown(); d.server_close(); klick(536, 135); QTest.qWait(6000); ist("Leseprogramm aus", o.property("stickText"), "Fehler")
print("Meldungen:", mel or "keine", "|", f, "Fehler", flush=True); os._exit(f)

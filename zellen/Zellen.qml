import QtQuick 2.4

/*
 * Zellen - Zellspannungen und Akkuwerte des Ioniq 5 als Add-on fuer IONIQ Tools (1920x720, Qt 5.4, nur ES5).
 * Liest jede Sekunde /tmp/zellen/werte.json und fuer das Tagebuch /tmp/zellen/tagebuch.csv, beides von zellend.
 * "Auf USB" bittet zellend, das Tagebuch auf den Stick zu schreiben. Sendet nichts ans Auto und aendert dort nichts.
 */
Rectangle {
    id: seite
    width: 1920
    height: 720

    signal closeRequested()

    property string quelle: "file:///tmp/zellen/werte.json"
    property string buchQuelle: "file:///tmp/zellen/tagebuch.csv"
    property bool tag: (typeof AppHomeModel !== "undefined" && AppHomeModel.dayLightSuffix === "#GUI_DAY")

    property color cGrund:   tag ? "#F2F3F5" : "#0A0B0D"
    property color cTitel:   tag ? "#ECEEF1" : "#0D0E12"
    property color cKarte:   tag ? "#FFFFFF" : "#14161B"
    property color cRand:    tag ? "#CBD0D8" : "#262A32"
    property color cText:    tag ? "#14181D" : "#FFFFFF"
    property color cLeise:   tag ? "#5C6672" : "#98A2B0"
    property color cAkzent:  tag ? "#009AD6" : "#27B4EA"
    property color cGut:     tag ? "#00866F" : "#3ED6A6"
    property color cAchtung: tag ? "#B45F00" : "#F5A524"
    property color cHeiss:   tag ? "#D01F1F" : "#FF4D4D"

    property var w: null          // letzter Stand
    property int letzteNr: -1
    property int still: 0         // Sekunden ohne neue Datei
    property bool laeuft: w !== null && still < 5

    color: cGrund

    // ---- Zahlen --------------------------------------------------------------------------------------------------
    function da(x) { return laeuft && x !== null && x !== undefined }
    function zahl(x, teiler, stellen) { return da(x) ? (x / teiler).toFixed(stellen).replace(".", ",") : "–" }

    property int diff: da(w ? w.zmin : null) ? w.zmax - w.zmin : -1
    property string lage: {
        if (w === null || still >= 5) return "Leseprogramm läuft nicht"
        if (!w.can) return "CAN-Bus nicht erreichbar"
        if (w.alter < 0) return "Warte auf Daten vom Auto …"
        if (w.alter > 60) return "Auto sendet gerade nichts"
        if (w.zmin === null) return "Warte auf Zellwerte …"
        return "Live"
    }
    property bool lageGut: laeuft && w.can === 1 && w.alter >= 0 && w.alter <= 60 && w.zmin !== null

    property int genau: da(w ? w.genau : null) ? w.genau : 1        // Schrittweite der Zellwerte in mV: 1 oder 20
    property int stellen: genau === 1 ? 3 : 2
    property bool heizt: da(w ? w.heizt : null) && w.heizt === 1    // Akkuheizung laeuft

    // Die Karten bleiben stehen und holen sich nur ihren Text; eine Liste als Modell wuerde sie jede Sekunde neu bauen
    function zelle(i, feld) {
        var v = w === null ? {} : w
        if (i === 0) {
            if (feld === "wert") return zahl(v.zmin, 1000, stellen)
            return feld === "klein" ? "tiefste 30 Min" : da(v.tiefst) ? zahl(v.tiefst, 1000, stellen) + " V" : "–"
        }
        if (i === 1) {
            if (feld === "wert") return zahl(v.zmax, 1000, stellen)
            return feld === "klein" ? "Genauigkeit" : genau + " mV"
        }
        if (i === 2) {
            if (feld === "wert") return diff < 0 ? "–" : diff < genau ? "< " + genau : "" + diff
            return feld === "klein" ? "größter 30 Min" : da(v.groesst) ? (v.groesst < genau ? "< " + genau : v.groesst) + " mV" : "–"
        }
        if (feld === "wert") return v.zellen ? zahl(v.volt, 10 * v.zellen, 3) : "–"
        return feld === "klein" ? "in Reihe" : v.zellen ? v.zellen + " Zellen" : "–"
    }
    function akku(i, feld) {
        var v = w === null ? {} : w
        if (i === 0) {
            if (feld === "titel") return fluss < 0 ? "In den Akku" : fluss > 0 ? "Aus dem Akku" : "Leistung"
            if (feld === "wert") return da(v.kw) ? zahl(Math.abs(v.kw), 10, 1) : "–"
            return "kW"
        }
        if (i === 1) {
            if (feld === "titel") return "Packspannung"
            return feld === "wert" ? zahl(v.volt, 10, 1) : "V"
        }
        if (i === 2) {
            if (feld === "titel") return "Akkutemperatur"
            return feld === "wert" ? (da(v.tmin) ? zahl((v.tmin + v.tmax) * 5, 10, 1).replace("-", "−") : "–") : "°C"
        }
        if (feld === "titel") return "Darf laden mit"
        return feld === "wert" ? zahl(v.laden, 100, 0) : "kW"
    }
    // Rechts klein in der Karte: beim Strom die Ampere, bei der Temperatur kaelteste / waermste Stelle oder die Heizung
    function akkuKlein(i, feld) {
        var v = w === null ? {} : w
        if (i === 0) return feld === "klein" ? "Strom" : strom
        if (heizt) return feld === "klein" ? "Heizung" : v.heizwatt > 0 ? zahl(v.heizwatt, 1000, 1) + " kW" : "an"
        return feld === "klein" ? "kalt / warm" : da(v.tmin) ? v.tmin + " / " + v.tmax + " °C" : "–"
    }
    property string strom: da(w ? w.ampere : null) ? zahl(w.ampere, 10, 1).replace("-", "−") + " A" : "–"
    property real stand: da(w ? w.soc : null) ? w.soc / 200 : 0   // 0 .. 1
    property bool kurveOffen: false
    property int fluss: da(w ? w.kw : null) ? w.kw : 0   // 0,1 kW, minus = in den Akku

    // ---- Tagebuch ------------------------------------------------------------------------------------------------
    property bool buchOffen: false
    property int buchWahl: 0          // 0 SOH, 1 Unterschied in Ruhe, 2 groesster Unterschied, 3 Temperatur
    property var buch: []             // je Tag [Tage seit 1970, SOH, Ruhe, groesster, kaelteste, waermste], null = unbekannt
    property string buchText: ""
    onBuchOffenChanged: if (buchOffen) buchLesen()
    onBuchWahlChanged: verlauf.requestPaint()
    onBuchChanged: verlauf.requestPaint()

    function buchLesen() {
        var x = new XMLHttpRequest()
        x.onreadystatechange = function() {
            if (x.readyState !== XMLHttpRequest.DONE || x.responseText === seite.buchText) return
            var neu = [], z = x.responseText.split("\n"), i, k, f, m
            for (i = 0; i < z.length; i++) {
                f = z[i].split(";")
                m = /^(\d{4})-(\d\d)-(\d\d)$/.exec(f[0])
                if (!m) continue
                var zeile = [Date.UTC(+m[1], m[2] - 1, +m[3]) / 86400000], spalte = [1, 2, 3, 6, 7]
                for (k = 0; k < spalte.length; k++) zeile.push(f[spalte[k]] ? parseInt(f[spalte[k]], 10) : null)
                neu.push(zeile)
            }
            seite.buchText = x.responseText
            seite.buch = neu
        }
        try { x.open("GET", buchQuelle, true); x.send(null) } catch (e) {}
    }
    Timer { interval: 10000; running: seite.buchOffen; repeat: true; onTriggered: seite.buchLesen() }

    // ---- Tagebuch auf den USB-Stick ------------------------------------------------------------------------------
    property string stickUrl: "http://127.0.0.1:8795/stick"
    property int stickLage: 0         // 0 bereit, 1 schreibt gerade, 2 gesichert, 3 hat nicht geklappt
    property string stickText: "Auf USB"
    property int stickNr: 0           // eine zu spaete Antwort zaehlt nicht mehr

    function stickEnde(was) {
        var texte = { "ok": "Gesichert", "kein-stick": "Kein Stick", "voll": "Stick ist voll", "gesperrt": "Schreibschutz", "leer": "Noch leer" }
        stickNr = stickNr + 1
        stickText = texte[was] ? texte[was] : "Fehler"
        stickLage = was === "ok" ? 2 : 3
        stickUhr.interval = 6000
        stickUhr.restart()
    }
    function stickSichern() {
        if (stickLage === 1) return
        var x = new XMLHttpRequest(), nr = stickNr
        stickLage = 1
        stickText = "Moment …"
        stickUhr.interval = 25000
        stickUhr.restart()
        x.onreadystatechange = function() {
            if (x.readyState !== XMLHttpRequest.DONE || nr !== seite.stickNr) return
            var was = ""
            try { was = JSON.parse(x.responseText).stick } catch (e) {}
            seite.stickEnde(was)
        }
        try {
            x.open("POST", stickUrl, true)
            x.setRequestHeader("X-Zellen", "1")
            x.send("")
        } catch (e) { stickEnde("") }
    }
    Timer {
        id: stickUhr
        onTriggered: {
            if (seite.stickLage === 1) { seite.stickEnde(""); return }
            seite.stickLage = 0
            seite.stickText = "Auf USB"
        }
    }

    function zwei(n) { return n < 10 ? "0" + n : "" + n }
    function datum(tage) {
        var d = new Date(tage * 86400000)
        return zwei(d.getUTCDate()) + "." + zwei(d.getUTCMonth() + 1) + "." + zwei(d.getUTCFullYear() % 100)
    }
    // Erster (richtung 1) oder letzter (-1) bekannter Wert einer Spalte
    function buchWert(spalte, richtung) {
        for (var i = richtung > 0 ? 0 : buch.length - 1; i >= 0 && i < buch.length; i += richtung)
            if (buch[i][spalte] !== null) return buch[i][spalte]
        return null
    }
    function strich(x) { return x === null ? "–" : ("" + x).replace("-", "−") }
    function buchKarte(i, feld) {
        if (i === 3) {
            if (feld === "wert") return buch.length ? strich(buchWert(4, -1)) + " / " + strich(buchWert(5, -1)) : "–"
            if (feld === "klein") return "kalt / warm"
            return buch.length ? datum(buch[buch.length - 1][0]) : "–"
        }
        if (feld === "wert") return strich(buchWert(i + 1, -1))
        return feld === "klein" ? "am Anfang" : strich(buchWert(i + 1, 1)) + (i === 0 ? " %" : " mV")
    }

    // ---- Lesen ---------------------------------------------------------------------------------------------------
    function lesen() {
        var x = new XMLHttpRequest()
        x.onreadystatechange = function() {
            if (x.readyState !== XMLHttpRequest.DONE) return
            var neu = null
            try { neu = JSON.parse(x.responseText) } catch (e) { neu = null }
            if (neu === null || neu.ende !== 1 || neu.nr === seite.letzteNr) {
                seite.still = seite.still + 1
                return
            }
            seite.letzteNr = neu.nr
            seite.still = 0
            seite.w = neu
            if (seite.kurveOffen && !seite.buchOffen) kurve.requestPaint()
        }
        try {
            x.open("GET", seite.quelle, true)
            x.send(null)
        } catch (e) {
            seite.still = seite.still + 1
        }
    }

    Timer { interval: 1000; running: true; repeat: true; triggeredOnStart: true; onTriggered: seite.lesen() }

    // Beruehrungen nicht an die Home-Seite dahinter durchlassen
    MouseArea { anchors.fill: parent }

    // ---- Kopfzeile -----------------------------------------------------------------------------------------------
    Rectangle {
        x: 0; y: 90; width: 1920; height: 90
        color: seite.cTitel

        Rectangle {
            x: 16; width: 174; height: 68; radius: 14
            anchors.verticalCenter: parent.verticalCenter
            color: zurueck.pressed ? seite.cRand : seite.cKarte
            border.color: zurueck.pressed ? seite.cAkzent : seite.cRand
            border.width: 1
            Text {
                anchors.centerIn: parent
                text: "<  Home"
                color: seite.cText
                font.family: "HKMC_FONT_R"; font.pixelSize: 32
            }
            MouseArea { id: zurueck; anchors.fill: parent; onClicked: seite.closeRequested() }
        }
        Rectangle {
            x: 204; width: 200; height: 68; radius: 14
            anchors.verticalCenter: parent.verticalCenter
            color: umschalten.pressed ? seite.cRand : seite.cKarte
            border.color: umschalten.pressed ? seite.cAkzent : seite.cRand
            border.width: 1
            Text {
                anchors.centerIn: parent
                text: seite.buchOffen ? "Zellen" : "Tagebuch"
                color: seite.cText
                font.family: "HKMC_FONT_R"; font.pixelSize: 32
            }
            MouseArea { id: umschalten; anchors.fill: parent; onClicked: seite.buchOffen = !seite.buchOffen }
        }
        Rectangle {
            x: 418; width: 236; height: 68; radius: 14
            visible: seite.buchOffen
            anchors.verticalCenter: parent.verticalCenter
            color: aufUsb.pressed ? seite.cRand : seite.cKarte
            border.color: seite.stickLage === 2 ? seite.cGut : seite.stickLage === 3 ? seite.cAchtung : aufUsb.pressed ? seite.cAkzent : seite.cRand
            border.width: seite.stickLage > 1 ? 3 : 1
            Text {
                anchors.centerIn: parent
                text: seite.stickText
                color: seite.stickLage === 2 ? seite.cGut : seite.stickLage === 3 ? seite.cAchtung : seite.cText
                font.family: "HKMC_FONT_R"; font.pixelSize: 32
            }
            MouseArea { id: aufUsb; anchors.fill: parent; onClicked: seite.stickSichern() }
        }

        Text {
            anchors.centerIn: parent
            text: seite.buchOffen ? "Akku-Tagebuch" : "Zellen"
            color: seite.cText
            font.family: "HKMC_FONT_B"; font.pixelSize: 42
        }

        Row {
            anchors.right: parent.right; anchors.rightMargin: 28
            anchors.verticalCenter: parent.verticalCenter
            spacing: 14
            Rectangle {
                width: 14; height: 14; radius: 7
                anchors.verticalCenter: parent.verticalCenter
                color: seite.lageGut ? seite.cGut : seite.cAchtung
            }
            Text {
                text: seite.lage
                color: seite.cText
                font.family: "HKMC_FONT_R"; font.pixelSize: 28
            }
        }

        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: seite.cRand }
    }

    // ---- Mitte: das Auto, der Akku fuellt sich bis zum Ladestand --------------------------------------------------
    Item {
        x: 410; y: 184; width: 1100; height: 536
        visible: !seite.kurveOffen && !seite.buchOffen

        Image { anchors.horizontalCenter: parent.horizontalCenter; y: -24; source: "schein.png"; visible: !seite.tag; asynchronous: true }
        Image { id: auto; y: 6; width: 1100; height: 430; source: "auto.png"; asynchronous: true }

        // Ausschnitt so breit wie der Ladestand; Lage und Groesse von akku.png kommen aus quelle/bilder.py
        Item {
            x: 354; y: auto.y + 289; height: 48
            width: Math.round(407 * seite.stand)
            clip: true
            visible: auto.status === Image.Ready
            Image { id: fuellung; source: "akku.png"; asynchronous: true }
        }
        SequentialAnimation {
            running: seite.fluss < -2 && !seite.kurveOffen && !seite.buchOffen
            loops: Animation.Infinite
            onRunningChanged: if (!running) fuellung.opacity = 1
            NumberAnimation { target: fuellung; property: "opacity"; from: 1; to: 0.35; duration: 1100; easing.type: Easing.InOutSine }
            NumberAnimation { target: fuellung; property: "opacity"; from: 0.35; to: 1; duration: 1100; easing.type: Easing.InOutSine }
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 438
            spacing: 14
            Text {
                id: ladestand
                text: seite.stand > 0 ? seite.zahl(seite.w.soc, 2, 1) + " %" : "–"
                color: seite.cText
                font.family: "HKMC_FONT_B"; font.pixelSize: 54
            }
            Text {
                text: "Ladestand"
                color: seite.cLeise
                font.family: "HKMC_FONT_R"; font.pixelSize: 28
                anchors.baseline: ladestand.baseline
            }
            Item { width: 34; height: 1 }
            Text {
                text: seite.da(seite.w ? seite.w.soh : null) ? seite.w.soh + " %" : "–"
                color: seite.cText
                font.family: "HKMC_FONT_B"; font.pixelSize: 54
                anchors.baseline: ladestand.baseline
            }
            Text {
                text: "SOH"
                color: seite.cLeise
                font.family: "HKMC_FONT_R"; font.pixelSize: 28
                anchors.baseline: ladestand.baseline
            }
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 502
            text: "Auto antippen für den Verlauf"
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 21
        }
        MouseArea { anchors.fill: parent; onClicked: seite.kurveOffen = true }
    }

    // ---- Mitte, nach Antippen: Verlauf der letzten 30 Minuten ----------------------------------------------------
    Rectangle {
        x: 420; y: 200; width: 1080; height: 498; radius: 16
        visible: seite.kurveOffen && !seite.buchOffen
        color: seite.cKarte
        border.color: seite.cRand; border.width: 1

        Text {
            x: 26; y: 16
            text: "Schnitt je Zelle in Volt, letzte 30 Minuten"
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 28
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 26
            y: 20
            text: "Antippen schließt"
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 21
        }

        Canvas {
            id: kurve
            x: 26; y: 70; width: 1028; height: 372
            property color strich: seite.cAkzent
            property color linie: seite.cRand
            property int achseUnten: 0   // 0,1 mV
            property int achseOben: 0
            onStrichChanged: requestPaint()
            onVisibleChanged: if (visible) requestPaint()

            onPaint: {
                var c = getContext("2d")
                c.reset()
                var v = seite.w && seite.w.verlauf ? seite.w.verlauf : []
                var i, min = 0, max = 0
                for (i = 0; i < v.length; i++) {
                    if (!v[i]) continue
                    if (!min || v[i][0] < min) min = v[i][0]
                    if (v[i][0] > max) max = v[i][0]
                }
                if (!max) { achseOben = 0; return }
                // Mindestens 40 mV hoch, sonst saehe Messrauschen wie ein Einbruch aus. Raender auf 10 mV.
                var mitte = (min + max) / 2, hub = Math.max(max - min, 400) / 2
                var unten = Math.floor((mitte - hub) / 100) * 100, oben = Math.ceil((mitte + hub) / 100) * 100
                achseUnten = unten
                achseOben = oben
                var links = 92, rechts = width - 4, tief = height - 14, hoch = 12
                function y(mv) { return tief - (mv - unten) / (oben - unten) * (tief - hoch) }
                function x(n) { return links + n / (v.length - 1) * (rechts - links) }

                c.strokeStyle = linie
                c.lineWidth = 1
                for (i = 0; i <= 4; i++) {
                    var mv = unten + (oben - unten) * i / 4
                    c.beginPath(); c.moveTo(links, y(mv)); c.lineTo(rechts, y(mv)); c.stroke()
                }

                c.strokeStyle = strich
                c.lineWidth = 4
                c.lineJoin = "round"
                c.lineCap = "round"
                var stift = false
                c.beginPath()
                for (i = 0; i < v.length; i++) {
                    if (!v[i]) { stift = false; continue }
                    if (stift) c.lineTo(x(i), y(v[i][0]))
                    else { c.moveTo(x(i), y(v[i][0])); c.lineTo(x(i) + 0.1, y(v[i][0])) }
                    stift = true
                }
                c.stroke()
            }
        }
        Repeater {
            model: 5
            Text {
                visible: kurve.achseOben > 0
                x: 26; y: kurve.y + 12 + (kurve.height - 26) * (4 - index) / 4 - height / 2
                text: ((kurve.achseUnten + (kurve.achseOben - kurve.achseUnten) * index / 4) / 10000).toFixed(3).replace(".", ",")
                color: seite.cLeise
                font.family: "HKMC_FONT_R"; font.pixelSize: 24
            }
        }
        Repeater {
            model: ["vor 30 Min", "vor 15 Min", "jetzt"]
            Text {
                visible: kurve.achseOben > 0
                x: kurve.x + 92 + index * (kurve.width - 96) / 2 - index * width / 2
                y: 450
                text: modelData
                color: seite.cLeise
                font.family: "HKMC_FONT_R"; font.pixelSize: 22
            }
        }
        Text {
            anchors.centerIn: parent
            visible: kurve.achseOben === 0
            text: "Die Kurve beginnt mit den ersten Zellwerten"
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 28
        }
        MouseArea { anchors.fill: parent; onClicked: seite.kurveOffen = false }
    }

    // ---- Links: Zellen -------------------------------------------------------------------------------------------
    Column {
        x: 24; y: 200
        visible: !seite.buchOffen
        spacing: 14
        Repeater {
            model: ["Niedrigste Zelle", "Höchste Zelle", "Unterschied", "Schnitt je Zelle"]
            Rectangle {
                width: 376; height: 114; radius: 16
                color: seite.cKarte
                border.color: seite.cRand; border.width: 1
                Text {
                    x: 20; y: 10
                    text: modelData
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 25
                }
                Text {
                    id: zellwert
                    x: 20; y: 40
                    text: seite.zelle(index, "wert")
                    color: index !== 2 || seite.diff < 0 ? seite.cText : seite.diff <= 40 ? seite.cGut : seite.cAchtung
                    font.family: "HKMC_FONT_B"; font.pixelSize: 54
                }
                Text {
                    anchors.left: zellwert.right; anchors.leftMargin: 8
                    anchors.baseline: zellwert.baseline
                    text: index === 2 ? "mV" : "V"
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 28
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 18
                    y: 50
                    text: seite.zelle(index, "klein")
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 19
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 18
                    y: 73
                    text: seite.zelle(index, "gross")
                    color: seite.cText
                    font.family: "HKMC_FONT_R"; font.pixelSize: 23
                }
            }
        }
    }

    // ---- Rechts: Akku --------------------------------------------------------------------------------------------
    Column {
        x: 1520; y: 200
        visible: !seite.buchOffen
        spacing: 14
        Repeater {
            model: 4
            Rectangle {
                width: 376; height: 114; radius: 16
                color: seite.cKarte
                border.color: seite.cRand; border.width: 1
                Text {
                    x: 20; y: 10
                    text: seite.akku(index, "titel")
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 25
                }
                Text {
                    id: akkuwert
                    x: 20; y: 40
                    text: seite.akku(index, "wert")
                    color: index === 0 && seite.fluss < 0 ? seite.cGut : index === 2 && seite.heizt ? seite.cHeiss : seite.cText
                    font.family: "HKMC_FONT_B"; font.pixelSize: 54
                }
                Text {
                    anchors.left: akkuwert.right; anchors.leftMargin: 8
                    anchors.baseline: akkuwert.baseline
                    text: seite.akku(index, "einheit")
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 28
                }
                Text {
                    visible: index === 0 || index === 2
                    anchors.right: parent.right; anchors.rightMargin: 18
                    y: 50
                    text: seite.akkuKlein(index, "klein")
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 19
                }
                Text {
                    visible: index === 0 || index === 2
                    anchors.right: parent.right; anchors.rightMargin: 18
                    y: 73
                    text: seite.akkuKlein(index, "gross")
                    color: seite.cText
                    font.family: "HKMC_FONT_R"; font.pixelSize: 23
                }
            }
        }
    }

    // ---- Tagebuch: links antippen, was rechts gezeigt wird --------------------------------------------------------
    Column {
        x: 24; y: 200
        visible: seite.buchOffen
        spacing: 14
        Repeater {
            model: ["SOH", "Unterschied in Ruhe", "Größter Unterschied", "Akkutemperatur"]
            Rectangle {
                width: 376; height: 114; radius: 16
                color: seite.cKarte
                border.color: seite.buchWahl === index ? seite.cAkzent : seite.cRand
                border.width: seite.buchWahl === index ? 3 : 1
                Text {
                    x: 20; y: 10
                    text: modelData
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 25
                }
                Text {
                    id: buchzahl
                    x: 20; y: 40
                    text: seite.buchKarte(index, "wert")
                    color: seite.cText
                    font.family: "HKMC_FONT_B"; font.pixelSize: index === 3 ? 46 : 54
                }
                Text {
                    anchors.left: buchzahl.right; anchors.leftMargin: 8
                    anchors.baseline: buchzahl.baseline
                    text: index === 0 ? "%" : index === 3 ? "°C" : "mV"
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 28
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 18
                    y: 50
                    text: seite.buchKarte(index, "klein")
                    color: seite.cLeise
                    font.family: "HKMC_FONT_R"; font.pixelSize: 19
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 18
                    y: 73
                    text: seite.buchKarte(index, "gross")
                    color: seite.cText
                    font.family: "HKMC_FONT_R"; font.pixelSize: 23
                }
                MouseArea { anchors.fill: parent; onClicked: seite.buchWahl = index }
            }
        }
    }
    Rectangle {
        x: 420; y: 200; width: 1476; height: 498; radius: 16
        visible: seite.buchOffen
        color: seite.cKarte
        border.color: seite.cRand; border.width: 1

        Text {
            x: 26; y: 16
            text: ["SOH in %", "Unterschied der Zellen in Ruhe, in mV", "Größter Unterschied am Tag, in mV", "Kälteste bis wärmste Stelle am Tag, in °C"][seite.buchWahl]
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 28
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 26
            y: 20
            text: seite.buch.length === 0 ? "" : (seite.buch.length === 1 ? "1 Tag" : seite.buch.length + " Tage") + " seit " + seite.datum(seite.buch[0][0])
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 24
        }

        Canvas {
            id: verlauf
            x: 26; y: 70; width: 1424; height: 372
            property color strich: seite.cAkzent
            property color linie: seite.cRand
            property int unten: 0
            property int oben: 0        // 0 und unten 0: nichts zu zeigen
            property int von: 0
            property int bis: 0
            onStrichChanged: requestPaint()
            onVisibleChanged: if (visible) requestPaint()

            onPaint: {
                var c = getContext("2d")
                c.reset()
                // Je Tag [Tag, tiefer Wert, hoher Wert]
                var a = seite.buch, w = seite.buchWahl, p = [], i, min = 0, max = 0
                for (i = 0; i < a.length; i++) {
                    var tief = a[i][w === 3 ? 4 : w + 1], hoch = a[i][w === 3 ? 5 : w + 1]
                    if (tief === null || hoch === null) continue
                    if (!p.length || tief < min) min = tief
                    if (!p.length || hoch > max) max = hoch
                    p.push([a[i][0], tief, hoch])
                }
                if (!p.length) { unten = 0; oben = 0; return }
                // Immer ein Vielfaches von 20 hoch: 4 gleiche Stufen mit glatten Zahlen
                if (w === 0) { oben = 100; unten = 100 - Math.ceil((101 - min) / 20) * 20 }
                else if (w === 3) { unten = Math.floor((min - 1) / 10) * 10; oben = unten + Math.ceil((max + 1 - unten) / 20) * 20 }
                else { unten = 0; oben = Math.ceil((max + 1) / 20) * 20 }
                von = p[0][0]
                bis = Math.max(p[p.length - 1][0], von + 14)

                var links = 92, rechts = width - 14, boden = height - 14, decke = 12
                var u = unten, o = oben, v = von, b = bis
                function y(wert) { return boden - (wert - u) / (o - u) * (boden - decke) }
                function x(tag) { return links + 14 + (tag - v) / (b - v) * (rechts - links - 14) }

                c.strokeStyle = linie
                c.lineWidth = 1
                for (i = 0; i <= 4; i++) {
                    var h = y(u + (o - u) * i / 4)
                    c.beginPath(); c.moveTo(links, h); c.lineTo(rechts, h); c.stroke()
                }
                c.strokeStyle = strich
                c.fillStyle = strich
                c.lineCap = "round"
                c.lineJoin = "round"
                if (w === 3) {
                    c.lineWidth = Math.max(2, Math.min(18, (rechts - links) / (b - v) * 0.5))
                    for (i = 0; i < p.length; i++) {
                        c.beginPath(); c.moveTo(x(p[i][0]), y(p[i][1])); c.lineTo(x(p[i][0]), y(p[i][2]) - 0.1); c.stroke()
                    }
                    return
                }
                c.lineWidth = 4
                c.beginPath()
                for (i = 0; i < p.length; i++) {
                    if (i) c.lineTo(x(p[i][0]), y(p[i][1]))
                    else c.moveTo(x(p[i][0]), y(p[i][1]))
                }
                if (p.length > 1) c.stroke()
                if (p.length > 100) return
                for (i = 0; i < p.length; i++) {
                    c.beginPath(); c.arc(x(p[i][0]), y(p[i][1]), 7, 0, 2 * Math.PI, false); c.fill()
                }
            }
        }
        Repeater {
            model: 5
            Text {
                visible: verlauf.oben !== verlauf.unten
                x: 26; y: verlauf.y + 12 + (verlauf.height - 26) * (4 - index) / 4 - height / 2
                text: seite.strich(verlauf.unten + (verlauf.oben - verlauf.unten) * index / 4)
                color: seite.cLeise
                font.family: "HKMC_FONT_R"; font.pixelSize: 24
            }
        }
        Repeater {
            model: 3
            Text {
                visible: verlauf.oben !== verlauf.unten
                x: verlauf.x + 92 + index * (verlauf.width - 106) / 2 - index * width / 2
                y: 450
                text: seite.datum(Math.round(verlauf.von + (verlauf.bis - verlauf.von) * index / 2))
                color: seite.cLeise
                font.family: "HKMC_FONT_R"; font.pixelSize: 22
            }
        }
        Text {
            anchors.centerIn: parent
            visible: verlauf.oben === verlauf.unten
            horizontalAlignment: Text.AlignHCenter
            lineHeight: 1.3
            text: "Noch kein Eintrag. Der erste kommt nach etwa einer Minute,\ndanach einer für jeden Tag, an dem das Auto an ist."
            color: seite.cLeise
            font.family: "HKMC_FONT_R"; font.pixelSize: 28
        }
    }
}

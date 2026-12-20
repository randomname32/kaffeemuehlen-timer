# ☕ Kaffeemühlen-Timer

Eine WLAN-Steckdose schaltet eine einfache Kaffeemühle genau so lange ein, wie es für die
gewünschte Menge Kaffeepulver nötig ist. Bedient wird sie über eine Webseite am Handy, die
die Steckdose selbst ausliefert, oder über eine kleine Fernbedienung mit Farbdisplay und Drehknopf
neben der Mühle.

Die Mühle braucht dafür nur einen Ein/Aus-Schalter, der eingeschaltet bleiben kann. Die
Menge ergibt sich aus der Mahlzeit. Die App lernt pro Mahlgrad, wie viele Gramm pro
Sekunde herauskommen (Kalibrierung mit einer Küchenwaage).

| Handy-App | Läuft | Fernbedienung |
|---|---|---|
| <img src="anleitung/bilder/a-brew.jpg" width="200"> | <img src="anleitung/bilder/a-run.jpg" width="200"> | <img src="anleitung/bilder/d-preset.jpg" width="150"> <img src="anleitung/bilder/d-mahlt.jpg" width="150"> |

**Anleitung für Nutzer (Einrichtung und Bedienung):** [`anleitung/Kaffeemuehle-Anleitung.pdf`](anleitung/Kaffeemuehle-Anleitung.pdf)

## Was kann es?

- **Presets** mit Symbol, z. B. „3 Tassen Filter“ oder „French Press“: antippen bzw. an
  der Fernbedienung auswählen und drücken, die Mühle mahlt die passende Menge.
- **Profile** (Mahlgrad und Gramm pro Tasse) und **freie Menge** in Gramm.
- **Kalibrierung** pro Mahlgrad: ein paar Probeläufe wiegen, die App legt eine Gerade
  `Gramm = a + b · Sekunden` durch die Punkte. Gewogene Alltags-Mahlvorgänge fließen mit ein.
- **Protokoll** mit Soll und Ist.
- Abschalten per Hardware-Timer in der Steckdose, unabhängig von WLAN, Handy oder Fernbedienung.
- **Hand-Modus:** Knopf an der Steckdose kurz drücken, die Mühle läuft dann wie ohne Timer.
- Einrichtung ohne App oder Cloud: Die Steckdose öffnet einen Hotspot mit deutscher
  Einrichtungsseite. Backup, Wiederherstellen und Firmware-Update in der App.

## Aufbau

| Ordner / Datei | Inhalt |
|---|---|
| [`steckdose/`](steckdose/) | **Firmware der Steckdose** (Gosund SP1 v23, ESP8285). Läuft zum Testen auch auf ESP8266-Boards und dem ESP32. Darin auch die **Handy-App** ([`index.html`](steckdose/index.html)), sie wird beim Bauen in die Firmware eingebettet. |
| [`fernbedienung/`](fernbedienung/) | **Fernbedienung**: Firmware, Display-Layout (`display/`), Schaltplan (`elektronik/`), Gehäuse mit Druckdateien (`gehaeuse/`). Eigenes [README](fernbedienung/README.md). |
| [`fernbedienung/v2-entwurf/`](fernbedienung/v2-entwurf/) | **Entwurf v2:** Hauptplatine auf Lochraster mit Steckern für alle Kabel und ein passendes Gehäuse. Noch nicht gebaut. |
| [`anleitung/`](anleitung/) | Anleitung als PDF, Quelle `anleitung.html` und Screenshots. |

## Steckdose

Getestet mit einer **Gosund SP1 v23** (ESP8285, 1 MB), die vorher Tasmota hatte. Die Firmware
lässt sich über die Tasmota-Update-Seite aufspielen, ohne die Steckdose zu öffnen.

- Bauen: `steckdose/flash.sh steckdose` → `steckdose/build/kaffeemuehle-steckdose-<version>.bin.gz`
- Tasmota-Steckdose umflashen: [`steckdose/UMFLASHEN.md`](steckdose/UMFLASHEN.md)
- Erst auf einem Testboard ausprobieren (ESP8266, z. B. NodeMCU): `steckdose/flash.sh esp8266`.
  Die Board-LED spielt das Relais, die FLASH-Taste den Knopf.

Pins (aus der Tasmota-Vorlage, am Gerät bestätigt): Relais GPIO14, Knopf GPIO3, rote LED
GPIO13, blaue LED GPIO1. Andere Steckdosen mit ESP8266 brauchen eventuell andere Pins.

## Fernbedienung

| 3D-Ansicht | Innenleben |
|---|---|
| <img src="fernbedienung/gehaeuse/ansicht-aussen.jpg" width="380" alt="Fernbedienung: Display links, Drehknopf rechts, dahinter der Schalter"> | <img src="fernbedienung/gehaeuse/ansicht-innen.jpg" width="380" alt="Durchsichtiges Gehäuse mit Display, Drehgeber, Akku und Kleinteile-Platine"> |

Sie wacht per Knopfdruck aus dem Deep Sleep auf, holt sich Presets und Kalibrierung von der
Steckdose und schickt nur Befehle. Die Zeit misst die Steckdose: Fällt die Fernbedienung oder
das WLAN aus, schaltet die Mühle trotzdem pünktlich ab.

- Flashen: `fernbedienung/flash.sh xiao`. Das WLAN wird über den Hotspot „Kaffeemuehle-Fernbedienung“ eingerichtet.
  Zum Entwickeln kann `fernbedienung/wifi_secrets.h` ein festes WLAN vorgeben (nicht im Repo).
- Gehäuse: fertige Druckdateien in [`fernbedienung/gehaeuse/stl/`](fernbedienung/gehaeuse/stl/).
  Neu bauen mit `python3 fernbedienung/gehaeuse/build.py` (OpenSCAD nötig), dabei entstehen auch
  Passproben (Displayfenster, Schraubaufnahmen, Drehgeber-Loch, Knopf, XIAO-Sitz). Lohnt sich,
  bevor man das ganze Gehäuse druckt.
- Display-Layout ausprobieren: `fernbedienung/display/vorschau.html` im Browser öffnen.
- Details: [`fernbedienung/README.md`](fernbedienung/README.md)

## Hardware

### Steckdose
| Teil | Typ |
|---|---|
| WLAN-Steckdose | Gosund SP1 v23 (ESP8285, 1 MB Flash) mit Tasmota. Die eigene Firmware kommt über die Tasmota-Update-Seite drauf. |
| Mühle | beliebige Kaffeemühle mit Ein/Aus-Schalter, der eingeschaltet bleiben kann |
| Zum Kalibrieren | Küchenwaage (0,1 g) |

### Fernbedienung
| Teil | Typ |
|---|---|
| Board | Seeed **XIAO ESP32-S3** (8 MB Flash, 8 MB PSRAM, Ladeschaltung für LiPo eingebaut), mit U.FL-Antenne |
| Display | 1,69" **ST7789V3**, 240 × 280, SPI, 8 Pins (GERUI) |
| Drehgeber | **KY-040** mit D-Achse, Knopf aus dem 3D-Drucker (`drehknopf.stl`) |
| Akku | LiPo 3,7 V **1000 mAh**, 11 × 25 × 45 mm, Kabel an der kurzen Seite (YELUFT) |
| Schalter | Mini-Kippschalter mit M5-Gewinde, trennt den Akku |
| Kleinteile-Platine | Lochraster 7 × 5 Löcher: P-MOSFET **AO3401A** (SOT-23), **100 kΩ**, **2 × 220 kΩ**, **100 nF**. Plan: [`fernbedienung/elektronik/kleinteile-platine.svg`](fernbedienung/elektronik/kleinteile-platine.svg) |
| Schrauben | M2 × 8 Senkkopf: 4 (Boden) · M2 × 8: 2 (Akkubügel) + 1 (XIAO-Halter) · M2 × 6: 2 (Kleinteile-Platine) · M2 × 4: 4 (Display) |
| Druckteile | `fernbedienung/gehaeuse/stl/`: gehaeuse, boden, akkubuegel, xiao-halter, drehknopf |
| Kabel | dünne Litze bzw. Dupont-Kabel, Schrumpfschlauch |

Schaltbild: [`fernbedienung/elektronik/schaltplan.svg`](fernbedienung/elektronik/schaltplan.svg)

### Verdrahtung XIAO ESP32-S3
| XIAO | GPIO | Anschluss | Hinweis |
|---|---|---|---|
| D0 | 1 | Mitte Spannungsteiler: BAT+ → 220 kΩ → **D0** → 220 kΩ → GND, dazu 100 nF D0 → GND | Akkustand |
| D1 | 2 | KY-040 **SW** | weckt aus dem Deep Sleep, interner Pull-up |
| D2 | 3 | KY-040 **CLK** | |
| D3 | 4 | KY-040 **DT** | |
| D4 | 5 | Display **DC** | |
| D5 | 6 | Display **CS** | |
| D6 | 43 | KY-040 **+** | im Schlaf aus. **Muss angeschlossen sein**, sonst zählt der Drehgeber unregelmäßig |
| D7 | 44 | Display **BLK** | Helligkeit (PWM) |
| D8 | 7 | Display **SCL** | SPI-Takt |
| D9 | 8 | **Gate** des AO3401A, 100 kΩ vom Gate nach 3V3 | LOW = Display an |
| D10 | 9 | Display **SDA** | SPI-Daten |
| 3V3 | – | **Source** des AO3401A | |
| – | – | **Drain** des AO3401A → Display **VCC** und **RES** | Display bekommt beim Einschalten einen Power-on-Reset |
| GND | – | Display GND, KY-040 GND, unteres Ende des Teilers | |
| BAT+ (Pad unten) | – | Akku + → Schalter → BAT+, dazu oberes Ende des Teilers | Polarität vor dem Anlöten messen! |
| BAT− (Pad unten) | – | Akku − | |

Hinweise:
- Laden per USB-C am XIAO, nur mit eingeschaltetem Schalter (er sitzt zwischen Akku und BAT+).
  Ein leerer Akku braucht ca. 10–12 h.
- Den Teiler hinter den Schalter löten, sonst zieht er im ausgeschalteten Zustand weiter Strom.
- Ist auf dem KY-040 neben SW ein Widerstand (R1) bestückt: auslöten. Sonst fließt im Schlaf Strom.
- Ruhestrom geschätzt ca. 25 µA, 1000 mAh reichen geschätzt ca. 1 Jahr (nicht gemessen).
- Die Akkuanzeige ist nur auf ca. ±0,1 V genau, also eine grobe Stufe.

## Bauen

Getestet unter Linux; die Skripte laufen auch unter macOS (Bash). Benötigt werden
[arduino-cli](https://arduino.github.io/arduino-cli/latest/installation/) im `PATH` und Python 3.

Einmalig Boards und Bibliotheken installieren (Versionen wie getestet):

```sh
arduino-cli core update-index --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core install esp8266:esp8266@3.1.2 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core install esp32:esp32@4.0.0
arduino-cli lib install ArduinoJson@7.4.3 LovyanGFX@1.3.1 U8g2@2.36.19
```

Dann:

```sh
steckdose/flash.sh                    # zeigt alle Ziele der Steckdosen-Firmware
fernbedienung/flash.sh                # zeigt alle Ziele der Fernbedienung
```

- Liegt `arduino-cli` nicht im `PATH`: `CLI=/pfad/zu/arduino-cli steckdose/flash.sh …`
- Anderer USB-Port: `PORT=/dev/ttyUSB1 …`. Unter Linux muss man in der Gruppe `dialout` sein.
- Gehäuse neu bauen braucht zusätzlich [OpenSCAD](https://openscad.org/) und `npm` (holt three.js).

## ⚠️ Sicherheit

- Die Steckdose schaltet **Netzspannung**. Nie geöffnet am Netz betreiben.
- Umflashen auf eigenes Risiko. Geht beim Update etwas schief, hilft nur Öffnen und Flashen über
  die Lötpunkte.
- Die App hat kein Passwort: Jeder im selben WLAN kann die Mühle starten und Firmware
  aufspielen, wie bei Tasmota ab Werk. Anfragen von fremden Webseiten werden abgelehnt.
- Ein Druck auf ein Preset startet die Mühle sofort.

## Lizenz

© 2026 Johannes Martini

Alles in diesem Repository (Firmware, App, Gehäuse, Platine, Bilder, Anleitung) steht unter
[Creative Commons Namensnennung 4.0 International (CC BY 4.0)](https://creativecommons.org/licenses/by/4.0/deed.de),
Volltext in [`LICENSE`](LICENSE). Du darfst alles verwenden, ändern und weitergeben, auch
kommerziell, wenn du den Urheber nennst und auf die Lizenz verweist, z. B.:

> Kaffeemühlen-Timer von Johannes Martini, CC BY 4.0

Die unter „Verwendet“ genannten Bibliotheken haben ihre eigenen Lizenzen.

## Verwendet

- [ArduinoJson](https://arduinojson.org/) (MIT)
- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) (FreeBSD)
- [U8g2](https://github.com/olikraus/u8g2) Schriften (siehe deren Lizenzen; `fernbedienung/display/fonts.json` ist daraus exportiert)
- [three.js](https://threejs.org/) (MIT) in der 3D-Ansicht des Gehäuses, wird beim Bauen geholt

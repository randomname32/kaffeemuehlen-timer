# Fernbedienung

Kleines Akku-Gerät neben der Mühle: Farbdisplay, Drehknopf, Deep Sleep. Es holt sich Presets und
Kalibrierung von der Steckdose und schickt nur Befehle; die Zeit misst die Steckdose.
Teileliste und Verdrahtung stehen im [Haupt-README](../README.md#hardware).

<img src="../anleitung/bilder/d-preset.jpg" width="160"> <img src="../anleitung/bilder/d-mahlt.jpg" width="160">

## Ordner

| Pfad | Inhalt |
|---|---|
| [`fernbedienung.ino`](fernbedienung.ino) | Firmware (XIAO ESP32-S3). Oben im Kopf: Bedienung und benutzte Steckdosen-API. |
| [`icons.h`](icons.h) | Symbole für die Presets. **Erzeugt** von `display/build.py`, nicht von Hand ändern. |
| [`flash.sh`](flash.sh) | Bauen, flashen, serieller Monitor. |
| [`eingabetest/`](eingabetest/) | Minimal-Sketch: gibt Drehgeber und Knopf seriell aus. Zum Prüfen der Verdrahtung. |
| [`display/`](display/) | Display-Layout im Browser: `vorschau.html` zeigt alle Bildschirme 1:1 mit den echten Schriften und hat einen Simulator. |
| [`elektronik/`](elektronik/) | Schaltplan und Plan der Kleinteile-Platine (Lochraster 7 × 5). |
| [`gehaeuse/`](gehaeuse/) | Gehäuse in OpenSCAD, fertige Druckdateien in `gehaeuse/stl/`, Passproben in `gehaeuse/testdrucke/`. |
| [`v2-entwurf/`](v2-entwurf/) | Nicht gebaut: Hauptplatine mit Steckern und passendes Gehäuse. |

## Firmware

```sh
./flash.sh xiao                 # bauen, per USB flashen, serieller Monitor
COMPILE_ONLY=1 ./flash.sh xiao  # nur bauen
./flash.sh eingabe-xiao         # Eingabetest statt Firmware
```

Weitere Ziele: `devkit` (ESP32-S3-DevKit, ohne Deep Sleep) und `eingabe` (Eingabetest am DevKit).
Bibliotheken: LovyanGFX, U8g2 (nur Schriften), ArduinoJson 7.

Das WLAN kommt über den Hotspot „Kaffeemuehle-Fernbedienung“ (beim Aufwachen 5 s drücken). Zum
Entwickeln kann eine `wifi_secrets.h` neben der `.ino` ein festes WLAN vorgeben; sie ist in `.gitignore`:

```c
#define WIFI_SSID_DEFAULT "…"
#define WIFI_PASS_DEFAULT "…"
```

## Display-Layout ändern

1. `display/vorschau.src.html` bearbeiten (Layout) oder `display/icons.txt` (Symbole, 24 × 24).
2. `python3 display/build.py` ausführen. Das schreibt `display/vorschau.html`, `icons.h` und die
   Symbole in die App (`../steckdose/index.html`).
3. `display/vorschau.html` im Browser prüfen, dann die Zeichenbefehle in `fernbedienung.ino` anpassen.

`display/fonts.json` sind die U8g2-Schriften als Pixeldaten (exportiert mit `display/u8g2_export.c`,
Befehl im Kopf von `display/build.py`).

## Gehäuse

```sh
python3 gehaeuse/build.py       # braucht OpenSCAD und npm (holt three.js für die 3D-Ansicht)
```

- Maße: `PARAMS` in `gehaeuse/build.py` (einzige Quelle), Geometrie in `gehaeuse/gehaeuse.scad`,
  Drehknopf in `gehaeuse/knopf.scad`.
- Ergebnis: `build/gehaeuse.html` (3D-Ansicht mit allen Teilen, Maßen und Montagehinweisen) und
  die fünf Druckdateien in `gehaeuse/stl/` (Gehäuse, Boden, Akkubügel, XIAO-Halter, Drehknopf).
- Bilder im Haupt-README: `python3 gehaeuse/render.py` rendert `ansicht-aussen.jpg` und
  `ansicht-innen.jpg` aus der 3D-Ansicht (braucht Playwright).
- Passproben: `gehaeuse/testdrucke/*.scad` (Displayfenster, Schraubaufnahmen, Drehgeber-Loch,
  Knopfbohrung) und zwei Teile aus `gehaeuse.scad` (Oberseite, XIAO-Sitz). Sie landen in
  `gehaeuse/stl/testdrucke/` und sind nicht im Repo. Vor dem ersten ganzen Gehäuse lohnt sich
  ein Testdruck, weil Drucker unterschiedlich maßhaltig sind.

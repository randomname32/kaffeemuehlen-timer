# CLAUDE.md

Hinweise für KI-Assistenten (und Menschen), die zum ersten Mal in diesem Repo arbeiten.
Überblick für Nutzer: [`README.md`](README.md). Alle Texte, Kommentare und Oberflächen sind auf Deutsch.

## Was ist das?

Ein Timer für eine einfache Kaffeemühle. Eine WLAN-Steckdose (Gosund SP1 v23, ESP8285) mit eigener
Firmware schaltet die Mühle so lange ein, wie es für die gewünschte Menge nötig ist. Bedient wird über
eine Web-App, die die Steckdose selbst ausliefert, oder über eine Akku-Fernbedienung (XIAO ESP32-S3,
Farbdisplay, Drehknopf). **Die Steckdose ist die einzige Quelle für Daten und Zeitmessung**; App und
Fernbedienung schicken nur Befehle.

## Ordner

| Pfad | Inhalt |
|---|---|
| `steckdose/` | Firmware der Steckdose (`steckdose.ino`, ESP8266-Core), `flash.sh`, `UMFLASHEN.md`. |
| `steckdose/index.html` | Die Handy-App (eine Datei, Vanilla JS, keine Abhängigkeiten). Wird in die Firmware eingebettet. |
| `fernbedienung/` | Firmware der Fernbedienung, Display-Layout, Elektronik, Gehäuse. Eigenes [README](fernbedienung/README.md). |
| `fernbedienung/v2-entwurf/` | Nicht gebauter Entwurf (Hauptplatine + Gehäuse). Nicht mit v1 vermischen. |
| `anleitung/` | Nutzer-Anleitung: `anleitung.html` → `Kaffeemuehle-Anleitung.pdf` (Browser, Drucken als A4-PDF), Screenshots in `bilder/`. |

## Erzeugte Dateien: nicht von Hand ändern

| Datei | Erzeugt von | Quelle |
|---|---|---|
| `steckdose/index_html.h` | `python3 steckdose/make_index_h.py` (macht `steckdose/flash.sh` automatisch) | `steckdose/index.html` |
| `fernbedienung/icons.h`, Symbol-Block in `steckdose/index.html` | `python3 fernbedienung/display/build.py` | `fernbedienung/display/icons.txt` |
| `fernbedienung/display/vorschau.html` | `python3 fernbedienung/display/build.py` | `vorschau.src.html`, `fonts.json`, `icons.txt` |
| `fernbedienung/gehaeuse/stl/*.stl` | `python3 fernbedienung/gehaeuse/build.py` (OpenSCAD, npm) | `gehaeuse.scad`, `knopf.scad`, `PARAMS` in `build.py` |
| `fernbedienung/gehaeuse/ansicht-*.jpg` | `python3 fernbedienung/gehaeuse/render.py` (Playwright) | `fernbedienung/build/gehaeuse.html` |
| `fernbedienung/v2-entwurf/platine/{bauplan.*,MASSE.md,pinbelegung.md}` | `python3 plan5.py` | `placement.json` |

Nach einer Änderung an `steckdose/index.html` immer `make_index_h.py` laufen lassen und beide Dateien committen.
Die STLs sind eingecheckt, damit man ohne OpenSCAD drucken kann. Ein Neubau ändert sie byteweise, auch
wenn die Geometrie gleich bleibt: nur committen, wenn sich das Gehäuse wirklich geändert hat.

## Bauen

Voraussetzungen und Installationsbefehle (Cores, Bibliotheken mit Versionen): README, Abschnitt „Bauen“.
Die Skripte nehmen `arduino-cli` aus dem `PATH`, sonst `CLI=/pfad/zu/arduino-cli`.

```sh
steckdose/flash.sh esp8266-ota                  # Steckdosen-Firmware nur bauen (Test-Board)
steckdose/flash.sh steckdose                    # → steckdose/build/kaffeemuehle-steckdose-<FW_VERSION>.bin.gz (OTA)
COMPILE_ONLY=1 fernbedienung/flash.sh xiao      # Fernbedienung prüfen
fernbedienung/flash.sh xiao                     # per USB flashen + Monitor
```

- `FW_VERSION` (oben in beiden `.ino`) bei jedem Build hochzählen, der auf ein Gerät kommt. Die App zeigt
  sie an, so ist erkennbar, was läuft.
- Die Steckdose bekommt Updates über die Update-Seite der App (`/update`), ohne sie zu öffnen.
  Vorher auf einem NodeMCU (`flash.sh esp8266`) oder ESP32 (`flash.sh esp32`) testen, dort spielt die LED das Relais.

## Steckdosen-API (von App und Fernbedienung benutzt)

`GET /api/state` (alles), `GET /api/sel` (nur die geteilte Auswahl, wird oft abgefragt),
`POST /api/run` (`{"kind":"brew","preset_id":…}` u. a.), `POST /api/stop`, `POST /api/select`,
`POST /api/manual`, dazu Konfiguration, Kalibrierung, Backup (`/api/export`, `/api/import`) und
`/update`. Alle Routen: `server.on(…)` in `setup()` von `steckdose/steckdose.ino`.

## Fallen

- **Ein `POST /api/run` startet die echte Mühle.** Nicht gegen eine Steckdose im Betrieb testen.
- Die Firmware lehnt Anfragen mit fremdem `Origin` ab (Schutz gegen fremde Webseiten im selben WLAN).
  Diese Prüfung nicht entfernen. Es gibt bewusst kein Passwort.
- Preferences-Namespace der Fernbedienung (`"fernbedienung"`) nicht umbenennen, sonst sind WLAN und
  Steckdosen-Adresse auf gebauten Geräten nach dem nächsten Flashen weg.
- Fernbedienung: KY-040 „+“ hängt an D6 und wird im Schlaf abgeschaltet. Ohne diese Leitung zählt der
  Drehgeber unregelmäßig (schwebende Pull-ups), das sieht aus wie ein Firmware-Fehler.
- Display-Layout zuerst in `display/vorschau.src.html` ändern und prüfen, dann in `fernbedienung.ino`
  nachziehen. Beide benutzen dieselben Schriften und Koordinaten.

## Nicht ins Repo

`.gitignore` deckt ab: `data.json` und `kaffeemuehle-backup*.json` (persönliche Daten und App-Backups),
`*.dmp` (Tasmota-Konfiguration mit WLAN-Passwort), `fernbedienung/wifi_secrets.h` (festes
Entwicklungs-WLAN), alle `build/`-Ordner, erzeugte Passproben, sowie `_archiv/` (lokale alte Entwürfe).
Vor jedem Commit `git status` auf solche Dateien prüfen.

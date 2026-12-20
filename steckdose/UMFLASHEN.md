# Steckdose umflashen (Tasmota → Kaffeemühle)

Getestet mit einer **Gosund SP1 v23** (ESP8285, 1 MB Flash), auf der **Tasmota** läuft. Die Firmware
wird über die Update-Seite von Tasmota aufgespielt. Aufschrauben ist nicht nötig. Dauer: ca. 10 Minuten.

Pins der Gosund SP1 v23: Relais GPIO14, Knopf GPIO3, rote LED GPIO13, blaue LED GPIO1. Andere
Steckdosen mit ESP8266/ESP8285 brauchen eventuell andere Pins (Abschnitt „Hardware“ oben in
`steckdose.ino`, `HW_GOSUND`).

Danach ist die Steckdose nur noch die Mühlen-Steckdose. Eine Energiemessung hat sie dann nicht mehr.

## Vorher
1. **Firmware bauen:** `./flash.sh steckdose` → `build/kaffeemuehle-steckdose-<version>.bin.gz`
   (ca. 330 KB).
2. **Platz prüfen:** In Tasmota unter *Information* muss „Free Program Space“ größer sein als die Datei.
   Sonst zuerst `tasmota-minimal.bin.gz` von ota.tasmota.com aufspielen, dann diese Datei.
3. **Tasmota-Einstellungen sichern** (nur für den Weg zurück): *Configuration → Backup Configuration*.
4. Den Stecker der Mühle oder eines anderen Geräts aus der Steckdose ziehen. Die Steckdose selbst bleibt
   **eingesteckt**.

## Flashen
5. Tasmota im Browser öffnen → *Firmware Upgrade* → „Upgrade by file upload“ → die `.bin.gz` wählen →
   *Start upgrade*.
6. **Nicht ausstecken**, bis die Seite fertig meldet (ca. 1 min). Danach startet die Steckdose neu.
   Meldet Tasmota einen Fehler (z. B. „Not enough space“ oder „Magic byte is not 0xE9“), ist nichts
   passiert und Tasmota läuft weiter.

## Einrichten
7. Die **blaue LED blinkt**, am Handy erscheint das WLAN **Kaffeemuehle-Setup**. Weiter wie in der
   Anleitung, Teil 1 (`anleitung/Kaffeemuehle-Anleitung.pdf`).
8. Kurztest **ohne** Mühle:
   - START mit 1 Tasse: Das Relais klickt, die rote LED leuchtet und geht pünktlich aus.
   - Knopf kurz drücken: Das Relais bleibt an (Hand-Modus). Nochmal drücken: aus.
   - Knopf 5 s halten: Die blaue LED blinkt (Hotspot).
   - Aus- und wieder einstecken: Das Relais ist aus, nach ca. 10 s ist die Steckdose wieder erreichbar.
9. Erst dann die **Mühle anschließen**, in der App einen Mahlgrad kalibrieren und Profile anlegen.

Spätere Updates: In der App unter *Einstellungen → Gerät & Daten → Firmware-Update* die neue `.bin.gz`
hochladen.

## Wenn etwas schiefgeht
- **Kein Hotspot, keine LED nach 2 min:** einmal aus- und wieder einstecken. Bleibt es dunkel, ist die
  Firmware nicht gestartet. Retten geht dann nur durch Aufschrauben und Flashen über die Lötpunkte.
  Das ist sehr unwahrscheinlich, weil Tasmota die Datei vor dem Umschalten prüft.
- **Hotspot da, aber Relais, Knopf oder LED reagieren falsch:** Die Pins passen nicht zu deiner
  Steckdose. Sie ist trotzdem erreichbar. Pins in `steckdose.ino` anpassen, neu bauen und über
  das Firmware-Update in der App aufspielen.
- **Zurück zu Tasmota:** In der App unter Firmware-Update zuerst `tasmota-minimal.bin.gz` und dann
  `tasmota.bin.gz` von ota.tasmota.com hochladen. Danach das Tasmota-Backup aus Schritt 3 einspielen.

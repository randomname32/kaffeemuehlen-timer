#!/usr/bin/env bash
# Baut die Firmware und flasht sie.
#
#   ./flash.sh esp32        ESP32 per USB flashen (Test: LED spielt das Relais) + serieller Monitor
#   ./flash.sh esp8266      ESP8266-Board (NodeMCU, Wemos D1 mini) per USB, gleiche Firmware wie die Steckdose
#   ./flash.sh steckdose    Firmware für die Gosund SP1 v23 bauen → build/kaffeemuehle-steckdose-<Version>.bin.gz
#                           (wird über die Update-Seite hochgeladen, nicht per USB)
#   ./flash.sh esp8266-ota  Firmware fürs ESP8266-Board bauen → build/kaffeemuehle-esp8266-<Version>.bin.gz
#                           (über die Update-Seite hochladen, ohne USB)
#
#   PORT=/dev/ttyUSB1 ./flash.sh esp32     anderen USB-Port nehmen
#   CLI=/pfad/zu/arduino-cli ./flash.sh …  falls arduino-cli nicht im PATH liegt
set -euo pipefail
cd "$(dirname "$0")"
CLI="${CLI:-arduino-cli}"
case "${1:-}" in esp32|esp8266|steckdose|esp8266-ota) ;; *) sed -n '2,12p' "$(basename "$0")"; exit 1 ;; esac
command -v "$CLI" >/dev/null || { echo "arduino-cli nicht gefunden: installieren (siehe README, Abschnitt Bauen) oder CLI=/pfad/zu/arduino-cli setzen."; exit 1; }
VER="$(sed -n 's/^const char\*  *FW_VERSION *= *"\(.*\)";.*/\1/p' steckdose.ino)"
python3 make_index_h.py

case "${1:-}" in
  esp32|esp8266)
    if [ "$1" = esp32 ]; then
      FQBN="esp32:esp32:esp32:PartitionScheme=min_spiffs"; EXTRA=()
    else
      FQBN="esp8266:esp8266:nodemcuv2:eesz=4M2M"
      EXTRA=(--build-property "compiler.cpp.extra_flags=-DDEV_BOARD=1")
    fi
    if [ "$(uname)" = Linux ] && ! id -nG | grep -qw dialout; then
      echo "Du bist nicht in der Gruppe 'dialout', der USB-Port ist gesperrt."
      echo "Einmalig: sudo usermod -aG dialout $USER && newgrp dialout   (dann im selben Terminal nochmal)"; exit 1
    fi
    PORT="${PORT:-$(ls /dev/ttyUSB* /dev/ttyACM* /dev/cu.usbserial* /dev/cu.usbmodem* 2>/dev/null | head -1 || true)}"
    if [ -z "$PORT" ]; then
      echo "Kein Board am USB gefunden. USB-Kabel mit Datenleitung? Sonst PORT=… angeben."
      exit 1
    fi
    "$CLI" compile --fqbn "$FQBN" "${EXTRA[@]}" .
    echo "Flashe auf $PORT … (hängt es bei 'Connecting…': BOOT- bzw. FLASH-Taste gedrückt halten)"
    "$CLI" upload --fqbn "$FQBN" -p "$PORT" .
    echo "Serieller Monitor (Beenden mit Strg+C):"
    "$CLI" monitor -p "$PORT" -c baudrate=115200
    ;;
  steckdose)
    FQBN="esp8266:esp8266:esp8285:eesz=1M64"
    mkdir -p build
    "$CLI" compile --fqbn "$FQBN" --output-dir build/8285 .
    gzip -9 -c build/8285/steckdose.ino.bin > build/kaffeemuehle-steckdose-$VER.bin.gz
    ls -la build/kaffeemuehle-steckdose-$VER.bin.gz
    echo "Fertig. Hochladen über die Update-Seite (siehe UMFLASHEN.md)."
    ;;
  esp8266-ota)
    FQBN="esp8266:esp8266:nodemcuv2:eesz=4M2M"
    mkdir -p build
    "$CLI" compile --fqbn "$FQBN" --build-property "compiler.cpp.extra_flags=-DDEV_BOARD=1" --output-dir build/nodemcu .
    gzip -9 -c build/nodemcu/steckdose.ino.bin > build/kaffeemuehle-esp8266-$VER.bin.gz
    ls -la build/kaffeemuehle-esp8266-$VER.bin.gz
    echo "Fertig. In der App ⚙ → Gerät → Firmware-Update hochladen."
    ;;
  *)
    sed -n '2,12p' "$(basename "$0")"; exit 1 ;;
esac

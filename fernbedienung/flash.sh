#!/usr/bin/env bash
# Fernbedienung bauen und per USB flashen, danach serieller Monitor.
#   ./flash.sh eingabe    Eingabetest: nur ESP32-S3-DevKit + KY-040, Eingaben seriell an den PC
#   ./flash.sh eingabe-xiao   dasselbe am XIAO ESP32-S3 (KY-040 an D1/D2/D3/D6)
#   ./flash.sh devkit     ESP32-S3-DevKit (zum Entwickeln, ohne Deep Sleep)
#   ./flash.sh xiao       Seeed XIAO ESP32-S3: die eigentliche Fernbedienung (Pins im README, Abschnitt Hardware)
#   PORT=/dev/ttyUSB1 ./flash.sh …     anderen USB-Port nehmen
#   COMPILE_ONLY=1 ./flash.sh …        nur bauen
#   CLI=/pfad/zu/arduino-cli ./flash.sh …   falls arduino-cli nicht im PATH liegt
set -euo pipefail
cd "$(dirname "$0")"
CLI="${CLI:-arduino-cli}"
SKETCH=.
case "${1:-}" in
  eingabe) FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc"; SKETCH=eingabetest ;;
  eingabe-xiao) FQBN="esp32:esp32:XIAO_ESP32S3:CDCOnBoot=default"; SKETCH=eingabetest ;;
  devkit) FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=min_spiffs"; NO_SLEEP=1 ;;
  xiao)   FQBN="esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB,PSRAM=opi" ;;
  *) sed -n '2,9p' "$(basename "$0")"; exit 1 ;;
esac
command -v "$CLI" >/dev/null || { echo "arduino-cli nicht gefunden: installieren (siehe README, Abschnitt Bauen) oder CLI=/pfad/zu/arduino-cli setzen."; exit 1; }
FLAGS="-DNO_DEEP_SLEEP=${NO_SLEEP:-0}"
"$CLI" compile --fqbn "$FQBN" --build-property "compiler.cpp.extra_flags=$FLAGS" --output-dir "build/$1" "$SKETCH"
[ "${COMPILE_ONLY:-0}" = 1 ] && exit 0
if [ "$(uname)" = Linux ] && ! id -nG | grep -qw dialout; then echo "Nicht in der Gruppe dialout: sudo usermod -aG dialout \$USER, dann neu anmelden"; exit 1; fi
PORT="${PORT:-$(ls /dev/ttyUSB* /dev/ttyACM* /dev/cu.usbmodem* /dev/cu.usbserial* 2>/dev/null | head -1 || true)}"
[ -z "$PORT" ] && { echo "Kein Board am USB gefunden."; exit 1; }
"$CLI" upload --fqbn "$FQBN" -p "$PORT" --input-dir "build/$1" "$SKETCH"
"$CLI" monitor -p "$PORT" -c baudrate=115200

/*
  Eingabetest der Fernbedienung: nur ESP32 + Drehgeber KY-040, kein Display, kein WLAN.
  Jede Eingabe geht als eine Zeile über USB (seriell, 115200 Baud) an den PC:

    ENC +1 pos=3          Drehung um eine Raste (rechts +1, links -1), pos = Summe seit Start
    BTN short 140ms       kurz gedrückt (< 0,8 s)
    BTN long 1200ms       lang gedrückt (0,8–5 s)
    BTN hold5s            5 s gehalten (kommt sofort nach 5 s, nicht erst beim Loslassen)
    READY …               nach dem Start, mit der Pinbelegung

  Die Zeilen sind so aufgebaut, dass ein Programm auf dem PC sie direkt auswerten kann
  (erstes Wort = Art, dann Werte).

  Verdrahtung ESP32-S3-DevKit (N16R8), alles an der linken Stiftleiste oben:
    KY-040 GND → GND,  + → G4,  CLK → G5,  DT → G6,  SW → G7
  Verdrahtung Seeed XIAO ESP32-S3: + → D6,  CLK → D2,  DT → D3,  SW → D1,  GND → GND   (../flash.sh eingabe-xiao)
  Verdrahtung klassisches ESP32 DevKit: + → 25, CLK → 32, DT → 33, SW → 27
  Flashen: ../flash.sh eingabe   (S3: Ausgabe kommt an beiden USB-C-Buchsen)
*/

#if defined(ARDUINO_XIAO_ESP32S3)       // Seeed XIAO ESP32-S3, Pins wie in der fertigen Fernbedienung (README.md, Abschnitt Hardware)
const int PIN_ENC_PWR = 43;   // D6
const int PIN_ENC_A   = 3;    // D2: CLK
const int PIN_ENC_B   = 4;    // D3: DT
const int PIN_BTN     = 2;    // D1: SW
#elif CONFIG_IDF_TARGET_ESP32S3
const int PIN_ENC_PWR = 4;    // "+" des KY-040 (später im Schlaf abschaltbar)
const int PIN_ENC_A   = 5;    // CLK
const int PIN_ENC_B   = 6;    // DT
const int PIN_BTN     = 7;    // SW (RTC-Pin, kann später aus dem Deep Sleep wecken)
#else
const int PIN_ENC_PWR = 25;
const int PIN_ENC_A   = 32;
const int PIN_ENC_B   = 33;
const int PIN_BTN     = 27;
#endif

// Ausgabe an den PC. Beim S3 mit "USB CDC On Boot" ist Serial die native USB-Buchse und
// Serial0 die Buchse am USB-Seriell-Chip. Es wird an beide geschrieben, egal welche steckt.
void out(const char* fmt, ...) {
  char line[96];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  va_end(ap);
  Serial.print(line);
#if ARDUINO_USB_CDC_ON_BOOT && !defined(ARDUINO_XIAO_ESP32S3)   // XIAO: Serial0 liegt auf D6/D7 (KY-040 +)
  Serial0.print(line);
#endif
}

#ifndef STEPS_PER_DETENT
  #define STEPS_PER_DETENT 4  // KY-040: meist 4 Flanken pro Raste, manche 2
#endif
#ifndef ENC_REVERSE
  #define ENC_REVERSE 0       // 1 = Drehrichtung umkehren
#endif

const uint32_t LONG_PRESS_MS = 800;
const uint32_t HOLD_MS       = 5000;
const uint32_t DEBOUNCE_MS   = 30;

// Quadratur-Auswertung per Zustandstabelle. Gezählt wird erst, wenn der Knopf in der Raste
// angekommen ist (Ruhezustand der Kontakte), danach fängt die Zählung neu an. So geht beim
// Richtungswechsel keine Raste verloren, auch wenn ein Kontakt geprellt hat.
volatile int encDetentCount = 0;
volatile int8_t encAcc = 0;
volatile uint8_t encState = 0;
uint8_t encRest = 3;                          // Kontaktstellung in der Raste, wird beim Start gelesen
void IRAM_ATTR encIsr() {
  static const int8_t table[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  uint8_t ab = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  encState = ((encState << 2) | ab) & 0x0F;
  encAcc += table[encState];
  if (ab == encRest || (STEPS_PER_DETENT == 2 && ab == (encRest ^ 3))) {
    if (encAcc >= STEPS_PER_DETENT / 2) encDetentCount++;
    else if (encAcc <= -STEPS_PER_DETENT / 2) encDetentCount--;
    encAcc = 0;
  }
}
int encDetents() {               // ganze Rasten seit dem letzten Aufruf
  noInterrupts();
  int d = encDetentCount;
  encDetentCount = 0;
  interrupts();
  return ENC_REVERSE ? -d : d;
}
void encBegin() {                // nach pinMode, Knopf steht dabei still in einer Raste
  encRest = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  encState = encRest;
  encAcc = 0;
  attachInterrupt(PIN_ENC_A, encIsr, CHANGE);
  attachInterrupt(PIN_ENC_B, encIsr, CHANGE);
}

long position = 0;

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && !defined(ARDUINO_XIAO_ESP32S3)
  Serial0.begin(115200);
#endif
  pinMode(PIN_ENC_PWR, OUTPUT);
  digitalWrite(PIN_ENC_PWR, HIGH);
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_BTN, INPUT_PULLUP);       // SW hat auf vielen KY-040 keinen eigenen Pull-up
  delay(2);
  encBegin();
  delay(200);
  out("\nREADY eingabetest pwr=%d clk=%d dt=%d sw=%d steps_per_detent=%d rest=%d\n",
                PIN_ENC_PWR, PIN_ENC_A, PIN_ENC_B, PIN_BTN, STEPS_PER_DETENT, encRest);
}

void loop() {
  // Drehen: ganze Rasten melden
  int d = encDetents();
  while (d != 0) {
    int s = d > 0 ? 1 : -1;
    position += s;
    d -= s;
    out("ENC %+d pos=%ld\n", s, position);
  }

  // Taster: entprellt, kurz / lang / 5 s gehalten
  static bool stable = false, lastRaw = false, holdSent = false;
  static uint32_t changedAt = 0, downAt = 0;
  bool raw = digitalRead(PIN_BTN) == LOW;
  uint32_t now = millis();
  if (raw != lastRaw) { lastRaw = raw; changedAt = now; }
  if (raw != stable && now - changedAt >= DEBOUNCE_MS) {
    stable = raw;
    if (stable) { downAt = now; holdSent = false; }
    else if (!holdSent) {
      uint32_t held = now - downAt;
      out("BTN %s %lums\n", held >= LONG_PRESS_MS ? "long" : "short", (unsigned long)held);
    }
  }
  if (stable && !holdSent && now - downAt >= HOLD_MS) {
    holdSent = true;
    out("BTN hold5s\n");
  }
  delay(2);
}

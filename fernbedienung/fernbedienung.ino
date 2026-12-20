/*
  Kaffeemühlen-Fernbedienung – Bediengerät mit Display und Drehknopf
  ==================================================================
  Schickt nur Befehle an die Mühlen-Steckdose (Firmware im Ordner steckdose/):
    GET  /api/state   Profile, Kalibrierung, letzte Auswahl, Hand-Modus, laufender Vorgang
    POST /api/run     {"kind":"brew","preset_id":…} oder {"kind":"brew","profile_id":…,"grind_id":…,"cups":n}
    POST /api/select  aktuelle Auswahl (geteilt mit der App)
    POST /api/stop
    POST /api/manual  {}  (Hand-Modus aus)
  Die Mahlzeit misst die Steckdose. Fällt die Fernbedienung oder das WLAN aus, schaltet sie trotzdem ab.

  Bedienung
    Drücken weckt die Fernbedienung (dieser Druck startet nichts).
    Drehen = durch die Presets blättern, „Manuell“ ist der letzte Eintrag.
    Kurz drücken = mahlen, während des Mahlens drücken = STOPP.
    Bei „Manuell“ kurz drücken = einstellen: Drehen ändert die markierte Zeile (Profil, Tassen),
    Drücken = nächste Zeile, bei „Mahlen“ drücken = mahlen. Lang drücken = zurück zur Liste.
    Beim Aufwachen 5 s gedrückt halten = Einrichtung (Hotspot "Kaffeemuehle-Fernbedienung").
    Nach 20 s ohne Bedienung: Display aus, Deep Sleep.

  Hardware
    Seeed XIAO ESP32-S3 mit LiPo (zum Entwickeln auch ein ESP32-S3-DevKit ohne Deep Sleep), Drehgeber KY-040,
    Farbdisplay 1,69" ST7789V3 240×280 über SPI. Jede Anzeige steht als Kurzfassung auch im seriellen Monitor.
    Verdrahtung: README.md im Hauptordner, Abschnitt Hardware

  Anzeige: Layout 1:1 wie display/vorschau.src.html (dort wird es ausprobiert, mit denselben Schriften).
  Bibliotheken: LovyanGFX, U8g2 (nur die Schriften), ArduinoJson 7
*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <LovyanGFX.hpp>
#include <U8g2lib.h>                    // nur für die Schriften (lgfx::U8g2font)
#include <ArduinoJson.h>
#include "icons.h"                      // Symbole, erzeugt von display/build.py
#include <esp_sleep.h>
#include <driver/gpio.h>
#if !CONFIG_IDF_TARGET_ESP32C3
  #include <driver/rtc_io.h>
#endif

// Zum Testen: WLAN vorbelegen, ohne Einrichtung über den Hotspot (Datei ist in .gitignore)
#if __has_include("wifi_secrets.h")
  #include "wifi_secrets.h"
#endif
#ifndef WIFI_SSID_DEFAULT
  #define WIFI_SSID_DEFAULT ""
  #define WIFI_PASS_DEFAULT ""
#endif
// Testboard am PC: kein echter Deep Sleep, sonst verschwindet die USB-Verbindung
#ifndef NO_DEEP_SLEEP
  #define NO_DEEP_SLEEP 0
#endif

// ---------------------------------------------------------------- Hardware
#if defined(ARDUINO_XIAO_ESP32S3)
  // Seeed XIAO ESP32-S3 mit Akku (README.md, Abschnitt Hardware). Alle 11 Pins belegt.
  const int PIN_BAT     = 1;            // D0: Mitte Spannungsteiler 220k/220k (ADC1)
  const int PIN_BTN     = 2;            // D1: Taster, weckt (RTC-Pin)
  const int PIN_ENC_A   = 3;            // D2: CLK
  const int PIN_ENC_B   = 4;            // D3: DT
  const int PIN_TFT_DC  = 5;            // D4
  const int PIN_TFT_CS  = 6;            // D5
  const int PIN_ENC_PWR = 43;           // D6: "+" des KY-040 (TX: zuckt beim Booten, schadet hier nicht)
  const int PIN_TFT_BL  = 44;           // D7: Hintergrundlicht (PWM)
  const int PIN_TFT_SCLK = 7;           // D8
  const int PIN_DISP_PWR = 8;           // D9: Gate P-MOSFET AO3401A vor VCC des Displays, LOW = an
  const int PIN_TFT_MOSI = 9;           // D10
  const int PIN_TFT_RST = -1;           // RES am geschalteten Display-VCC, Reset per Befehl
#elif CONFIG_IDF_TARGET_ESP32S3         // ESP32-S3-DevKit (Prototyp), linke Stiftleiste
  const int PIN_ENC_PWR = 4;            // "+" des KY-040, im Schlaf aus
  const int PIN_BTN     = 7;            // Taster, weckt
  const int PIN_ENC_A   = 5;            // CLK
  const int PIN_ENC_B   = 6;            // DT
  const int PIN_TFT_SCLK = 15, PIN_TFT_MOSI = 16, PIN_TFT_RST = 17, PIN_TFT_DC = 18, PIN_TFT_CS = 10;
  const int PIN_TFT_BL  = 8;            // Hintergrundlicht (PWM)
  const int PIN_DISP_PWR = -1;          // Akkuversion: P-MOSFET vor VCC des Displays, LOW = an
  const int PIN_BAT     = -1;           // kein Akku
#else
  #error "Nur ESP32-S3. XIAO ESP32-C3 und OLED sind durch XIAO ESP32-S3 und Farbdisplay ersetzt."
#endif

#ifndef STEPS_PER_DETENT
  #define STEPS_PER_DETENT 4            // KY-040: 4 Flanken pro Raste (bei manchen 2)
#endif
#ifndef ENC_REVERSE
  #define ENC_REVERSE 0                 // 1 = Drehrichtung umkehren
#endif

const char*    FW_VERSION   = "0.7";
const char*    SETUP_AP     = "Kaffeemuehle-Fernbedienung";
const char*    DEFAULT_PLUG = "kaffeemuehle.local";
const uint32_t IDLE_SLEEP_MS = 20000;
const uint32_t LONG_PRESS_MS = 800;
const uint32_t SETUP_HOLD_MS = 5000;
const uint32_t PORTAL_MS     = 10UL * 60 * 1000;
const int      MAX_CUPS      = 8;
const uint8_t  BRIGHTNESS    = 200;      // Hintergrundlicht 0–255

// ---------------------------------------------------------------- Zustand
// Überlebt den Deep Sleep: WLAN-Kanal und Router für schnelles Verbinden, Adresse der Steckdose
RTC_DATA_ATTR uint8_t  rtcBssid[6];
RTC_DATA_ATTR int32_t  rtcChannel = 0;
RTC_DATA_ATTR uint32_t rtcPlugIp = 0;
RTC_DATA_ATTR int      rtcCups = 0;
RTC_DATA_ATTR char     rtcProfile[12] = "";
bool selDirty = false;          // Auswahl geändert, noch nicht an die Steckdose geschickt
uint32_t selChangedAt = 0;

Preferences prefs;
String wifiSsid, wifiPass, plugHost;
IPAddress plugIp;

struct Profile { String id, name, grindId, grind; float gpc; float a, b; };
struct Preset { String id, name, icon; int profile; int cups; };
Profile profiles[12];
Preset presets[12];
int nProfiles = 0, curProfile = 0, cups = 2;     // curProfile/cups = Auswahl unter „Manuell“
int nPresets = 0, idx = 0;                        // idx == nPresets: „Manuell“
int editField = 0;                                // Manuell einstellen: 0 Profil, 1 Tassen, 2 Mahlen
bool manualOn = false;
float lockRemaining = 0;

enum Mode { M_CONNECT, M_READY, M_EDIT, M_RUN, M_DONE, M_MANUAL, M_ERROR, M_SETUP };
Mode mode = M_CONNECT;
String errorText;
uint32_t runEndMs = 0, runStartMs = 0, doneUntil = 0, lastInput = 0, lastPoll = 0;
// Knopf (siehe readButton): btnDownAt = seit wann gedrückt, btnIgnore = Druck vom Aufwecken nicht auswerten
uint32_t btnDownAt = 0, btnSeen = 0;
bool btnFired = false, btnIgnore = true, wantPortal = false;
extern volatile uint32_t btnPresses;
// Beim Aufwecken gehalten: zählt ab dem Start, auch während das WLAN noch verbindet
bool setupHeld() { return btnDownAt && !btnFired && digitalRead(PIN_BTN) == LOW && millis() - btnDownAt >= SETUP_HOLD_MS; }
float runSecs = 0, runGrams = 0;
String runName;

// ---------------------------------------------------------------- Drehencoder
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

// ---------------------------------------------------------------- Anzeige
// Layout 1:1 wie display/vorschau.src.html (dort wird es ausprobiert). Gezeichnet wird in einen
// Puffer (Sprite) und dann auf einmal zum Display geschickt: kein Flackern. Neu gezeichnet wird
// nur, wenn sich die Kurzfassung ändert; die steht dann auch im seriellen Monitor.
// Kein Software-Reset (0x01) vor der Init-Liste: Am XIAO blieb das Display damit schwarz.
// RES hängt am geschalteten VCC, der Power-on-Reset beim Einschalten reicht. Zwischen zwei Benutzungen ist das
// Display mindestens einige Sekunden stromlos (Tiefschlaf), die Kondensatoren sind dann entladen.
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
 public:
  LGFX() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 20000000;
    b.pin_sclk = PIN_TFT_SCLK; b.pin_mosi = PIN_TFT_MOSI; b.pin_miso = -1; b.pin_dc = PIN_TFT_DC;
    b.dma_channel = SPI_DMA_CH_AUTO;
    bus.config(b);
    panel.setBus(&bus);
    auto p = panel.config();
    p.pin_cs = PIN_TFT_CS; p.pin_rst = PIN_TFT_RST; p.pin_busy = -1;
    p.panel_width = 240; p.panel_height = 280;
    p.memory_width = 240; p.memory_height = 320;
    p.offset_x = 0; p.offset_y = 20;     // 240×280 liegt im 240×320-Speicher des ST7789 um 20 Zeilen versetzt
    p.invert = true;                     // IPS-Panel: Farben invertiert ansteuern
    p.rgb_order = false;
    p.readable = false;
    panel.config(p);
    auto l = light.config();
    l.pin_bl = PIN_TFT_BL; l.invert = false; l.freq = 12000; l.pwm_channel = 7;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};
LGFX tft;
LGFX_Sprite canvas(&tft);
lgfx::LovyanGFX* g = &tft;              // Ziel der Zeichenbefehle: Puffer, sonst direkt das Display

// Farben (RGB565) wie in der Vorschau
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
const uint16_t C_BG = rgb565(18, 20, 24), C_CARD = rgb565(34, 38, 46), C_CARD_SEL = rgb565(60, 46, 28);
const uint16_t C_FG = rgb565(240, 238, 233), C_MUTED = rgb565(140, 146, 156), C_DIM = rgb565(52, 56, 64);
const uint16_t C_ACCENT = rgb565(224, 164, 88), C_OK = rgb565(94, 194, 106), C_WARN = rgb565(240, 180, 60), C_ERR = rgb565(226, 82, 70);

// Schriften aus U8g2 (FreeUniversal regular/bold, Logisoso für die Sekunden)
const lgfx::U8g2font F_R11(u8g2_font_fur11_tf), F_R14(u8g2_font_fur14_tf), F_R17(u8g2_font_fur17_tf);
const lgfx::U8g2font F_B11(u8g2_font_fub11_tf), F_B14(u8g2_font_fub14_tf), F_B17(u8g2_font_fub17_tf);
const lgfx::U8g2font F_B20(u8g2_font_fub20_tf), F_B25(u8g2_font_fub25_tf);
const lgfx::U8g2font F_L38(u8g2_font_logisoso38_tf), F_L46(u8g2_font_logisoso46_tf);

const int W = 240;
String lastScreen, lastSummary;
bool beginScreen(const String& summary, const String& extra = "") {   // extra: zählt nur fürs Neuzeichnen
  String key = summary + "\x01" + extra;
  if (key == lastScreen) return false;
  lastScreen = key;
  if (summary != lastSummary) { lastSummary = summary; Serial.println(summary); }
  g->fillScreen(C_BG);
  return true;
}
void endScreen() { if (g == &canvas) canvas.pushSprite(0, 0); }
void displayOn() {
  tft.wakeup();
  tft.setBrightness(BRIGHTNESS);
  lastScreen = "";                       // alles neu zeichnen
}
void displayOff() {
  tft.setBrightness(0);
  tft.sleep();
}

String fmt1(float x) {           // 12,5
  char b[16]; snprintf(b, sizeof b, "%.1f", x);
  String s = b; s.replace('.', ',');
  return s;
}

const float BAT_EMPTY_V = 3.40f;
bool usbPlugged() {
#if ARDUINO_USB_MODE == 1                 // USB-Modus „Hardware CDC“ (flash.sh xiao)
  return HWCDC::isPlugged();
#else
  return false;
#endif
}  // darunter: nur "Akku laden" zeigen, kein WLAN (schont den Akku)
float batteryVolts() {
  if (PIN_BAT < 0) return -1;
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BAT);
  float v = mv / 8.0f * 2.0f / 1000.0f;            // Teiler 1:2
  return v < 2.5f ? -1 : v;                        // unter 2,5 V: kein Akku dran (nur USB), nicht „leer“
}
float batteryV = -1;             // einmal pro Aufwachen gemessen
int battery = -1;
int batteryPercent(float v) {    // grob: ±0,1 V Messfehler, also nur als Balken/Stufe sinnvoll
  if (v < 0) return -1;
  return constrain((int)((v - 3.3f) / (4.15f - 3.3f) * 100), 0, 100);
}

int tw(const String& t) { return g->textWidth(t.c_str()); }
void txt(const String& t, int x, int y, uint16_t c) { g->setTextColor(c); g->drawString(t.c_str(), x, y); }
void center(const String& t, int y, uint16_t c) { txt(t, (W - tw(t)) / 2, y, c); }
String fitText(String t, int maxW) {               // kürzen mit „..“, falls zu breit
  if (tw(t) <= maxW) return t;
  while (t.length() > 1 && tw(t + "..") > maxW) {
    int cut = t.length() - 1;
    while (cut > 0 && (t[cut] & 0xC0) == 0x80) cut--;   // UTF-8 nicht mitten im Zeichen trennen
    t.remove(cut);
  }
  t.trim();
  return t + "..";
}
int wrapText(const String& text, int maxW, String* lines, int maxLines) {   // Wörter auf Zeilen verteilen
  int n = 0;
  String cur;
  int start = 0;
  while (start <= (int)text.length() && n < maxLines) {
    int sp = text.indexOf(' ', start);
    String word = text.substring(start, sp < 0 ? text.length() : sp);
    String t = cur.length() ? cur + " " + word : word;
    if (tw(t) <= maxW || !cur.length()) cur = t;
    else { lines[n++] = cur; cur = word; }
    if (sp < 0) break;
    start = sp + 1;
  }
  if (cur.length() && n < maxLines) lines[n++] = cur;
  return n;
}
// größte Schrift aus der Liste, in der der Text höchstens maxW breit ist
void fitFont(const lgfx::U8g2font* const* fonts, int n, const String& t, int maxW) {
  for (int i = 0; i < n; i++) { g->setFont(fonts[i]); if (tw(t) <= maxW) return; }
}
void drawIcon(const char* key, int x, int y, int scale, uint16_t c) {   // 24×24 XBM, vergrößert
  const uint8_t* bits = iconBits(key);
  for (int r = 0; r < 24; r++)
    for (int col = 0; col < 24; col++)
      if (pgm_read_byte(bits + r * 3 + col / 8) & (1 << (col % 8))) g->fillRect(x + col * scale, y + r * scale, scale, scale, c);
}
// Kopfzeile: links ein kurzer Text, rechts das Akku-Symbol
void drawTop(const String& left) {
  if (left.length()) { g->setFont(&F_R11); txt(left, 26, 28, C_MUTED); }
  if (battery < 0) return;
  uint16_t col = battery < 15 ? C_ERR : battery < 30 ? C_WARN : C_OK;
  g->drawRoundRect(188, 17, 24, 12, 3, C_MUTED);
  g->fillRect(212, 20, 3, 6, C_MUTED);
  g->fillRect(190, 19, max(1, (int)roundf(20 * battery / 100.0f)), 8, col);
}

// ---------------------------------------------------------------- Steckdose
String api(const char* method, const char* path, const String& body, int& code) {
  if (plugIp == IPAddress()) { code = -1; return ""; }
  HTTPClient http;
  http.setConnectTimeout(1500);                     // Steckdose weg: nicht 5 s pro Anfrage hängen
  http.setTimeout(3000);
  http.begin("http://" + plugIp.toString() + path);
  if (String(method) == "POST") {
    http.addHeader("Content-Type", "application/json");
    code = http.POST(body);
  } else {
    code = http.GET();
  }
  String out = code > 0 ? http.getString() : "";
  http.end();
  return out;
}

bool resolvePlug(bool force) {
  if (plugIp.fromString(plugHost)) return true;    // feste IP eingetragen
  if (!force && rtcPlugIp) {
    plugIp = IPAddress(rtcPlugIp & 0xFF, (rtcPlugIp >> 8) & 0xFF, (rtcPlugIp >> 16) & 0xFF, rtcPlugIp >> 24);
    return true;
  }
  String h = plugHost;
  IPAddress ip;
  if (h.endsWith(".local") || h.indexOf('.') < 0) {  // mDNS: kaffeemuehle.local oder nur kaffeemuehle
    if (h.endsWith(".local")) h.remove(h.length() - 6);
    MDNS.begin("kaffeemuehle-fernbedienung");
    ip = MDNS.queryHost(h.c_str(), 2000);
  } else if (!WiFi.hostByName(h.c_str(), ip)) {     // normaler DNS-Name, z. B. kaffeemuehle.fritz.box
    ip = IPAddress();
  }
  if (ip == IPAddress()) return false;
  plugIp = ip;
  rtcPlugIp = (uint32_t)ip[0] | ((uint32_t)ip[1] << 8) | ((uint32_t)ip[2] << 16) | ((uint32_t)ip[3] << 24);
  return true;
}

// Zustand der Steckdose holen. Nur die Felder, die die Fernbedienung braucht.
bool fetchState() {
  int code;
  String s = api("GET", "/api/state", "", code);
  if (code != 200 && resolvePlug(true)) s = api("GET", "/api/state", "", code);
  if (code != 200) { errorText = "Steckdose nicht erreichbar"; return false; }
  JsonDocument filter;
  filter["profiles"][0]["id"] = true; filter["profiles"][0]["name"] = true;
  filter["profiles"][0]["grind_id"] = true; filter["profiles"][0]["grams_per_cup"] = true;
  filter["grinds"][0]["id"] = true; filter["grinds"][0]["name"] = true;
  filter["grinds"][0]["fit"]["a"] = true; filter["grinds"][0]["fit"]["b"] = true;
  filter["presets"][0]["id"] = true; filter["presets"][0]["name"] = true; filter["presets"][0]["icon"] = true;
  filter["presets"][0]["profile_id"] = true; filter["presets"][0]["cups"] = true;
  filter["last"] = true; filter["device"]["manual"] = true;
  filter["active"] = true; filter["lock_remaining"] = true;
  JsonDocument d;
  if (deserializeJson(d, s, DeserializationOption::Filter(filter))) { errorText = "Antwort unlesbar"; return false; }
  nProfiles = 0;
  for (JsonObject p : d["profiles"].as<JsonArray>()) {
    if (nProfiles >= 12) break;
    Profile& q = profiles[nProfiles++];
    q.id = (const char*)(p["id"] | ""); q.name = (const char*)(p["name"] | "?");
    q.grindId = (const char*)(p["grind_id"] | ""); q.gpc = p["grams_per_cup"] | 0.0f;
    q.a = 0; q.b = 0; q.grind = "?";
    for (JsonObject g : d["grinds"].as<JsonArray>())
      if (q.grindId == (const char*)(g["id"] | "")) {
        q.grind = (const char*)(g["name"] | "?");
        q.a = g["fit"]["a"] | 0.0f; q.b = g["fit"]["b"] | 0.0f;
      }
  }
  nPresets = 0;
  for (JsonObject p : d["presets"].as<JsonArray>()) {
    if (nPresets >= 12) break;
    String pid = (const char*)(p["profile_id"] | "");
    int pi = -1;
    for (int i = 0; i < nProfiles; i++) if (profiles[i].id == pid) pi = i;
    if (pi < 0) continue;                        // Profil gelöscht: Preset auslassen
    Preset& q = presets[nPresets++];
    q.id = (const char*)(p["id"] | ""); q.name = (const char*)(p["name"] | "?");
    q.icon = (const char*)(p["icon"] | "tasse"); q.profile = pi; q.cups = p["cups"] | 1;
  }
  // Auswahl: die Steckdose merkt sich die aktuelle (geteilt mit der App). Fallback: im Schlaf gemerkt.
  String want = (const char*)(d["last"]["profile_id"] | (const char*)rtcProfile);
  curProfile = 0;
  for (int i = 0; i < nProfiles; i++) if (profiles[i].id == want) curProfile = i;
  cups = d["last"]["cups"] | (rtcCups ? rtcCups : 2);
  String wantPreset = (const char*)(d["last"]["preset_id"] | "");
  idx = nPresets;                                // Manuell, falls kein Preset gewählt
  for (int i = 0; i < nPresets; i++) if (presets[i].id == wantPreset) idx = i;
  selDirty = false;
  manualOn = d["device"]["manual"] | false;
  lockRemaining = d["lock_remaining"] | 0.0f;
  JsonObject act = d["active"];
  if (!act.isNull() && (float)(act["remaining"] | 0.0f) > 0) {   // läuft schon (z. B. von der App)
    runName = (const char*)(act["preset"] | (act["profile"] | "Mahlt"));
    runSecs = act["seconds"] | 0.0f;
    runGrams = act["target_g"] | 0.0f;
    runEndMs = millis() + (uint32_t)((float)act["remaining"] * 1000);
    runStartMs = runEndMs - (uint32_t)(runSecs * 1000);
    mode = M_RUN;
  }
  return true;
}

// Auswahl an die Steckdose schicken, damit die App sie anzeigt. 0,1 s gesammelt, nicht pro Raste.
void pushSelection() {
  selDirty = false;
  if (!nProfiles) return;
  JsonDocument b;
  if (idx < nPresets) b["preset_id"] = presets[idx].id;
  else { b["preset_id"] = nullptr; b["profile_id"] = profiles[curProfile].id; b["cups"] = cups; }
  String body; serializeJson(b, body);
  int code;
  api("POST", "/api/select", body, code);
  if (code != 200) Serial.printf("Auswahl nicht gesendet (HTTP %d)\n", code);
}

float secondsFor(const Profile& p, int n) {
  if (p.b <= 0) return -1;
  return roundf((n * p.gpc - p.a) / p.b * 10) / 10;
}

void startRun() {
  if (!nProfiles) return;
  JsonDocument b;
  b["kind"] = "brew";
  if (idx < nPresets) { b["preset_id"] = presets[idx].id; runName = presets[idx].name; }
  else {
    Profile& p = profiles[curProfile];
    b["profile_id"] = p.id; b["grind_id"] = p.grindId; b["cups"] = cups; runName = "Manuell";
  }
  String body; serializeJson(b, body);
  int code;
  String s = api("POST", "/api/run", body, code);
  JsonDocument r;
  deserializeJson(r, s);
  if (code < 0 && fetchState() && mode == M_RUN) return;   // Antwort verloren, aber die Mühle läuft: Countdown zeigen
  if (code != 200) {
    errorText = (const char*)(r["error"] | "Start fehlgeschlagen");
    mode = M_ERROR;
    return;
  }
  runSecs = r["run"]["seconds"] | 0.0f;
  runGrams = r["run"]["target_g"] | 0.0f;
  runStartMs = millis();
  runEndMs = runStartMs + (uint32_t)(runSecs * 1000);
  mode = M_RUN;
}

// true = Steckdose hat geantwortet: 200 gestoppt, 400 lief schon nicht mehr. Sonst einmal wiederholen und
// ehrlich melden, statt „abgebrochen“ zu zeigen, während die Mühle weiterläuft.
bool stopRun() {
  int code = -1;
  for (int i = 0; i < 2 && code != 200 && code != 400; i++) api("POST", "/api/stop", "{}", code);
  if (code != 200 && code != 400) {
    errorText = "Stopp nicht angekommen – die Mühle läuft bis zum Ende";
    mode = M_ERROR;
    return false;
  }
  mode = M_READY;
  fetchState();
  return true;
}

// ---------------------------------------------------------------- WLAN
bool connectWifi() {
  static bool evt = false;
  if (!evt) {                                       // Grund ausgeben, wenn die Verbindung scheitert
    evt = true;
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
      Serial.printf("WLAN getrennt, Grund %d\n", info.wifi_sta_disconnected.reason);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  uint32_t t0 = millis();
  if (rtcChannel) {                                 // schnell: bekannter Kanal und Router
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str(), rtcChannel, rtcBssid);
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 3000) { if (setupHeld()) { wantPortal = true; return false; } delay(20); }
  }
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect();
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) { if (setupHeld()) { wantPortal = true; return false; } delay(50); }
  }
  if (WiFi.status() != WL_CONNECTED) { rtcChannel = 0; return false; }
  rtcChannel = WiFi.channel();
  memcpy(rtcBssid, WiFi.BSSID(), 6);
  Serial.printf("WLAN verbunden nach %lu ms, %s\n", (unsigned long)(millis() - t0), WiFi.localIP().toString().c_str());
  return true;
}

// ---------------------------------------------------------------- Einrichtung (Hotspot)
WebServer* web = nullptr;
DNSServer* dns = nullptr;
uint32_t portalUntil = 0;

const char SETUP_PAGE[] PROGMEM = R"KM(<!doctype html><html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Fernbedienung einrichten</title>
<style>body{margin:0;font:17px/1.45 system-ui,sans-serif;background:#1d1611;color:#f3e9df;padding:18px}
label{display:block;color:#b3a291;font-size:14px;margin:12px 0 4px}input,select,button{width:100%;box-sizing:border-box;font:inherit;padding:13px;border-radius:10px;border:1px solid #3d3127;background:#16110d;color:#f3e9df}
button{background:#e0a458;color:#1d1611;border:0;font-weight:700;margin-top:16px}.m{color:#b3a291;font-size:14px}</style></head>
<body><h2>☕ Fernbedienung einrichten</h2><div class="m">Dasselbe WLAN wie die Mühlen-Steckdose.</div>
<form method="POST" action="/save"><label>WLAN</label><select name="ssid">%LIST%</select>
<label>… oder verstecktes WLAN (Name)</label><input name="ssid2" placeholder="nur wenn es nicht in der Liste steht">
<label>WLAN-Passwort</label><input name="pass" type="password" placeholder="leer = bisheriges behalten">
<label>Adresse der Steckdose</label><input name="plug" value="%PLUG%">
<div class="m">Meist passt „kaffeemuehle.local“. Sonst die Adresse aus der App (Einstellungen → Gerät &amp; Daten), z. B. 192.168.1.50.</div>
<button>Speichern</button></form></body></html>)KM";

// WLAN-Namen sind frei wählbar (bis 32 Byte): maskieren, sonst läuft z. B. „<svg onload=…>“ als Skript
String htmlEscape(String s) {
  s.replace("&", "&amp;"); s.replace("<", "&lt;"); s.replace(">", "&gt;"); s.replace("\"", "&quot;");
  return s;
}

void startPortal() {
  mode = M_SETUP;
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(SETUP_AP);
  dns = new DNSServer();
  dns->start(53, "*", WiFi.softAPIP());
  web = new WebServer(80);
  web->on("/save", HTTP_POST, [] {
    String ssid = web->arg("ssid2").length() ? web->arg("ssid2") : web->arg("ssid"), pass = web->arg("pass");
    if (!pass.length() && ssid == wifiSsid) pass = wifiPass;   // leeres Feld = altes Passwort behalten
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    String p = web->arg("plug"); p.trim();
    prefs.putString("plug", p.length() ? p : String(DEFAULT_PLUG));
    rtcChannel = 0; rtcPlugIp = 0;
    web->send(200, "text/html; charset=utf-8",
              "<meta name=viewport content='width=device-width'><body style='font:18px system-ui;padding:20px'>"
              "<h2>Gespeichert ✓</h2>Die Fernbedienung startet neu und verbindet sich. Das Display zeigt, ob es geklappt hat.</body>");
    delay(1000);
    ESP.restart();
  });
  web->onNotFound([] {
    int n = WiFi.scanComplete();
    if (n < 0) n = WiFi.scanNetworks();
    String list;
    for (int i = 0; i < n; i++) {
      String s = WiFi.SSID(i), e = htmlEscape(s);
      if (!s.length() || list.indexOf("value=\"" + e + "\"") >= 0) continue;
      list += "<option value=\"" + e + "\"" + String(s == wifiSsid ? " selected" : "") + ">" + e + "</option>";
    }
    if (wifiSsid.length() && list.indexOf(" selected>") < 0) {      // bisheriges WLAN gerade nicht im Scan: trotzdem vorwählen
      String e = htmlEscape(wifiSsid);
      list = "<option value=\"" + e + "\" selected>" + e + "</option>" + list;
    }
    String page = FPSTR(SETUP_PAGE);
    page.replace("%LIST%", list);
    page.replace("%PLUG%", htmlEscape(plugHost));
    web->send(200, "text/html; charset=utf-8", page);
  });
  web->begin();
  WiFi.scanNetworks(true);
  portalUntil = millis() + PORTAL_MS;
  Serial.printf("Einrichtung: WLAN \"%s\", dann http://192.168.4.1\n", SETUP_AP);
}

// ---------------------------------------------------------------- Schlafen
void goToSleep() {
  if (selDirty && WiFi.status() == WL_CONNECTED) pushSelection();
#if NO_DEEP_SLEEP
  Serial.println("Schlafe … (Testboard: nur simuliert, USB bleibt an. Knopf drücken weckt.)");
  displayOff();
  while (digitalRead(PIN_BTN) == HIGH) delay(20);   // wie das Wecken per Knopf
  while (digitalRead(PIN_BTN) == LOW) delay(20);    // Druck zum Wecken zählt nicht als Eingabe
  delay(30);
  btnSeen = btnPresses; btnDownAt = 0;            // der Weck-Druck zählt nicht
  displayOn();
  Serial.println("Aufgewacht");
  lastInput = millis();
  if (mode == M_SETUP || mode == M_ERROR || WiFi.status() != WL_CONNECTED) ESP.restart();
  fetchState();
  return;
#endif
  Serial.println("Schlafe …");
  displayOff();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  detachInterrupt(PIN_ENC_A);
  detachInterrupt(PIN_ENC_B);
  detachInterrupt(PIN_BTN);
  rtcCups = cups;
  if (nProfiles) strlcpy(rtcProfile, profiles[curProfile].id.c_str(), sizeof rtcProfile);
  sleepNow();
}

// Pins für den Tiefschlaf festlegen, Wecker wählen, schlafen. Auch direkt nach einem Timer-Wecken aufgerufen.
void sleepNow() {
  pinMode(PIN_ENC_PWR, INPUT_PULLDOWN);   // KY-040 stromlos
  pinMode(PIN_ENC_A, INPUT_PULLDOWN);
  pinMode(PIN_ENC_B, INPUT_PULLDOWN);
#if !CONFIG_IDF_TARGET_ESP32C3
  if (PIN_DISP_PWR >= 0) {
    // Display stromlos: Signalpins auf 0 V ziehen (speist nichts über die Schutzdioden, nichts schwebt),
    // das Gate bleibt Eingang, der 100k-Pull-up schaltet ab. Alles im Tiefschlaf festhalten: GPIO43/44 sind keine
    // RTC-Pins und bekämen sonst ihren Reset-Pull-up zurück.
    for (int pin : {PIN_TFT_SCLK, PIN_TFT_MOSI, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_BL}) pinMode(pin, INPUT_PULLDOWN);
    pinMode(PIN_DISP_PWR, INPUT);
    for (int pin : {PIN_TFT_SCLK, PIN_TFT_MOSI, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_BL, PIN_DISP_PWR, PIN_ENC_PWR, PIN_ENC_A, PIN_ENC_B})
      gpio_hold_en((gpio_num_t)pin);
    gpio_deep_sleep_hold_en();
  }
#endif
  // Klemmt der Knopf, würde er sofort wieder wecken (Schleife bis der Akku leer ist). Dann stattdessen
  // ein Wecker in 30 min, der nur nachsieht und wieder schläft.
  pinMode(PIN_BTN, INPUT_PULLUP);
  uint32_t t0 = millis();
  while (digitalRead(PIN_BTN) == LOW && millis() - t0 < 2000) delay(10);
  if (digitalRead(PIN_BTN) == LOW) {
    Serial.println("Knopf gedrückt/klemmt: Wecker in 30 min statt Knopf");
    esp_sleep_enable_timer_wakeup(30ULL * 60 * 1000000);
  } else {
#if CONFIG_IDF_TARGET_ESP32C3
    // Core 4.x / IDF 5.5: setzt den internen Pull-up für die Wecktaste selbst
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(1ULL << PIN_BTN, ESP_GPIO_WAKEUP_GPIO_LOW);
#else
    rtc_gpio_pullup_en((gpio_num_t)PIN_BTN);
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_BTN);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_BTN, 0);
#endif
  }
  Serial.flush();
  esp_deep_sleep_start();
}

// ---------------------------------------------------------------- Knopf
// Liefert 1 = kurz, 2 = lang (beim Loslassen), 3 = 5 s gehalten (sofort)
// Knopf: Abfrage in loop(), dazu zählt ein Interrupt jeden Druck mit. So geht ein kurzer Druck (z. B. STOPP)
// nicht verloren, während eine HTTP-Anfrage blockiert. Prellen: ein Druck zählt nur nach
// 30 ms Ruhe, das Prellen beim Loslassen beginnt mit einer steigenden Flanke und zählt deshalb nicht.
volatile uint32_t btnPresses = 0, btnLastEdge = 0;
void IRAM_ATTR btnIsr() {
  uint32_t t = millis();
  if (digitalRead(PIN_BTN) == LOW && t - btnLastEdge > 30) btnPresses++;
  btnLastEdge = t;
}
int readButton() {
  bool down = digitalRead(PIN_BTN) == LOW;
  uint32_t now = millis();
  if (down && !btnDownAt) { btnDownAt = now ? now : 1; btnFired = false; btnSeen = btnPresses; }
  if (down && !btnFired && now - btnDownAt >= SETUP_HOLD_MS) { btnFired = true; return 3; }
  if (!down && btnDownAt) {
    uint32_t held = now - btnDownAt;
    btnDownAt = 0;
    btnSeen = btnPresses;
    if (btnIgnore) { btnIgnore = false; return 0; }
    if (btnFired || held < 40) return 0;
    return held >= LONG_PRESS_MS ? 2 : 1;
  }
  if (!down && !btnDownAt) {
    btnIgnore = false;
    if (btnPresses != btnSeen) { btnSeen = btnPresses; return 1; }   // Druck kam, während eine Anfrage lief
  }
  return 0;
}

// ---------------------------------------------------------------- Ablauf
// Mengen-Text: mit Kalibrierung Gramm und Sekunden, sonst der Hinweis
String valuesText(const Profile& p, int n, float& secs) {
  secs = secondsFor(p, n);
  return fmt1(n * p.gpc) + " g · " + (secs > 0 ? fmt1(secs) + " s" : String("nicht kalibriert"));
}
String cupsText(int n) { return String(n) + (n == 1 ? " Tasse" : " Tassen"); }
const lgfx::U8g2font* const VAL_FONTS[] = {&F_B20, &F_B17, &F_B14};

void drawEmpty() {
  if (!beginScreen("[Kaffeemühle] Noch nichts angelegt")) return;
  drawTop("");
  drawIcon("bohne", 120 - 48, 50, 4, C_DIM);
  g->setFont(&F_B17); center("Noch nichts angelegt", 186, C_FG);
  g->setFont(&F_R14); center("In der App einrichten", 212, C_MUTED);
  endScreen();
}
// Listeneintrag: großes Symbol, Name, Mahlgrad, Werte, Positionspunkte
void drawItem() {
  if (!nProfiles) { drawEmpty(); return; }
  bool isMan = idx >= nPresets;
  const Profile& p = profiles[isMan ? curProfile : presets[idx].profile];
  int n = isMan ? cups : presets[idx].cups;
  float secs;
  String vals = valuesText(p, n, secs);
  String name = isMan ? String("Manuell") : presets[idx].name;
  String grind = "Mahlgrad " + p.grind;
  String info = isMan ? p.name + " · " + grind + " · " + cupsText(n) : grind;
  if (!beginScreen("[" + name + "] " + info + " | " + vals + (lockRemaining > 0 ? " | Kurz warten ..." : ""),
                   String(idx) + "/" + String(nPresets))) return;
  drawTop(isMan ? String("Drücken = einstellen") : String(idx + 1) + " / " + String(nPresets + 1));
  drawIcon(isMan ? "manuell" : presets[idx].icon.c_str(), 120 - 36, 42, 3, C_ACCENT);
  g->setFont(&F_B20);
  String lines[2];
  int nl = wrapText(name, 212, lines, 2);
  for (int i = 0; i < nl; i++) lines[i] = fitText(lines[i], 212);
  if (isMan) {
    center(lines[0], 148, C_FG);
    g->setFont(&F_R14);
    center(fitText(p.name, 212), 174, C_FG);
    center(fitText(grind + " · " + cupsText(n), 212), 204, C_MUTED);
  } else {
    if (nl == 1) center(lines[0], 160, C_FG);
    else { center(lines[0], 148, C_FG); center(lines[1], 174, C_FG); }
    g->setFont(&F_R14);
    center(grind, 204, C_MUTED);
  }
  fitFont(VAL_FONTS, 3, vals, 212);
  center(fitText(vals, 212), 234, secs > 0 ? C_ACCENT : C_WARN);
  if (lockRemaining > 0) {
    g->setFont(&F_R11); center("Kurz warten ...", 266, C_WARN);
  } else {                                         // Positionspunkte
    int total = nPresets + 1, step = total > 8 ? 12 : 16, x0 = 120 - (total - 1) * step / 2;
    for (int i = 0; i < total; i++)
      if (i == idx) g->fillCircle(x0 + i * step, 261, 4, C_ACCENT); else g->fillCircle(x0 + i * step, 261, 3, C_DIM);
  }
  endScreen();
}
// Manuell einstellen: zwei Karten (Profil, Tassen) und ein Knopf „Mahlen“, die gewählte Zeile ist hervorgehoben
void drawEdit() {
  const Profile& p = profiles[curProfile];
  float secs;
  String vals = valuesText(p, cups, secs);
  String grind = "Mahlgrad " + p.grind;
  if (!beginScreen("[Manuell einstellen] " + p.name + " · " + grind + " | " + cupsText(cups) + " | Zeile " + String(editField))) return;
  drawTop("Manuell einstellen");
  const char* labels[2] = {"Profil", "Tassen"};
  String values[2] = {p.name, cupsText(cups)};
  for (int i = 0; i < 2; i++) {
    int y = 42 + i * 66;
    bool sel = editField == i;
    g->fillRoundRect(16, y, 208, 58, 10, sel ? C_CARD_SEL : C_CARD);
    if (sel) { g->drawRoundRect(16, y, 208, 58, 10, C_ACCENT); g->drawRoundRect(17, y + 1, 206, 56, 9, C_ACCENT); }
    g->setFont(&F_R11);
    txt(labels[i], 30, y + 21, sel ? C_ACCENT : C_MUTED);
    if (i == 0) txt(grind, 210 - tw(grind), y + 21, C_MUTED);
    g->setFont(&F_B17);
    txt(fitText(values[i], 180), 30, y + 46, C_FG);
  }
  bool sel = editField == 2;
  g->fillRoundRect(16, 174, 208, 44, 22, sel ? C_ACCENT : C_CARD);
  g->setFont(&F_B17); center("Mahlen", 203, sel ? C_BG : C_FG);
  g->setFont(&F_B14); center(vals, 244, secs > 0 ? C_ACCENT : C_WARN);
  g->setFont(&F_R11); center("lang drücken = zurück", 267, C_MUTED);
  endScreen();
}
// Ring mit Inhalt: Countdown, Stopp, Fertig, Hand-Modus
const int RING_X = 120, RING_Y = 140, RING_RO = 84, RING_RI = 70;
void ringScreen(const String& title, uint16_t col, float progress) {
  drawTop("");
  if (title.length()) { g->setFont(&F_B14); center(fitText(title, 128), 34, C_FG); }
  g->fillArc(RING_X, RING_Y, RING_RO, RING_RI, 0, 360, C_DIM);
  if (progress > 0) g->fillArc(RING_X, RING_Y, RING_RO, RING_RI, -90, -90 + 360 * min(1.0f, progress), col);
}
void drawRun(float left) {
  String name = runName.length() ? runName : String("Mahlt");
  if (!beginScreen("[" + name + "] " + fmt1(left) + " s | " + fmt1(runGrams) + " g")) return;
  ringScreen(name, C_ACCENT, runSecs > 0 ? 1 - left / runSecs : 0);
  g->setFont(&F_L46); center(fmt1(left), RING_Y + 20, C_FG);
  g->setFont(&F_R14); center("Sekunden", RING_Y + 44, C_MUTED);
  g->setFont(&F_B20); center(fmt1(runGrams) + " g", 250, C_ACCENT);
  g->setFont(&F_R11); center("Drücken = Stopp", 271, C_MUTED);
  endScreen();
}
void drawStop() {
  if (!beginScreen("[" + runName + "] STOPP | abgebrochen")) return;
  ringScreen(runName, C_ERR, 1);
  g->setFont(&F_B25); center("STOPP", RING_Y + 10, C_ERR);
  g->setFont(&F_B17); center("abgebrochen", 250, C_FG);
  endScreen();
}
void drawDone() {
  if (!beginScreen("[Fertig] " + fmt1(runGrams) + " g")) return;
  ringScreen("", C_OK, 1);
  g->drawWideLine(RING_X - 30, RING_Y + 2, RING_X - 8, RING_Y + 24, 6, C_OK);   // Haken
  g->drawWideLine(RING_X - 8, RING_Y + 24, RING_X + 32, RING_Y - 20, 6, C_OK);
  g->setFont(&F_B20); center("Fertig · " + fmt1(runGrams) + " g", 250, C_FG);
  g->setFont(&F_R11); center("Guten Appetit", 271, C_MUTED);
  endScreen();
}
void drawHand() {
  if (!beginScreen("[Steckdose] Von Hand an | Drücken = Steckdose aus")) return;
  ringScreen("Steckdose", C_WARN, 1);
  drawIcon("manuell", RING_X - 36, RING_Y - 36, 3, C_WARN);
  g->setFont(&F_B20); center("Von Hand an", 250, C_FG);
  g->setFont(&F_R11); center("Drücken = Steckdose aus", 271, C_MUTED);
  endScreen();
}
void drawConnect() {
  if (!beginScreen("[Kaffeemühle] Verbinde ...")) return;
  drawTop("");
  drawIcon("bohne", 120 - 60, 50, 5, C_ACCENT);
  g->setFont(&F_R17); center("Verbinde ...", 222, C_MUTED);
  endScreen();
}
void drawError() {
  if (!beginScreen("[Fehler] " + errorText)) return;
  drawTop("");
  g->setFont(&F_B17); center("Fehler", 36, C_ERR);
  g->fillCircle(120, 92, 32, C_ERR);
  g->setFont(&F_L38); center("!", 111, C_BG);
  g->setFont(&F_R14);
  String lines[4];
  int n = wrapText(errorText, 204, lines, 4);
  for (int i = 0; i < n; i++) center(fitText(lines[i], 204), 160 + i * 22, C_FG);
  g->setFont(&F_R11); center("Drücken = nochmal", 249, C_MUTED);
  center("5 s halten = WLAN einrichten", 267, C_MUTED);
  endScreen();
}
void drawBatteryEmpty(bool weak) {
  if (!beginScreen(weak ? "[Akku zu schwach] Neustart beim Senden, bitte laden" : "[Akku leer] bitte über USB-C laden (Schalter an)")) return;
  drawTop("");
  g->setFont(&F_B17); center(weak ? "Akku zu schwach" : "Akku leer", 36, C_ERR);
  g->drawRoundRect(70, 80, 92, 48, 8, C_ERR);                 // leere Batterie
  g->fillRoundRect(162, 94, 8, 20, 3, C_ERR);
  g->fillRect(76, 86, 10, 36, C_ERR);
  g->setFont(&F_R14); center("Bitte über USB-C laden", 176, C_FG);
  center("(Schalter dabei an)", 200, C_MUTED);
  endScreen();
}
void drawSetup() {
  if (!beginScreen(String("[Einrichtung] WLAN ") + SETUP_AP + ", dann http://192.168.4.1")) return;
  drawTop("");
  g->setFont(&F_B17); center("Einrichtung", 36, C_FG);
  g->setFont(&F_R14); center("Mit dem Handy ins WLAN", 80, C_MUTED);
  g->fillRoundRect(16, 94, 208, 44, 10, C_CARD);
  const lgfx::U8g2font* const ssidFonts[] = {&F_B14, &F_B11};
  fitFont(ssidFonts, 2, SETUP_AP, 196); center(SETUP_AP, 121, C_ACCENT);
  g->setFont(&F_R14); center("dann im Browser öffnen:", 176, C_MUTED);
  g->setFont(&F_B20); center("192.168.4.1", 206, C_FG);
  g->setFont(&F_R11); center("Drücken = abbrechen", 267, C_MUTED);
  endScreen();
}

void setup() {
#if !CONFIG_IDF_TARGET_ESP32C3
  if (PIN_DISP_PWR >= 0) {                  // Halten aus dem Tiefschlaf lösen, sonst lassen sich die Pins nicht schalten
    gpio_deep_sleep_hold_dis();
    for (int pin : {PIN_TFT_SCLK, PIN_TFT_MOSI, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_BL, PIN_DISP_PWR, PIN_ENC_PWR, PIN_ENC_A, PIN_ENC_B})
      gpio_hold_dis((gpio_num_t)pin);
  }
#endif
  Serial.begin(115200);
#ifdef WAIT_SERIAL
  while (!Serial && millis() < WAIT_SERIAL) delay(10);   // nur zum Testen am PC: Ausgabe ab dem ersten Zeichen
#endif
  esp_sleep_wakeup_cause_t wake = esp_sleep_get_wakeup_cause();
#if !NO_DEEP_SLEEP
  if (wake == ESP_SLEEP_WAKEUP_TIMER) sleepNow();   // Kontrolle bei klemmendem Knopf: ohne Display und WLAN gleich wieder schlafen
#endif
  pinMode(PIN_ENC_PWR, OUTPUT);
  digitalWrite(PIN_ENC_PWR, HIGH);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  delay(2);                                 // Pull-ups und KY-040 einschwingen lassen
  encBegin();
  attachInterrupt(PIN_BTN, btnIsr, CHANGE);
  if (wake == ESP_SLEEP_WAKEUP_EXT0 && digitalRead(PIN_BTN) == LOW) { btnDownAt = 1; btnSeen = btnPresses; }   // 5 s zählen ab dem Aufwecken
  if (PIN_BAT >= 0) analogSetPinAttenuation(PIN_BAT, ADC_11db);

  if (PIN_DISP_PWR >= 0) { pinMode(PIN_DISP_PWR, OUTPUT); digitalWrite(PIN_DISP_PWR, LOW); delay(20); }   // Einschalt-Reset des ST7789
  tft.init();
  tft.setBrightness(0);                        // Licht erst an, wenn das erste Bild steht
  tft.fillScreen(C_BG);
  canvas.setColorDepth(16);
  canvas.setPsram(true);
  if (!canvas.createSprite(240, 280)) { canvas.setPsram(false); canvas.createSprite(240, 280); }
  if (canvas.getBuffer()) g = &canvas;
  else Serial.println("Kein Speicher für den Bildpuffer, zeichne direkt (flackert)");
  g->setTextDatum(lgfx::textdatum_t::baseline_left);
  Serial.printf("\nKaffeemühlen-Fernbedienung %s, geweckt: %d\n", FW_VERSION, (int)esp_sleep_get_wakeup_cause());

  prefs.begin("fernbedienung", false);             // hier liegen WLAN und Steckdosen-Adresse
  wifiSsid = prefs.getString("ssid", WIFI_SSID_DEFAULT);
  wifiPass = prefs.getString("pass", WIFI_PASS_DEFAULT);
  plugHost = prefs.getString("plug", DEFAULT_PLUG);
  lastInput = millis();
  batteryV = batteryVolts();
  battery = batteryPercent(batteryV);
  Serial.printf("Akku %.2f V (%d %%), Reset-Grund %d\n", batteryV, battery, (int)esp_reset_reason());
  // Akku leer, oder der letzte Start endete im Brownout (Spannung brach beim WLAN-Senden ein): kein WLAN-Versuch,
  // Hinweis zeigen, schlafen bis zum nächsten Knopfdruck. Bricht so die Neustart-Schleife ab.
  bool brownout = esp_reset_reason() == ESP_RST_BROWNOUT;
  // Am PC (USB mit Daten) nie „leer“: dort hängt kein Akku oder er lädt gerade
  bool empty = batteryV > 0 && batteryV < BAT_EMPTY_V && !usbPlugged();
  if (empty || brownout) {
    Serial.printf("Akku leer (%.2f V)%s\n", batteryV, brownout ? ", Neustart wegen Unterspannung" : "");
    drawBatteryEmpty(!empty);
    tft.setBrightness(BRIGHTNESS);
    delay(4000);
    goToSleep();
  }

  if (!wifiSsid.length()) {
    startPortal();
    drawSetup();
    tft.setBrightness(BRIGHTNESS);
    return;
  }
  drawConnect();
  tft.setBrightness(BRIGHTNESS);
  if (!connectWifi()) {
    if (wantPortal) { btnFired = true; startPortal(); drawSetup(); return; }   // beim Aufwecken 5 s gehalten
    errorText = "WLAN \"" + wifiSsid + "\" nicht erreichbar"; mode = M_ERROR; return;
  }
  if (!resolvePlug(false)) { errorText = "Steckdose nicht gefunden (" + plugHost + ")"; mode = M_ERROR; return; }
  mode = fetchState() ? (mode == M_RUN ? M_RUN : M_READY) : M_ERROR;
}

void loop() {
  uint32_t now = millis();
#ifdef BAT_TRACE                                    // Diagnose: Akkuspannung 4× pro Sekunde (Ladeverhalten prüfen)
  static uint32_t lastTrace = 0;
  if (now - lastTrace >= 250) { lastTrace = now; Serial.printf("BAT %.3f V%s\n", batteryVolts(), usbPlugged() ? " (USB)" : ""); }
#endif
  int btn = readButton();
  int turn = encDetents();
  if (btn || turn) lastInput = now;

  if (mode == M_SETUP) {
    dns->processNextRequest();
    web->handleClient();
    drawSetup();
    if (btn == 1 || now > portalUntil) goToSleep();
    delay(5);
    return;
  }
  if (btn == 3 && mode != M_RUN) { startPortal(); return; }

  if (mode == M_READY && manualOn) mode = M_MANUAL;
  switch (mode) {
    case M_READY:
      if (turn && nProfiles) { idx = ((idx + turn) % (nPresets + 1) + nPresets + 1) % (nPresets + 1); selDirty = true; selChangedAt = now; }
      if (btn == 1 && nProfiles && idx >= nPresets) { mode = M_EDIT; editField = 0; drawEdit(); break; }
      if (selDirty && now - selChangedAt > 100) pushSelection();
      if (btn == 1 && lockRemaining <= 0) startRun();
      if (mode == M_READY) drawItem();
      if (lockRemaining > 0 && now - lastPoll > 1000) { lastPoll = now; fetchState(); }
      break;
    case M_EDIT:
      if (turn && editField == 0) { curProfile = ((curProfile + turn) % nProfiles + nProfiles) % nProfiles; }
      if (turn && editField == 1) cups = constrain(cups + turn, 1, MAX_CUPS);
      if (turn && editField < 2) { selDirty = true; selChangedAt = now; }
      if (btn == 2) mode = M_READY;
      if (selDirty && (btn == 1 || now - selChangedAt > 100)) pushSelection();
      if (btn == 1) {
        if (editField < 2) editField++;
        else if (lockRemaining <= 0) startRun();
      }
      if (mode == M_EDIT) drawEdit(); else if (mode == M_READY) drawItem();
      break;
    case M_RUN: {
      lastInput = now;                          // beim Mahlen nicht einschlafen
      if (btn) { if (stopRun()) { drawStop(); delay(1200); } break; }
      float left = max(0.0f, (int32_t)(runEndMs - now) / 1000.0f);
      drawRun(left);
      if (now - lastPoll > 3000) {              // Stopp an der Steckdose oder in der App mitbekommen (selten: blockiert kurz)
        lastPoll = now;
        int code;
        String s = api("GET", "/api/state", "", code);
        if (code == 200 && s.indexOf("\"active\":null") >= 0 && left > 0.5) { mode = M_READY; fetchState(); }
      }
      if (left <= 0) { mode = M_DONE; doneUntil = now + 4000; }
      break;
    }
    case M_DONE:
      drawDone();
      if (btn || turn) { mode = M_READY; fetchState(); }   // gleich nochmal mahlen
#ifndef NO_AUTO_SLEEP
      else if ((int32_t)(now - doneUntil) > 0) goToSleep();
#else
      else if ((int32_t)(now - doneUntil) > 0) { mode = M_READY; fetchState(); }
#endif   // sonst sofort schlafen statt 20 s Leerlauf
      break;
    case M_MANUAL:
      drawHand();
      if (btn == 1) { int code; api("POST", "/api/manual", "{}", code); fetchState(); }
      if (!manualOn) mode = M_READY;
      else if (now - lastPoll > 2000) { lastPoll = now; fetchState(); }
      break;
    case M_ERROR:
      drawError();
      if (btn == 1) {
        drawConnect();
        if (WiFi.status() == WL_CONNECTED || connectWifi()) {
          // fetchState() setzt selbst M_RUN, wenn schon gemahlen wird: das nicht überschreiben
          if (resolvePlug(true) && fetchState()) { if (mode != M_RUN) mode = M_READY; }
          else mode = M_ERROR;
        }
      }
      break;
    default:
      break;
  }
#ifndef NO_AUTO_SLEEP                           // zum Fehlersuchen: -DNO_AUTO_SLEEP, dann bleibt es wach
  if (now - lastInput > IDLE_SLEEP_MS) goToSleep();
#endif
  delay(5);
}

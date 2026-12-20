/*
  Kaffeemühlen-Timer – Firmware mit Handy-Seite
  =============================================
  Ein Sketch für zwei Geräte:

  * ESP32 (z. B. ESP32 Dev Module)  – zum Testen. Die Onboard-LED (GPIO2) spielt
    das Relais, die BOOT-Taste ist STOPP. Mit USE_TASMOTA 1 schaltet der ESP32
    stattdessen eine Tasmota-Steckdose übers WLAN.
  * Gosund SP1 v23 (ESP8285)        – die Steckdose selbst, ersetzt Tasmota.
    Relais GPIO14, Knopf GPIO3, rote LED GPIO13 (Mühle läuft), blaue LED GPIO1 (Einrichtung).

  Das Gerät liefert die App aus (index.html, gzip-komprimiert in index_html.h)
  und bietet dafür eine JSON-API. Die Daten (Mahlgrade, Profile,
  kurzes Protokoll) liegen als /data.json im Flash.

  Einrichtung (für Laien gedacht):
    Ohne gespeichertes WLAN öffnet das Gerät den offenen Hotspot "Kaffeemuehle-Setup".
    Das Handy zeigt automatisch die Einrichtungsseite: WLAN wählen, Passwort,
    "Verbinden". Danach steht dort die Adresse der Kaffeemühle zum Merken.
    Knopf kurz drücken: Relais dauerhaft an/aus (Mühle wie ohne Zwischenstecker benutzen).
    Den Hotspot gibt es wieder (WLAN ändern oder Adresse nachsehen), wenn man
    den Knopf 5 s hält oder in der App unter Einstellungen → Gerät & Daten
    "Einrichtungs-Hotspot öffnen" tippt.
    Ist das gespeicherte WLAN beim Start nicht erreichbar (z. B. Router startet
    nach Stromausfall noch), öffnet der Hotspot für 3 min und das Gerät versucht
    es danach erneut.

  Firmware-Update: http://<Gerät>/update (jederzeit, App: Einstellungen → Gerät & Daten).
  Geräte-Log (RAM): /api/log, in der App unter Einstellungen → Protokoll.
  Strom: Im Leerlauf Modem-Sleep (Funk schläft zwischen den Router-Beacons), beim Mahlen aus.
  Anfragen fremder Webseiten (anderer Origin) werden abgelehnt.

  Im Code steht kein WLAN, keine IP und kein Passwort.
  Bibliothek: ArduinoJson (7.x).
*/

#ifndef USE_TASMOTA
  #define USE_TASMOTA 0            // nur ESP32: 1 = schaltet die Tasmota-Steckdose übers WLAN
#endif
#if defined(ESP8266)
  #undef USE_TASMOTA
  #define USE_TASMOTA 0            // auf der Steckdose immer das eigene Relais
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <ESP8266mDNS.h>
  using WebServerT    = ESP8266WebServer;
  #define IS_ESP8266 1
#else
  #include <WiFi.h>
  #include <WebServer.h>
  #include <ESPmDNS.h>
  #include <Update.h>
  #include <esp_timer.h>
  using WebServerT    = WebServer;
  #define IS_ESP8266 0
#endif
#if USE_TASMOTA
  #if defined(ESP8266)
    #include <ESP8266HTTPClient.h>
  #else
    #include <HTTPClient.h>
  #endif
#endif
#include <DNSServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <Ticker.h>
#include <time.h>
#include <math.h>

#include "index_html.h"
#include "setup_html.h"

// ---------------------------------------------------------------- Hardware
// Welche Hardware? ESP8266 ohne DEV_BOARD = Gosund-Steckdose.
// DEV_BOARD=1 (flash.sh esp8266) = ESP8266-Entwicklerboard (NodeMCU, Wemos D1 mini) zum Testen.
#if IS_ESP8266 && !defined(DEV_BOARD)
  #define HW_GOSUND 1
  const int  RELAY_PIN    = 14;   // Relais
  const bool RELAY_ON_LEVEL = HIGH;
  const int  BUTTON_PIN   = 3;    // LOW = gedrückt (RX-Pin, deshalb kein Serial)
  const int  LED_RUN_PIN  = 13;   // rot, invertiert
  const int  LED_SETUP_PIN = 1;   // blau, invertiert (TX-Pin)
  const bool USE_SERIAL   = false;
  const char* DEVICE_NAME = "Mühlen-Steckdose";
#elif IS_ESP8266
  #define HW_GOSUND 0
  const int  RELAY_PIN    = 2;    // Onboard-LED spielt das Relais (leuchtet bei LOW)
  const bool RELAY_ON_LEVEL = LOW;
  const int  BUTTON_PIN   = 0;    // FLASH-Taste
  const int  LED_RUN_PIN  = -1;
  const int  LED_SETUP_PIN = -1;
  const bool USE_SERIAL   = true;
  const char* DEVICE_NAME = "ESP8266 (Test, LED = Relais)";
#else
  #define HW_GOSUND 0
  const int  RELAY_PIN    = 2;    // Onboard-LED spielt das Relais
  const bool RELAY_ON_LEVEL = HIGH;
  const int  BUTTON_PIN   = 0;    // BOOT-Taste
  const int  LED_RUN_PIN  = -1;
  const int  LED_SETUP_PIN = -1;
  const bool USE_SERIAL   = true;
  const char* DEVICE_NAME = USE_TASMOTA ? "ESP32 → Tasmota" : "ESP32 (Test, LED = Relais)";
#endif

// ---------------------------------------------------------------- Einstellungen
const char*  FW_VERSION     = "0.16";
const char*  HOSTNAME       = "kaffeemuehle";           // http://kaffeemuehle.local (iPhone, Mac, Windows)
const char*  SETUP_AP       = "Kaffeemuehle-Setup";     // offener Einrichtungs-Hotspot
const char*  DATA_PATH      = "/data.json";
const char*  WIFI_PATH      = "/wifi.json";
const char*  TZ_BERLIN      = "CET-1CEST,M3.5.0,M10.5.0/3";

const double SAFETY_S       = 3.0;    // Tasmota: Notaus-Reserve (PulseTime)
// Tasmota-Backlog fügt zwischen "Power1 ON" und "Delay" ca. 0,2 s ein. Messpunkte aus dieser
// Zeit werden beim Laden einmalig um diese Zeit verlängert (migrateTiming), dann stimmt die
// Kalibrierung für das eigene Relais, das genau die berechnete Zeit läuft.
const double TASMOTA_EXTRA_S = 0.2;
const int    CAL_VERSION     = 2;      // 2 = Messzeiten sind echte Relais-Zeiten
const double MAX_RUN_S      = 120.0;
const int    MAX_CUPS       = 8;
const size_t MAX_RUNS       = IS_ESP8266 ? 20 : 80;   // Protokoll im Flash begrenzen
const size_t MAX_MEAS       = 40;                      // Messpunkte je Mahlgrad
const uint32_t SETUP_HOLD_MS     = 5000;              // Knopf so lange halten → Hotspot
const uint32_t PORTAL_MS         = 10UL * 60 * 1000;  // Hotspot-Dauer, wenn WLAN bekannt
const uint32_t PORTAL_RETRY_MS   = 3UL * 60 * 1000;   // WLAN beim Start weg (z. B. Router startet noch)
const uint32_t PORTAL_AFTER_OK_MS = 5UL * 60 * 1000;  // nach erfolgreicher Einrichtung
const uint32_t CONNECT_TIMEOUT_MS = 20000;

// Log: geht auf die serielle Schnittstelle (falls vorhanden) und in einen Ringpuffer im RAM,
// den die App unter Einstellungen → Protokoll anzeigt (/api/log). Jede Zeile hat eine Stufe:
// LOGF = Info (wichtige Ereignisse), LOGD = Debug (Details). Nach Stromausfall ist der Puffer leer.
const size_t LOG_SIZE = IS_ESP8266 ? 4096 : 16384;
char   logBuf[LOG_SIZE];
size_t logHead = 0;
bool   logWrapped = false, logLineStart = true;
#define SERIALF(...) do { if (USE_SERIAL) Serial.printf(__VA_ARGS__); } while (0)
#define LOGF(...) kmLog('I', __VA_ARGS__)
#define LOGD(...) kmLog('D', __VA_ARGS__)

void logPut(const char* p) {
  for (; *p; p++) {
    logBuf[logHead++] = *p;
    if (logHead >= LOG_SIZE) { logHead = 0; logWrapped = true; }
  }
}

void kmLog(char level, const char* fmt, ...) {
  char line[192];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  va_end(ap);
  if (USE_SERIAL) Serial.print(line);
  for (char* p = line; *p;) {
    if (logLineStart && *p == '\n') { p++; continue; }        // keine leeren Zeilen
    if (logLineStart) {
      char ts[32];
      time_t now = time(nullptr);
      uint32_t up = millis() / 1000;
      if (now > 1600000000) {
        struct tm t;
        localtime_r(&now, &t);
        snprintf(ts, sizeof ts, "%c %02d.%02d. %02d:%02d:%02d ", level, t.tm_mday, t.tm_mon + 1, t.tm_hour, t.tm_min, t.tm_sec);
      } else {               // vor der Zeitsynchronisation: Zeit seit dem Start
        snprintf(ts, sizeof ts, "%c +%lu:%02lu:%02lu ", level, (unsigned long)(up / 3600), (unsigned long)(up / 60 % 60), (unsigned long)(up % 60));
      }
      logPut(ts);
      logLineStart = false;
    }
    char* nl = strchr(p, '\n');
    if (!nl) { logPut(p); break; }
    *nl = 0;
    logPut(p);
    logPut("\n");
    p = nl + 1;
    logLineStart = true;
  }
}

WebServerT    server(80);
DNSServer     dns;
JsonDocument  db;                     // gesamter Datenstand
Ticker        relayTicker;

struct ActiveRun {
  bool         has = false;
  JsonDocument run;
  double       startS = 0, endS = 0;
} active;
double lockUntil = 0;
volatile bool relayIsOn = false;
// Hand-Modus: Knopf kurz gedrückt → Relais dauerhaft an, die Mühle wird mit ihrem eigenen
// Schalter bedient. Solange das so ist, startet die App nichts.
volatile bool manualOn = false;
// Aktuelle Auswahl (db.last) wird zwischen App und Fernbedienung geteilt. selSeq zählt jede Änderung,
// damit die Clients merken, dass jemand anderes gewählt hat. Nur im RAM: kein Flash-Schreiben pro Drehung.
uint32_t selSeq = 1;

// WLAN und Einrichtungs-Hotspot
String   wifiSsid, wifiPass;               // gespeichertes Heim-WLAN
String   pendSsid, pendPass;               // gerade eingegeben, noch nicht bestätigt
enum ConnState { CS_IDLE, CS_CONNECTING, CS_OK, CS_FAIL } connState = CS_IDLE;
uint32_t connStart = 0;
bool     portalOn = false;
uint32_t portalUntil = 0;                  // 0 = offen, bis eingerichtet
bool     mdnsOn = false;
String   updateError;
uint32_t switchAt = 0;                     // WLAN-Wechsel aus der App, startet nach der Antwort

// ---------------------------------------------------------------- Hilfen
// Trockenmodus gibt es nur für den Tasmota-Betrieb. Die eigene Steckdose hängt an der Mühle.
bool isDry() { return USE_TASMOTA && (db["config"]["dry_run"] | true); }

double nowS() {
#if IS_ESP8266
  return micros64() / 1e6;
#else
  return esp_timer_get_time() / 1e6;
#endif
}
double round1(double x) { return round(x * 10.0) / 10.0; }
double round2(double x) { return round(x * 100.0) / 100.0; }

String nowIso() {
  time_t t = time(nullptr);
  struct tm tm;
  localtime_r(&t, &tm);
  if (tm.tm_year < 120) return "0000-00-00 00:00:00";   // noch keine Uhrzeit (NTP)
  char buf[24];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
  return buf;
}

String newId() {
#if IS_ESP8266
  uint32_t r = ESP.random();
#else
  uint32_t r = esp_random();
#endif
  char buf[9];
  snprintf(buf, sizeof(buf), "%08lx", (unsigned long)r);
  return buf;
}

String urlEncode(const String& s) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}

JsonObject findById(JsonArray arr, const char* id) {
  if (!id) return JsonObject();
  for (JsonObject o : arr) if (o["id"] == id) return o;
  return JsonObject();
}

void setLed(int pin, bool on) { if (pin >= 0) digitalWrite(pin, on ? LOW : HIGH); }  // invertiert

// ---------------------------------------------------------------- Relais (lokal)
void relayOff() {
  digitalWrite(RELAY_PIN, !RELAY_ON_LEVEL);
  relayIsOn = false;
  manualOn = false;
  setLed(LED_RUN_PIN, false);
}

void relayOnFor(double secs) {
  relayTicker.detach();
  digitalWrite(RELAY_PIN, RELAY_ON_LEVEL);
  relayIsOn = true;
  setLed(LED_RUN_PIN, true);
  relayTicker.once_ms((uint32_t)lround(secs * 1000.0), relayOff);   // Abschalten per Timer
  WiFi.setSleep(false);              // während des Mahlens: STOPP aus der App ohne Verzögerung
  LOGD("Relais AN für %.2f s\n", secs);
}

void manualSet(bool on, const char* who) {
  if (USE_TASMOTA || on == manualOn) return;
  relayTicker.detach();
  if (on) {
    digitalWrite(RELAY_PIN, RELAY_ON_LEVEL);
    relayIsOn = true;
    manualOn = true;
    setLed(LED_RUN_PIN, true);
    WiFi.setSleep(false);
  } else {
    relayOff();
  }
  LOGF("Von Hand %s (%s)\n", on ? "EIN" : "AUS", who);
}

// ---------------------------------------------------------------- Daten
void ensureDefaults() {
  if (!db["config"].is<JsonObject>()) db["config"].to<JsonObject>();
  JsonObject cfg = db["config"];
  if (!cfg["plug_ip"].is<const char*>()) cfg["plug_ip"] = "";
  // Trockenmodus schützt nur bei einer fremden Tasmota-Steckdose. Mit eigenem Relais
  // gibt es nichts zu schützen, und eine Laien-Person soll keinen Schalter suchen müssen.
  if (cfg["dry_run"].isNull()) cfg["dry_run"] = (bool)USE_TASMOTA;
  if (cfg["tare_g"].isNull()) cfg["tare_g"] = 0.0;
  // Noch keine Messpunkte: gleich als neue Zeitbasis markieren
  if (cfg["cal_v"].isNull()) {
    bool any = false;
    for (JsonObject g : db["grinds"].as<JsonArray>()) if (g["measurements"].size()) any = true;
    if (!any) cfg["cal_v"] = CAL_VERSION;
  }
  if (!db["grinds"].is<JsonArray>()) db["grinds"].to<JsonArray>();
  if (!db["profiles"].is<JsonArray>()) db["profiles"].to<JsonArray>();
  if (!db["presets"].is<JsonArray>()) db["presets"].to<JsonArray>();   // {id, name, icon, profile_id, cups}
  if (!db["runs"].is<JsonArray>()) db["runs"].to<JsonArray>();
  if (!db["last"].is<JsonObject>()) {
    db["last"].to<JsonObject>();
    db["last"]["profile_id"] = nullptr;
    db["last"]["cups"] = 2;
  }
  if (!db["last"]["preset_id"].is<const char*>()) db["last"]["preset_id"] = nullptr;   // null = Manuell
}

// Alte Daten (Tasmota-Zeit, Firmware bis 0.9): Das Relais lief 0,2 s länger als die
// gespeicherte Zeit. Messzeiten einmalig auf die echte Laufzeit umrechnen. Die Gerade bleibt
// dieselbe, nur der Anlauf-Wert verschiebt sich. Neue Backups tragen cal_v und bleiben, wie sie sind.
void migrateTiming() {
  if (USE_TASMOTA || (db["config"]["cal_v"] | 1) >= CAL_VERSION) return;
  int n = 0;
  for (JsonObject g : db["grinds"].as<JsonArray>())
    for (JsonObject m : g["measurements"].as<JsonArray>()) {
      m["t"] = round2((double)m["t"] + TASMOTA_EXTRA_S);
      n++;
    }
  db["config"]["cal_v"] = CAL_VERSION;
  LOGF("Kalibrierung umgerechnet: %d Messzeiten +%.1f s (ohne Tasmota-Verzögerung)\n", n, TASMOTA_EXTRA_S);
}

void trimData() {
  JsonArray runs = db["runs"];
  while (runs.size() > MAX_RUNS) runs.remove(0);
  for (JsonObject r : runs) r.remove("cmd");            // spart Platz, nur Info
  for (JsonObject g : db["grinds"].as<JsonArray>()) {
    JsonArray ms = g["measurements"];
    while (ms.size() > MAX_MEAS) ms.remove(0);
  }
}

bool loadDb() {
  // Strom weg zwischen Löschen und Umbenennen in saveDb(): dann liegt nur die Zwischendatei da
  if (!LittleFS.exists(DATA_PATH) && LittleFS.exists("/data.tmp")) {
    LittleFS.rename("/data.tmp", DATA_PATH);
    LOGF("Daten aus Zwischendatei wiederhergestellt\n");
  }
  File f = LittleFS.open(DATA_PATH, "r");
  if (!f) { db.clear(); ensureDefaults(); return false; }
  DeserializationError e = deserializeJson(db, f);
  f.close();
  if (e) { LOGF("data.json defekt (%s), starte leer\n", e.c_str()); db.clear(); }
  ensureDefaults();
  if ((db["config"]["cal_v"] | 1) < CAL_VERSION && !USE_TASMOTA) { migrateTiming(); saveDb(); }
  return true;
}

void saveDb() {
  File f = LittleFS.open("/data.tmp", "w");
  if (!f) { LOGF("Speichern fehlgeschlagen\n"); return; }
  size_t n = serializeJson(db, f);
  f.close();
  if (n == 0 || n != measureJson(db)) {          // Flash voll o. Ä.: alte Datei behalten
    LOGF("Speichern unvollständig (%u Bytes), alte Daten bleiben\n", (unsigned)n);
    LittleFS.remove("/data.tmp");
    return;
  }
  LOGD("Daten gespeichert (%u Bytes)\n", (unsigned)n);
  LittleFS.remove(DATA_PATH);
  LittleFS.rename("/data.tmp", DATA_PATH);
}

// ---------------------------------------------------------------- Kalibrierung
struct Fit { int n = 0; bool ok = false, rough = false; double a = 0, b = 0, rmse = 0; };

// Gerade gramm = a + b*t per kleinste Quadrate
Fit computeFit(JsonArray ms, JsonArray resid = JsonArray()) {
  Fit f;
  f.n = ms.size();
  if (f.n == 0) return f;
  double st = 0, sg = 0, tMin = 1e9, tMax = -1e9;
  for (JsonObject m : ms) {
    double t = m["t"], g = m["grams"];
    st += t; sg += g; tMin = min(tMin, t); tMax = max(tMax, t);
  }
  if (tMax - tMin < 1e-9) {           // nur eine Dauer: Gerade durch 0
    f.a = 0; f.b = sg / st; f.rough = true;
  } else {
    double mt = st / f.n, mg = sg / f.n, sxx = 0, sxy = 0;
    for (JsonObject m : ms) {
      double t = m["t"], g = m["grams"];
      sxx += (t - mt) * (t - mt); sxy += (t - mt) * (g - mg);
    }
    f.b = sxy / sxx; f.a = mg - f.b * mt; f.rough = f.n < 3;
  }
  f.ok = true;
  double sq = 0;
  for (JsonObject m : ms) {
    double r = round2((double)m["grams"] - (f.a + f.b * (double)m["t"]));
    sq += r * r;
    if (!resid.isNull()) resid.add(r);
  }
  f.rmse = round2(sqrt(sq / f.n));
  return f;
}

double secondsFor(JsonObject grind, double grams) {   // < 0 = nicht kalibriert
  Fit f = computeFit(grind["measurements"]);
  if (!f.ok || f.b <= 0) return -1;
  return round1((grams - f.a) / f.b);
}

void addMeasurement(JsonObject grind, double t, double grams, const char* runId,
                    const char* source, JsonVariant scaleG, JsonVariant tareG) {
  JsonArray ms = grind["measurements"];
  JsonObject m;
  if (runId) for (JsonObject old : ms) if (old["run_id"] == runId) { m = old; break; }
  String date = m.isNull() ? nowIso() : String((const char*)m["date"]);
  String id = runId ? String(runId) : String();
  if (m.isNull()) m = ms.add<JsonObject>();
  m.clear();
  m["t"] = t; m["grams"] = grams; m["date"] = date; m["source"] = source;
  if (id.length()) m["run_id"] = id;
  if (!scaleG.isNull()) { m["scale_g"] = scaleG.as<double>(); m["tare_g"] = tareG.as<double>(); }
}

// Gewogener Alltags-Mahlvorgang wird Messpunkt (echter Füllstand des Trichters)
void brewToCalibration(JsonObject run, JsonVariant scaleG, JsonVariant tareG) {
  if (run["kind"] != "brew" || run["dry_run"] == true || run["aborted"] == true) return;
  if (run["actual_g"].isNull()) return;
  JsonObject g = findById(db["grinds"], run["grind_id"]);
  if (g.isNull()) return;
  addMeasurement(g, run["seconds"], run["actual_g"], run["id"], "brew", scaleG, tareG);
}

// ---------------------------------------------------------------- Tasmota (nur USE_TASMOTA)
String tasmota(const String& cmd, JsonDocument& resp, int timeoutMs = 4000, int retries = 0) {
#if !USE_TASMOTA
  return "Tasmota-Modus ist nicht eingebaut";
#else
  if (!strlen(db["config"]["plug_ip"] | "")) return "Keine Steckdosen-Adresse eingetragen (⚙).";
  String url = "http://" + String((const char*)db["config"]["plug_ip"]) + "/cm?cmnd=" + urlEncode(cmd);
  String last;
  for (int i = 0; i <= retries; i++) {
    WiFiClient client;
    HTTPClient http;
    http.setTimeout(timeoutMs);
    if (http.begin(client, url)) {
      int code = http.GET();
      if (code == 200) {
        deserializeJson(resp, http.getString());
        http.end();
        return "";
      }
      last = code < 0 ? http.errorToString(code) : String("HTTP ") + code;
      http.end();
    } else {
      last = "ungültige URL";
    }
    delay(300);
  }
  return "Steckdose " + String((const char*)db["config"]["plug_ip"]) + " antwortet nicht (" + last + ")";
#endif
}

int pulseValue(double secs) {   // 1..111 = 0,1-s-Schritte, ab 112 = (Wert-100) Sekunden
  int s = (int)ceil(secs);
  return s <= 11 ? s * 10 : s + 100;
}

// Zustand des Relais: "ON"/"OFF", bei Fehler "" und err gesetzt
String plugPower(String& err, int* rssi = nullptr) {
  err = "";
  if (!USE_TASMOTA) {
    if (rssi) *rssi = constrain(2 * (WiFi.RSSI() + 100), 0, 100);   // wie Tasmota in %
    return relayIsOn ? "ON" : "OFF";
  }
  JsonDocument r;
  err = tasmota("Status 11", r, 4000, 2);
  if (err.length()) return "";
  JsonObject sts = r["StatusSTS"];
  if (rssi) *rssi = sts["Wifi"]["RSSI"] | -1;
  const char* p = sts["POWER"] | (const char*)sts["POWER1"];
  return p ? String(p) : String("?");
}

// ---------------------------------------------------------------- Antworten
// Schreibt JSON in Stücken direkt an den Client (spart RAM auf dem ESP8266)
class ChunkPrint : public Print {
 public:
  size_t write(uint8_t c) override {
    buf_[n_++] = c;
    if (n_ == sizeof(buf_)) flush();
    return 1;
  }
  void flush() override {
    if (n_) { server.sendContent(buf_, n_); n_ = 0; }
  }
 private:
  char buf_[512];
  size_t n_ = 0;
};

void beginChunked(int code) {
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(code, "application/json; charset=utf-8", "");
}

void sendJson(int code, JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json; charset=utf-8", out);
}

void sendError(int code, const String& msg) {
  JsonDocument d;
  d["error"] = msg;
  sendJson(code, d);
}

void sendState() {
  beginChunked(200);
  ChunkPrint p;
  {
    JsonDocument cfg;
    cfg.set(db["config"]);
    cfg["dry_run"] = isDry();
    p.print("{\"config\":");
    serializeJson(cfg, p);
  }
  {
    JsonDocument dev;
    dev["name"] = DEVICE_NAME;
    dev["fw"] = FW_VERSION;
    dev["local"] = !USE_TASMOTA;
    dev["plug"] = (bool)HW_GOSUND;
    dev["rssi"] = WiFi.RSSI();
    dev["heap"] = ESP.getFreeHeap();
    dev["ip"] = WiFi.localIP().toString();
    dev["ssid"] = wifiSsid;
    dev["portal"] = portalOn;
    dev["update"] = true;
    dev["manual"] = (bool)manualOn;
    dev["wifi_state"] = connState == CS_CONNECTING ? "connecting" : connState == CS_FAIL ? "fail" : "idle";
    dev["wifi_try"] = pendSsid;
    p.print(",\"device\":");
    serializeJson(dev, p);
  }
  p.print(",\"grinds\":[");
  bool first = true;
  for (JsonObject g : db["grinds"].as<JsonArray>()) {
    JsonDocument o;
    o.set(g);
    JsonObject fo = o["fit"].to<JsonObject>();
    Fit f = computeFit(g["measurements"], fo["resid"].to<JsonArray>());
    fo["n"] = f.n;
    if (f.ok) { fo["a"] = f.a; fo["b"] = f.b; fo["rmse"] = f.rmse; fo["rough"] = f.rough; }
    else      { fo["a"] = nullptr; fo["b"] = nullptr; fo["rmse"] = nullptr; }
    if (!first) p.print(',');
    first = false;
    serializeJson(o, p);
  }
  p.print("],\"profiles\":");
  serializeJson(db["profiles"], p);
  p.print(",\"presets\":");
  serializeJson(db["presets"], p);
  p.print(",\"last\":");
  serializeJson(db["last"], p);
  p.printf(",\"sel_seq\":%u", (unsigned)selSeq);
  p.print(",\"runs\":[");
  JsonArray runs = db["runs"];
  for (int i = (int)runs.size() - 1, k = 0; i >= 0 && k < 40; i--, k++) {
    if (k) p.print(',');
    serializeJson(runs[i], p);
  }
  p.print("],\"active\":");
  double t = nowS();
  if (active.has && active.endS > t - 1) {
    JsonDocument a;
    a.set(active.run);
    a["remaining"] = max(0.0, active.endS - t);
    serializeJson(a, p);
  } else {
    p.print("null");
  }
  p.printf(",\"lock_remaining\":%.2f}", max(0.0, lockUntil - t));
  p.flush();
  server.sendContent("");
}

bool readBody(JsonDocument& body) {
  if (deserializeJson(body, server.arg("plain"))) { sendError(400, "Ungültiges JSON"); return false; }
  return true;
}

// ---------------------------------------------------------------- Aktionen
void handleRun() {
  JsonDocument body;
  if (!readBody(body)) return;
  JsonObject cfg = db["config"];
  double t = nowS();
  if (manualOn)
    return sendError(409, "Die Steckdose ist von Hand eingeschaltet. Erst ausschalten, dann mit der App mahlen.");
  if ((active.has && active.endS > t) || relayIsOn) return sendError(400, "Es läuft schon ein Mahlvorgang.");
  if (lockUntil > t)
    return sendError(400, "Kurz warten (" + String((int)ceil(lockUntil - t)) +
                          " s), der abgebrochene Lauf ist noch nicht abgelaufen.");

  // Preset: Profil und Tassen daraus nehmen
  JsonObject preset;
  if (body["preset_id"].is<const char*>()) {
    preset = findById(db["presets"], body["preset_id"]);
    if (preset.isNull()) return sendError(400, "Preset nicht gefunden.");
    JsonObject pr = findById(db["profiles"], preset["profile_id"]);
    if (pr.isNull()) return sendError(400, "Das Profil dieses Presets gibt es nicht mehr.");
    body["kind"] = "brew"; body["profile_id"] = pr["id"]; body["grind_id"] = pr["grind_id"];
    body["cups"] = preset["cups"]; body.remove("grams");
  }
  JsonObject grind = findById(db["grinds"], body["grind_id"]);
  if (grind.isNull()) return sendError(400, "Mahlgrad fehlt.");
  String kind = body["kind"] | "";

  JsonDocument run;
  run["id"] = newId(); run["date"] = nowIso(); run["kind"] = kind;
  run["grind_id"] = grind["id"]; run["grind"] = grind["name"]; run["dry_run"] = isDry();

  double secs;
  if (kind == "cal") {
    secs = round1(body["seconds"] | 0.0);
  } else if (kind == "brew") {
    JsonObject profile = findById(db["profiles"], body["profile_id"]);
    double grams;
    if ((body["grams"] | 0.0) > 0) {
      grams = body["grams"];
      if (!profile.isNull()) run["profile"] = profile["name"]; else run["profile"] = nullptr;
    } else {
      if (profile.isNull()) return sendError(400, "Profil fehlt.");
      int cups = body["cups"] | 0;
      if (cups < 1 || cups > MAX_CUPS) return sendError(400, "Tassen 1–8.");
      grams = cups * (double)profile["grams_per_cup"];
      run["profile"] = profile["name"]; run["cups"] = cups;
      if (!preset.isNull()) {
        run["preset"] = preset["name"]; run["icon"] = preset["icon"];
        db["last"]["preset_id"] = preset["id"];
      } else {
        db["last"]["preset_id"] = nullptr;
        db["last"]["profile_id"] = profile["id"]; db["last"]["cups"] = cups;
      }
      selSeq++;
    }
    secs = secondsFor(grind, grams);
    if (secs < 0) return sendError(400, "Dieser Mahlgrad ist noch nicht kalibriert.");
    run["target_g"] = round1(grams);
  } else {
    return sendError(400, "kind muss cal oder brew sein.");
  }

  if (secs < 0.2 || secs > MAX_RUN_S)
    return sendError(400, "Laufzeit " + String(secs, 1) + " s außerhalb 0,2–120 s.");
  run["seconds"] = secs;
  bool dry = isDry();

  if (USE_TASMOTA) {
    int tenths = max(2, (int)lround(secs * 10));
    String cmd = "Backlog PulseTime1 " + String(pulseValue(secs + SAFETY_S)) + ";Power1 ON;Delay " +
                 String(tenths) + ";Power1 OFF;PulseTime1 0";
    if (!dry) {
      String err;
      String p = plugPower(err);
      if (err.length()) return sendError(400, err);
      if (p != "OFF")   // auch bei unbekanntem Zustand nichts senden
        return sendError(400, "Die Steckdose ist nicht AUS (Zustand: " + p +
                              "). Hängt noch der Repeater dran? Nichts gesendet.");
      JsonDocument r;
      err = tasmota(cmd, r, 6000, 0);   // nie doppelt senden
      if (err.length()) {
        lockUntil = nowS() + secs + SAFETY_S + 1;
        return sendError(400, "Unklar, ob gestartet: " + err + ". Bitte Mühle beobachten.");
      }
    }
  } else if (!dry) {
    relayOnFor(secs);
  }
  LOGF("Start %s: %.1f g in %.1f s, Mahlgrad %s\n", kind == "cal" ? "Messlauf" : "Mahlen",
       (double)(run["target_g"] | 0.0), secs, (const char*)(grind["name"] | "?"));

  active.startS = nowS();
  active.endS = active.startS + secs;
  active.run = run;
  active.has = true;

  db["runs"].add(run);
  trimData();
  saveDb();

  JsonDocument out;
  JsonObject o = out["run"].to<JsonObject>();
  o.set(run.as<JsonObject>());
  o["start_ts"] = active.startS;
  o["end_ts"] = active.endS;
  sendJson(200, out);
}

// Abbrechen: Relais sofort aus. Gibt eine kurze Meldung zurück.
String stopRun() {
  String msg = "gestoppt";
  LOGF("STOPP nach %.1f s\n", active.has ? nowS() - active.startS : 0.0);
  bool dry = isDry();
  if (!USE_TASMOTA) {
    relayTicker.detach();
    relayOff();
  } else if (!dry) {
    JsonDocument r;
    String err = tasmota("Power1 OFF", r, 4000, 2);
    if (err.length()) return err;
    if (tasmota("Backlog", r, 4000, 1).length() == 0) {
      msg += " (Backlog: " + String((const char*)(r["Backlog"] | "?")) + ")";
      tasmota("PulseTime1 0", r, 4000, 1);
    } else {
      if (active.has) lockUntil = active.endS + 1;   // sein "Power1 OFF" kommt noch
      msg += " (Warteschlange nicht geleert, kurze Sperre)";
    }
  }
  if (active.has && active.endS > nowS()) {
    active.run["aborted"] = true;
    JsonObject r = findById(db["runs"], active.run["id"]);
    if (!r.isNull()) r["aborted"] = true;
    saveDb();
    active.endS = nowS();
  }
  return msg;
}

// Auswahl von App oder Fernbedienung: {"preset_id":"…"|null, "profile_id":"…","cups":2}.
// preset_id null = Manuell (Profil + Tassen). Fehlende Felder bleiben wie sie sind.
void handleSelect() {
  JsonDocument body;
  if (!readBody(body)) return;
  if (body["preset_id"].is<const char*>()) {        // Preset gewählt
    if (findById(db["presets"], body["preset_id"]).isNull()) return sendError(404, "Preset nicht gefunden.");
    db["last"]["preset_id"] = body["preset_id"];
  } else if (body.containsKey("preset_id")) {       // null = Manuell
    db["last"]["preset_id"] = nullptr;
  }
  if (body["profile_id"].is<const char*>()) {
    const char* id = body["profile_id"];
    bool found = false;
    for (JsonObject pr : db["profiles"].as<JsonArray>()) if (pr["id"] == id) found = true;
    if (!found) return sendError(404, "Profil nicht gefunden.");
    db["last"]["profile_id"] = id;
  }
  if (!body["cups"].isNull()) {
    int cups = body["cups"] | 0;
    if (cups < 1 || cups > MAX_CUPS) return sendError(400, "Tassen 1–8.");
    db["last"]["cups"] = cups;
  }
  selSeq++;
  JsonDocument out;
  out["sel_seq"] = selSeq;
  out["last"] = db["last"];
  sendJson(200, out);
}

// Nur die Auswahl, klein und schnell: die App fragt das alle 0,5 s ab, solange die Mahlen-Seite offen ist
void handleSel() {
  JsonDocument out;
  out["sel_seq"] = selSeq;
  out["last"] = db["last"];
  sendJson(200, out);
}

void handleStop() {
  String msg = stopRun();
  if (!msg.startsWith("gestoppt")) return sendError(400, msg);
  JsonDocument out;
  out["msg"] = msg;
  sendJson(200, out);
}

void handlePlug() {
  String err;
  int rssi = -1;
  String p = plugPower(err, &rssi);
  if (err.length()) return sendError(500, err);
  JsonDocument out;
  out["power"] = p;
  out["rssi"] = rssi;
  sendJson(200, out);
}

void handlePlugSetup() {
  JsonDocument out;
  if (!USE_TASMOTA) {
    out["result"]["info"] = "Relais wird direkt geschaltet, nach dem Einschalten ist es immer aus.";
    return sendJson(200, out);
  }
  if (isDry()) return sendError(400, "Im Trockenmodus wird nichts an der Steckdose geändert.");
  JsonDocument r1, r2;
  String err = tasmota("PowerOnState 0", r1, 4000, 1);
  if (!err.length()) err = tasmota("PulseTime1 0", r2, 4000, 1);
  if (err.length()) return sendError(400, err);
  JsonObject res = out["result"].to<JsonObject>();
  for (JsonPair kv : r1.as<JsonObject>()) res[kv.key()] = kv.value();
  for (JsonPair kv : r2.as<JsonObject>()) res[kv.key()] = kv.value();
  sendJson(200, out);
}

// Alle Änderungen am Datenstand; antworten mit dem neuen Zustand
void handleEdit(const String& path) {
  JsonDocument body;
  if (!readBody(body)) return;
  if (path == "/api/config") {
    if (!body["dry_run"].isNull()) db["config"]["dry_run"] = body["dry_run"].as<bool>();
    String ip = body["plug_ip"] | "";
    ip.trim();
    if (ip.length()) db["config"]["plug_ip"] = ip;
    if (!body["tare_g"].isNull()) db["config"]["tare_g"] = max(0.0, body["tare_g"].as<double>());
  } else if (path == "/api/grind") {
    JsonArray grinds = db["grinds"];
    const char* id = body["id"];
    if (body["delete"] == true) {
      for (JsonObject p : db["profiles"].as<JsonArray>())
        if (p["grind_id"] == id) return sendError(400, "Mahlgrad wird noch von einem Profil benutzt.");
      for (size_t i = 0; i < grinds.size(); i++) if (grinds[i]["id"] == id) { grinds.remove(i); break; }
    } else {
      String name = body["name"] | "";
      name.trim();
      if (!name.length()) return sendError(400, "Name fehlt.");
      JsonObject g = findById(grinds, id);
      if (g.isNull()) {
        g = grinds.add<JsonObject>();
        g["id"] = newId();
        g["measurements"].to<JsonArray>();
      }
      g["name"] = name;
    }
  } else if (path == "/api/measurement") {
    JsonObject g = findById(db["grinds"], body["grind_id"]);
    if (g.isNull()) return sendError(400, "Mahlgrad fehlt.");
    if (!body["delete"].isNull()) {
      g["measurements"].as<JsonArray>().remove(body["delete"].as<int>());
    } else {
      const char* runId = body["run_id"];
      addMeasurement(g, body["t"], body["grams"], runId, "cal", body["scale_g"], body["tare_g"]);
      JsonObject r = findById(db["runs"], runId);
      if (!r.isNull()) r["actual_g"] = body["grams"].as<double>();
    }
  } else if (path == "/api/profile") {
    JsonArray profiles = db["profiles"];
    const char* id = body["id"];
    if (body["delete"] == true) {
      for (JsonObject ps : db["presets"].as<JsonArray>())
        if (ps["profile_id"] == id) return sendError(400, "Profil wird noch von einem Preset benutzt.");
      for (size_t i = 0; i < profiles.size(); i++) if (profiles[i]["id"] == id) { profiles.remove(i); break; }
    } else {
      JsonObject p = findById(profiles, id);
      if (p.isNull()) { p = profiles.add<JsonObject>(); p["id"] = newId(); }
      String name = body["name"] | "";
      name.trim();
      p["name"] = name;
      p["grind_id"] = body["grind_id"];
      p["grams_per_cup"] = body["grams_per_cup"].as<double>();
    }
  } else if (path == "/api/preset") {               // anlegen, ändern, löschen, verschieben
    JsonArray presets = db["presets"];
    const char* id = body["id"];
    int idx = -1;
    for (size_t i = 0; i < presets.size(); i++) if (presets[i]["id"] == id) idx = i;
    if (body["delete"] == true) {
      if (idx >= 0) presets.remove(idx);
      if (db["last"]["preset_id"] == id) db["last"]["preset_id"] = nullptr;
    } else if (!body["move"].isNull()) {              // -1 = nach oben, 1 = nach unten
      int to = idx + (body["move"].as<int>() < 0 ? -1 : 1);
      if (idx < 0 || to < 0 || to >= (int)presets.size()) return sendError(400, "Geht nicht weiter.");
      JsonDocument a, b;
      a.set(presets[idx]); b.set(presets[to]);
      presets[idx].set(b); presets[to].set(a);
    } else {
      String name = body["name"] | "";
      name.trim();
      if (!name.length()) return sendError(400, "Name fehlt.");
      if (findById(db["profiles"], body["profile_id"]).isNull()) return sendError(400, "Profil fehlt.");
      int cups = body["cups"] | 0;
      if (cups < 1 || cups > MAX_CUPS) return sendError(400, "Tassen 1–8.");
      JsonObject ps = idx >= 0 ? presets[idx].as<JsonObject>() : presets.add<JsonObject>();
      if (idx < 0) ps["id"] = newId();
      ps["name"] = name;
      ps["icon"] = (const char*)(body["icon"] | "tasse");
      ps["profile_id"] = body["profile_id"];
      ps["cups"] = cups;
    }
    selSeq++;
  } else if (path == "/api/weigh") {
    JsonObject r = findById(db["runs"], body["run_id"]);
    if (!r.isNull()) {
      r["actual_g"] = body["grams"].as<double>();
      brewToCalibration(r, body["scale_g"], body["tare_g"]);
    }
  } else {
    return sendError(404, "unbekannt: " + path);
  }
  trimData();
  saveDb();
  sendState();
}

// Datenstand übernehmen (Backup aus der App, /api/export)
void handleImport() {
  JsonDocument incoming;
  DeserializationError e = deserializeJson(incoming, server.arg("plain"));
  if (e) return sendError(400, String("Ungültiges JSON: ") + e.c_str());
  if (!incoming["grinds"].is<JsonArray>()) return sendError(400, "Kein Datenstand (grinds fehlt).");
  db = std::move(incoming);
  ensureDefaults();
  LOGF("Backup eingespielt: %u Mahlgrade, %u Profile\n", (unsigned)db["grinds"].size(), (unsigned)db["profiles"].size());
  db["config"]["dry_run"] = (bool)USE_TASMOTA;   // Tasmota: nach dem Import nie sofort echt schalten
  migrateTiming();                                // Backup aus der Tasmota-Zeit oder von älterer Firmware
  trimData();
  saveDb();
  active.has = false;
  sendState();
}

// Werkseinstellungen: WLAN und alle Daten löschen, neu starten → Einrichtungs-Hotspot
void handleFactoryReset() {
  LOGF("Werksreset\n");
  JsonDocument out;
  out["msg"] = String("Alles gelöscht. Das Gerät startet neu und öffnet den Hotspot ") + SETUP_AP + ".";
  sendJson(200, out);
  delay(800);
  relayTicker.detach();
  relayOff();
  LittleFS.remove(DATA_PATH);
  LittleFS.remove(WIFI_PATH);
#if IS_ESP8266
  WiFi.disconnect(true);
  ESP.eraseConfig();                  // auch WLAN-Daten im SDK-Bereich (z. B. von Tasmota)
#else
  WiFi.disconnect(true, true);
#endif
  delay(200);
  ESP.restart();
}

void handleExport() {
  File f = LittleFS.open(DATA_PATH, "r");
  if (!f) return sendError(404, "Noch keine Daten.");
  server.sendHeader("Content-Disposition", "attachment; filename=kaffeemuehle-backup.json");
  server.streamFile(f, "application/json");
  f.close();
}

// WLAN wechseln aus der App (ohne Hotspot). Klappt das neue nicht, geht es zurück ins alte.
void handleWifiChange() {
  JsonDocument body;
  if (!readBody(body)) return;
  String ssid = body["ssid"] | "";
  if (!ssid.length()) return sendError(400, "WLAN-Name fehlt.");
  if (relayIsOn) return sendError(400, "Bitte warten, bis die Mühle fertig ist.");
  pendSsid = ssid;
  pendPass = body["pass"] | "";
  switchAt = millis() + 500;
  LOGF("App: WLAN wechseln zu \"%s\"\n", ssid.c_str());
  JsonDocument out;
  out["msg"] = "wechsle";
  sendJson(200, out);
}

void handleWifiSetup() {
  LOGF("App: Hotspot öffnen\n");
  startPortal(PORTAL_MS);
  JsonDocument out;
  out["msg"] = String("Hotspot \"") + SETUP_AP + "\" ist für 10 Minuten offen.";
  sendJson(200, out);
}

// ---------------------------------------------------------------- WLAN
bool loadWifi() {
  File f = LittleFS.open(WIFI_PATH, "r");
  if (!f) return false;
  JsonDocument d;
  bool ok = !deserializeJson(d, f);
  f.close();
  wifiSsid = d["ssid"] | "";
  wifiPass = d["pass"] | "";
  return ok && wifiSsid.length();
}

void saveWifi() {
  JsonDocument d;
  d["ssid"] = wifiSsid;
  d["pass"] = wifiPass;
  File f = LittleFS.open(WIFI_PATH, "w");
  if (f) { serializeJson(d, f); f.close(); }
}

// mDNS nur ohne Hotspot: Auf dem ESP8266 schickt mDNS sonst IGMP-Pakete über die
// Hotspot-Schnittstelle, auch nachdem sie abgebaut ist → Absturz (Exception 28 in cnx_node_search).
void stopMdns() {
  if (!mdnsOn) return;
  MDNS.end();
  mdnsOn = false;
}

void startMdns() {
  static uint32_t lastTry = 0;
  if (mdnsOn || portalOn || WiFi.status() != WL_CONNECTED) return;
  if (lastTry && millis() - lastTry < 10000) return;   // nicht in jeder Schleife neu versuchen
  lastTry = millis();
  mdnsOn = MDNS.begin(HOSTNAME);
  if (mdnsOn) MDNS.addService("http", "tcp", 80);
}

// Hotspot öffnen. ms = 0: offen, bis ein WLAN eingerichtet ist.
void startPortal(uint32_t ms) {
  portalUntil = ms ? millis() + ms : 0;
  if (portalOn) return;
  stopMdns();
  portalOn = true;
  WiFi.mode(WIFI_AP_STA);                     // STA wird für die Netzwerksuche gebraucht
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(SETUP_AP);
  dns.start(53, "*", IPAddress(192, 168, 4, 1));
  WiFi.scanNetworks(true);                    // im Hintergrund, Ergebnis für /setup/scan
  LOGF("Einrichtungs-Hotspot \"%s\" offen (http://192.168.4.1)\n", SETUP_AP);
}

void stopPortal() {
  if (!portalOn) return;
  portalOn = false;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  setLed(LED_SETUP_PIN, false);
  LOGF("Einrichtungs-Hotspot geschlossen\n");
}

// Schutz vor fremden Webseiten: Ein Browser im WLAN darf sonst von jeder Seite aus
// Formulare an das Gerät schicken (Mühle starten, Firmware hochladen). Browser senden bei
// solchen Anfragen den Origin der fremden Seite mit.
bool foreignOrigin() {
  LOGD("POST %s\n", server.uri().c_str());
  String o = server.header("Origin");
  if (!o.length() || o == "http://" + server.hostHeader()) return false;
  LOGF("Abgelehnt: %s von fremder Webseite %s\n", server.uri().c_str(), o.c_str());
  server.send(403, "application/json", "{\"error\":\"Anfrage von fremder Webseite abgelehnt\"}");
  return true;
}

// Kam die Anfrage über den Hotspot?
bool viaPortal() { return portalOn && server.client().localIP() == IPAddress(192, 168, 4, 1); }

void redirectToSetup() {
  server.sendHeader("Location", "http://192.168.4.1/setup");
  server.send(302, "text/plain", "");
}

void handleSetupPage() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html; charset=utf-8", SETUP_HTML);
}

void handleSetupScan() {
  if (server.hasArg("neu")) { WiFi.scanDelete(); WiFi.scanNetworks(false); }
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { delay(2500); n = WiFi.scanComplete(); }
  if (n < 0) n = WiFi.scanNetworks(false);
  // stärkstes Signal zuerst, doppelte Namen nur einmal
  JsonDocument out;
  JsonArray arr = out.to<JsonArray>();
  bool used[64] = {false};
  for (int k = 0; k < n && k < 64; k++) {
    int best = -1;
    for (int i = 0; i < n && i < 64; i++)
      if (!used[i] && WiFi.SSID(i).length() && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best))) best = i;
    if (best < 0) break;
    used[best] = true;
    String name = WiFi.SSID(best);
    bool dup = false;
    for (JsonObject o : arr) if (o["ssid"] == name) dup = true;
    if (dup) continue;
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = name;
    int r = WiFi.RSSI(best);
    o["bars"] = r > -55 ? 4 : r > -65 ? 3 : r > -75 ? 2 : 1;
#if IS_ESP8266
    o["open"] = WiFi.encryptionType(best) == ENC_TYPE_NONE;
#else
    o["open"] = WiFi.encryptionType(best) == WIFI_AUTH_OPEN;
#endif
  }
  sendJson(200, out);
}

void handleSetupSave() {
  JsonDocument body;
  if (!readBody(body)) return;
  pendSsid = body["ssid"] | "";
  pendPass = body["pass"] | "";
  if (!pendSsid.length()) return sendError(400, "WLAN-Name fehlt.");
  connState = CS_CONNECTING;
  connStart = millis();
  if (portalOn) WiFi.mode(WIFI_AP_STA);
  stopMdns();
  WiFi.begin(pendSsid.c_str(), pendPass.c_str());
  LOGF("Einrichtung: verbinde mit \"%s\"\n", pendSsid.c_str());
  JsonDocument out;
  out["state"] = "connecting";
  sendJson(200, out);
}

void handleSetupStatus() {
  JsonDocument out;
  bool connected = WiFi.status() == WL_CONNECTED;
  const char* st = connState == CS_CONNECTING ? "connecting" : connState == CS_FAIL ? "fail"
                 : connected ? "ok" : "idle";
  out["state"] = st;
  out["ssid"] = connState == CS_IDLE && connected ? wifiSsid : pendSsid;
  if (connected) out["ip"] = WiFi.localIP().toString();
  sendJson(200, out);
}

// Verbindungsversuch aus der Einrichtung auswerten (in loop)
void checkConnect() {
  if (connState != CS_CONNECTING) return;
  if (WiFi.status() == WL_CONNECTED) {
    wifiSsid = pendSsid;
    wifiPass = pendPass;
    saveWifi();                                 // erst speichern, wenn es geklappt hat
    connState = CS_OK;
    portalUntil = millis() + PORTAL_AFTER_OK_MS;  // Zeit, die Adresse abzulesen
    startMdns();
    LOGD("WLAN-Daten gespeichert: %s\n", wifiSsid.c_str());
  } else if (millis() - connStart > CONNECT_TIMEOUT_MS) {
    connState = CS_FAIL;
    WiFi.disconnect(false);                     // kein Dauersuchen, das stört den Hotspot
    // Neues WLAN klappte nicht, aber das alte ist bekannt: dorthin zurück
    if (wifiSsid.length() && (pendSsid != wifiSsid || pendPass != wifiPass)) {
      LOGF("WLAN \"%s\" klappt nicht, zurück zu \"%s\"\n", pendSsid.c_str(), wifiSsid.c_str());
      WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    } else {
      LOGF("WLAN \"%s\" klappt nicht\n", pendSsid.c_str());
    }
  }
}

// ---------------------------------------------------------------- Firmware-Update
const char UPDATE_HTML[] PROGMEM = R"KMUPD(<!doctype html><html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Firmware-Update</title>
<style>body{margin:0;font:17px/1.45 system-ui,sans-serif;background:#1d1611;color:#f3e9df;padding:18px}
a{color:#e0a458}.back{display:inline-block;margin-bottom:10px;text-decoration:none;font-size:16px}
.card{background:#2a211a;border:1px solid #3d3127;border-radius:14px;padding:16px;margin:14px 0}
input,button{font:inherit;margin:10px 0;width:100%;box-sizing:border-box}
button{padding:13px;border:0;border-radius:10px;background:#e0a458;color:#1d1611;font-weight:700}
button:disabled{opacity:.4}.mute{color:#b3a291;font-size:14px}
.bar{height:10px;background:#16110d;border-radius:99px;overflow:hidden;margin:10px 0}
#fill{height:100%;width:0;background:#e0a458}.ok{color:#6fbf73}.bad{color:#e2574c}.hidden{display:none}</style></head>
<body><a class="back" href="/">← Zurück zur Kaffeemühle</a>
<h2 style="margin:4px 0">Firmware-Update</h2><div class="mute">Installiert: Version %FW%</div>
<div class="card"><div>Datei auswählen (.bin oder .bin.gz). Die Mühle bleibt dabei aus.</div>
<input id="f" type="file" accept=".bin,.gz"><button id="go" onclick="up()">Hochladen</button>
<div id="prog" class="hidden"><div class="bar"><div id="fill"></div></div><div id="st" class="mute"></div></div></div>
<script>
const $=i=>document.getElementById(i);
function back(){const t=Date.now(),p=()=>fetch('/api/state',{cache:'no-store'}).then(r=>r.json()).then(s=>{
 $('st').innerHTML='<span class="ok">✓ Fertig. Neue Version '+s.device.fw+' läuft.</span> <a href="/">Zur Kaffeemühle</a>';
 setTimeout(()=>location.href='/',2500)}).catch(()=>{if(Date.now()-t<60000)setTimeout(p,1500);
 else $('st').innerHTML='<span class="bad">Das Gerät meldet sich nicht zurück.</span> Steckdose kurz aus- und einstecken, dann <a href="/">neu laden</a>.'});setTimeout(p,4000)}
function up(){const f=$('f').files[0];if(!f){$('prog').classList.remove('hidden');$('st').innerHTML='<span class="bad">Bitte zuerst eine Datei auswählen.</span>';return}
 const fd=new FormData();fd.append('firmware',f);const x=new XMLHttpRequest();
 $('go').disabled=true;$('prog').classList.remove('hidden');$('st').textContent='Lade hoch …';
 x.upload.onprogress=e=>{if(e.lengthComputable){const p=Math.round(e.loaded*100/e.total);$('fill').style.width=p+'%';$('st').textContent='Lade hoch … '+p+' %'}};
 x.onload=()=>{if(x.status==200){$('fill').style.width='100%';$('st').textContent='Update installiert. Das Gerät startet neu …';back()}
  else{$('st').innerHTML='<span class="bad">'+x.responseText+'</span>';$('go').disabled=false}};
 x.onerror=()=>{$('st').innerHTML='<span class="bad">Verbindung abgebrochen. Bitte nochmal versuchen.</span>';$('go').disabled=false};
 x.open('POST','/update?xhr=1');x.send(fd)}
</script></body></html>)KMUPD";

void handleUpdatePage() {
  String html = FPSTR(UPDATE_HTML);
  html.replace("%FW%", FW_VERSION);
  server.send(200, "text/html; charset=utf-8", html);
}

void handleUpdateUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateError = "";
    LOGF("Firmware-Update: %s\n", up.filename.c_str());
    String o = server.header("Origin");
    if (o.length() && o != "http://" + server.hostHeader()) { updateError = "Anfrage von fremder Webseite abgelehnt"; return; }
    relayTicker.detach();
    relayOff();
#if IS_ESP8266
    Update.runAsync(true);
    uint32_t space = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
    if (!Update.begin(space)) updateError = Update.getErrorString();
#else
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) updateError = Update.errorString();
#endif
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!updateError.length() && Update.write(up.buf, up.currentSize) != up.currentSize)
#if IS_ESP8266
      updateError = Update.getErrorString();
#else
      updateError = Update.errorString();
#endif
  } else if (up.status == UPLOAD_FILE_END) {
    if (!updateError.length() && !Update.end(true))
#if IS_ESP8266
      updateError = Update.getErrorString();
#else
      updateError = Update.errorString();
#endif
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.end();
    updateError = "Upload abgebrochen";
  }
}

// Antwort für ein klassisches Formular (z. B. die Update-Seite älterer Firmware): eine Seite,
// die den POST aus dem Verlauf nimmt (kein "Daten erneut senden" beim Neuladen) und nach dem
// Neustart von selbst zur App zurückgeht.
const char UPDATE_DONE_HTML[] PROGMEM = R"KMDONE(<!doctype html><html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Firmware-Update</title>
<style>body{margin:0;font:17px/1.45 system-ui,sans-serif;background:#1d1611;color:#f3e9df;padding:18px}a{color:#e0a458}
.ok{color:#6fbf73}.bad{color:#e2574c}</style></head><body><a href="/" style="text-decoration:none">← Zurück zur Kaffeemühle</a>
<h2>Firmware-Update</h2><p id="st">%MSG%</p>
<script>history.replaceState(null,'','/update');
if(%OK%){const t=Date.now(),p=()=>fetch('/api/state',{cache:'no-store'}).then(r=>r.json()).then(s=>{
 document.getElementById('st').innerHTML='<span class="ok">✓ Fertig. Neue Version '+s.device.fw+' läuft.</span>';setTimeout(()=>location.replace('/'),2000)})
 .catch(()=>Date.now()-t<60000?setTimeout(p,1500):document.getElementById('st').innerHTML='<span class="bad">Das Gerät meldet sich nicht zurück.</span> Steckdose kurz aus- und einstecken, dann <a href="/">neu laden</a>.');setTimeout(p,4000)}
</script></body></html>)KMDONE";

void handleUpdateDone() {
  bool ok = !updateError.length();
  if (ok) LOGF("Firmware-Update fertig, Neustart\n");
  else LOGF("Firmware-Update fehlgeschlagen: %s\n", updateError.c_str());
  if (server.hasArg("xhr")) {
    if (!ok) return server.send(500, "text/plain; charset=utf-8", "Update fehlgeschlagen: " + updateError);
    server.send(200, "text/plain; charset=utf-8", "Update erfolgreich. Das Gerät startet neu …");
  } else {
    String html = FPSTR(UPDATE_DONE_HTML);
    html.replace("%OK%", ok ? "true" : "false");
    html.replace("%MSG%", ok ? String("Update installiert. Das Gerät startet neu …")
                             : "<span class=\"bad\">Update fehlgeschlagen: " + updateError + "</span> <a href=\"/update\">Nochmal versuchen</a>");
    server.send(ok ? 200 : 500, "text/html; charset=utf-8", html);
  }
  if (!ok) return;
  delay(800);
  ESP.restart();
}

// ---------------------------------------------------------------- Knopf
void handleButton() {
  static uint32_t downSince = 0;
  static bool handled = false;
  bool down = digitalRead(BUTTON_PIN) == LOW;
  uint32_t now = millis();
  if (!down) {
    // kurz gedrückt und losgelassen (nicht beim Mahlen, kein Hotspot): Hand-Modus an/aus
    if (downSince && !handled && now - downSince >= 50 && now - downSince < 1500)
      manualSet(!manualOn, "Knopf");
    downSince = 0;
    handled = false;
    return;
  }
  if (!downSince) { downSince = now; return; }
  uint32_t held = now - downSince;
  bool running = (relayIsOn && !manualOn) || (active.has && active.endS > nowS());
  if (held > 50 && !handled && running) {
    LOGF("Knopf gedrückt während des Mahlens\n");
    stopRun();                                   // Druck während des Mahlens = STOPP
    handled = true;
  } else if (held > SETUP_HOLD_MS && !handled && !running) {
    LOGF("Knopf 5 s gehalten: Einrichtungs-Hotspot\n");
    handled = true;
    startPortal(PORTAL_MS);
  }
}

// ---------------------------------------------------------------- Setup
void connectWifi() {
  WiFi.persistent(false);              // Zugangsdaten nur in /wifi.json
#if IS_ESP8266
  WiFi.hostname(HOSTNAME);
#else
  WiFi.setHostname(HOSTNAME);
#endif
  if (!loadWifi()) {
    LOGF("Noch kein WLAN eingerichtet\n");
    startPortal(0);                    // offen, bis eingerichtet
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  LOGF("Verbinde mit WLAN \"%s\"", wifiSsid.c_str());
  for (int i = 0; i < 60 && WiFi.status() != WL_CONNECTED; i++) { delay(500); SERIALF("."); }
  LOGF("\n");
  if (WiFi.status() != WL_CONNECTED) {
    LOGF("WLAN nicht erreichbar, Hotspot für 3 min, dann neuer Versuch\n");
    WiFi.disconnect(false);
    startPortal(PORTAL_RETRY_MS);      // danach neuer Versuch (loop)
    return;
  }
  startMdns();
}

void printAddress() {
  SERIALF("\n==============================================\n");
  if (WiFi.status() == WL_CONNECTED)
    SERIALF("  Kaffeemühle: http://%s   (oder http://%s.local)\n", WiFi.localIP().toString().c_str(), HOSTNAME);
  if (portalOn) SERIALF("  Einrichtungs-Hotspot: \"%s\" → http://192.168.4.1\n", SETUP_AP);
  SERIALF("  Gerät: %s, Firmware %s\n", DEVICE_NAME, FW_VERSION);
  SERIALF("  Modus: %s, WLAN-Signal %d dBm, freier Speicher %u Bytes\n",
       isDry() ? "TROCKENMODUS" : "ECHT", WiFi.RSSI(), ESP.getFreeHeap());
  SERIALF("==============================================\n");
}

// Warum ist das Gerät neu gestartet? Bei einem Absturz steht hier die Exception.
String resetReason() {
#if IS_ESP8266
  rst_info* ri = ESP.getResetInfoPtr();
  if (ri->reason == REASON_EXCEPTION_RST || ri->reason == REASON_SOFT_WDT_RST || ri->reason == REASON_WDT_RST)
    return ESP.getResetReason() + " – " + ESP.getResetInfo();
  return ESP.getResetReason();
#else
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "Einstecken";
    case ESP_RST_EXT:      return "Reset-Taste";
    case ESP_RST_SW:       return "Neustart per Software";
    case ESP_RST_PANIC:    return "Absturz (Panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "Watchdog";
    case ESP_RST_BROWNOUT: return "Unterspannung";
    default:               return String("Code ") + (int)esp_reset_reason();
  }
#endif
}

// Protokoll des Geräts als Text, älteste Zeile zuerst
void handleLog() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/plain; charset=utf-8", "");
  char head[200];
  snprintf(head, sizeof head, "# %s, Firmware %s, läuft seit %lu min, freier Speicher %u Bytes, WLAN %d dBm\n",
           DEVICE_NAME, FW_VERSION, (unsigned long)(millis() / 60000), (unsigned)ESP.getFreeHeap(), (int)WiFi.RSSI());
  server.sendContent(head);
  if (logWrapped) {
    // ab der ersten vollständigen Zeile nach dem Schreibzeiger
    size_t i = logHead;
    while (i < LOG_SIZE && logBuf[i] != '\n') i++;
    if (i + 1 < LOG_SIZE) server.sendContent(logBuf + i + 1, LOG_SIZE - i - 1);
  }
  if (logHead) server.sendContent(logBuf, logHead);
  server.sendContent("");
}

void setup() {
  digitalWrite(RELAY_PIN, !RELAY_ON_LEVEL);   // Mühle nach dem Start immer aus
  pinMode(RELAY_PIN, OUTPUT);
  if (USE_SERIAL) {
    Serial.begin(115200);
    delay(300);
  }
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  if (LED_RUN_PIN >= 0)   { pinMode(LED_RUN_PIN, OUTPUT);   setLed(LED_RUN_PIN, false); }
  if (LED_SETUP_PIN >= 0) { pinMode(LED_SETUP_PIN, OUTPUT); setLed(LED_SETUP_PIN, false); }
#if !IS_ESP8266
  setCpuFrequencyMhz(80);              // reicht für Webserver und Relais, spart ca. 20 mA
#endif
  LOGF("\nKaffeemühle startet (%s, Firmware %s)\n", DEVICE_NAME, FW_VERSION);
  LOGF("Grund des Neustarts: %s\n", resetReason().c_str());

#if IS_ESP8266
  LittleFS.begin();
#else
  LittleFS.begin(true);                // beim ersten Start formatieren
#endif
  LOGF("%s\n", loadDb() ? "Datenstand geladen." : "Noch kein Datenstand, starte leer.");

  connectWifi();
#if IS_ESP8266
  configTime(TZ_BERLIN, "pool.ntp.org", "time.cloudflare.com");
#else
  configTzTime(TZ_BERLIN, "pool.ntp.org", "time.cloudflare.com");
#endif

  server.on("/", HTTP_GET, [] {
    if (viaPortal()) return redirectToSetup();
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", (PGM_P)INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
  });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/sel", HTTP_GET, handleSel);
  server.on("/api/plug", HTTP_GET, handlePlug);
  server.on("/api/export", HTTP_GET, handleExport);
  server.on("/api/log", HTTP_GET, handleLog);
  server.on("/api/run", HTTP_POST, [] { if (!foreignOrigin()) handleRun(); });
  server.on("/api/stop", HTTP_POST, [] { if (!foreignOrigin()) handleStop(); });
  server.on("/api/select", HTTP_POST, [] { if (!foreignOrigin()) handleSelect(); });
  server.on("/api/manual", HTTP_POST, [] {       // {"on":true} = wie Knopf drücken; ohne Angabe: aus
    if (foreignOrigin()) return;
    JsonDocument body;
    deserializeJson(body, server.arg("plain"));
    bool on = body["on"] | false;
    if (on && !manualOn && ((active.has && active.endS > nowS()) || relayIsOn)) return sendError(400, "Es läuft gerade ein Mahlvorgang.");
    manualSet(on, "App");
    sendState();
  });
  server.on("/api/plug/setup", HTTP_POST, [] { if (!foreignOrigin()) handlePlugSetup(); });
  server.on("/api/import", HTTP_POST, [] { if (!foreignOrigin()) handleImport(); });
  server.on("/api/factory-reset", HTTP_POST, [] { if (!foreignOrigin()) handleFactoryReset(); });
  server.on("/api/wifi/setup", HTTP_POST, [] { if (!foreignOrigin()) handleWifiSetup(); });
  server.on("/api/wifi", HTTP_POST, [] { if (!foreignOrigin()) handleWifiChange(); });
  server.on("/setup", HTTP_GET, handleSetupPage);
  server.on("/setup/scan", HTTP_GET, handleSetupScan);
  server.on("/setup/save", HTTP_POST, [] { if (!foreignOrigin()) handleSetupSave(); });
  server.on("/setup/status", HTTP_GET, handleSetupStatus);
  server.on("/setup/finish", HTTP_POST, [] {
    if (foreignOrigin()) return;
    // Seite hat die Adresse angezeigt: Hotspot gleich schließen, damit das Handy ins Heim-WLAN zurückgeht
    if (WiFi.status() == WL_CONNECTED && portalOn) portalUntil = millis() + 5000;
    server.send(200, "application/json", "{}");
  });
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  for (const char* p : {"/api/config", "/api/grind", "/api/measurement", "/api/profile", "/api/preset", "/api/weigh"}) {
    String path = p;
    server.on(p, HTTP_POST, [path] { if (!foreignOrigin()) handleEdit(path); });
  }
  server.onNotFound([] {
    if (portalOn) return redirectToSetup();      // Captive Portal: Handy zeigt die Einrichtung
    sendError(404, "nicht gefunden");
  });
#if IS_ESP8266
  server.collectHeaders("Origin");
#else
  const char* headers[] = {"Origin"};
  server.collectHeaders(headers, 1);
#endif
  server.begin();
  printAddress();
}

void loop() {
  server.handleClient();
  if (portalOn) dns.processNextRequest();
#if IS_ESP8266
  if (mdnsOn) MDNS.update();
#endif
  handleButton();
  checkConnect();

  // Ereignisse fürs Protokoll
  static bool wasOn = false, wasManual = false, wasConnected = false, timeOk = false;
  if (wasOn && !relayIsOn) {
    if (!wasManual) LOGF("Relais AUS nach %.2f s\n", active.has ? nowS() - active.startS : 0.0);
    WiFi.setSleep(true);             // Leerlauf: Funk schläft zwischen den Beacons des Routers (Modem-Sleep)
  }
  wasOn = relayIsOn;
  wasManual = manualOn;
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != wasConnected) {
    if (connected) LOGF("WLAN verbunden: \"%s\", %s, %d dBm\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    else LOGF("WLAN getrennt (Status %d)\n", (int)WiFi.status());
    wasConnected = connected;
  }
  if (!timeOk && time(nullptr) > 1600000000) { timeOk = true; LOGD("Uhrzeit synchronisiert\n"); }
  static uint32_t lastStat = 0;
  if (millis() - lastStat > 10UL * 60 * 1000) {
    lastStat = millis();
    LOGD("Status: freier Speicher %u Bytes, WLAN %d dBm, Hotspot %s\n", (unsigned)ESP.getFreeHeap(), (int)WiFi.RSSI(), portalOn ? "offen" : "zu");
  }

  // Absicherung: Relais darf nie länger an sein als geplant
  if (!USE_TASMOTA && relayIsOn && !manualOn && nowS() > active.endS + 1.0) relayOff();

  // Hotspot: blaue LED blinkt; nach Ablauf schließen und Heim-WLAN neu versuchen
  if (portalOn) {
    setLed(LED_SETUP_PIN, (millis() / 500) % 2);
    if (portalUntil && (int32_t)(millis() - portalUntil) > 0 && connState != CS_CONNECTING) {
      stopPortal();
      connState = CS_IDLE;
      if (WiFi.status() != WL_CONNECTED && wifiSsid.length()) {
        WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
        connState = CS_CONNECTING;               // gleiche Auswertung wie bei der Einrichtung
        pendSsid = wifiSsid; pendPass = wifiPass;
        connStart = millis();
      }
    }
  }
  // Wechsel aus der App: erst antworten, dann umschalten
  if (switchAt && (int32_t)(millis() - switchAt) > 0) {
    switchAt = 0;
    stopMdns();
    connState = CS_CONNECTING;
    connStart = millis();
    WiFi.begin(pendSsid.c_str(), pendPass.c_str());
  }
  // Nach einem Fehlschlag 20 s Zeit, um ins alte WLAN zurückzufinden; sonst Hotspot für 3 min
  if (connState == CS_FAIL && millis() - connStart > CONNECT_TIMEOUT_MS + 20000) {
    connState = CS_IDLE;
    if (!portalOn && WiFi.status() != WL_CONNECTED) startPortal(PORTAL_RETRY_MS);
  }
  if (connState == CS_OK && !portalOn) connState = CS_IDLE;
  startMdns();

  // Wie Tasmota ("Sleep 50"): im Leerlauf 50 ms Pause je Durchlauf, das senkt die CPU-Last.
  // Beim Mahlen und bei offenem Hotspot nur 10 ms, damit Knopf und STOPP sofort wirken.
  delay(relayIsOn || portalOn ? 10 : 50);
}

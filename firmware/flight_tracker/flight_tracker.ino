/*
  FLIGHTAGOTCHI - desk flight tracker with a mascot  (v0.7.0)
  ESP32 + 2.8" ILI9341 (with XPT2046 touch) + low-trigger buzzer + 2 buttons

  ---------------- WIRING ----------------
    Display VCC -> 3V3   GND -> GND   CS -> D15   RESET -> D4   DC -> D2
            SDI -> D23   SCK -> D18   LED -> 3V3 (always on)
            SDO -> nothing (would clash with the touch chip on D19)
    Touch   T_CLK -> D18   T_DIN -> D23   T_DO -> D19   T_CS -> D22   T_IRQ -> D27
    Buzzer  VCC -> 3V3   I/O -> D21   GND -> GND
    Button A (left)  : one leg -> D16 (RX2), other leg -> GND
    Button B (right) : one leg -> D17 (TX2), other leg -> GND

  ---------------- BUTTONS ----------------
    A tap          : next nearby plane
    A hold 2 s     : standby on/off (screen off, no sound)
    B tap          : sound on/off
    B hold 2 s     : info page (WiFi, address, password, location)
    B hold 8 s     : WiFi setup (to add a new network)
    A + B hold 10 s: factory reset
    Any button wakes it from standby / night-off.

  ---------------- TOUCH ----------------
    First touch    : 3-point touch setup (calibration)
    Tap  sky       : weather card          hold sky  : info page
    Tap  eyes      : poke the mascot       hold eyes : demo flyover (for filming)
    Tap  card      : next nearby plane     hold card : logbook
    Swipe left/right: pages (main, logbook, info). Any touch wakes the screen.
    Serial (115200): type "help" for test commands (screenshot, moods, demo, sky).

  ---------------- AUTOMATIC ----------------
    WiFi     : remembers up to 6 networks, joins the strongest known one, switches
               if one disappears. No known network -> opens "Skywatch-Setup" for
               5 min, then retries known ones, repeat.
    Location : from nearby WiFi (or internet), re-checked every 5 min (moves).
    Time     : from the internet. Quiet hours (no chime) and night dimming.
    Weather  : Open-Meteo every 15 min (sky colours, clouds, rain, smog, sun, moon).
    Settings : web page at http://skywatch.local (or the IP on the info page).
    Updates  : over WiFi - Arduino IDE shows a network port "skywatch",
               or upload a .bin at http://skywatch.local/update.
    Recovery : restarts itself if it hangs, loses data for 15 min, runs low on
               memory, plus a daily fresh start at 4 am. Display self-repair.

  Libraries: Adafruit ILI9341 (+GFX, BusIO), ArduinoJson 7, WiFiManager (tzapu)
  Board: ESP32 Dev Module, Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA)"
*/

#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <time.h>
#include "esp_system.h"

// Private values (home coordinates, API keys) live in config_local.h, which is
// not committed. Copy config_local.example.h to config_local.h to set them.
#if __has_include("config_local.h")
#include "config_local.h"
#endif
#ifndef SEED_LAT
#define SEED_LAT 0.0f          // 0,0 = no seed; location is found automatically
#define SEED_LON 0.0f
#endif
#ifndef GOOGLE_KEY
#define GOOGLE_KEY ""          // optional Google Geolocation key (beacondb is used otherwise)
#endif

#define FW_VERSION "0.7.0"
#define HOSTNAME   "skywatch"

// ---------------- Pins ----------------
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST   4
#define TOUCH_CS  22
#define TOUCH_IRQ 27
#define BUZZER   21
#define BTN_A    16
#define BTN_B    17
#define BOOT_BTN  0

// ---------------- Settings (editable on the web page) ----------------
struct Settings {
  float nearbyKm   = 6.0;    // show planes this close (now or soon)
  float overheadKm = 2.5;    // chime when this close
  int   lookaheadS = 90;     // show planes arriving within this many seconds
  bool  sound      = true;
  int   quietFrom  = 23, quietTo = 7;   // no chime between these hours
  int   dimFrom    = 22, dimTo   = 7;   // "night" hours (for night-off)
  bool  nightOff   = false;              // blank the screen at night
  bool  fixedLoc   = false;              // true = always use the coordinates below
  float fixLat     = SEED_LAT;           // also used as the starting location
  float fixLon     = SEED_LON;
  char  tz[40]     = "IST-5:30";         // POSIX time zone
  int   spiMHz     = 10;                 // display speed; raise only with short, tidy wires
};
Settings cfg;

// ---------------- Fixed limits ----------------
const int   SEARCH_NM = 10;
const uint32_t POLL_MS = 3000;
const int   STALE_S = 60;
const uint32_t MOVE_CHECK_MS = 5UL * 60 * 1000;
const char *GOOGLE_GEO_KEY = GOOGLE_KEY;
const float TERM_KM = 60;

// ---------------- Types ----------------
const int SCAN_MAX = 12;
struct WifiScan {
  int n;
  String bssid[SCAN_MAX];
  int rssi[SCAN_MAX];
};

const int WIFI_MAX = 6;
struct WifiCred {
  char ssid[33];
  char pass[65];
};

struct Plane {
  char hex[8];
  char callsign[10];
  char reg[12];
  char type[6];
  char desc[34];
  int  alt;
  float gs;
  float track;
  int  vrate;
  double lat, lon;
  uint32_t tPos;
  char cat[3];       // ADS-B emitter category, e.g. "A3"
  uint8_t mil;       // 1 = military (from the receiver network's database)
};

struct Wx {
  bool  ok;
  float temp, wind;
  int   code, cloud, windDir, aqi;
  int   sunrise, sunset;     // local minutes since midnight
  uint32_t at;
};

struct Geo {
  float dist, tcpa, dcpa, bearing, elev, age;
};

struct Apt {
  char  code[5];
  char  city[18];
  float lat, lon;
};

const int MAX_APT = 6, MAX_LEG = 5;
struct Route {
  char callsign[10];
  bool known;
  char iataCs[10];
  char airline[34];
  int  nApt;
  Apt  apt[MAX_APT];
  int  nLeg;
  uint8_t legA[MAX_LEG], legB[MAX_LEG];
};

struct RouteView {
  int kind;      // 0 unknown, 1 full, 2 arriving at a, 3 departed from a
  int a, b;
};

enum NetState { NET_CONNECTING, NET_ONLINE, NET_PORTAL, NET_OFFLINE };

const int MAXP = 40;
struct Shared {
  uint32_t seq;
  int      netState;
  char     ssid[33];
  char     ip[16];
  int      rssi;
  uint32_t lastOkMs;
  char     source[12];
  int      n;
  Plane    p[MAXP];
  char     loc[24];
  uint32_t locSeq;
  Wx       wx;
};

struct Btn {
  int pin;
  bool down;
  uint32_t t0;
  bool longFired, vlongFired;
};

// ---------------- Globals ----------------
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
WebServer server(80);
HTTPUpdateServer httpUpdater;

Shared shared, view;
SemaphoreHandle_t lock;

const int CACHE_N = 32;
Route cache[CACHE_N];
int cacheNext = 0;

WifiCred wifiList[WIFI_MAX];
int wifiCount = 0;
char devicePw[12] = "";

float homeLat = 0, homeLon = 0;
char  locSource[24] = "";

volatile bool standby = false;
volatile bool portalRequest = false, portalCancel = false;
volatile bool serverAllowed = true, serverStopped = true;
volatile bool otaActive = false;
volatile uint32_t netHeartbeat = 0;
volatile bool displaySpeedChanged = false;
volatile bool portalSuppressed = false;   // serial "noportal": testing without WiFi

// ================================================================
// Small helpers
// ================================================================
void buzz(int freq, int ms) {          // low-trigger module: LOW = sound
  tone(BUZZER, freq);
  delay(ms);
  noTone(BUZZER);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);
}
void chime() { buzz(1319, 90); delay(30); buzz(1760, 140); }
void click() { buzz(2000, 15); }

float distanceKm(float lat1, float lon1, float lat2, float lon2) {
  const float R = 6371.0;
  float dLat = radians(lat2 - lat1), dLon = radians(lon2 - lon1);
  float a = sin(dLat / 2) * sin(dLat / 2) +
            cos(radians(lat1)) * cos(radians(lat2)) * sin(dLon / 2) * sin(dLon / 2);
  return 2 * R * atan2(sqrt(a), sqrt(1 - a));
}

float bearingDeg(float lat1, float lon1, float lat2, float lon2) {
  float y = sin(radians(lon2 - lon1)) * cos(radians(lat2));
  float x = cos(radians(lat1)) * sin(radians(lat2)) -
            sin(radians(lat1)) * cos(radians(lat2)) * cos(radians(lon2 - lon1));
  float b = degrees(atan2(y, x));
  return b < 0 ? b + 360 : b;
}

const char *compass(float deg) {
  static const char *d[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
  return d[(int)((deg + 22.5) / 45.0) % 8];
}

void trimCopy(char *dst, const char *src, size_t n) {
  if (!src) { dst[0] = 0; return; }
  strncpy(dst, src, n - 1);
  dst[n - 1] = 0;
  for (int i = strlen(dst) - 1; i >= 0 && dst[i] == ' '; i--) dst[i] = 0;
}

bool inHours(int h, int from, int to) {
  if (h < 0 || from == to) return false;
  return from < to ? (h >= from && h < to) : (h >= from || h < to);
}

int localHour() {
  struct tm t;
  if (!getLocalTime(&t, 0)) return -1;
  return t.tm_hour;
}

void setNetState(int s, const char *ssid = nullptr) {
  xSemaphoreTake(lock, portMAX_DELAY);
  shared.netState = s;
  if (ssid) strlcpy(shared.ssid, ssid, sizeof shared.ssid);
  if (s == NET_ONLINE) {
    strlcpy(shared.ip, WiFi.localIP().toString().c_str(), sizeof shared.ip);
    shared.rssi = WiFi.RSSI();
  }
  shared.seq++;
  xSemaphoreGive(lock);
}

// ================================================================
// Settings, WiFi list, device password (stored in flash)
// ================================================================
void loadSettings() {
  Preferences p;
  if (!p.begin("cfg", true)) return;      // nothing saved yet: defaults
  cfg.nearbyKm    = p.getFloat("near", cfg.nearbyKm);
  cfg.overheadKm  = p.getFloat("over", cfg.overheadKm);
  cfg.lookaheadS  = p.getInt("look", cfg.lookaheadS);
  cfg.sound       = p.getBool("snd", cfg.sound);
  cfg.quietFrom   = p.getInt("qf", cfg.quietFrom);
  cfg.quietTo     = p.getInt("qt", cfg.quietTo);
  cfg.dimFrom     = p.getInt("df", cfg.dimFrom);
  cfg.dimTo       = p.getInt("dt", cfg.dimTo);
  cfg.nightOff    = p.getBool("noff", cfg.nightOff);
  cfg.fixedLoc    = p.getBool("fix", cfg.fixedLoc);
  cfg.fixLat      = p.getFloat("flat", cfg.fixLat);
  cfg.fixLon      = p.getFloat("flon", cfg.fixLon);
  cfg.spiMHz      = p.getInt("spi", cfg.spiMHz);
  String tz = p.getString("tz", cfg.tz);
  strlcpy(cfg.tz, tz.c_str(), sizeof cfg.tz);
  p.end();
}

void saveSettings() {
  Preferences p;
  p.begin("cfg", false);
  p.putFloat("near", cfg.nearbyKm);
  p.putFloat("over", cfg.overheadKm);
  p.putInt("look", cfg.lookaheadS);
  p.putBool("snd", cfg.sound);
  p.putInt("qf", cfg.quietFrom);
  p.putInt("qt", cfg.quietTo);
  p.putInt("df", cfg.dimFrom);
  p.putInt("dt", cfg.dimTo);
  p.putBool("noff", cfg.nightOff);
  p.putBool("fix", cfg.fixedLoc);
  p.putFloat("flat", cfg.fixLat);
  p.putFloat("flon", cfg.fixLon);
  p.putString("tz", cfg.tz);
  p.putInt("spi", cfg.spiMHz);
  p.end();
}

void loadWifiList() {
  Preferences p;
  wifiCount = 0;
  if (!p.begin("wifi", true)) return;
  int n = min((int)p.getInt("n", 0), (int)WIFI_MAX);
  for (int i = 0; i < n; i++) {
    char k[4];
    snprintf(k, sizeof k, "s%d", i);
    String s = p.getString(k, "");
    snprintf(k, sizeof k, "p%d", i);
    String pw = p.getString(k, "");
    if (s.length() == 0) continue;
    strlcpy(wifiList[wifiCount].ssid, s.c_str(), 33);
    strlcpy(wifiList[wifiCount].pass, pw.c_str(), 65);
    wifiCount++;
  }
  p.end();
}

void saveWifiList() {          // call with lock held
  Preferences p;
  p.begin("wifi", false);
  p.clear();
  p.putInt("n", wifiCount);
  for (int i = 0; i < wifiCount; i++) {
    char k[4];
    snprintf(k, sizeof k, "s%d", i);
    p.putString(k, wifiList[i].ssid);
    snprintf(k, sizeof k, "p%d", i);
    p.putString(k, wifiList[i].pass);
  }
  p.end();
}

// Put a network at the top of the list (most recently used first)
void rememberWifi(const char *ssid, const char *pass) {
  if (!ssid || !ssid[0]) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  WifiCred c;
  strlcpy(c.ssid, ssid, 33);
  strlcpy(c.pass, pass ? pass : "", 65);
  int j = 0;
  WifiCred out[WIFI_MAX];
  out[j++] = c;
  for (int i = 0; i < wifiCount && j < WIFI_MAX; i++)
    if (strcmp(wifiList[i].ssid, ssid) != 0) out[j++] = wifiList[i];
  memcpy(wifiList, out, sizeof(WifiCred) * j);
  wifiCount = j;
  saveWifiList();
  xSemaphoreGive(lock);
}

void forgetWifi(int idx) {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (idx >= 0 && idx < wifiCount) {
    for (int i = idx; i < wifiCount - 1; i++) wifiList[i] = wifiList[i + 1];
    wifiCount--;
    saveWifiList();
  }
  xSemaphoreGive(lock);
}

void loadDevicePassword() {
  Preferences p;
  p.begin("sys", false);
  String pw = p.getString("pw", "");
  if (pw.length() < 6) {
    const char *chars = "abcdefghjkmnpqrstuvwxyz23456789";
    pw = "";
    for (int i = 0; i < 8; i++) pw += chars[esp_random() % strlen(chars)];
    p.putString("pw", pw);
  }
  strlcpy(devicePw, pw.c_str(), sizeof devicePw);
  p.end();
}

void factoryReset() {
  for (const char *ns : { "cfg", "wifi", "skywatch", "log", "touch" }) {
    Preferences p;
    p.begin(ns, false);
    p.clear();
    p.end();
  }
  WiFi.disconnect(true, true);     // also erase WiFi saved by the system
  delay(300);
  ESP.restart();
}

// ================================================================
// Plane maths
// ================================================================
Geo predict(const Plane &p, uint32_t now) {
  Geo g;
  float dt = (int32_t)(now - p.tPos) / 1000.0;
  if (dt < 0) dt = 0;
  g.age = dt;
  if (dt > STALE_S) dt = STALE_S;
  float kx = 111.320 * cos(radians(homeLat));
  float ky = 110.574;
  float x = (p.lon - homeLon) * kx;
  float y = (p.lat - homeLat) * ky;
  float v = p.gs * 1.852 / 3600.0;
  float vx = v * sin(radians(p.track));
  float vy = v * cos(radians(p.track));
  x += vx * dt;
  y += vy * dt;
  g.dist = sqrt(x * x + y * y);
  float vv = vx * vx + vy * vy;
  float tc = vv > 1e-8 ? -(x * vx + y * vy) / vv : 0;
  if (tc > 0) {
    g.tcpa = tc;
    float cx = x + vx * tc, cy = y + vy * tc;
    g.dcpa = sqrt(cx * cx + cy * cy);
  } else {
    g.tcpa = 0;
    g.dcpa = g.dist;
  }
  float b = degrees(atan2(x, y));
  g.bearing = b < 0 ? b + 360 : b;
  g.elev = degrees(atan2(p.alt * 0.0003048, max(g.dist, 0.05f)));
  return g;
}

float closeness(const Geo &g) {
  if (g.tcpa > 0 && g.tcpa <= cfg.lookaheadS) return min(g.dist, g.dcpa);
  return g.dist;
}

// ================================================================
// HTTP + data
// ================================================================
bool httpGet(const char *url, String &body, int &code) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(15000);
  http.setConnectTimeout(8000);
  http.setUserAgent("SkywatchDesk/" FW_VERSION " (ESP32 hobby project)");
  if (!http.begin(client, url)) { code = -1; return false; }
  code = http.GET();
  if (code == 200) body = http.getString();
  http.end();
  return code == 200;
}

Plane tmpPlanes[MAXP];

int fetchPlanes(const char *url) {
  String body;
  int code;
  if (!httpGet(url, body, code)) {
    Serial.printf("Planes HTTP %d (%s)\n", code, url);
    return -1;
  }
  uint32_t got = millis();
  JsonDocument filter;
  JsonObject fa = filter["ac"].add<JsonObject>();
  for (const char *k : { "hex", "flight", "r", "t", "desc", "alt_baro", "gs", "track",
                         "true_heading", "baro_rate", "lat", "lon", "seen_pos", "category", "dbFlags" })
    fa[k] = true;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (err) {
    Serial.printf("JSON error: %s (%u bytes)\n", err.c_str(), body.length());
    return -1;
  }
  int n = 0;
  for (JsonObject a : doc["ac"].as<JsonArray>()) {
    if (n >= MAXP) break;
    if (a["lat"].isNull() || a["lon"].isNull()) continue;
    if (!a["alt_baro"].is<int>()) continue;
    float seen = a["seen_pos"] | 0.0f;
    if (seen > STALE_S) continue;
    Plane &p = tmpPlanes[n++];
    trimCopy(p.hex, a["hex"] | "", sizeof p.hex);
    trimCopy(p.callsign, a["flight"] | "", sizeof p.callsign);
    trimCopy(p.reg, a["r"] | "", sizeof p.reg);
    trimCopy(p.type, a["t"] | "", sizeof p.type);
    trimCopy(p.desc, a["desc"] | "", sizeof p.desc);
    p.alt = a["alt_baro"];
    p.gs = a["gs"] | 0.0f;
    p.track = a["track"].isNull() ? (a["true_heading"] | 0.0f) : (a["track"] | 0.0f);
    p.vrate = (int)(a["baro_rate"] | 0.0f);
    p.lat = a["lat"];
    p.lon = a["lon"];
    p.tPos = got - (uint32_t)(seen * 1000);
    trimCopy(p.cat, a["category"] | "", sizeof p.cat);
    p.mil = ((int)(a["dbFlags"] | 0) & 1) ? 1 : 0;
  }
  return n;
}

// ---------------- Routes ----------------
bool cachedRoute(const char *cs, Route &out) {      // lock held
  for (auto &r : cache)
    if (r.callsign[0] && strcmp(r.callsign, cs) == 0) { out = r; return true; }
  return false;
}

int addApt(Route &r, const char *iata, const char *icao, const char *city, float lat, float lon) {
  const char *code = (iata && iata[0]) ? iata : icao;
  if (!code || !code[0] || (lat == 0 && lon == 0)) return -1;
  for (int i = 0; i < r.nApt; i++) if (strcmp(r.apt[i].code, code) == 0) return i;
  if (r.nApt >= MAX_APT) return -1;
  Apt &a = r.apt[r.nApt];
  trimCopy(a.code, code, sizeof a.code);
  trimCopy(a.city, city ? city : "", sizeof a.city);
  a.lat = lat;
  a.lon = lon;
  return r.nApt++;
}

void addLeg(Route &r, int a, int b) {
  if (a < 0 || b < 0 || a == b || r.nLeg >= MAX_LEG) return;
  for (int i = 0; i < r.nLeg; i++) if (r.legA[i] == a && r.legB[i] == b) return;
  r.legA[r.nLeg] = a;
  r.legB[r.nLeg] = b;
  r.nLeg++;
}

bool fetchRoute(const char *cs, Route &r) {
  memset(&r, 0, sizeof r);
  trimCopy(r.callsign, cs, sizeof r.callsign);
  bool answered = false;
  String body;
  int code;

  String url = String("https://vrs-standing-data.adsb.lol/routes/") + String(cs).substring(0, 2) + "/" + cs + ".json";
  httpGet(url.c_str(), body, code);
  if (code == 404) answered = true;
  if (code == 200) {
    JsonDocument filter;
    JsonObject fa = filter["_airports"].add<JsonObject>();
    for (const char *k : { "iata", "icao", "location", "lat", "lon" }) fa[k] = true;
    JsonDocument doc;
    if (!deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
      answered = true;
      int prev = -1;
      for (JsonObject a : doc["_airports"].as<JsonArray>()) {
        int i = addApt(r, a["iata"] | "", a["icao"] | "", a["location"] | "", a["lat"] | 0.0f, a["lon"] | 0.0f);
        addLeg(r, prev, i);
        prev = i;
      }
    }
  }

  url = String("https://api.adsbdb.com/v0/callsign/") + cs;
  httpGet(url.c_str(), body, code);
  if (code == 404) answered = true;
  if (code == 200) {
    JsonDocument filter;
    JsonObject fr = filter["response"]["flightroute"].to<JsonObject>();
    fr["callsign_iata"] = true;
    fr["airline"]["name"] = true;
    for (const char *end : { "origin", "destination" })
      for (const char *k : { "iata_code", "icao_code", "municipality", "latitude", "longitude" })
        fr[end][k] = true;
    JsonDocument doc;
    if (!deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
      answered = true;
      JsonObject j = doc["response"]["flightroute"];
      if (!j.isNull()) {
        trimCopy(r.iataCs, j["callsign_iata"] | "", sizeof r.iataCs);
        trimCopy(r.airline, j["airline"]["name"] | "", sizeof r.airline);
        JsonObject o = j["origin"], d = j["destination"];
        int a = addApt(r, o["iata_code"] | "", o["icao_code"] | "", o["municipality"] | "",
                       o["latitude"] | 0.0f, o["longitude"] | 0.0f);
        int b = addApt(r, d["iata_code"] | "", d["icao_code"] | "", d["municipality"] | "",
                       d["latitude"] | 0.0f, d["longitude"] | 0.0f);
        addLeg(r, a, b);
      }
    }
  }
  if (!answered) Serial.printf("Route lookup failed for %s, will retry\n", cs);
  r.known = r.nLeg > 0;
  return answered;
}

RouteView decideRoute(const Route &r, const Plane &p) {
  RouteView v = { 0, -1, -1 };
  if (!r.known) return v;
  bool climbing = p.vrate > 500, descending = p.vrate < -500;
  bool low = p.alt < 12000;
  float best = 1e9;
  for (int i = 0; i < r.nLeg; i++) {
    const Apt &A = r.apt[r.legA[i]], &B = r.apt[r.legB[i]];
    float dA = distanceKm(p.lat, p.lon, A.lat, A.lon);
    float dB = distanceKm(p.lat, p.lon, B.lat, B.lon);
    float L = distanceKm(A.lat, A.lon, B.lat, B.lon);
    float detour = dA + dB - L;
    bool ok;
    if (dB < TERM_KM && low) ok = !climbing;
    else if (dA < TERM_KM && low) ok = !descending;
    else {
      float diff = fabs(fmod(bearingDeg(p.lat, p.lon, B.lat, B.lon) - p.track + 540.0f, 360.0f) - 180.0f);
      ok = p.alt >= 8000 && detour < max(60.0f, 0.15f * L) && diff < 70;
    }
    if (ok && detour < best) {
      best = detour;
      v = { 1, r.legA[i], r.legB[i] };
    }
  }
  if (v.kind) return v;
  float nearest = TERM_KM;
  for (int i = 0; i < r.nApt; i++) {
    float d = distanceKm(p.lat, p.lon, r.apt[i].lat, r.apt[i].lon);
    if (d >= nearest || !low) continue;
    if (descending || (!climbing && p.alt < 6000)) { v = { 2, i, -1 }; nearest = d; }
    else if (climbing) { v = { 3, i, -1 }; nearest = d; }
  }
  return v;
}

// ================================================================
// Location
// ================================================================
Preferences locPrefs;
bool homeKnown = false;
char savedFp[SCAN_MAX * 18 + 1] = "";

void scanWifi(WifiScan &s) {
  s.n = 0;
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0 || ssid.endsWith("_nomap")) continue;
    int r = WiFi.RSSI(i);
    int pos = s.n < SCAN_MAX ? s.n++ : -1;
    if (pos < 0) {
      int weakest = 0;
      for (int k = 1; k < SCAN_MAX; k++) if (s.rssi[k] < s.rssi[weakest]) weakest = k;
      if (r <= s.rssi[weakest]) continue;
      pos = weakest;
    }
    s.bssid[pos] = WiFi.BSSIDstr(i);
    s.rssi[pos] = r;
  }
  WiFi.scanDelete();
}

void makeFingerprint(const WifiScan &s, char *out, size_t len) {
  out[0] = 0;
  for (int i = 0; i < s.n; i++) {
    strlcat(out, s.bssid[i].c_str(), len);
    strlcat(out, ",", len);
  }
}

int fingerprintOverlap(const WifiScan &s, const char *fp) {
  int same = 0;
  for (int i = 0; i < s.n; i++)
    if (strstr(fp, s.bssid[i].c_str())) same++;
  return same;
}

bool locateWifiAt(const char *url, const char *name, const WifiScan &s, float &lat, float &lon, char *src) {
  if (s.n < 2) return false;
  JsonDocument req;
  req["considerIp"] = false;
  JsonArray aps = req["wifiAccessPoints"].to<JsonArray>();
  for (int i = 0; i < s.n; i++) {
    JsonObject ap = aps.add<JsonObject>();
    ap["macAddress"] = s.bssid[i];
    ap["signalStrength"] = s.rssi[i];
  }
  String body;
  serializeJson(req, body);
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  http.setUserAgent("SkywatchDesk/" FW_VERSION " (ESP32 hobby project)");
  if (!http.begin(client, url)) return false;
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  if (code != 200) {
    Serial.printf("%s location HTTP %d\n", name, code);
    http.end();
    return false;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getString());
  http.end();
  if (err || doc["location"].isNull()) return false;
  lat = doc["location"]["lat"];
  lon = doc["location"]["lng"];
  snprintf(src, 24, "%s +-%dm", name, (int)(doc["accuracy"] | 0.0f));
  return true;
}

bool locateByIp(float &lat, float &lon, char *src) {
  String body;
  int code;
  if (!httpGet("https://ipwho.is/?fields=success,latitude,longitude,city", body, code)) return false;
  JsonDocument doc;
  if (deserializeJson(doc, body) || !(doc["success"] | false)) return false;
  lat = doc["latitude"];
  lon = doc["longitude"];
  snprintf(src, 24, "approx (%.12s)", (const char *)(doc["city"] | "city"));
  return true;
}

void saveLocation() {
  locPrefs.putFloat("lat", homeLat);
  locPrefs.putFloat("lon", homeLon);
  locPrefs.putString("src", locSource);
  locPrefs.putString("fp", savedFp);
}

void loadSavedLocation() {
  locPrefs.begin("skywatch", false);
  if (locPrefs.isKey("lat")) {
    homeLat = locPrefs.getFloat("lat");
    homeLon = locPrefs.getFloat("lon");
    locPrefs.getString("src", locSource, sizeof locSource);
    locPrefs.getString("fp", savedFp, sizeof savedFp);
    homeKnown = true;
  }
  bool rough = !homeKnown || strncmp(locSource, "approx", 6) == 0;
  if (rough && (cfg.fixLat != 0 || cfg.fixLon != 0)) {   // your coordinates beat a city-level guess
    homeLat = cfg.fixLat;
    homeLon = cfg.fixLon;
    strcpy(locSource, "set by you");
    homeKnown = true;
  }
  if (false) {
    homeLat = cfg.fixLat;
    homeLon = cfg.fixLon;
    strcpy(locSource, "set by you");
    homeKnown = true;
  }
}

bool updateLocation(bool force) {
  if (cfg.fixedLoc) {
    bool changed = !homeKnown || homeLat != cfg.fixLat || homeLon != cfg.fixLon;
    homeLat = cfg.fixLat;
    homeLon = cfg.fixLon;
    strcpy(locSource, "fixed");
    homeKnown = true;
    return changed;
  }
  WifiScan s;
  scanWifi(s);
  bool rough = strncmp(locSource, "approx", 6) == 0;
  if (homeKnown && !force && !rough) {
    if (s.n < 3) return false;
    int same = fingerprintOverlap(s, savedFp);
    if (same * 3 >= s.n) return false;
    Serial.printf("Surroundings changed (%d/%d networks match) - relocating\n", same, s.n);
  }
  float lat, lon;
  char src[24];
  bool ok = false;
  if (strlen(GOOGLE_GEO_KEY) > 0) {
    String url = String("https://www.googleapis.com/geolocation/v1/geolocate?key=") + GOOGLE_GEO_KEY;
    ok = locateWifiAt(url.c_str(), "Google", s, lat, lon, src);
  }
  if (!ok) ok = locateWifiAt("https://api.beacondb.net/v1/geolocate", "WiFi", s, lat, lon, src);
  if (!ok && (rough || !homeKnown || force || s.n >= 3)) ok = locateByIp(lat, lon, src);
  if (!ok) return false;

  // A city-level guess never replaces a precise location in the same area.
  if (homeKnown && !rough && strncmp(src, "approx", 6) == 0 &&
      distanceKm(homeLat, homeLon, lat, lon) < 30) {
    makeFingerprint(s, savedFp, sizeof savedFp);    // same place: stop re-checking
    saveLocation();
    return false;
  }
  bool changed = !homeKnown || distanceKm(homeLat, homeLon, lat, lon) > 0.2 ||
                 strcmp(src, locSource) != 0;
  homeLat = lat;
  homeLon = lon;
  strlcpy(locSource, src, sizeof locSource);
  makeFingerprint(s, savedFp, sizeof savedFp);
  homeKnown = true;
  saveLocation();
  Serial.printf("Location %.5f, %.5f (%s)\n", homeLat, homeLon, locSource);
  return changed;
}

// ================================================================
// WiFi: join the strongest known network; setup portal when none
// ================================================================
bool waitConnected(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (WiFi.status() == WL_CONNECTED) return true;
    netHeartbeat = millis();
    vTaskDelay(pdMS_TO_TICKS(250));
  }
  return WiFi.status() == WL_CONNECTED;
}

bool connectKnown() {
  WifiCred list[WIFI_MAX];
  int n;
  xSemaphoreTake(lock, portMAX_DELAY);
  n = wifiCount;
  memcpy(list, wifiList, sizeof(WifiCred) * n);
  xSemaphoreGive(lock);

  if (n == 0) {                          // first run: try what the system remembers
    setNetState(NET_CONNECTING, "saved WiFi");
    WiFi.begin();
    if (waitConnected(15000)) {
      rememberWifi(WiFi.SSID().c_str(), WiFi.psk().c_str());
      return true;
    }
    return false;
  }

  int found = WiFi.scanNetworks();
  struct Cand { int i, rssi; } c[WIFI_MAX];
  int nc = 0;
  for (int i = 0; i < n; i++) {
    int best = -999;
    for (int k = 0; k < found; k++)
      if (WiFi.SSID(k) == list[i].ssid && WiFi.RSSI(k) > best) best = WiFi.RSSI(k);
    if (best > -999) c[nc++] = { i, best };
  }
  WiFi.scanDelete();
  for (int a = 0; a < nc; a++)
    for (int b = a + 1; b < nc; b++)
      if (c[b].rssi > c[a].rssi) { Cand t = c[a]; c[a] = c[b]; c[b] = t; }

  for (int k = 0; k < nc; k++) {
    const WifiCred &w = list[c[k].i];
    Serial.printf("Trying WiFi %s (%d dBm)\n", w.ssid, c[k].rssi);
    setNetState(NET_CONNECTING, w.ssid);
    WiFi.begin(w.ssid, w.pass);
    if (waitConnected(15000)) {
      rememberWifi(w.ssid, w.pass);
      return true;
    }
    WiFi.disconnect();
    vTaskDelay(pdMS_TO_TICKS(300));
  }
  return false;
}

void runPortal() {
  serverAllowed = false;
  uint32_t t = millis();
  while (!serverStopped && millis() - t < 3000) vTaskDelay(pdMS_TO_TICKS(20));

  Serial.println("Opening WiFi setup portal 'Skywatch-Setup'");
  setNetState(NET_PORTAL);
  WiFiManager wm;
  wm.setConfigPortalBlocking(false);
  wm.setConnectTimeout(20);
  wm.setTitle("Skywatch WiFi setup");
  wm.startConfigPortal("Skywatch-Setup");
  uint32_t t0 = millis();
  while (millis() - t0 < 300000 && !portalCancel) {
    netHeartbeat = millis();
    if (wm.process()) break;
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  if (WiFi.status() == WL_CONNECTED && WiFi.SSID().length())
    rememberWifi(WiFi.SSID().c_str(), WiFi.psk().c_str());
  wm.stopConfigPortal();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  portalCancel = false;
  serverAllowed = true;
}

void onConnected() {
  WiFi.setTxPower(WIFI_POWER_11dBm);     // smaller current spikes
  WiFi.setSleep(false);
  // Time servers by IP address (Google, Cloudflare). Using names here crashes the
  // ESP32 core when a download starts while the name lookup is still pending.
  static bool timeStarted = false;
  if (!timeStarted) {
    configTzTime(cfg.tz, "216.239.35.0", "162.159.200.1", "216.239.35.4");
    timeStarted = true;
    struct tm t;
    for (int i = 0; i < 40 && !getLocalTime(&t, 0); i++) { netHeartbeat = millis(); vTaskDelay(pdMS_TO_TICKS(200)); }
  }
  setNetState(NET_ONLINE, WiFi.SSID().c_str());
  Serial.printf("WiFi OK: %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
}

// Returns true once online. Handles reconnects, other known networks and the portal.
bool ensureWifi() {
  static int failRounds = 0;
  static bool wasOnline = false;

  if (portalRequest) {
    portalRequest = false;
    runPortal();
    if (WiFi.status() == WL_CONNECTED) { onConnected(); return true; }
  }
  if (WiFi.status() == WL_CONNECTED) {
    if (!wasOnline) { onConnected(); wasOnline = true; }
    failRounds = 0;
    return true;
  }

  if (wasOnline) {                       // dropped: give the same network a moment
    wasOnline = false;
    setNetState(NET_CONNECTING);
    WiFi.reconnect();
    if (waitConnected(10000)) { onConnected(); wasOnline = true; return true; }
  }
  if (connectKnown()) { onConnected(); wasOnline = true; failRounds = 0; return true; }

  failRounds++;
  int known;
  xSemaphoreTake(lock, portMAX_DELAY);
  known = wifiCount;
  xSemaphoreGive(lock);
  if ((known == 0 || failRounds >= 2) && !portalSuppressed) {   // nothing known nearby: let the user add one
    failRounds = 0;
    runPortal();
    if (WiFi.status() == WL_CONNECTED) { onConnected(); wasOnline = true; return true; }
  } else {
    setNetState(NET_OFFLINE);
    vTaskDelay(pdMS_TO_TICKS(10000));
  }
  return false;
}

#include "weather.h"

// ================================================================
// Network task (core 0): WiFi, location, planes, routes, weather, self-restart
// ================================================================
void netTask(void *) {
  char urlFi[128], urlLol[128];
  uint32_t lastMoveCheck = 0, lastLol = 0, failDelay = POLL_MS, onlineSince = 0;
  bool firstLocCheck = true;

  for (;;) {
    netHeartbeat = millis();
    if (standby || otaActive) { vTaskDelay(pdMS_TO_TICKS(500)); continue; }

    if (!ensureWifi()) { onlineSince = 0; continue; }
    if (!onlineSince) onlineSince = millis();
    uint32_t start = millis();

    // Location (startup, every 5 min, more rarely if only approximate)
    uint32_t every = strncmp(locSource, "approx", 6) == 0 ? 6 * MOVE_CHECK_MS : MOVE_CHECK_MS;
    if (firstLocCheck || !homeKnown || millis() - lastMoveCheck > every) {
      firstLocCheck = false;
      lastMoveCheck = millis();
      if (updateLocation(false)) {
        xSemaphoreTake(lock, portMAX_DELAY);
        strlcpy(shared.loc, locSource, sizeof shared.loc);
        shared.locSeq++;
        shared.n = 0;
        shared.seq++;
        xSemaphoreGive(lock);
      }
    }
    if (!homeKnown) { vTaskDelay(pdMS_TO_TICKS(15000)); continue; }

    // Weather every 15 min (5 min after a failure)
    static uint32_t lastWx = 0;
    static bool wxOk = false;
    if (!lastWx || millis() - lastWx > (wxOk ? 15UL : 5UL) * 60 * 1000) {
      lastWx = millis();
      Wx w = shared.wx;
      wxOk = fetchWeather(homeLat, homeLon, w);
      if (wxOk) {
        xSemaphoreTake(lock, portMAX_DELAY);
        shared.wx = w;
        shared.seq++;
        xSemaphoreGive(lock);
      }
    }

    snprintf(urlFi, sizeof urlFi, "https://opendata.adsb.fi/api/v3/lat/%.5f/lon/%.5f/dist/%d",
             homeLat, homeLon, SEARCH_NM);
    snprintf(urlLol, sizeof urlLol, "https://api.adsb.lol/v2/point/%.5f/%.5f/%d",
             homeLat, homeLon, SEARCH_NM);

    const char *src = "adsb.fi";
    int n = fetchPlanes(urlFi);
    if (n < 0 && millis() - lastLol > 30000) {
      lastLol = millis();
      src = "adsb.lol";
      n = fetchPlanes(urlLol);
    }

    if (n >= 0) {
      xSemaphoreTake(lock, portMAX_DELAY);
      shared.lastOkMs = millis();
      shared.rssi = WiFi.RSSI();
      strcpy(shared.source, src);
      shared.n = n;
      memcpy(shared.p, tmpPlanes, sizeof(Plane) * n);
      shared.seq++;
      xSemaphoreGive(lock);

      int lookups = 0;
      uint32_t now = millis();
      for (int i = 0; i < n && lookups < 2; i++) {
        const Plane &p = tmpPlanes[i];
        if (!p.callsign[0]) continue;
        if (closeness(predict(p, now)) > cfg.nearbyKm + 4) continue;
        Route r;
        xSemaphoreTake(lock, portMAX_DELAY);
        bool have = cachedRoute(p.callsign, r);
        xSemaphoreGive(lock);
        if (have) continue;
        lookups++;
        if (fetchRoute(p.callsign, r)) {
          xSemaphoreTake(lock, portMAX_DELAY);
          cache[cacheNext] = r;
          cacheNext = (cacheNext + 1) % CACHE_N;
          shared.seq++;
          xSemaphoreGive(lock);
        }
      }
      Serial.printf("[%s] %d planes in %lu ms, heap %u\n", src, n,
                    (unsigned long)(millis() - start), ESP.getFreeHeap());
      failDelay = POLL_MS;
    } else {
      failDelay = min<uint32_t>(failDelay * 2, 30000);
    }

    // Self-restart if data has been missing for 15 minutes while online
    uint32_t lastOk = shared.lastOkMs ? shared.lastOkMs : onlineSince;
    if (millis() - lastOk > 15UL * 60 * 1000) {
      Serial.println("No data for 15 min - restarting");
      delay(200);
      ESP.restart();
    }
    if (ESP.getFreeHeap() < 25000) {
      Serial.println("Memory low - restarting");
      delay(200);
      ESP.restart();
    }

    uint32_t wait = n >= 0 ? POLL_MS : failDelay;
    uint32_t spent = millis() - start;
    vTaskDelay(pdMS_TO_TICKS(spent < wait ? wait - spent : 200));
  }
}

// ================================================================
// Web settings page (http://skywatch.local)
// ================================================================
String htmlEsc(const char *s) {
  String o;
  for (; *s; s++) {
    if (*s == '<') o += "&lt;";
    else if (*s == '>') o += "&gt;";
    else if (*s == '&') o += "&amp;";
    else if (*s == '"') o += "&quot;";
    else if (*s == '\'') o += "&#39;";
    else o += *s;
  }
  return o;
}

bool needAuth() {
  if (server.authenticate("admin", devicePw)) return false;
  server.requestAuthentication(BASIC_AUTH, "Skywatch", "Password is on the device: hold right button 2 s");
  return true;
}

String numField(const char *name, const char *label, float v, int decimals = 1) {
  return String("<label>") + label + "</label><input name=" + name + " type=number step=any value='" +
         String(v, decimals) + "'>";
}

void handleRoot() {
  Shared s;
  xSemaphoreTake(lock, portMAX_DELAY);
  s.netState = shared.netState;
  strlcpy(s.ssid, shared.ssid, sizeof s.ssid);
  strlcpy(s.ip, shared.ip, sizeof s.ip);
  s.n = shared.n;
  s.lastOkMs = shared.lastOkMs;
  WifiCred list[WIFI_MAX];
  int nw = wifiCount;
  memcpy(list, wifiList, sizeof(WifiCred) * nw);
  xSemaphoreGive(lock);

  String h;
  h.reserve(6000);
  h += F("<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
         "<title>flightagotchi</title><style>body{font-family:system-ui,sans-serif;max-width:560px;margin:auto;padding:14px;"
         "background:#111;color:#eee}h1{color:#f90;margin:4px 0}fieldset{border:1px solid #333;border-radius:10px;margin:14px 0;padding:10px 14px}"
         "legend{color:#f90}label{display:block;font-size:13px;color:#aaa;margin-top:8px}input,select{width:100%;padding:9px;"
         "box-sizing:border-box;background:#222;color:#eee;border:1px solid #444;border-radius:7px}"
         "input[type=checkbox]{width:auto}button{margin-top:12px;padding:10px 16px;background:#f90;border:0;border-radius:7px;"
         "font-weight:600}.row{display:flex;gap:10px}.row>div{flex:1}small{color:#888}li{margin:6px 0}"
         ".x{background:#444;color:#eee;padding:4px 10px;margin:0 0 0 8px}</style></head><body>");
  h += "<h1>flightagotchi</h1><small>firmware " FW_VERSION " &middot; uptime " + String(millis() / 60000) + " min</small>";

  h += "<fieldset><legend>Status</legend>";
  h += "WiFi: <b>" + htmlEsc(s.ssid) + "</b> (" + String(WiFi.RSSI()) + " dBm), IP " + s.ip + "<br>";
  h += "Location: " + String(homeLat, 5) + ", " + String(homeLon, 5) + " (" + htmlEsc(locSource) + ")<br>";
  h += "Planes tracked: " + String(s.n) + ", last data " +
       (s.lastOkMs ? String((millis() - s.lastOkMs) / 1000) + " s ago" : String("none yet")) + "<br>";
  h += "Free memory: " + String(ESP.getFreeHeap() / 1024) + " KB</fieldset>";

  h += "<form method=post action=/save><fieldset><legend>Tracking</legend><div class=row><div>";
  h += numField("near", "Show planes within (km)", cfg.nearbyKm);
  h += "</div><div>" + numField("over", "Chime within (km)", cfg.overheadKm);
  h += "</div></div>" + numField("look", "Show planes arriving within (seconds)", cfg.lookaheadS, 0);
  h += String("<label><input type=checkbox name=snd ") + (cfg.sound ? "checked" : "") + "> Chime when a plane passes</label>";
  h += "<div class=row><div>" + numField("qf", "Quiet from (hour 0-23)", cfg.quietFrom, 0) +
       "</div><div>" + numField("qt", "Quiet until (hour)", cfg.quietTo, 0) + "</div></div></fieldset>";

  h += "<fieldset><legend>Screen</legend><div class=row><div>" + numField("df", "Night from (hour)", cfg.dimFrom, 0) +
       "</div><div>" + numField("dt", "Night until (hour)", cfg.dimTo, 0) + "</div></div>";
  h += String("<label><input type=checkbox name=noff ") + (cfg.nightOff ? "checked" : "") +
       "> Blank the screen at night (a button or touch shows it for 30 s)</label>";
  h += numField("spi", "Display speed MHz (10 = safe with jumper wires, try 20-27 with short wires)", cfg.spiMHz, 0);
  h += "</fieldset>";

  h += "<fieldset><legend>Location &amp; time</legend>";
  h += String("<label><input type=checkbox name=fix ") + (cfg.fixedLoc ? "checked" : "") +
       "> Always use these coordinates (off = automatic)</label>";
  h += "<div class=row><div>" + numField("flat", "Latitude", cfg.fixLat, 6) + "</div><div>" +
       numField("flon", "Longitude", cfg.fixLon, 6) + "</div></div>";
  h += "<label>Time zone (POSIX, India = IST-5:30)</label><input name=tz value='" + htmlEsc(cfg.tz) + "'>";
  h += "<button>Save settings</button></fieldset></form>";

  h += "<fieldset><legend>WiFi networks</legend><small>Joins the strongest one in range.</small><ol>";
  for (int i = 0; i < nw; i++)
    h += "<li>" + htmlEsc(list[i].ssid) + "<form method=post action=/wifidel style=display:inline>"
         "<input type=hidden name=i value=" + String(i) + "><button class=x>remove</button></form></li>";
  h += "</ol><form method=post action=/wifiadd><div class=row><div><label>Network name</label><input name=ssid>"
       "</div><div><label>Password</label><input name=pass type=password></div></div><button>Add network</button></form>"
       "<small>Only 2.4 GHz networks work. Phone hotspot: set it to 2.4 GHz / maximise compatibility.</small></fieldset>";

  h += "<fieldset><legend>Fun</legend><a href=/screen.bmp style=color:#f90>Screenshot of the display</a> &middot; "
       "<a href=/demo style=color:#f90>Demo flyover</a> &middot; <a href=/calibrate style=color:#f90>Recalibrate touch</a></fieldset>";
  h += "<fieldset><legend>System</legend><a href=/update style=color:#f90>Upload new firmware (.bin)</a>"
       "<form method=post action=/restart><button>Restart</button></form></fieldset>";
  h += "<small>Changes need the device password (shown on the device: hold right button 2 s). User: admin</small></body></html>";
  server.send(200, "text/html", h);
}

void handleSave() {
  if (needAuth()) return;
  auto f = [](const char *k, float d) { return server.hasArg(k) ? server.arg(k).toFloat() : d; };
  cfg.nearbyKm    = constrain(f("near", cfg.nearbyKm), 0.5f, 30.0f);
  cfg.overheadKm  = constrain(f("over", cfg.overheadKm), 0.2f, 20.0f);
  cfg.lookaheadS  = constrain((int)f("look", cfg.lookaheadS), 0, 600);
  cfg.sound       = server.hasArg("snd");
  cfg.quietFrom   = constrain((int)f("qf", cfg.quietFrom), 0, 23);
  cfg.quietTo     = constrain((int)f("qt", cfg.quietTo), 0, 23);
  cfg.dimFrom     = constrain((int)f("df", cfg.dimFrom), 0, 23);
  cfg.dimTo       = constrain((int)f("dt", cfg.dimTo), 0, 23);
  cfg.nightOff    = server.hasArg("noff");
  bool wasFixed = cfg.fixedLoc;
  float oldLat = cfg.fixLat, oldLon = cfg.fixLon;
  cfg.fixedLoc    = server.hasArg("fix");
  cfg.fixLat      = constrain(f("flat", cfg.fixLat), -90.0f, 90.0f);
  cfg.fixLon      = constrain(f("flon", cfg.fixLon), -180.0f, 180.0f);
  int oldSpi = cfg.spiMHz;
  cfg.spiMHz      = constrain((int)f("spi", cfg.spiMHz), 8, 40);
  if (server.hasArg("tz") && server.arg("tz").length() > 2) strlcpy(cfg.tz, server.arg("tz").c_str(), sizeof cfg.tz);
  saveSettings();
  if (cfg.spiMHz != oldSpi) displaySpeedChanged = true;
  setenv("TZ", cfg.tz, 1);
  tzset();
  if (cfg.fixedLoc != wasFixed || cfg.fixLat != oldLat || cfg.fixLon != oldLon) {
    // apply location change right away
    if (cfg.fixedLoc) { homeLat = cfg.fixLat; homeLon = cfg.fixLon; strcpy(locSource, "fixed"); }
    xSemaphoreTake(lock, portMAX_DELAY);
    strlcpy(shared.loc, locSource, sizeof shared.loc);
    shared.locSeq++;
    shared.n = 0;
    shared.seq++;
    xSemaphoreGive(lock);
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleWifiAdd() {
  if (needAuth()) return;
  String ssid = server.arg("ssid"), pass = server.arg("pass");
  ssid.trim();
  if (ssid.length()) rememberWifi(ssid.c_str(), pass.c_str());
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleWifiDel() {
  if (needAuth()) return;
  forgetWifi(server.arg("i").toInt());
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleRestart() {
  if (needAuth()) return;
  server.send(200, "text/html", "<meta http-equiv=refresh content='15;url=/'>Restarting...");
  delay(500);
  ESP.restart();
}

// ================================================================
// Display, mascot, screens, buttons and touch (core 1) - see ui_*.h
// ================================================================
#include "ui_app.h"

// ================================================================
// Web server + OTA lifecycle (core 1)
// ================================================================
bool servicesInit = false, serverRunning = false;

void startServices() {
  if (!servicesInit) {
    ArduinoOTA.setHostname(HOSTNAME);
    ArduinoOTA.setPassword(devicePw);
    ArduinoOTA.onStart([]() {
      otaActive = true;
      disableLoopWDT();
      if (lgDirty) logSave();
      tft.fillScreen(C_BLACK);
      tft.setTextSize(2);
      tft.setTextColor(C_AMBER);
      tft.setCursor(12, 100);
      tft.print("Updating firmware...");
    });
    ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
      tft.fillRect(12, 130, (int)(296.0 * done / total), 10, C_AMBER);
    });
    ArduinoOTA.onEnd([]() { tft.setTextSize(1); tft.setTextColor(C_GREEN); tft.setCursor(12, 150); tft.print("Done - restarting"); });
    ArduinoOTA.onError([](ota_error_t e) {
      tft.setTextSize(1);
      tft.setTextColor(C_RED);
      tft.setCursor(12, 150);
      tft.print("Update failed - restarting");
      delay(1500);
      ESP.restart();
    });
    ArduinoOTA.begin();                       // also starts mDNS "skywatch.local"

    server.on("/", HTTP_GET, handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.on("/wifiadd", HTTP_POST, handleWifiAdd);
    server.on("/wifidel", HTTP_POST, handleWifiDel);
    server.on("/restart", HTTP_POST, handleRestart);
    server.on("/screen.bmp", HTTP_GET, handleScreenBmp);
    server.on("/demo", HTTP_GET, handleDemoWeb);
    server.on("/calibrate", HTTP_GET, handleCalibrateWeb);
    httpUpdater.setup(&server, "/update", "admin", devicePw);
    servicesInit = true;
  } else {
    MDNS.end();
    MDNS.begin(HOSTNAME);
    MDNS.enableArduino(3232, true);
  }
  MDNS.addService("http", "tcp", 80);
  server.begin();
  serverRunning = true;
  Serial.println("Web page: http://" HOSTNAME ".local");
}

void serviceNetwork() {
  static bool wasOnline = false;
  bool online = view.netState == NET_ONLINE && WiFi.status() == WL_CONNECTED;

  if (!serverAllowed && serverRunning) { server.stop(); serverRunning = false; }
  serverStopped = !serverRunning;
  if (online && !wasOnline && serverAllowed) startServices();
  if (online && serverAllowed && !serverRunning && servicesInit) startServices();
  wasOnline = online;

  if (online && serverRunning) {
    server.handleClient();
    ArduinoOTA.handle();
  }
}

// ================================================================
// Setup / loop
// ================================================================
void setup() {
  Serial.begin(115200);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);
  pinMode(BTN_A, INPUT_PULLUP);
  pinMode(BTN_B, INPUT_PULLUP);
  pinMode(BOOT_BTN, INPUT_PULLUP);
  pinMode(TOUCH_CS, OUTPUT);
  digitalWrite(TOUCH_CS, HIGH);         // keep the touch chip off the bus until we ask
  pinMode(TOUCH_IRQ, INPUT_PULLUP);

  esp_reset_reason_t why = esp_reset_reason();
  Serial.printf("\nFLIGHTAGOTCHI %s start, reset reason %d%s\n", FW_VERSION, why,
                why == ESP_RST_BROWNOUT ? " (POWER DIP)" : "");

  lock = xSemaphoreCreateMutex();
  loadSettings();
  loadWifiList();
  loadDevicePassword();
  loadSavedLocation();
  logLoad();
  loadTouchCal();
  buildSkyline();
  memset(&shared, 0, sizeof shared);
  strlcpy(shared.loc, homeKnown ? locSource : "searching...", sizeof shared.loc);
  shared.netState = NET_CONNECTING;
  setenv("TZ", cfg.tz, 1);
  tzset();

  startDisplay();
  tft.setTextColor(C_AMBER);
  tft.setTextSize(3);
  tft.setCursor(32, 90);
  tft.print("flightagotchi");
  tft.setTextSize(1);
  tft.setTextColor(C_DIM);
  tft.setCursor(32, 124);
  tft.print("v" FW_VERSION "  -  waking up");
  if (why == ESP_RST_BROWNOUT) { tft.setTextColor(C_RED); tft.setCursor(32, 140); tft.print("Restarted after a power dip"); }

  // Backup: hold BOOT during start to forget all WiFi networks
  for (int i = 0; i < 15; i++) {
    if (digitalRead(BOOT_BTN) == LOW) {
      xSemaphoreTake(lock, portMAX_DELAY);
      wifiCount = 0;
      saveWifiList();
      xSemaphoreGive(lock);
      WiFi.disconnect(true, true);
      buzz(800, 300);
      tft.setTextColor(C_YELLOW);
      tft.setCursor(32, 156);
      tft.print("WiFi list cleared");
      break;
    }
    delay(100);
  }

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  netHeartbeat = millis();
  xTaskCreatePinnedToCore(netTask, "net", 16384, nullptr, 1, nullptr, 0);

  tft.fillScreen(C_BLACK);
  forceRedraw = true;
  faceEvent(M_YAWN, 2200, millis());
  play(MEL_HELLO);
  enableLoopWDT();
}

void loop() {
  static uint32_t lastSeq = 0xFFFFFFFF, lastLocSeq = 0;
  static uint32_t lastKeep = 0, lastRestart = 0, lastLight = 0, lastFrame = 0;
  static int shownNet = -1;
  uint32_t now = millis();

  serviceNetwork();
  if (otaActive) return;
  handleButtons(now);
  handleSerial(now);
  soundTick(now);
  logTick(now);

  // Watchdog for the network task
  if (now - netHeartbeat > 180000) { Serial.println("Network task stuck - restarting"); delay(200); ESP.restart(); }
  // Daily fresh start at 4 am (if running > 20 h)
  if (now > 20UL * 3600 * 1000 && localHour() == 4) { if (lgDirty) logSave(); Serial.println("Daily restart"); delay(200); ESP.restart(); }

  xSemaphoreTake(lock, portMAX_DELAY);
  bool fresh = shared.seq != lastSeq;
  if (fresh) { memcpy(&view, &shared, sizeof view); lastSeq = shared.seq; }
  xSemaphoreGive(lock);
  if (view.locSeq != lastLocSeq) { lastLocSeq = view.locSeq; forceRedraw = true; }

  handleTouch(now);

  // Blank screen: standby, or night-off (a press / touch shows it for 30 s)
  if (now - lastLight > 1000) {
    lastLight = now;
    setBlank(standby || (sleepHours() && cfg.nightOff && now > wakeUntil));
  }
  if (screenBlank) { shownNet = -1; delay(20); return; }

  // Display self-repair: refresh the controller settings, full re-init every 10 min
  if (now - lastKeep > 1000) { lastKeep = now; displayKeepAlive(); }
  if (now - lastRestart > 600000 || displaySpeedChanged) {
    lastRestart = now;
    displaySpeedChanged = false;
    startDisplay();
    forceRedraw = true;
  }

  // WiFi setup portal page
  if (view.netState == NET_PORTAL) {
    if (shownNet != NET_PORTAL || toastUntil > now) {
      renderBands(tftSink, 0, MENU_H, drawMenuBar, C_BAR);
      if (shownNet != NET_PORTAL) renderBands(tftSink, PAGE_Y, PAGE_H, drawPortalPage);
      shownNet = NET_PORTAL;
    }
    delay(20);
    return;
  }
  if (shownNet == NET_PORTAL) forceRedraw = true;
  shownNet = view.netState;

  uiFrame(now, fresh);

  // ~30 frames per second
  uint32_t spent = millis() - lastFrame;
  if (spent < 33) delay(33 - spent);
  else delay(1);
  lastFrame = millis();
}

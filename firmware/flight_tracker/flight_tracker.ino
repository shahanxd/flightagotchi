/*
  SKYWATCH - desk flight tracker  (v0.6.1, sealed-unit firmware)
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
    Tap            : next nearby plane (or close the info page)
    Hold 1.5 s     : info page
    Any touch wakes it from standby / night-off.

  ---------------- AUTOMATIC ----------------
    WiFi     : remembers up to 6 networks, joins the strongest known one, switches
               if one disappears. No known network -> opens "Skywatch-Setup" for
               5 min, then retries known ones, repeat.
    Location : from nearby WiFi (or internet), re-checked every 5 min (moves).
    Time     : from the internet. Quiet hours (no chime) and night dimming.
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

#define FW_VERSION "0.6.1"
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

// ---------------- Colours ----------------
#define BG      ILI9341_BLACK
#define FG      ILI9341_WHITE
#define BAR     0xC618
#define DIM     0x7BEF
#define ACCENT  0xFD20
#define SKY     0x0010
#define CLOUD   0x8C71
#define GOOD    0x07E0
#define BAD     0xF800
#define WARN    0xFFE0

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
  for (const char *ns : { "cfg", "wifi", "skywatch" }) {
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
                         "true_heading", "baro_rate", "lat", "lon", "seen_pos" })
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
  if (known == 0 || failRounds >= 2) {   // nothing known nearby: let the user add one
    failRounds = 0;
    runPortal();
    if (WiFi.status() == WL_CONNECTED) { onConnected(); wasOnline = true; return true; }
  } else {
    setNetState(NET_OFFLINE);
    vTaskDelay(pdMS_TO_TICKS(10000));
  }
  return false;
}

// ================================================================
// Network task (core 0): WiFi, location, planes, routes, self-restart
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
         "<title>Skywatch</title><style>body{font-family:system-ui,sans-serif;max-width:560px;margin:auto;padding:14px;"
         "background:#111;color:#eee}h1{color:#f90;margin:4px 0}fieldset{border:1px solid #333;border-radius:10px;margin:14px 0;padding:10px 14px}"
         "legend{color:#f90}label{display:block;font-size:13px;color:#aaa;margin-top:8px}input,select{width:100%;padding:9px;"
         "box-sizing:border-box;background:#222;color:#eee;border:1px solid #444;border-radius:7px}"
         "input[type=checkbox]{width:auto}button{margin-top:12px;padding:10px 16px;background:#f90;border:0;border-radius:7px;"
         "font-weight:600}.row{display:flex;gap:10px}.row>div{flex:1}small{color:#888}li{margin:6px 0}"
         ".x{background:#444;color:#eee;padding:4px 10px;margin:0 0 0 8px}</style></head><body>");
  h += "<h1>SKYWATCH</h1><small>firmware " FW_VERSION " &middot; uptime " + String(millis() / 60000) + " min</small>";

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
       "> Blank the screen at night (a button or touch shows it for 30 s)</label></fieldset>";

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
  if (server.hasArg("tz") && server.arg("tz").length() > 2) strlcpy(cfg.tz, server.arg("tz").c_str(), sizeof cfg.tz);
  saveSettings();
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
// Display
// ================================================================
const uint32_t TFT_SPI_HZ = 10000000;     // safe for breadboard jumpers + WiFi noise

void startDisplay() {
  tft.begin(TFT_SPI_HZ);
  tft.setRotation(1);
  tft.fillScreen(BG);
}

void displayKeepAlive() {
  uint8_t px = 0x55;
  tft.sendCommand(ILI9341_SLPOUT);
  tft.sendCommand(ILI9341_NORON);
  tft.sendCommand(ILI9341_INVOFF);
  tft.sendCommand(ILI9341_PIXFMT, &px, 1);
  tft.setRotation(1);
  tft.sendCommand(ILI9341_DISPON);
}


void textAt(int x, int y, int size, uint16_t c, const char *s) {
  tft.setTextSize(size);
  tft.setTextColor(c);
  tft.setCursor(x, y);
  tft.print(s);
}

void textPad(int x, int y, int size, uint16_t c, const char *s, int width) {
  tft.setTextSize(size);
  tft.setTextColor(c, BG);
  tft.setCursor(x, y);
  tft.print(s);
  for (int n = strlen(s); n < width; n++) tft.print(' ');
}

void textRight(int xRight, int y, int size, uint16_t c, const char *s) {
  textAt(xRight - strlen(s) * 6 * size, y, size, c, s);
}

void fmtThousands(char *out, int v) {
  if (v >= 1000) sprintf(out, "%d,%03d", v / 1000, v % 1000);
  else sprintf(out, "%d", v);
}

void drawPlaneIcon(Adafruit_GFX &g, int x, int y, uint16_t c, bool right) {
  auto X = [&](int dx) { return right ? x + dx : x + 30 - dx; };
  g.fillRect(right ? x : x + 6, y - 2, 24, 5, c);
  g.fillTriangle(X(24), y - 2, X(24), y + 2, X(30), y, c);
  g.fillTriangle(X(10), y - 2, X(16), y - 2, X(6), y - 14, c);
  g.fillTriangle(X(10), y + 2, X(16), y + 2, X(6), y + 14, c);
  g.fillTriangle(X(0), y - 2, X(5), y - 2, X(-2), y - 8, c);
  g.fillTriangle(X(0), y + 2, X(5), y + 2, X(-2), y + 8, c);
}

void drawCloud(Adafruit_GFX &g, int x, int y, uint16_t c) {
  g.fillCircle(x, y, 6, c);
  g.fillCircle(x + 8, y - 4, 8, c);
  g.fillCircle(x + 18, y, 6, c);
  g.fillRect(x, y, 18, 6, c);
}

const int LANE_Y = 150, LANE_H = 32;
GFXcanvas16 lane(320, LANE_H);

// ---- UI state (core 1 only) ----
enum Page { PAGE_MAIN, PAGE_INFO };
int  page = PAGE_MAIN;
uint32_t pageSince = 0;
int  selIdx = -1;
char selHex[8] = "";
uint32_t selSince = 0, pinUntil = 0;
Route selRoute;
bool selRouteLoaded = false;
int  shownRouteKey = -1;
char beeped[8][8];
int  beepNext = 0;
char toastText[40] = "";
uint32_t toastUntil = 0;
bool forceRedraw = true;
uint32_t wakeUntil = 0;           // night-off: temporarily on after a button press

bool alreadyBeeped(const char *hex) {
  for (auto &b : beeped) if (strcmp(b, hex) == 0) return true;
  return false;
}

int findHex(const char *hex) {
  for (int i = 0; i < view.n; i++) if (strcmp(view.p[i].hex, hex) == 0) return i;
  return -1;
}

bool chimeAllowed() {
  return cfg.sound && !standby && !inHours(localHour(), cfg.quietFrom, cfg.quietTo);
}

void selectPlane(int idx, uint32_t now) {
  selIdx = idx;
  if (idx < 0) { selHex[0] = 0; return; }
  if (strcmp(selHex, view.p[idx].hex) != 0) {
    strcpy(selHex, view.p[idx].hex);
    selSince = now;
    selRouteLoaded = false;
  }
}

void choosePlane(uint32_t now) {
  int best = -1;
  float bestScore = 1e9;
  for (int i = 0; i < view.n; i++) {
    Geo g = predict(view.p[i], now);
    if (g.age > STALE_S) continue;
    float c = closeness(g);
    if (c > cfg.nearbyKm) continue;
    float score = c + 0.05 * g.dist;
    if (score < bestScore) { bestScore = score; best = i; }
    if (g.dist <= cfg.overheadKm && !alreadyBeeped(view.p[i].hex)) {
      strcpy(beeped[beepNext], view.p[i].hex);
      beepNext = (beepNext + 1) % 8;
      if (chimeAllowed()) chime();
    }
  }
  int cur = selHex[0] ? findHex(selHex) : -1;
  if (cur >= 0) {
    Geo g = predict(view.p[cur], now);
    float c = closeness(g);
    bool pinned = now < pinUntil && g.age <= STALE_S;
    bool stillRelevant = g.age <= STALE_S && c <= cfg.nearbyKm + 1.0;
    float curScore = c + 0.05 * g.dist;
    bool clearlyBetter = best >= 0 && best != cur && bestScore < curScore - 1.0 && now - selSince > 8000;
    if (pinned || (stillRelevant && !clearlyBetter)) { selIdx = cur; return; }
  }
  selectPlane(best, now);
}

// Button A tap: jump to the next plane in range
void nextPlane(uint32_t now) {
  int idx[MAXP];
  float sc[MAXP];
  int n = 0;
  for (int i = 0; i < view.n; i++) {
    Geo g = predict(view.p[i], now);
    if (g.age > STALE_S || closeness(g) > cfg.nearbyKm) continue;
    idx[n] = i;
    sc[n] = closeness(g) + 0.05 * g.dist;
    n++;
  }
  for (int a = 0; a < n; a++)
    for (int b = a + 1; b < n; b++)
      if (sc[b] < sc[a]) { float t = sc[a]; sc[a] = sc[b]; sc[b] = t; int u = idx[a]; idx[a] = idx[b]; idx[b] = u; }
  if (n <= 1) { snprintf(toastText, sizeof toastText, n ? "Only one plane nearby" : "No planes nearby"); toastUntil = now + 2000; return; }
  int pos = 0;
  for (int k = 0; k < n; k++) if (idx[k] == selIdx) pos = k;
  selectPlane(idx[(pos + 1) % n], now);
  pinUntil = now + 30000;
  snprintf(toastText, sizeof toastText, "Plane %d of %d", (pos + 1) % n + 1, n);
  toastUntil = now + 2000;
}

void drawMenuBar() {
  tft.fillRect(0, 0, 320, 20, BAR);
  textAt(8, 6, 1, ILI9341_BLACK, "SKYWATCH");
  if (!cfg.sound) textAt(64, 6, 1, ILI9341_BLACK, "[muted]");
}

void drawMenuRight(uint32_t now) {
  char buf[28];
  int inRange = 0;
  for (int i = 0; i < view.n; i++) if (predict(view.p[i], now).dist <= cfg.nearbyKm) inRange++;
  snprintf(buf, sizeof buf, "%d near / %d tracked", inRange, view.n);
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_BLACK, BAR);
  tft.setCursor(150, 6);
  tft.printf("%27s", buf);
}

void drawToast() {
  tft.fillRect(0, 0, 320, 20, ACCENT);
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_BLACK);
  tft.setCursor(8, 6);
  tft.print(toastText);
}

void drawCard(uint32_t now) {
  tft.fillRect(0, 21, 320, LANE_Y - 21, BG);
  tft.fillRect(0, 184, 320, 56, BG);

  if (selIdx < 0) {
    textAt(12, 36, 3, ACCENT, "CLEAR SKIES");
    char buf[48];
    snprintf(buf, sizeof buf, "Nothing within %.0f km", cfg.nearbyKm);
    textAt(12, 70, 1, FG, buf);
    snprintf(buf, sizeof buf, "Location: %s", view.loc);
    textAt(12, 134, 1, DIM, buf);
    return;
  }

  const Plane &f = view.p[selIdx];
  const Route &r = selRoute;
  bool haveInfo = selRouteLoaded && (r.iataCs[0] || r.airline[0]);
  const char *cs = (haveInfo && r.iataCs[0]) ? r.iataCs : (f.callsign[0] ? f.callsign : f.reg);
  textAt(12, 28, 3, ACCENT, cs[0] ? cs : f.hex);
  if (f.type[0]) textRight(308, 32, 2, FG, f.type);

  char line[48];
  const char *airline = !selRouteLoaded ? "Looking up..." : (haveInfo && r.airline[0]) ? r.airline : "Airline unknown";
  trimCopy(line, airline, 27);
  textAt(12, 58, 2, (haveInfo && r.airline[0]) ? FG : DIM, line);

  if (selRouteLoaded) {
    RouteView rv = decideRoute(r, f);
    shownRouteKey = rv.kind * 100 + rv.a * 10 + rv.b;
    const Apt *A = rv.a >= 0 ? &r.apt[rv.a] : nullptr;
    const Apt *B = rv.b >= 0 ? &r.apt[rv.b] : nullptr;
    if (rv.kind == 1) {
      snprintf(line, sizeof line, "%s > %s", A->code, B->code);
      textAt(12, 82, 4, FG, line);
      snprintf(line, sizeof line, "%.14s  ->  %.14s", A->city, B->city);
      textAt(12, 118, 1, BAR, line);
    } else if (rv.kind == 2) {
      snprintf(line, sizeof line, "? > %s", A->code);
      textAt(12, 82, 4, FG, line);
      snprintf(line, sizeof line, "Arriving %.16s (origin unsure)", A->city);
      textAt(12, 118, 1, BAR, line);
    } else if (rv.kind == 3) {
      snprintf(line, sizeof line, "%s > ?", A->code);
      textAt(12, 82, 4, FG, line);
      snprintf(line, sizeof line, "Departed %.16s (destination unsure)", A->city);
      textAt(12, 118, 1, BAR, line);
    } else {
      textAt(12, 86, 2, DIM, "Route unknown");
      if (r.known) textAt(12, 110, 1, DIM, "(database route didn't match this flight)");
    }
    Serial.printf("Route %s: claimed", f.callsign);
    for (int i = 0; i < r.nLeg; i++) Serial.printf(" %s-%s", r.apt[r.legA[i]].code, r.apt[r.legB[i]].code);
    Serial.printf(" | alt %d vr %d trk %.0f -> %s\n", f.alt, f.vrate, f.track,
                  rv.kind == 1 ? "full route" : rv.kind == 2 ? "arriving" : rv.kind == 3 ? "departed" : "unknown");
  }

  snprintf(line, sizeof line, "%.26s  %s", f.desc[0] ? f.desc : "Aircraft", f.reg);
  textAt(12, 134, 1, DIM, line);
  textAt(12, 188, 1, DIM, "ALT ft");
  textAt(122, 188, 1, DIM, "SPEED km/h");
  textAt(232, 188, 1, DIM, "DIST km");
}

void drawLive(uint32_t now) {
  char t[48], v[16];
  if (selIdx < 0) {
    if (view.netState != NET_ONLINE) {
      if (view.netState == NET_CONNECTING) snprintf(t, sizeof t, "Connecting to %.24s...", view.ssid);
      else strcpy(t, "No known WiFi nearby - retrying");
    } else {
      float bestD = 1e9;
      int bi = -1;
      for (int i = 0; i < view.n; i++) {
        Geo g = predict(view.p[i], now);
        if (g.age <= STALE_S && g.dist < bestD) { bestD = g.dist; bi = i; }
      }
      if (bi >= 0) {
        Geo g = predict(view.p[bi], now);
        const Plane &p = view.p[bi];
        snprintf(t, sizeof t, "Nearest: %s %.1f km %s", p.callsign[0] ? p.callsign : p.hex, g.dist, compass(g.bearing));
      } else strcpy(t, view.lastOkMs ? "No planes in the area" : "Getting plane data...");
    }
    textPad(12, 86, 1, DIM, t, 48);
    return;
  }
  const Plane &f = view.p[selIdx];
  Geo g = predict(f, now);
  fmtThousands(v, f.alt);
  snprintf(t, sizeof t, "%s%s", v, f.vrate > 300 ? "^" : f.vrate < -300 ? "v" : "");
  textPad(12, 200, 2, FG, t, 8);
  snprintf(t, sizeof t, "%d", (int)(f.gs * 1.852));
  textPad(122, 200, 2, FG, t, 8);
  snprintf(t, sizeof t, "%.1f", g.dist);
  textPad(232, 200, 2, g.dist <= cfg.overheadKm ? ACCENT : FG, t, 7);

  uint16_t c;
  if (g.dist <= cfg.overheadKm) {
    snprintf(t, sizeof t, "OVERHEAD - look %s, %d deg up", compass(g.bearing), (int)g.elev);
    c = ACCENT;
  } else if (g.tcpa > 0 && g.tcpa <= cfg.lookaheadS && g.dcpa < g.dist) {
    snprintf(t, sizeof t, "Coming: closest %.1f km in %d:%02d", g.dcpa, (int)g.tcpa / 60, (int)g.tcpa % 60);
    c = WARN;
  } else {
    snprintf(t, sizeof t, "Moving away, %s of you", compass(g.bearing));
    c = DIM;
  }
  textPad(8, 228, 1, c, t, 38);
}

void drawFreshness(uint32_t now) {
  char t[20];
  uint16_t c;
  if (view.netState == NET_CONNECTING) { strcpy(t, "WiFi..."); c = WARN; }
  else if (view.netState == NET_OFFLINE) { strcpy(t, "no WiFi"); c = BAD; }
  else if (view.lastOkMs == 0) { strcpy(t, "loading..."); c = DIM; }
  else {
    uint32_t age = (now - view.lastOkMs) / 1000;
    if (age <= 10) { strcpy(t, "LIVE"); c = GOOD; }
    else { snprintf(t, sizeof t, "%lus old", (unsigned long)age); c = age > 30 ? BAD : WARN; }
  }
  tft.setTextSize(1);
  tft.setTextColor(c, BG);
  tft.setCursor(254, 228);
  tft.printf("%10s", t);
}

void drawPortalPage() {
  tft.fillRect(0, 21, 320, 219, BG);
  textAt(12, 30, 2, ACCENT, "WiFi setup");
  textAt(12, 58, 1, FG, "No known WiFi here. To add one:");
  textAt(12, 76, 1, FG, "1. On your phone, join WiFi:");
  textAt(24, 90, 2, FG, "Skywatch-Setup");
  textAt(12, 114, 1, FG, "2. A page opens (or visit 192.168.4.1)");
  textAt(12, 130, 1, FG, "3. 'Configure WiFi' > pick network > Save");
  textAt(12, 154, 1, DIM, "Only 2.4 GHz networks. Saved ones are kept.");
  textAt(12, 170, 1, DIM, "Retries known WiFi automatically in 5 min.");
  textAt(12, 196, 1, DIM, "Right button: cancel and retry now");
}

void drawInfoPage() {
  tft.fillRect(0, 21, 320, 219, BG);
  char b[64];
  textAt(12, 28, 2, ACCENT, "Info");
  snprintf(b, sizeof b, "WiFi:     %.24s (%d dBm)", view.ssid, WiFi.RSSI());
  textAt(12, 52, 1, FG, b);
  snprintf(b, sizeof b, "Settings: http://" HOSTNAME ".local");
  textAt(12, 66, 1, FG, b);
  snprintf(b, sizeof b, "      or: http://%s", view.ip);
  textAt(12, 78, 1, FG, b);
  snprintf(b, sizeof b, "Password: %s  (user: admin)", devicePw);
  textAt(12, 92, 1, ACCENT, b);
  snprintf(b, sizeof b, "Location: %.4f, %.4f", homeLat, homeLon);
  textAt(12, 108, 1, FG, b);
  snprintf(b, sizeof b, "          %s", locSource);
  textAt(12, 120, 1, DIM, b);
  snprintf(b, sizeof b, "Firmware %s, up %lu min, %u KB free", FW_VERSION, (unsigned long)(millis() / 60000), ESP.getFreeHeap() / 1024);
  textAt(12, 136, 1, DIM, b);
  textAt(12, 160, 1, BAR, "LEFT  tap: next plane    hold: standby");
  textAt(12, 174, 1, BAR, "RIGHT tap: sound on/off  hold: this page");
  textAt(12, 188, 1, BAR, "RIGHT hold 8s: add WiFi network");
  textAt(12, 202, 1, BAR, "BOTH  hold 10s: factory reset");
  textAt(12, 216, 1, BAR, "SCREEN tap: next plane   hold: this page");
  textAt(12, 222, 1, DIM, "Closes by itself in 30 s");
}

// ================================================================
// Buttons
// ================================================================
Btn btnA = { BTN_A, false, 0, false, false };
Btn btnB = { BTN_B, false, 0, false, false };

// returns 0 none, 1 tap, 2 hold 2 s, 3 hold 8 s
int readButton(Btn &b, uint32_t now) {
  bool down = digitalRead(b.pin) == LOW;
  int ev = 0;
  if (down && !b.down) { b.down = true; b.t0 = now; b.longFired = b.vlongFired = false; }
  else if (down && b.down) {
    if (!b.longFired && now - b.t0 > 2000) { b.longFired = true; ev = 2; }
    if (!b.vlongFired && now - b.t0 > 8000) { b.vlongFired = true; ev = 3; }
  } else if (!down && b.down) {
    b.down = false;
    if (now - b.t0 > 40 && !b.longFired) ev = 1;
  }
  return ev;
}

void toast(const char *msg, uint32_t now) {
  strlcpy(toastText, msg, sizeof toastText);
  toastUntil = now + 2000;
}

// The backlight is wired straight to 3V3, so "off" = black screen + no drawing.
bool screenBlank = false;
void setBlank(bool on) {
  if (on == screenBlank) return;
  screenBlank = on;
  tft.fillScreen(BG);
  if (!on) { drawMenuBar(); forceRedraw = true; }
}

void enterStandby(bool on) {
  standby = on;
  if (!on) wakeUntil = millis() + 30000;
  setBlank(on);
}

void wakeScreen(uint32_t now) {
  standby = false;
  wakeUntil = now + 30000;
  setBlank(false);
  click();
}

void handleButtons(uint32_t now) {
  int a = readButton(btnA, now);
  int b = readButton(btnB, now);

  // both held 10 s: factory reset
  if (btnA.down && btnB.down) {
    uint32_t held = now - max(btnA.t0, btnB.t0);
    if (held > 3000) {
      char m[40];
      snprintf(m, sizeof m, "Factory reset in %lu s - release to cancel", (unsigned long)(10 - min<uint32_t>(held / 1000, 10)));
      toast(m, now);
    }
    if (held > 10000) { toast("Resetting...", now); drawToast(); factoryReset(); }
    return;
  }
  if (!a && !b) return;

  // any press wakes the screen first
  if (screenBlank && (a == 1 || b == 1)) { wakeScreen(now); return; }

  if (a == 1) { click(); if (page == PAGE_INFO) { page = PAGE_MAIN; forceRedraw = true; } else nextPlane(now); }
  if (a == 2) { click(); enterStandby(!standby); }
  if (b == 1) {
    click();
    if (view.netState == NET_PORTAL) { portalCancel = true; return; }
    cfg.sound = !cfg.sound;
    saveSettings();
    toast(cfg.sound ? "Sound on" : "Sound off", now);
    drawMenuBar();
  }
  if (b == 2) {
    click();
    page = page == PAGE_INFO ? PAGE_MAIN : PAGE_INFO;
    pageSince = now;
    forceRedraw = true;
    toast("Keep holding 6 s more to add WiFi", now);
  }
  if (b == 3) {
    buzz(800, 200);
    page = PAGE_MAIN;
    portalRequest = true;
    toast("Opening WiFi setup...", now);
  }
}

// ================================================================
// Touch (XPT2046 on the display board, shares the display's SPI bus)
// Tap = next plane / close info page, hold 1.5 s = info page,
// any touch wakes a blank screen. Raw positions are logged on serial
// (used later to calibrate on-screen touch areas).
// ================================================================
static int16_t bestTwoAvg(int16_t a, int16_t b, int16_t c) {
  int16_t ab = abs(a - b), ac = abs(a - c), bc = abs(b - c);
  if (ab <= ac && ab <= bc) return (a + b) / 2;
  if (ac <= ab && ac <= bc) return (a + c) / 2;
  return (b + c) / 2;
}

// Returns pressure (0 = not touched) and raw x / y (0-4095)
int readTouchRaw(int16_t &rx, int16_t &ry) {
  if (digitalRead(TOUCH_IRQ) == HIGH) return 0;      // cheap check, no SPI traffic
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(TOUCH_CS, LOW);
  SPI.transfer(0xB1);
  int16_t z1 = SPI.transfer16(0xC1) >> 3;
  int z = z1 + 4095;
  int16_t z2 = SPI.transfer16(0x91) >> 3;
  z -= z2;
  int16_t d[6];
  SPI.transfer16(0x91);                               // first reading is noisy
  d[0] = SPI.transfer16(0xD1) >> 3;
  d[1] = SPI.transfer16(0x91) >> 3;
  d[2] = SPI.transfer16(0xD1) >> 3;
  d[3] = SPI.transfer16(0x91) >> 3;
  d[4] = SPI.transfer16(0xD0) >> 3;                   // last one powers down
  d[5] = SPI.transfer16(0) >> 3;
  digitalWrite(TOUCH_CS, HIGH);
  SPI.endTransaction();
  if (z < 300) return 0;
  rx = bestTwoAvg(d[0], d[2], d[4]);
  ry = bestTwoAvg(d[1], d[3], d[5]);
  return z;
}

void handleTouch(uint32_t now) {
  static bool down = false, held = false;
  static uint32_t t0 = 0, lastPoll = 0, lastSeen = 0;
  if (now - lastPoll < 25) return;
  lastPoll = now;

  int16_t x = 0, y = 0;
  if (readTouchRaw(x, y)) {
    lastSeen = now;
    if (!down) {
      down = true; held = false; t0 = now;
      Serial.printf("Touch raw %d,%d\n", x, y);
    } else if (!held && !screenBlank && now - t0 > 1500) {
      held = true;
      click();
      page = page == PAGE_INFO ? PAGE_MAIN : PAGE_INFO;
      pageSince = now;
      forceRedraw = true;
    }
    return;
  }
  if (down && now - lastSeen > 80) {                  // released (ignores short dropouts)
    down = false;
    if (held || lastSeen - t0 < 30) return;
    if (screenBlank) { wakeScreen(now); return; }
    click();
    if (page == PAGE_INFO) { page = PAGE_MAIN; forceRedraw = true; }
    else nextPlane(now);
  }
}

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
      tft.fillScreen(BG);
      textAt(12, 100, 2, ACCENT, "Updating firmware...");
    });
    ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
      tft.fillRect(12, 130, (int)(296.0 * done / total), 10, ACCENT);
    });
    ArduinoOTA.onEnd([]() { textAt(12, 150, 1, GOOD, "Done - restarting"); });
    ArduinoOTA.onError([](ota_error_t e) {
      textAt(12, 150, 1, BAD, "Update failed - restarting");
      delay(1500);
      ESP.restart();
    });
    ArduinoOTA.begin();                       // also starts mDNS "skywatch.local"

    server.on("/", HTTP_GET, handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.on("/wifiadd", HTTP_POST, handleWifiAdd);
    server.on("/wifidel", HTTP_POST, handleWifiDel);
    server.on("/restart", HTTP_POST, handleRestart);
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
  Serial.printf("\nSKYWATCH %s start, reset reason %d%s\n", FW_VERSION, why,
                why == ESP_RST_BROWNOUT ? " (POWER DIP)" : "");

  lock = xSemaphoreCreateMutex();
  loadSettings();
  loadWifiList();
  loadDevicePassword();
  loadSavedLocation();
  memset(&shared, 0, sizeof shared);
  memset(beeped, 0, sizeof beeped);
  strlcpy(shared.loc, homeKnown ? locSource : "searching...", sizeof shared.loc);
  shared.netState = NET_CONNECTING;
  setenv("TZ", cfg.tz, 1);
  tzset();

  startDisplay();
  drawMenuBar();
  textAt(12, 60, 3, ACCENT, "SKYWATCH");
  textAt(12, 94, 1, DIM, "v" FW_VERSION "  -  starting");
  if (why == ESP_RST_BROWNOUT) textAt(12, 110, 1, BAD, "Restarted after a power dip");

  // Backup: hold BOOT during start to forget all WiFi networks
  for (int i = 0; i < 15; i++) {
    if (digitalRead(BOOT_BTN) == LOW) {
      xSemaphoreTake(lock, portMAX_DELAY);
      wifiCount = 0;
      saveWifiList();
      xSemaphoreGive(lock);
      WiFi.disconnect(true, true);
      buzz(800, 300);
      textAt(12, 126, 1, WARN, "WiFi list cleared");
      break;
    }
    delay(100);
  }

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  netHeartbeat = millis();
  xTaskCreatePinnedToCore(netTask, "net", 16384, nullptr, 1, nullptr, 0);

  tft.fillScreen(BG);
  drawMenuBar();
  enableLoopWDT();
}

void loop() {
  static uint32_t lastSeq = 0xFFFFFFFF, lastTick = 0, lastLocSeq = 0;
  static uint32_t lastKeep = 0, lastRepaint = 0, lastRestart = 0, lastLight = 0;
  static char shownHex[8] = "-";
  static bool shownRoute = false, toastShown = false;
  static int shownNet = -1;
  static int x = -40, cloudX = 0;
  uint32_t now = millis();

  serviceNetwork();
  if (otaActive) return;
  handleButtons(now);

  // Watchdog for the network task
  if (now - netHeartbeat > 180000) { Serial.println("Network task stuck - restarting"); delay(200); ESP.restart(); }

  // Daily fresh start at 4 am (if running > 20 h)
  if (now > 20UL * 3600 * 1000 && localHour() == 4) { Serial.println("Daily restart"); delay(200); ESP.restart(); }

  xSemaphoreTake(lock, portMAX_DELAY);
  bool fresh = shared.seq != lastSeq;
  if (fresh) { memcpy(&view, &shared, sizeof view); lastSeq = shared.seq; }
  xSemaphoreGive(lock);
  if (view.locSeq != lastLocSeq) { lastLocSeq = view.locSeq; forceRedraw = true; }

  handleTouch(now);

  // Blank screen: standby, or night-off (a press / touch shows it for 30 s)
  if (now - lastLight > 1000) {
    lastLight = now;
    bool night = inHours(localHour(), cfg.dimFrom, cfg.dimTo);
    setBlank(standby || (night && cfg.nightOff && now > wakeUntil));
  }
  if (screenBlank) { shownNet = -1; delay(20); return; }

  // Setup portal page
  if (view.netState == NET_PORTAL) {
    if (shownNet != NET_PORTAL) { drawMenuBar(); drawPortalPage(); shownNet = NET_PORTAL; }
    if (now - lastKeep > 1000) { lastKeep = now; displayKeepAlive(); }
    if (toastUntil > now && !toastShown) { drawToast(); toastShown = true; }
    delay(20);
    return;
  }
  if (shownNet == NET_PORTAL) forceRedraw = true;
  shownNet = view.netState;

  // Info page (auto-closes after 30 s)
  if (page == PAGE_INFO) {
    if (now - pageSince > 30000) { page = PAGE_MAIN; forceRedraw = true; }
    else if (forceRedraw) { drawInfoPage(); forceRedraw = false; }
  }

  if (page == PAGE_MAIN && (now - lastTick >= 250 || fresh)) {
    lastTick = now;
    choosePlane(now);
    if (selIdx >= 0 && !selRouteLoaded) {
      xSemaphoreTake(lock, portMAX_DELAY);
      selRouteLoaded = cachedRoute(view.p[selIdx].callsign, selRoute);
      xSemaphoreGive(lock);
      if (!view.p[selIdx].callsign[0]) { selRouteLoaded = true; memset(&selRoute, 0, sizeof selRoute); }
    }
    static uint32_t lastRouteCheck = 0;
    if (selIdx >= 0 && selRouteLoaded && now - lastRouteCheck > 5000) {
      lastRouteCheck = now;
      RouteView rv = decideRoute(selRoute, view.p[selIdx]);
      if (rv.kind * 100 + rv.a * 10 + rv.b != shownRouteKey) forceRedraw = true;
    }
    const char *hexNow = selIdx >= 0 ? selHex : "";
    if (forceRedraw || strcmp(hexNow, shownHex) != 0 || selRouteLoaded != shownRoute) {
      if (strcmp(hexNow, shownHex) != 0) x = -40;
      drawCard(now);
      strcpy(shownHex, hexNow);
      shownRoute = selRouteLoaded;
      forceRedraw = false;
    }
    drawLive(now);
    if (toastUntil <= now) drawMenuRight(now);
    drawFreshness(now);
  }

  // Toast on the menu bar
  if (toastUntil > now) { drawToast(); toastShown = true; }
  else if (toastShown) { toastShown = false; drawMenuBar(); if (page == PAGE_MAIN) drawMenuRight(now); }

  // Display self-repair
  if (now - lastKeep > 1000) { lastKeep = now; displayKeepAlive(); }
  if (now - lastRestart > 600000) {
    lastRestart = lastRepaint = now;
    startDisplay();
    drawMenuBar();
    forceRedraw = true;
  } else if (now - lastRepaint > 60000) {
    lastRepaint = now;
    drawMenuBar();
    forceRedraw = true;
  }

  // Animation lane
  lane.fillScreen(SKY);
  if (page == PAGE_MAIN && selIdx >= 0) {
    const Plane &f = view.p[selIdx];
    bool right = f.track < 180;
    int speed = constrain((int)(f.gs / 120), 1, 5);
    int px = right ? x : 320 - 30 - x;
    drawPlaneIcon(lane, px, LANE_H / 2, FG, right);
    x += speed;
    if (x > 350) x = -40;
  } else {
    cloudX = (cloudX + 1) % 400;
    drawCloud(lane, 360 - cloudX - 40, 16, CLOUD);
    drawCloud(lane, (560 - cloudX) % 400 - 40, 20, CLOUD);
  }
  if (page == PAGE_MAIN) tft.drawRGBBitmap(0, LANE_Y, lane.getBuffer(), 320, LANE_H);
  delay(16);
}

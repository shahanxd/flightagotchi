// model.h - the data model shared by the firmware and the desktop simulator
// (tools/sim): pins, settings, plane / route types and the geometry helpers.
#pragma once

#define FW_VERSION "0.11.1"
#define HOSTNAME   "skywatch"

// ---------------- Pins ----------------
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST   4
#define TOUCH_CS  22
#define TOUCH_IRQ 27
#define TOUCH_CLK 14   // touch has its own SPI bus, so no pin feeds two wires
#define TOUCH_DIN 13
#define TOUCH_DO  19
#define BUZZER   21
#define BTN_A    16
#define BTN_B    17
#define BTN_A_GND 25   // held LOW: a ground pin of its own for each button
#define BTN_B_GND 26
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
const float TERM_KM = 60;

// ---------------- Types ----------------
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

float homeLat = 0, homeLon = 0;

// ---------------- Geometry ----------------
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


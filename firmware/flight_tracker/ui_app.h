// ui_app.h - everything on core 1: choosing the plane, the choreography
// (eyes jump into the plane, the boarding pass prints), the mascot's moods,
// touch, buttons, serial commands and screenshots.
#pragma once
#include "ui_core.h"
#include "planes_info.h"
#include "sound.h"
#include "logbook.h"
#include "ui_sky.h"
#include "ui_face.h"
#include "ui_scene.h"

// ================================================================
// Display
// ================================================================
uint32_t tftSpiHz() { return (uint32_t)constrain(cfg.spiMHz, 8, 40) * 1000000UL; }

void startDisplay() {
  tft.begin(tftSpiHz());
  tft.setRotation(1);
  tft.cp437(true);
  tft.fillScreen(C_BLACK);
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

// ================================================================
// State
// ================================================================
enum Page { PAGE_MAIN, PAGE_LOG, PAGE_INFO, PAGE_CAL };
enum PanelMode { PM_IDLE, PM_PASS };
enum EyesAt { AT_PANEL, AT_FLYING, AT_PLANE };
enum Phase { PH_IDLE, PH_LIFT, PH_PRINT, PH_TRACK, PH_UNPRINT, PH_DROP };

int page = PAGE_MAIN, shownPage = -1;
uint32_t pageSince = 0;
int panelMode = PM_IDLE, eyesAt = AT_PANEL, phase = PH_IDLE;
uint32_t phaseT0 = 0, revealT0 = 0, revealMs = 420;
int  selIdx = -1;
char selHex[8] = "";
uint32_t selSince = 0, pinUntil = 0;
Route selRoute;
bool selRouteLoaded = false;
char toastText[44] = "";
uint32_t toastUntil = 0;
bool forceRedraw = true;
uint32_t wakeUntil = 0;
bool screenBlank = false;
uint32_t wxPopUntil = 0;
uint32_t lastPlaneSeen = 0;
float uiFps = 0;
char tagText[40] = "";
bool tagHot = false;
uint32_t flapSince = 0, popT0 = 0, hopT0 = 0;
char planeHex[8] = "", flownHex[8] = "";

struct Focus {
  bool on = false, demo = false;
  Plane p;
  Geo g;
  float s = 0, cross = 0;         // along-track km (negative = still coming), sideways km
  int kind = K_UNKNOWN, airline = -1;
  bool cargo = false;
} fo;

struct CardText {
  char flight[12], airline[26], type[8], kind[24];
  char from[6], to[6], fromCity[20], toCity[20];
  char pre[4];
  int routeKind, kmToGo, etaMin;
  float progress;                 // 0..1 along the route, -1 unknown
} ct;

struct Demo { bool on = false; uint32_t t0 = 0; int step = 0; int kind = K_NARROW; int airline = -1; bool cargo = false; } demo;
const uint32_t DEMO_MS = 16000;

struct SkyOverride { bool on = false; int minute = 720, code = 0, cloud = 10, aqi = 40; float temp = 25; } skyOv;

int evMood = M_IDLE;
uint32_t evUntil = 0;
uint32_t gazeUntil = 0, nextSaccade = 0;
int pokeCount = 0;
uint32_t lastPoke = 0;

struct TouchCal { uint32_t magic; bool swap; float xa, xb, ya, yb; } tcal;
const uint32_t TCAL_MAGIC = 0x54434131;
int calStep = 0;
int16_t calRaw[3][2];
const int CAL_PT[3][2] = { { 30, 30 }, { 290, 30 }, { 30, 210 } };
bool touchCalibrated() { return tcal.magic == TCAL_MAGIC; }

#include "ui_screens.h"

// ================================================================
// Small helpers
// ================================================================
bool chimeAllowed() {
  return cfg.sound && !standby && !inHours(localHour(), cfg.quietFrom, cfg.quietTo);
}

void toast(const char *msg, uint32_t now) {
  strlcpy(toastText, msg, sizeof toastText);
  toastUntil = now + 2200;
}

void faceEvent(int mood, uint32_t ms, uint32_t now) {
  evMood = mood;
  evUntil = now + ms;
}

void lookAt(float gx, float gy, uint32_t ms, uint32_t now) {
  fc.tgx = gx;
  fc.tgy = gy;
  gazeUntil = now + ms;
}

int findHex(const char *hex) {
  for (int i = 0; i < view.n; i++) if (strcmp(view.p[i].hex, hex) == 0) return i;
  return -1;
}

void alongTrack(const Plane &p, uint32_t now, float &s, float &cross) {
  float dt = clampf((int32_t)(now - p.tPos) / 1000.0f, 0, STALE_S);
  float kx = 111.320f * cosf(radians(homeLat)), ky = 110.574f;
  float x = (p.lon - homeLon) * kx, y = (p.lat - homeLat) * ky;
  float v = p.gs * 1.852f / 3600.0f;
  float vx = v * sinf(radians(p.track)), vy = v * cosf(radians(p.track));
  x += vx * dt;
  y += vy * dt;
  if (v < 1e-4f) { s = 0; cross = sqrtf(x * x + y * y); return; }
  s = (x * vx + y * vy) / v;
  cross = fabsf(x * vy - y * vx) / v;
}

int flyDir() { return (fo.p.track > 0 && fo.p.track < 180) ? 1 : -1; }

// ================================================================
// Choosing the plane to show
// ================================================================
void selectPlane(int idx, uint32_t now) {
  selIdx = idx;
  if (idx < 0) { selHex[0] = 0; return; }
  if (strcmp(selHex, view.p[idx].hex) != 0) {
    strcpy(selHex, view.p[idx].hex);
    selSince = now;
    selRouteLoaded = false;
  }
}

void celebrateNewAirline(int al, uint32_t now) {
  char m[44];
  snprintf(m, sizeof m, "New airline: %s!", AIRLINES[al].name);
  toast(m, now);
  faceEvent(M_NEW, 3200, now);
  play(S_NEW);
  uint16_t cols[] = { AIRLINES[al].color, AIRLINES[al].accent, C_WHITE, C_YELLOW };
  float x = panelMode == PM_PASS ? 30 : 160, y = panelMode == PM_PASS ? PANEL_Y + 28 : PANEL_Y + 30;
  burst(x, y, 18, P_CONFETTI, cols, 4, 140, 1100);
}

void choosePlane(uint32_t now) {
  int best = -1;
  float bestScore = 1e9;
  for (int i = 0; i < view.n; i++) {
    const Plane &p = view.p[i];
    Geo g = predict(p, now);
    if (g.age > STALE_S) continue;
    if (g.dist <= cfg.nearbyKm) {
      lastPlaneSeen = now;
      int kind = classify(p), al = airlineIndex(p);
      if (logPlane(p, kind, isCargo(p, al), al, g.dist)) celebrateNewAirline(al, now);
    }
    float c = closeness(g);
    if (c > cfg.nearbyKm) continue;
    float score = c + 0.05 * g.dist;
    if (score < bestScore) { bestScore = score; best = i; }
  }
  int cur = selHex[0] ? findHex(selHex) : -1;
  if (cur >= 0) {
    Geo g = predict(view.p[cur], now);
    float c = closeness(g);
    bool pinned = now < pinUntil && g.age <= STALE_S;
    bool stillRelevant = g.age <= STALE_S && c <= cfg.nearbyKm + 1.0;
    float curScore = c + 0.05 * g.dist;
    bool clearlyBetter = best >= 0 && best != cur && bestScore < curScore - 1.0 && now - selSince > 8000;
    bool busy = popT0 && now - popT0 < 4000;
    if (busy || pinned || (stillRelevant && !clearlyBetter)) { selIdx = cur; return; }
  }
  selectPlane(best, now);
}

void nextPlane(uint32_t now) {
  if (demo.on) { demo.on = false; toast("Demo stopped", now); return; }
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
  if (n <= 1) { toast(n ? "Only one plane nearby" : "No planes nearby", now); return; }
  int pos = 0;
  for (int k = 0; k < n; k++) if (idx[k] == selIdx) pos = k;
  selectPlane(idx[(pos + 1) % n], now);
  pinUntil = now + 30000;
  char m[32];
  snprintf(m, sizeof m, "Plane %d of %d", (pos + 1) % n + 1, n);
  toast(m, now);
}

// ---------------- demo flyover (for filming) ----------------
struct DemoStep { int kind; const char *airline; bool cargo; };
const DemoStep DEMO_STEPS[] = {
  { K_NARROW, "IGO", false }, { K_SUPER, "UAE", false }, { K_WIDE, "AIC", false }, { K_TURBOPROP, "LLR", false },
  { K_JUMBO, "DLH", false }, { K_HELI, "", false }, { K_WIDE, "FDX", true }, { K_FIGHTER, "MIL", false },
  { K_BIZJET, "", false }, { K_LIGHT, "", false }, { K_NARROW, "AKJ", false }, { K_MILTRANS, "MIL", false },
};
const int DEMO_N = sizeof(DEMO_STEPS) / sizeof(DEMO_STEPS[0]);

int airlineByIcao(const char *icao) {
  for (int i = 0; i < AIRLINE_COUNT; i++) if (!strcmp(AIRLINES[i].icao, icao)) return i;
  return -1;
}

void startDemo(int kind, int airline, bool cargo, uint32_t now) {
  demo.on = true;
  demo.t0 = now;
  demo.kind = kind;
  demo.airline = airline;
  demo.cargo = cargo;
  flownHex[0] = 0;
  page = PAGE_MAIN;
}

void startNextDemo(uint32_t now) {
  const DemoStep &d = DEMO_STEPS[demo.step % DEMO_N];
  demo.step++;
  startDemo(d.kind, d.airline[0] ? airlineByIcao(d.airline) : -1, d.cargo, now);
}

void demoPlane(uint32_t now) {
  static const char *TYPES[KIND_N] = { "A320", "C172", "AT76", "C68A", "A20N", "B789", "B748", "A388", "H145", "SU30", "C17" };
  static const char *DESCS[KIND_N] = { "Airbus A320", "Cessna 172", "ATR 72-600", "Cessna Latitude", "Airbus A320neo",
                                       "Boeing 787-9", "Boeing 747-8", "Airbus A380", "Airbus H145", "Sukhoi Su-30",
                                       "Boeing C-17" };
  static const int ALT[KIND_N] = { 12000, 3500, 9000, 21000, 14000, 33000, 36000, 35000, 1500, 9000, 16000 };
  static const int GS[KIND_N] = { 300, 105, 250, 420, 330, 480, 500, 490, 120, 520, 380 };
  Plane &p = fo.p;
  memset(&p, 0, sizeof p);
  snprintf(p.hex, sizeof p.hex, "demo%d", demo.step % 10);
  if (demo.airline >= 0 && strcmp(AIRLINES[demo.airline].icao, "MIL"))
    snprintf(p.callsign, sizeof p.callsign, "%s%d", AIRLINES[demo.airline].icao, 2026 + demo.step);
  else strcpy(p.callsign, demo.kind == K_FIGHTER || demo.kind == K_MILTRANS ? "IFC204" : "VTDMO");
  strcpy(p.type, TYPES[demo.kind]);
  strcpy(p.desc, DESCS[demo.kind]);
  strcpy(p.reg, "demo");
  p.alt = ALT[demo.kind];
  p.gs = GS[demo.kind];
  p.track = demo.step % 2 ? 90 : 270;
  p.vrate = demo.kind == K_NARROW ? -900 : 0;
  p.mil = demo.kind == K_FIGHTER || demo.kind == K_MILTRANS;
  float R = max(cfg.nearbyKm, 3.0f);
  float t = (now - demo.t0) / (float)DEMO_MS;
  fo.s = -R + 2 * R * t;
  fo.cross = 0.5f;
  fo.g.dist = sqrtf(fo.s * fo.s + fo.cross * fo.cross);
  fo.g.bearing = (fo.s < 0) == (p.track < 180) ? 270 : 90;
  fo.g.elev = degrees(atan2f(p.alt * 0.0003048f, max(fo.g.dist, 0.05f)));
  fo.g.tcpa = fo.s < 0 ? -fo.s / (p.gs * 1.852f / 3600) : 0;
  fo.g.dcpa = fo.cross;
  fo.g.age = 0;
  fo.on = true;
  fo.demo = true;
  fo.kind = demo.kind;
  fo.airline = demo.airline;
  fo.cargo = demo.cargo;
  if (now - demo.t0 > DEMO_MS) { demo.on = false; fo.on = selIdx >= 0; }
}

// Fills fo from the selected plane (or the demo) and works out the card text.
void buildFocus(uint32_t now) {
  if (demo.on) demoPlane(now);
  if (!demo.on) {
    if (selIdx < 0) { fo.on = false; return; }
    fo.on = true;
    fo.demo = false;
    fo.p = view.p[selIdx];
    fo.g = predict(fo.p, now);
    alongTrack(fo.p, now, fo.s, fo.cross);
    fo.kind = classify(fo.p);
    fo.airline = airlineIndex(fo.p);
    fo.cargo = isCargo(fo.p, fo.airline);
  }
  const Plane &p = fo.p;
  callsignPrefix(p.callsign, ct.pre);
  bool haveRoute = !fo.demo && selRouteLoaded;
  if (haveRoute && selRoute.iataCs[0]) strlcpy(ct.flight, selRoute.iataCs, sizeof ct.flight);
  else if (fo.demo && fo.airline >= 0 && strcmp(AIRLINES[fo.airline].iata, "--"))
    snprintf(ct.flight, sizeof ct.flight, "%s%d", AIRLINES[fo.airline].iata, 2026 + demo.step);
  else strlcpy(ct.flight, p.callsign[0] ? p.callsign : (p.reg[0] ? p.reg : p.hex), sizeof ct.flight);

  if (fo.airline >= 0) strlcpy(ct.airline, AIRLINES[fo.airline].name, sizeof ct.airline);
  else if (haveRoute && selRoute.airline[0]) strlcpy(ct.airline, selRoute.airline, sizeof ct.airline);
  else if (!fo.demo && !selRouteLoaded && p.callsign[0]) strcpy(ct.airline, "looking up");
  else strlcpy(ct.airline, p.desc[0] ? p.desc : "unknown", sizeof ct.airline);

  strlcpy(ct.type, p.type[0] ? p.type : "", sizeof ct.type);
  snprintf(ct.kind, sizeof ct.kind, "%s%s", fo.cargo ? "cargo " : "", KIND_NAME[fo.kind]);

  ct.routeKind = 0;
  ct.from[0] = ct.to[0] = ct.fromCity[0] = ct.toCity[0] = 0;
  ct.kmToGo = ct.etaMin = -1;
  ct.progress = -1;
  if (fo.demo) {
    strcpy(ct.from, "DEL"); strcpy(ct.to, "BOM");
    strcpy(ct.fromCity, "Delhi"); strcpy(ct.toCity, "Mumbai");
    ct.routeKind = 1;
    ct.progress = 0.12f + 0.25f * (now - demo.t0) / DEMO_MS;
    ct.kmToGo = 1080;
    ct.etaMin = (int)(1080 / (p.gs * 1.852f) * 60);
    return;
  }
  if (!haveRoute) return;
  RouteView rv = decideRoute(selRoute, p);
  ct.routeKind = rv.kind;
  const Apt *A = rv.a >= 0 ? &selRoute.apt[rv.a] : nullptr;
  const Apt *Bp = rv.b >= 0 ? &selRoute.apt[rv.b] : nullptr;
  if (rv.kind == 1) {
    strlcpy(ct.from, A->code, sizeof ct.from); strlcpy(ct.to, Bp->code, sizeof ct.to);
    strlcpy(ct.fromCity, A->city, sizeof ct.fromCity); strlcpy(ct.toCity, Bp->city, sizeof ct.toCity);
    float dA = distanceKm(p.lat, p.lon, A->lat, A->lon), dB = distanceKm(p.lat, p.lon, Bp->lat, Bp->lon);
    ct.progress = dA / max(1.0f, dA + dB);
    ct.kmToGo = (int)dB;
    float kmh = p.gs * 1.852f;
    if (dB > 250) kmh = max(kmh, 780.0f);          // still climbing: assume a normal cruise speed
    if (p.gs > 80) ct.etaMin = (int)(dB / kmh * 60) + (dB > 60 ? 12 : 3);   // + descent and approach
  } else if (rv.kind == 2) {
    strlcpy(ct.to, A->code, sizeof ct.to); strlcpy(ct.toCity, A->city, sizeof ct.toCity);
  } else if (rv.kind == 3) {
    strlcpy(ct.from, A->code, sizeof ct.from); strlcpy(ct.fromCity, A->city, sizeof ct.fromCity);
  }
}

void updateTag() {
  tagHot = false;
  if (!fo.on) { tagText[0] = 0; return; }
  if (fo.g.dist <= cfg.overheadKm || fabsf(fo.s) < 0.7f) { strcpy(tagText, "OVERHEAD! LOOK UP"); tagHot = true; }
  else if (fo.s < 0 && fo.g.tcpa > 0)
    snprintf(tagText, sizeof tagText, "CLOSEST %.1f KM IN %d:%02d", fo.g.dcpa, (int)fo.g.tcpa / 60, (int)fo.g.tcpa % 60);
  else snprintf(tagText, sizeof tagText, "%.1f KM %s, LEAVING", fo.g.dist, compass(fo.g.bearing));
}

// ================================================================
// Mood director
// ================================================================
int trackingMood() {
  if (fo.kind == K_FIGHTER) return M_DETERMINED;
  if (fo.p.mil) return M_SUSPICIOUS;
  if (fo.cargo) return M_CURIOUS;
  switch (fo.kind) {
    case K_JUMBO: case K_SUPER: return M_WOW;
    case K_LIGHT: return M_CUTE;
    case K_BIZJET: return M_SMUG;
    case K_HELI: return M_CURIOUS;
    case K_TURBOPROP: return M_HAPPY;
  }
  return M_FOCUS;
}

int reactionMood() {
  if (fo.kind == K_FIGHTER) return M_ALERT;
  if (fo.p.mil) return M_GRUMPY;
  if (fo.cargo) return M_CURIOUS;
  switch (fo.kind) {
    case K_JUMBO: case K_SUPER: return M_STAR;
    case K_WIDE: return M_WOW;
    case K_TURBOPROP: return M_LAUGH;
    case K_LIGHT: return M_LOVE;
    case K_BIZJET: return M_WINK;
    case K_HELI: return M_DIZZY;
  }
  return M_JOY;
}

bool sleepHours() { return inHours(localHour(), cfg.dimFrom, cfg.dimTo); }

int decideMood(uint32_t now) {
  if (evUntil > now) return evMood;
  if (eyesAt != AT_PANEL && fo.on) return trackingMood();
  if (view.netState == NET_OFFLINE || (view.netState == NET_CONNECTING && now > 90000)) return M_OFFLINE;
  if (sleepHours()) return now - lastPlaneSeen > 120000 ? M_ASLEEP : M_SLEEPY;
  if (sky.rain) return M_WET;
  if (sky.temp >= 38) return M_HOT;
  if (sky.temp <= 8) return M_COLD;
  if (sky.aqi >= 200 || sky.fog) return M_SQUINT;
  if (lastPlaneSeen && now - lastPlaneSeen > 15UL * 60 * 1000 && (now / 20000) % 3 == 0) return M_BORED;
  return M_IDLE;
}

void directFace(uint32_t now) {
  static bool wasSleep = false;
  bool sl = sleepHours();
  if (wasSleep && !sl) faceEvent(M_YAWN, 2600, now);
  wasSleep = sl;
  fc.mood = decideMood(now);
  fc.dim = sky.night;
  if (gazeUntil > now) return;
  if (eyesAt == AT_PLANE || eyesAt == AT_FLYING) {
    bool over = popT0 && now - popT0 < 2500;
    fc.tgx = over ? 0 : 0.35f;                      // look where it's going; at the top, look down at you
    fc.tgy = over ? 0.8f : 0;
    return;
  }
  if (fc.mood == M_ASLEEP || fc.mood == M_SLEEPY) { fc.tgx = 0; fc.tgy = 0.25f; return; }
  if (now > nextSaccade) {
    uint32_t r = esp_random();
    int what = r % 10;
    if (what < 2) { fc.tgx = -0.8f; fc.tgy = -1; }   // glance up at the clock
    else if (what < 3 && (sky.sunUp || sky.moonUp)) {
      fc.tgx = clampf(((sky.sunUp ? sky.sunX : sky.moonX) - SCR_W / 2) / 150.0f, -1, 1);
      fc.tgy = -1;
    } else {
      fc.tgx = ((int)(r >> 8) % 160 - 80) / 100.0f;
      fc.tgy = ((int)(r >> 16) % 110 - 50) / 100.0f;
    }
    nextSaccade = now + 1200 + (r >> 4) % 3200;
  }
}

void pokeFace(uint32_t now) {
  if (now - lastPoke > 4000) pokeCount = 0;
  pokeCount++;
  lastPoke = now;
  static const int PICK[] = { M_POKED, M_WINK, M_LAUGH, M_SHOCK, M_LOVE, M_HAPPY };
  int m = pokeCount >= 8 ? M_GRUMPY : pokeCount >= 5 ? M_DIZZY : PICK[esp_random() % 6];
  faceEvent(m, pokeCount >= 5 ? 2600 : 1600, now);
  const Tone *t = m == M_GRUMPY ? S_GRUMPY : (m == M_DIZZY || m == M_SHOCK) ? S_POKE3
                : (m == M_LAUGH || m == M_HAPPY) ? S_POKE2 : S_POKE1;
  sfx(t);
  if (m == M_LOVE) { uint16_t c[] = { C_RED, C_PINK }; burst(160, PANEL_Y + 20, 3, P_HEART, c, 2, 40, 900); }
}

// ================================================================
// Sky and plane placement
// ================================================================
void updateSkyInputs() {
  if (skyOv.on) {
    sky.minute = skyOv.minute; sky.code = skyOv.code; sky.cloud = skyOv.cloud;
    sky.aqi = skyOv.aqi; sky.temp = skyOv.temp;
    return;
  }
  struct tm t;
  if (getLocalTime(&t, 0)) sky.minute = t.tm_hour * 60 + t.tm_min;
  if (view.wx.ok) {
    sky.code = view.wx.code; sky.cloud = view.wx.cloud; sky.aqi = view.wx.aqi;
    sky.temp = view.wx.temp; sky.wind = view.wx.wind; sky.windDir = view.wx.windDir;
    if (view.wx.sunset > view.wx.sunrise) { sky.sunrise = view.wx.sunrise; sky.sunset = view.wx.sunset; }
  }
}

// x = how far along its pass the plane is (middle = closest point), y = altitude
void placePlane(uint32_t now) {
  static bool palNight = false;
  static int palKey = -1;
  if (!fo.demo) alongTrack(fo.p, now, fo.s, fo.cross);
  else demoPlane(now);
  int chibi = KIND_CHIBI[fo.kind];
  const ChibiDef &c = CHIBIS[chibi];
  int key = chibi * 1000 + fo.airline + (fo.cargo ? 500 : 0);
  if (key != palKey || palNight != sky.night || strcmp(planeHex, fo.p.hex)) {
    uint16_t tail = C_SOFT, acc = C_WHITE;
    if (fo.airline >= 0) { tail = AIRLINES[fo.airline].color; acc = AIRLINES[fo.airline].accent; }
    else if (ct.pre[0]) tail = prefixColour(ct.pre);
    if (tail == C_WHITE) tail = acc;
    setPlanePalette(plane, tail, acc, fo.cargo, fo.p.mil, sky.night);
    palKey = key;
    palNight = sky.night;
  }
  plane.chibi = chibi;
  plane.dir = flyDir();
  float R = max(cfg.nearbyKm, 3.0f);
  plane.cx = SCR_W / 2 + plane.dir * 150 * tanhf(fo.s / (R * 0.55f));
  float frac = powf(clampf(fo.p.alt / 38000.0f, 0, 1), 0.6f);
  float low = SKY_Y + SKY_H - 15 - c.h / 2.0f, high = SKY_Y + 4 + c.h / 2.0f;
  plane.cy = lerpf(low, high, frac) + sinf(now / 700.0f) * 1.5f;
  plane.scale = 1;
  if (popT0) {                                      // overhead: a big happy "pop"
    float u = (now - popT0) / 1500.0f;
    if (u >= 1) popT0 = 0;
    else plane.scale = 1 + 0.26f * (u < 0.35f ? easeOutBack(u / 0.35f) : 1 - easeInOut((u - 0.35f) / 0.65f));
  }
  if (hopT0) {                                      // tapped: a little hop
    float u = (now - hopT0) / 520.0f;
    if (u >= 1) hopT0 = 0;
    else plane.cy -= sinf(PI * u) * 12;
  }
  float halfH = c.h * plane.scale / 2;
  plane.cy = clampf(plane.cy, SKY_Y + halfH + 1, PANEL_Y - halfH - 1);
  plane.t = now;

  trail.on = fo.p.alt > 26000 && !sky.night && !sky.rain;
  trail.dir = plane.dir;
  trail.len = 80;
  trail.thick = 2;
  trail.tailX = (int)(plane.dir > 0 ? planeX0(plane) + 6 : planeX0(plane) + c.w * plane.scale - 6);
  trail.y = (int)(plane.cy - SKY_Y);
}

Rect trailRect() {
  if (!trail.on || !plane.on) return { 0, 0, 0, 0 };
  int a = trail.tailX, b = trail.tailX - trail.dir * trail.len;
  return { (int16_t)min(a, b), (int16_t)(trail.y + SKY_Y - 1), (int16_t)(max(a, b) + 1), (int16_t)(trail.y + SKY_Y + trail.thick + 2) };
}

void overheadMoment(uint32_t now, bool sound) {
  popT0 = now;
  strlcpy(flownHex, fo.p.hex, sizeof flownHex);
  faceEvent(reactionMood(), 3600, now);
  uint16_t tail = fo.airline >= 0 ? AIRLINES[fo.airline].color : C_SOFT;
  uint16_t cols[] = { C_WHITE, C_YELLOW, tail, C_WHITE };
  burst(plane.cx, plane.cy, 16, P_SPARK, cols, 4, 90, 900);
  if (sound) play(soundFor(fo.kind, fo.cargo));
}

void tapPlane(uint32_t now) {
  hopT0 = now;
  static const int M[] = { M_LAUGH, M_LOVE, M_JOY, M_WINK };
  int m = M[esp_random() % 4];
  faceEvent(m, 1600, now);
  uint16_t c[] = { C_RED, C_PINK, C_YELLOW, C_WHITE };
  burst(plane.cx, plane.cy - 12, 4, m == M_LOVE ? P_HEART : P_NOTE, c, 4, 45, 1000);
  sfx(S_HOP);
}

// ================================================================
// Choreography: idle <-> plane
// ================================================================
void startFlight(const Dock &a, const Dock &b, uint32_t ms, bool bounce, uint32_t now) {
  flight.on = true;
  flight.t0 = now;
  flight.ms = ms;
  flight.a = a;
  flight.b = b;
  flight.bounce = bounce;
  eyesAt = AT_FLYING;
}

void startReveal(int mode, uint32_t ms, uint32_t now) {
  panelMode = mode;
  revealT0 = now;
  revealMs = ms;
  revealY = PANEL_Y + 1;
}

void updatePhase(uint32_t now) {
  switch (phase) {
    case PH_IDLE:
      if (fo.on) {                                  // a plane arrives: the eyes jump into it
        plane.on = true;
        placePlane(now);
        strlcpy(planeHex, fo.p.hex, sizeof planeHex);
        startFlight(PANEL_DOCK, planeDock(plane), 650, false, now);
        markDirty(dockRect(PANEL_DOCK));
        if (wxPopUntil) { wxPopUntil = 0; markDirty(POPUP_RECT); }   // the plane takes the stage
        if (fo.demo) sfx(S_DOCK);
        phase = PH_LIFT;
        phaseT0 = now;
      }
      break;
    case PH_LIFT:
      flight.b = planeDock(plane);                  // follow the moving plane
      if (now - phaseT0 >= flight.ms) {
        eyesAt = AT_PLANE;
        plane.eyes = true;
        flight.on = false;
        flapSince = now;
        startReveal(PM_PASS, 420, now);
        phase = PH_PRINT;
        phaseT0 = now;
      }
      break;
    case PH_PRINT:
      if (!revealY) { phase = PH_TRACK; phaseT0 = now; }
      break;
    case PH_TRACK:
      if (!fo.on) {                                 // it leaves: keep it flying away as a ghost
        ghost = plane;
        plane.on = false;
        startReveal(PM_IDLE, 380, now);
        phase = PH_UNPRINT;
        phaseT0 = now;
      } else if (strcmp(planeHex, fo.p.hex)) {       // a different plane: puff, reprint
        uint16_t c[] = { C_WHITE, C_SOFT };
        burst(plane.cx, plane.cy, 8, P_PUFF, c, 2, 50, 600);
        strlcpy(planeHex, fo.p.hex, sizeof planeHex);
        flapSince = now;
        startReveal(PM_PASS, 300, now);
        phase = PH_PRINT;
      }
      break;
    case PH_UNPRINT:
      if (!revealY) {
        ghost.eyes = false;
        startFlight(planeDock(ghost), PANEL_DOCK, 600, true, now);
        if (fo.demo || demo.step) sfx(S_LAND);
        phase = PH_DROP;
        phaseT0 = now;
      }
      break;
    case PH_DROP:
      flight.a = ghost.on ? planeDock(ghost) : flight.a;
      if (now - phaseT0 >= flight.ms) {
        eyesAt = AT_PANEL;
        flight.on = false;
        faceEvent(M_HAPPY, 900, now);
        markDirty(dockRect(PANEL_DOCK));
        phase = PH_IDLE;
      }
      break;
  }
  if (revealY) {                                    // advance the "printing" reveal
    int prev = revealY;
    int y = PANEL_Y + (int)((now - revealT0) * PANEL_H / max<uint32_t>(1, revealMs));
    if (y >= SCR_H) {
      revealY = 0;
      markDirty({ 0, (int16_t)(prev - 3), SCR_W, SCR_H });
    } else {
      revealY = y;
      markDirty({ 0, (int16_t)(prev - 3), SCR_W, (int16_t)y });
    }
  }
  if (ghost.on) {                                   // the leaving plane drifts off screen
    ghost.cx += ghost.dir * 2.6f;
    ghost.cy -= 0.25f;
    ghost.t = now;
    Rect r = planeRect(ghost);
    if (r.x1 < 0 || r.x0 > SCR_W) ghost.on = false;
  }
  // the big moment: closest point
  if (phase == PH_TRACK && fo.on && strcmp(flownHex, fo.p.hex) && fo.s > -0.5f && fo.s < 1.5f && fo.cross <= cfg.nearbyKm)
    overheadMoment(now, fo.demo || fo.cross <= cfg.overheadKm);
}

// ================================================================
// Touch (XPT2046) with calibration and gestures
// ================================================================
void loadTouchCal() {
  memset(&tcal, 0, sizeof tcal);
  Preferences p;
  if (p.begin("touch", true)) {
    if (p.getBytesLength("c") == sizeof tcal) p.getBytes("c", &tcal, sizeof tcal);
    p.end();
  }
}

bool touchToScreen(int16_t rx, int16_t ry, int &sx, int &sy) {
  if (!touchCalibrated()) return false;
  float a = tcal.swap ? ry : rx, b = tcal.swap ? rx : ry;
  sx = constrain((int)((a - tcal.xa) * SCR_W / (tcal.xb - tcal.xa)), 0, SCR_W - 1);
  sy = constrain((int)((b - tcal.ya) * SCR_H / (tcal.yb - tcal.ya)), 0, SCR_H - 1);
  return true;
}

void goPage(int p, uint32_t now) {
  page = p;
  pageSince = now;
  forceRedraw = true;
}

void startCalibration(uint32_t now) {
  goPage(PAGE_CAL, now);
  calStep = 0;
}

void calibrationPoint(int16_t rx, int16_t ry, uint32_t now) {
  calRaw[calStep][0] = rx;
  calRaw[calStep][1] = ry;
  click();
  calStep++;
  forceRedraw = true;
  if (calStep < 3) return;
  bool swap = abs(calRaw[1][1] - calRaw[0][1]) > abs(calRaw[1][0] - calRaw[0][0]);
  auto A = [&](int i) { return (float)(swap ? calRaw[i][1] : calRaw[i][0]); };
  auto B = [&](int i) { return (float)(swap ? calRaw[i][0] : calRaw[i][1]); };
  if (fabsf(A(1) - A(0)) < 300 || fabsf(B(2) - B(0)) < 300) {
    toast("Touch: try again, press firmly", now);
    sfx(S_ERR);
    calStep = 0;
    return;
  }
  float kx = (A(1) - A(0)) / 260.0f, ky = (B(2) - B(0)) / 180.0f;
  tcal = { TCAL_MAGIC, swap, A(0) - 30 * kx, A(0) + 290 * kx, B(0) - 30 * ky, B(0) + 210 * ky };
  Preferences p;
  p.begin("touch", false);
  p.putBytes("c", &tcal, sizeof tcal);
  p.end();
  Serial.printf("Touch calibrated: swap %d x %.0f..%.0f y %.0f..%.0f\n", swap, tcal.xa, tcal.xb, tcal.ya, tcal.yb);
  toast("Touch ready!", now);
  sfx(S_OK);
  goPage(PAGE_MAIN, now);
  faceEvent(M_HAPPY, 2000, now);
}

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

void setBlank(bool on) {
  if (on == screenBlank) return;
  screenBlank = on;
  tft.fillScreen(C_BLACK);
  if (!on) forceRedraw = true;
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
  sfx(S_YAWN);
  faceEvent(M_YAWN, 1800, now);
}

bool hitPlane(int x, int y) {
  if (!plane.on) return false;
  Rect r = planeRect(plane);
  return x >= r.x0 - 8 && x < r.x1 + 8 && y >= r.y0 - 8 && y < r.y1 + 8;
}
bool hitPlate(int x, int y) {
  Rect r = dockRect(PANEL_DOCK);
  return panelMode == PM_IDLE && eyesAt == AT_PANEL && x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1;
}

void toggleWeather(uint32_t now) {
  wxPopUntil = wxPopUntil > now ? 0 : now + 6000;
  markDirty(unite(POPUP_RECT, CLOCK_RECT));
  lookAt(0, -1, 1500, now);
}

void onTap(int x, int y, uint32_t now) {
  if (page != PAGE_MAIN) { goPage(PAGE_MAIN, now); sfx(S_BACK); return; }
  if (hitPlane(x, y)) { tapPlane(now); return; }
  if (hitPlate(x, y)) { pokeFace(now); lookAt(clampf((x - 160) / 90.0f, -1, 1), 0.3f, 900, now); return; }
  click();
  if (y < PANEL_Y) { toggleWeather(now); return; }
  if (wxPopUntil > now) { toggleWeather(now); return; }
  nextPlane(now);
}

void onHold(int x, int y, uint32_t now) {
  click();
  if (page == PAGE_INFO) { startCalibration(now); return; }
  if (page != PAGE_MAIN) return;
  if (hitPlane(x, y) || hitPlate(x, y)) startNextDemo(now);
  else if (y < PANEL_Y) goPage(PAGE_INFO, now);
  else goPage(PAGE_LOG, now);
}

void onSwipe(int dir, uint32_t now) {
  static const int ORDER[] = { PAGE_MAIN, PAGE_LOG, PAGE_INFO };
  int i = 0;
  for (int k = 0; k < 3; k++) if (ORDER[k] == page) i = k;
  click();
  goPage(ORDER[(i + dir + 3) % 3], now);
}

void handleTouch(uint32_t now) {
  static bool down = false, held = false;
  static uint32_t t0 = 0, lastPoll = 0, lastSeen = 0;
  static int sx0, sy0, sx1, sy1;
  static int32_t accX, accY, accN;
  if (now - lastPoll < 20) return;
  lastPoll = now;

  int16_t rx = 0, ry = 0;
  if (readTouchRaw(rx, ry)) {
    lastSeen = now;
    int x = 0, y = 0;
    bool mapped = touchToScreen(rx, ry, x, y);
    if (!down) {
      down = true; held = false; t0 = now;
      sx0 = sx1 = x; sy0 = sy1 = y;
      accX = accY = accN = 0;
      Serial.printf("Touch raw %d,%d -> %d,%d\n", rx, ry, x, y);
    }
    sx1 = x; sy1 = y;
    accX += rx; accY += ry; accN++;
    if (!held && mapped && !screenBlank && page != PAGE_CAL && now - t0 > 1200 &&
        abs(sx1 - sx0) < 25 && abs(sy1 - sy0) < 25) {
      held = true;
      onHold(sx0, sy0, now);
    }
    return;
  }
  if (!down || now - lastSeen <= 80) return;         // released (ignores short dropouts)
  down = false;
  if (screenBlank) { wakeScreen(now); return; }
  if (page == PAGE_CAL) { if (accN) calibrationPoint(accX / accN, accY / accN, now); return; }
  if (!touchCalibrated()) { startCalibration(now); return; }
  if (held || lastSeen - t0 < 30) return;
  int dx = sx1 - sx0, dy = sy1 - sy0;
  if (abs(dx) > 70 && abs(dx) > 2 * abs(dy) && lastSeen - t0 < 900) { onSwipe(dx < 0 ? 1 : -1, now); return; }
  onTap(sx0, sy0, now);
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

void handleButtons(uint32_t now) {
  int a = readButton(btnA, now);
  int b = readButton(btnB, now);

  if (btnA.down && btnB.down) {                            // both held 10 s: factory reset
    uint32_t held = now - max(btnA.t0, btnB.t0);
    if (held > 3000) {
      char m[44];
      snprintf(m, sizeof m, "Factory reset in %lu s - let go to cancel", (unsigned long)(10 - min<uint32_t>(held / 1000, 10)));
      toast(m, now);
    }
    if (held > 10000) { factoryReset(); }
    return;
  }
  if (!a && !b) return;
  if (screenBlank && (a == 1 || b == 1)) { wakeScreen(now); return; }

  if (a == 1) { click(); if (page != PAGE_MAIN) goPage(PAGE_MAIN, now); else nextPlane(now); }
  if (a == 2) {
    click();
    if (page == PAGE_INFO) startCalibration(now);
    else enterStandby(!standby);
  }
  if (b == 1) {
    if (view.netState == NET_PORTAL) { portalCancel = true; return; }
    cfg.sound = !cfg.sound;
    saveSettings();
    if (cfg.sound) sfx(S_OK);
    toast(cfg.sound ? "Sound on" : "Sound off", now);
  }
  if (b == 2) {
    click();
    goPage(page == PAGE_INFO ? PAGE_MAIN : PAGE_INFO, now);
    toast("Keep holding 6 s more to add WiFi", now);
  }
  if (b == 3) {
    buzz(1200, 200);
    page = PAGE_MAIN;
    portalRequest = true;
    toast("Opening WiFi setup...", now);
  }
}

// ================================================================
// The frame
// ================================================================
void flushDirty(Sink &s) {
  for (int i = 0; i < nDirty; i++) renderScene(s, dirtyList[i]);
  nDirty = 0;
}

void renderScreen(Sink &s) {
  renderBands(s, 0, MENU_H, drawMenuBar, C_BAR);
  if (view.netState == NET_PORTAL) { renderBands(s, PAGE_Y, PAGE_H, drawPortalPage); return; }
  if (page == PAGE_MAIN) {
    int keep = revealY;
    revealY = 0;
    renderScene(s, MAIN_AREA);
    revealY = keep;
  } else renderBands(s, PAGE_Y, PAGE_H, pageDrawFn());
}

void uiFrame(uint32_t now, bool fresh) {
  static uint32_t lastTick = 0, lastLive = 0, lastMenu = 0, lastStrip = 0, lastPage = 0, lastFrameT = 0, nextFlash = 0;
  static uint32_t fpsT0 = 0, fpsN = 0;
  static int strip = 0;
  static bool menuToast = false, clockShown = true;
  static Rect prevPlane = { 0, 0, 0, 0 }, prevGhost = { 0, 0, 0, 0 }, prevEyes = { 0, 0, 0, 0 };
  float dt = lastFrameT ? min(0.1f, (now - lastFrameT) / 1000.0f) : 0.03f;
  lastFrameT = now;
  if (++fpsN >= 60) { uiFps = fpsN * 1000.0f / max<uint32_t>(1, now - fpsT0); fpsT0 = now; fpsN = 0; }

  bool full = forceRedraw || page != shownPage;
  forceRedraw = false;

  // ---- menu bar ----
  bool toastNow = toastUntil > now;
  if (full || now - lastMenu > 1000 || toastNow != menuToast) {
    lastMenu = now;
    menuToast = toastNow;
    renderBands(tftSink, 0, MENU_H, drawMenuBar, C_BAR);
  }

  if (page != PAGE_MAIN) {
    uint32_t every = page == PAGE_INFO ? 5000 : page == PAGE_LOG ? 10000 : 600000;
    if (full || now - lastPage > every) {
      lastPage = now;
      renderBands(tftSink, PAGE_Y, PAGE_H, pageDrawFn());
    }
    shownPage = page;
    if (page == PAGE_INFO && now - pageSince > 30000) goPage(PAGE_MAIN, now);
    if (page == PAGE_LOG && now - pageSince > 60000) goPage(PAGE_MAIN, now);
    return;
  }

  // ---- data: which plane ----
  if (fresh || now - lastTick >= 250 || full) {
    lastTick = now;
    choosePlane(now);
    if (selIdx >= 0 && !selRouteLoaded) {
      xSemaphoreTake(lock, portMAX_DELAY);
      selRouteLoaded = cachedRoute(view.p[selIdx].callsign, selRoute);
      xSemaphoreGive(lock);
      if (!view.p[selIdx].callsign[0]) { selRouteLoaded = true; memset(&selRoute, 0, sizeof selRoute); }
    }
    char wasKey[40];
    snprintf(wasKey, sizeof wasKey, "%s%s%s", ct.flight, ct.from, ct.to);
    buildFocus(now);
    updateTag();
    char key[40];
    snprintf(key, sizeof key, "%s%s%s", ct.flight, ct.from, ct.to);
    if (panelMode == PM_PASS && strcmp(key, wasKey) && phase == PH_TRACK) { flapSince = now; markDirty({ 0, (int16_t)PANEL_Y, SCR_W, SCR_H }); }
  }

  // ---- choreography and motion ----
  updatePhase(now);
  updateSkyInputs();
  if (plane.on) placePlane(now);
  if (eyesAt == AT_PLANE) plane.eyes = true;
  directFace(now);
  fc.spacing = eyesAt == AT_PANEL ? 1.0f : eyesAt == AT_PLANE ? PLANE_SPACING : flightNow(now).spacing;
  faceUpdate(now);
  faceRender(now);
  Rect pr = partsPrev;
  updateParticles(dt);
  partsPrev = particlesRect();
  markDirty(unite(pr, partsPrev));

  if (sky.rain == 3 && now > nextFlash) {                  // thunderstorm: lightning now and then
    if (nextFlash) { sky.flash = true; if (!fo.on) faceEvent(M_SHOCK, 1200, now); }
    nextFlash = now + 5000 + esp_random() % 9000;
  }

  // ---- what changed ----
  if (full) {
    sky.animT = now;
    computeSky();
    markDirty(MAIN_AREA);
  }
  Rect cur = unite(unite(planeRect(plane), tagRect()), trailRect());
  markDirty(unite(cur, prevPlane));
  prevPlane = cur;
  cur = planeRect(ghost);
  markDirty(unite(cur, prevGhost));
  prevGhost = cur;
  if (eyesAt == AT_PANEL) cur = eyesRect({ PANEL_DOCK.cx, PANEL_DOCK.cy, 1.0f });
  else if (eyesAt == AT_FLYING) cur = dockRect(flightNow(now));
  else cur = { 0, 0, 0, 0 };
  markDirty(unite(cur, prevEyes));
  prevEyes = cur;
  bool cv = clockVisible();
  if (cv != clockShown) { clockShown = cv; markDirty(CLOCK_RECT); }
  if (wxPopUntil && wxPopUntil <= now) { wxPopUntil = 0; markDirty(unite(POPUP_RECT, CLOCK_RECT)); }

  // the sky refreshes in 4 strips (clouds drift, stars twinkle) - every frame in rain
  uint32_t stripEvery = (sky.rain || sky.snow || sky.flash) ? 0 : 250;
  if (now - lastStrip >= stripEvery) {
    lastStrip = now;
    if (strip == 0) { sky.animT = now; computeSky(); }
    markDirty(mkRect(0, SKY_Y + strip * (SKY_H / 4), SCR_W, SKY_H / 4));
    strip = (strip + 1) % 4;
    if (strip == 0) sky.flash = false;
  }

  // live numbers on the pass / idle line
  if (panelMode == PM_PASS && now - flapSince < 900) { markDirty(PASS_CODES); markDirty(PASS_STUB); }
  if (now - lastLive > 1000) {
    lastLive = now;
    if (panelMode == PM_PASS && phase == PH_TRACK) { markDirty(PASS_LIVE_L); markDirty(PASS_STUB); }
    else if (panelMode == PM_IDLE) markDirty(mkRect(0, PANEL_Y + 94, SCR_W, 14));
  }

  flushDirty(tftSink);
  shownPage = page;
}

// ================================================================
// Screenshots (serial "shot" command and http://skywatch.local/screen.bmp)
// ================================================================
typedef void (*RowOut)(int y, const uint16_t *px, void *ctx);
bool captureScreen(RowOut out, void *ctx) {
  CaptureSink cap;
  cap.buf = (uint16_t *)malloc(SCR_W * CAP_ROWS * 2);
  if (!cap.buf) return false;
  for (int y0 = 0; y0 < SCR_H; y0 += CAP_ROWS) {
    cap.y0 = y0;
    memset(cap.buf, 0, SCR_W * CAP_ROWS * 2);
    renderScreen(cap);
    for (int r = 0; r < CAP_ROWS && y0 + r < SCR_H; r++) out(y0 + r, cap.buf + r * SCR_W, ctx);
    feedLoopWDT();
  }
  free(cap.buf);
  return true;
}

void serialScreenshot() {
  Serial.println("@SHOT 320 240");
  captureScreen([](int y, const uint16_t *px, void *) { serialShotRow(y, px); }, nullptr);
  Serial.println("@END");
}

// All expressions, one after another (for the design sheet)
void serialFaceSheet() {
  int keep = fc.mood;
  float gx = fc.gx, gy = fc.gy, spc = fc.spacing;
  fc.gx = fc.gy = 0;
  fc.spacing = 1;
  const int stride = (SCR_W + 7) / 8;
  static const char *H = "0123456789ABCDEF";
  for (int m = 0; m < MOOD_N; m++) {
    faceSnap(m);
    faceRender(1700);
    Serial.printf("@F %s %04X %04X ", MOOD_NAME[m], C_WHITE, fc.accent);
    for (const GFXcanvas1 *c : { &faceA, &faceB }) {
      const uint8_t *b = ((GFXcanvas1 *)c)->getBuffer();
      for (int i = 0; i < stride * FACE_H; i++) { Serial.write(H[b[i] >> 4]); Serial.write(H[b[i] & 15]); }
      Serial.write(' ');
      feedLoopWDT();
    }
    Serial.println();
  }
  fc.gx = gx; fc.gy = gy; fc.spacing = spc;
  faceSnap(keep);
}

void handleScreenBmp() {
  if (needAuth()) return;
  const uint32_t pix = SCR_W * SCR_H * 2, size = 14 + 40 + 12 + pix;
  uint8_t h[66] = { 'B', 'M' };
  auto put32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = (v >> (8 * i)) & 255; };
  put32(2, size); put32(10, 66); put32(14, 40); put32(18, SCR_W); put32(22, (uint32_t)(-SCR_H));
  h[26] = 1; h[28] = 16; put32(30, 3); put32(34, pix);
  put32(54, 0xF800); put32(58, 0x07E0); put32(62, 0x001F);
  WiFiClient c = server.client();
  c.print("HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: ");
  c.print(size);
  c.print("\r\nConnection: close\r\n\r\n");
  c.write(h, 66);
  captureScreen([](int, const uint16_t *px, void *ctx) { ((WiFiClient *)ctx)->write((const uint8_t *)px, SCR_W * 2); }, &c);
  c.stop();
}

void handleDemoWeb() {
  if (needAuth()) return;
  startNextDemo(millis());
  forceRedraw = true;
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleCalibrateWeb() {
  if (needAuth()) return;
  startCalibration(millis());
  server.sendHeader("Location", "/");
  server.send(303);
}

// ================================================================
// Serial commands (for testing without touching the device)
// ================================================================
int moodByName(const char *s) {
  for (int m = 0; m < MOOD_N; m++) if (!strcmp(MOOD_NAME[m], s)) return m;
  return isdigit((unsigned char)s[0]) ? constrain(atoi(s), 0, MOOD_N - 1) : -1;
}

void runCommand(char *cmd, uint32_t now) {
  char *arg = strchr(cmd, ' ');
  if (arg) *arg++ = 0;
  if (!strcmp(cmd, "shot")) serialScreenshot();
  else if (!strcmp(cmd, "sheet")) serialFaceSheet();
  else if (!strcmp(cmd, "mood") && arg) { int m = moodByName(arg); if (m >= 0) faceEvent(m, 20000, now); }
  else if (!strcmp(cmd, "demo")) {
    if (arg) {
      char k[12] = "", al[5] = "";
      int cargo = 0;
      sscanf(arg, "%11s %4s %d", k, al, &cargo);
      int kind = K_NARROW;
      for (int i = 0; i < KIND_N; i++) if (!strcmp(KIND_SHORT[i], k)) kind = i;
      demo.step++;
      startDemo(kind, al[0] ? airlineByIcao(al) : -1, cargo, now);
    } else startNextDemo(now);
    goPage(PAGE_MAIN, now);
  }
  else if (!strcmp(cmd, "pop")) { if (plane.on) overheadMoment(now, true); }
  else if (!strcmp(cmd, "hop")) { if (plane.on) tapPlane(now); }
  else if (!strcmp(cmd, "sky")) {
    if (arg && !strcmp(arg, "off")) skyOv.on = false;
    else if (arg) {
      int hh = 12, mm = 0;
      sscanf(arg, "%d:%d %d %d %d %f", &hh, &mm, &skyOv.code, &skyOv.cloud, &skyOv.aqi, &skyOv.temp);
      skyOv.minute = hh * 60 + mm;
      skyOv.on = true;
    }
    sky.cloudKey = -1;
    forceRedraw = true;
  }
  else if (!strcmp(cmd, "tap") && arg) { int x, y; if (sscanf(arg, "%d %d", &x, &y) == 2) onTap(x, y, now); }
  else if (!strcmp(cmd, "hold") && arg) { int x, y; if (sscanf(arg, "%d %d", &x, &y) == 2) onHold(x, y, now); }
  else if (!strcmp(cmd, "swipe") && arg) onSwipe(arg[0] == 'l' ? 1 : -1, now);
  else if (!strcmp(cmd, "page") && arg) {
    if (!strcmp(arg, "log")) goPage(PAGE_LOG, now);
    else if (!strcmp(arg, "info")) goPage(PAGE_INFO, now);
    else if (!strcmp(arg, "cal")) startCalibration(now);
    else goPage(PAGE_MAIN, now);
  }
  else if (!strcmp(cmd, "wx")) { wxPopUntil = now + 30000; markDirty(unite(POPUP_RECT, CLOCK_RECT)); }
  else if (!strcmp(cmd, "sound") && arg) {
    static const struct { const char *n; const Tone *t; } S[] = {
      { "click", S_CLICK }, { "hello", S_HELLO }, { "yawn", S_YAWN }, { "ok", S_OK }, { "err", S_ERR },
      { "poke1", S_POKE1 }, { "poke2", S_POKE2 }, { "poke3", S_POKE3 }, { "grumpy", S_GRUMPY }, { "new", S_NEW },
      { "hop", S_HOP }, { "dock", S_DOCK }, { "land", S_LAND },
      { "narrow", S_NARROW }, { "wide", S_WIDE }, { "jumbo", S_JUMBO }, { "prop", S_PROP }, { "light", S_LIGHT },
      { "bizjet", S_BIZJET }, { "heli", S_HELI }, { "fighter", S_FIGHTER }, { "mil", S_MIL }, { "cargo", S_CARGO } };
    for (auto &e : S) if (!strcmp(e.n, arg)) sndRaw(e.t);
  }
  else if (!strcmp(cmd, "stat")) Serial.printf("@STAT fps %.1f heap %u min %u largest %u phase %d\n", uiFps, ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), phase);
  else if (!strcmp(cmd, "noportal")) { portalSuppressed = true; portalCancel = true; Serial.println("WiFi setup portal off until restart"); }
  else Serial.println("commands: shot | sheet | mood <name> | demo [kind icao cargo] | pop | hop | sky hh:mm code cloud aqi temp | sky off | sound <name> | tap x y | hold x y | swipe l|r | page main|log|info|cal | wx | stat | noportal");
}

void handleSerial(uint32_t now) {
  static char buf[72];
  static int n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (n) { buf[n] = 0; runCommand(buf, now); n = 0; }
    } else if (n < (int)sizeof buf - 1) buf[n++] = c;
  }
}

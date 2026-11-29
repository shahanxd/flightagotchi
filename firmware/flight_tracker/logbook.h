// logbook.h - the collection: every plane that came near, airlines collected,
// counts per aircraft kind and a few records. Kept in flash (NVS "log").
#pragma once

struct LogData {
  uint32_t magic;
  uint32_t total;
  uint16_t today, day;
  uint32_t kind[KIND_N];
  uint32_t cargo, mil;
  uint8_t  airlines[16];             // bit per AIRLINES[] entry (max 128)
  float    closestKm;
  char     closestCs[10];
  int32_t  highest;
  char     highestCs[10];
  int32_t  fastest;                  // km/h
  char     fastestCs[10];
};
const uint32_t LOG_MAGIC = 0x4C4F4731;   // "LOG1"

LogData lg;
bool lgDirty = false;
uint32_t lgSavedAt = 0;
char seenHex[48][8];
int seenNext = 0;

void logReset() {
  memset(&lg, 0, sizeof lg);
  lg.magic = LOG_MAGIC;
  lg.closestKm = 999;
}

void logLoad() {
  logReset();
  Preferences p;
  if (p.begin("log", true)) {
    if (p.getBytesLength("d") == sizeof lg) p.getBytes("d", &lg, sizeof lg);
    p.end();
  }
  if (lg.magic != LOG_MAGIC) logReset();
  memset(seenHex, 0, sizeof seenHex);
}

void logSave() {
  Preferences p;
  if (!p.begin("log", false)) return;
  p.putBytes("d", &lg, sizeof lg);
  p.end();
  lgDirty = false;
  lgSavedAt = millis();
}

bool logHasAirline(int i) { return i >= 0 && i < 128 && (lg.airlines[i >> 3] & (1 << (i & 7))); }

int logAirlineCount() {
  int n = 0;
  for (int i = 0; i < AIRLINE_COUNT && i < 128; i++) if (logHasAirline(i)) n++;
  return n;
}

static int localDayStamp() {
  struct tm t;
  if (!getLocalTime(&t, 0)) return -1;
  return (t.tm_year % 100) * 400 + t.tm_yday;
}

// Records a plane the first time it comes within range. Returns true if its
// airline is new to the collection.
bool logPlane(const Plane &p, int kind, bool cargo, int airline, float distKm) {
  int d = localDayStamp();
  if (d >= 0 && d != lg.day) { lg.day = d; lg.today = 0; lgDirty = true; }

  const char *cs = p.callsign[0] ? p.callsign : p.hex;
  if (distKm < lg.closestKm) { lg.closestKm = distKm; strlcpy(lg.closestCs, cs, sizeof lg.closestCs); lgDirty = true; }
  if (p.alt > lg.highest) { lg.highest = p.alt; strlcpy(lg.highestCs, cs, sizeof lg.highestCs); lgDirty = true; }
  int kmh = (int)(p.gs * 1.852);
  if (kmh > lg.fastest && kmh < 1500) { lg.fastest = kmh; strlcpy(lg.fastestCs, cs, sizeof lg.fastestCs); lgDirty = true; }

  for (auto &h : seenHex) if (!strcmp(h, p.hex)) return false;
  strlcpy(seenHex[seenNext], p.hex, 8);
  seenNext = (seenNext + 1) % 48;

  lg.total++;
  lg.today++;
  lg.kind[kind]++;
  if (cargo) lg.cargo++;
  if (p.mil) lg.mil++;
  lgDirty = true;
  bool fresh = false;
  if (airline >= 0 && airline < 128 && !logHasAirline(airline)) {
    lg.airlines[airline >> 3] |= 1 << (airline & 7);
    fresh = true;
    logSave();                          // collections are saved right away
  }
  return fresh;
}

void logTick(uint32_t now) {
  if (lgDirty && now - lgSavedAt > 10UL * 60 * 1000) logSave();
}

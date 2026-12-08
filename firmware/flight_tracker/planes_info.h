// planes_info.h - what kind of aircraft is it, and whose is it?
#pragma once
#include "px_assets.h"

enum Kind { K_UNKNOWN, K_LIGHT, K_TURBOPROP, K_BIZJET, K_NARROW, K_WIDE, K_JUMBO, K_SUPER,
            K_HELI, K_FIGHTER, K_MILTRANS, KIND_N };

const char *KIND_NAME[KIND_N] = { "aircraft", "light aircraft", "turboprop", "business jet", "narrowbody",
                                  "widebody", "jumbo jet", "superjumbo", "helicopter", "fighter jet",
                                  "mil transport" };
const char *KIND_SHORT[KIND_N] = { "other", "light", "prop", "bizjet", "narrow", "wide", "jumbo", "super",
                                   "heli", "fighter", "mil" };
// which 3D model to show (-1: none; then a small hand-drawn helicopter stands in)
const int8_t KIND_FAM[KIND_N] = { FAM_NARROW, FAM_LIGHT, FAM_TURBOPROP, FAM_BIZJET, FAM_NARROW,
                                  FAM_WIDE, FAM_JUMBO, FAM_SUPER, FAM_HELI, FAM_FIGHTER, FAM_MILTRANS };

// ICAO type designators, space separated
static const char *T_SUPER = " A388 A380 A225 ";
static const char *T_JUMBO = " B741 B742 B743 B744 B748 B74S B74R A342 A343 A345 A346 IL86 A124 ";
static const char *T_WIDE =
  " A306 A30B A310 A332 A333 A337 A338 A339 A359 A35K B762 B763 B764 B772 B773 B77L B77W B778 B779 "
  "B788 B789 B78X IL96 MD11 DC10 A3ST ";
static const char *T_NARROW =
  " A318 A319 A320 A321 A19N A20N A21N B731 B732 B733 B734 B735 B736 B737 B738 B739 B37M B38M B39M B3XM "
  "B712 B752 B753 E170 E175 E190 E195 E290 E295 E75L E75S CRJ2 CRJ7 CRJ9 CRJX BCS1 BCS3 SU95 C919 AJ27 "
  "MD82 MD83 MD87 MD88 MD90 F100 F70 RJ85 RJ1H ";
static const char *T_TURBOPROP =
  " AT43 AT45 AT46 AT72 AT73 AT75 AT76 DH8A DH8B DH8C DH8D D228 D328 DHC6 B190 C208 PC12 SF34 JS41 E120 "
  "F50 BE20 BE30 BE9L AN26 AN24 L410 SW4 KODI P180 TBM7 TBM9 ";
static const char *T_BIZJET =
  " C25A C25B C25C C25M C500 C510 C525 C550 C560 C56X C650 C680 C68A C700 C750 CL30 CL35 CL60 GL5T GL6T "
  "GL7T GLEX GLF4 GLF5 GLF6 G280 F2TH F900 FA7X FA8X FA50 FA6X LJ35 LJ45 LJ60 LJ75 H25B H25C E50P E55P "
  "PC24 HDJT BE40 PRM1 E35L E545 E550 ASTR G150 GALX ";
static const char *T_LIGHT =
  " C150 C152 C162 C172 C182 C206 C210 P28A P28B P28R PA34 PA44 DA40 DA42 DA20 SR20 SR22 BE36 BE58 M20P "
  "TB20 C42 ZLIN ";
static const char *T_HELI =
  " H125 H130 H135 H145 H155 H160 H175 H215 H225 EC20 EC25 EC30 EC35 EC45 EC55 EC75 AS32 AS50 AS55 AS65 "
  "B06 B407 B412 B429 B505 R22 R44 R66 S61 S76 S92 A109 A119 A139 A149 A169 A189 MI8 MI17 MI24 MI26 "
  "ALH UH1 H60 CH47 H47 AH64 H64 KA62 LCH ";
static const char *T_FIGHTER =
  " SU30 SU27 SU35 MG29 MG21 MIR2 RFAL JAGR TJAS LCA F16 F15 F18 F35 EUFI HAWK HAWK MB39 ";
static const char *T_MILTRANS = " C17 C130 C30J IL76 IL78 A400 AN32 AN12 C295 C27J P8 E3TF E3CF K35R E6 KC10 A33M KC46 ";

static const char *CARGO_PREFIX =
  " FDX UPS GTI CKS CLX BCS DHK DAE AHK BDA ABW GEC BOX MPH SQC CAO CKK AZQ ICV TAY NCA CLU LCO QJE MSX "
  "BBD SKK GSS ";

static bool inList(const char *code, const char *list) {
  if (!code[0]) return false;
  char key[10];
  snprintf(key, sizeof key, " %s ", code);
  return strstr(list, key) != nullptr;
}

int classify(const Plane &p) {
  const char *t = p.type;
  if (p.cat[0] == 'A' && p.cat[1] == '7') return K_HELI;
  if (t[0]) {
    if (inList(t, T_HELI)) return K_HELI;
    if (inList(t, T_SUPER)) return K_SUPER;
    if (inList(t, T_JUMBO)) return K_JUMBO;
    if (inList(t, T_FIGHTER)) return K_FIGHTER;
    if (inList(t, T_MILTRANS)) return K_MILTRANS;
    if (inList(t, T_WIDE)) return K_WIDE;
    if (inList(t, T_NARROW)) return K_NARROW;
    if (inList(t, T_TURBOPROP)) return K_TURBOPROP;
    if (inList(t, T_BIZJET)) return K_BIZJET;
    if (inList(t, T_LIGHT)) return K_LIGHT;
  }
  if (p.mil) return p.cat[1] == '6' ? K_FIGHTER : K_MILTRANS;
  if (p.cat[0] == 'A') {
    switch (p.cat[1]) {
      case '1': return K_LIGHT;
      case '2': return K_BIZJET;
      case '3': case '4': return K_NARROW;
      case '5': return K_WIDE;
      case '6': return K_FIGHTER;
    }
  }
  return K_UNKNOWN;
}

// 3-letter airline prefix of a callsign ("IGO6677" -> "IGO"), or "" if it isn't one
static void callsignPrefix(const char *cs, char *out) {
  out[0] = 0;
  if (strlen(cs) < 4) return;
  for (int i = 0; i < 3; i++) if (!isalpha((unsigned char)cs[i])) return;
  if (!isdigit((unsigned char)cs[3])) return;
  memcpy(out, cs, 3);
  out[3] = 0;
}

int airlineIndex(const Plane &p) {
  if (p.mil) {
    for (int i = 0; i < AIRLINE_COUNT; i++) if (!strcmp(AIRLINES[i].icao, "MIL")) return i;
  }
  char pre[4];
  callsignPrefix(p.callsign, pre);
  if (!pre[0]) return -1;
  for (auto &a : AIRLINE_ALIASES) if (!strcmp(a.from, pre)) { strcpy(pre, a.to); break; }
  for (int i = 0; i < AIRLINE_COUNT; i++) if (!strcmp(AIRLINES[i].icao, pre)) return i;
  return -1;
}

bool isCargo(const Plane &p, int airline) {
  if (airline >= 0 && AIRLINES[airline].cargo) return true;
  char pre[4];
  callsignPrefix(p.callsign, pre);
  return pre[0] && inList(pre, CARGO_PREFIX);
}

// A colour for airlines we have no badge for (stable per prefix)
uint16_t prefixColour(const char *pre) {
  uint32_t h = hash32((pre[0] << 16) | (pre[1] << 8) | pre[2]);
  static const uint16_t pal[] = { 0x1A9F, 0xC8A4, 0x2C4A, 0x8A1F, 0xD3A0, 0x0517, 0x7A0F, 0x4208 };
  return pal[h % 8];
}

// Which 3D model to show for a plane (-1: none). Military transports come in three shapes:
// propellers (C-130, An-32), high-wing jets (C-17, IL-76) and airliner conversions (P-8, KC-10).
static const char *T_MIL_PROP = " C130 C30J A400 AN32 AN12 C295 C27J ";
static const char *T_MIL_NARROW = " P8 E3TF E3CF K35R E6 ";
static const char *T_MIL_WIDE = " KC10 A33M KC46 ";
int familyOf(int kind, const char *type) {
  if (kind == K_MILTRANS) {
    if (inList(type, T_MIL_PROP)) return FAM_MILTRANS;
    if (inList(type, T_MIL_NARROW)) return FAM_NARROW;
    if (inList(type, T_MIL_WIDE)) return FAM_WIDE;
    return FAM_MILJET;
  }
  return KIND_FAM[kind];
}

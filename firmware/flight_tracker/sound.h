// sound.h - little tunes on the buzzer, played without blocking the animation.
#pragma once

struct Note { uint16_t f, ms; };      // f = 0: rest, ms = 0: end

const Note MEL_CHIME[]   = { {1319, 90}, {0, 30}, {1760, 140}, {0, 0} };
const Note MEL_WIDE[]    = { {1047, 90}, {1319, 90}, {1760, 180}, {0, 0} };
const Note MEL_JUMBO[]   = { {1047, 110}, {1319, 110}, {1568, 110}, {2093, 280}, {0, 40}, {1568, 90}, {2093, 300}, {0, 0} };
const Note MEL_PROP[]    = { {1568, 70}, {0, 40}, {1568, 70}, {0, 40}, {2093, 140}, {0, 0} };
const Note MEL_LIGHT[]   = { {2349, 60}, {2637, 60}, {2349, 60}, {0, 0} };
const Note MEL_BIZJET[]  = { {1760, 80}, {2217, 80}, {2637, 160}, {0, 0} };
const Note MEL_HELI[]    = { {700, 40}, {0, 50}, {700, 40}, {0, 50}, {700, 40}, {0, 50}, {700, 40}, {0, 0} };
const Note MEL_FIGHTER[] = { {1800, 90}, {1200, 90}, {1800, 90}, {1200, 90}, {1800, 160}, {0, 0} };
const Note MEL_MIL[]     = { {784, 120}, {0, 30}, {784, 120}, {1047, 240}, {0, 0} };
const Note MEL_CARGO[]   = { {988, 80}, {1319, 80}, {988, 80}, {0, 0} };
const Note MEL_NEW[]     = { {1568, 70}, {2093, 70}, {2637, 70}, {3136, 200}, {0, 0} };
const Note MEL_POKE[]    = { {2400, 25}, {0, 30}, {2800, 25}, {0, 0} };
const Note MEL_HELLO[]   = { {1319, 60}, {1760, 60}, {2637, 120}, {0, 0} };

const Note *melody = nullptr;
int melIdx = 0;
uint32_t melNext = 0;

void buzzerOff() {
  noTone(BUZZER);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);          // low-trigger module: HIGH = silent
}

// force = play even in quiet hours / when muted (used for the poke squeak only if sound is on)
void play(const Note *m, bool force = false) {
  extern bool chimeAllowed();
  if (!force && !chimeAllowed()) return;
  melody = m;
  melIdx = 0;
  melNext = 0;
}

void soundTick(uint32_t now) {
  if (!melody || (int32_t)(now - melNext) < 0) return;
  const Note &n = melody[melIdx];
  if (n.ms == 0) { buzzerOff(); melody = nullptr; return; }
  if (n.f) tone(BUZZER, n.f); else buzzerOff();
  melNext = now + n.ms;
  melIdx++;
}

const Note *melodyFor(int kind, bool cargo) {
  if (cargo) return MEL_CARGO;
  switch (kind) {
    case K_WIDE: return MEL_WIDE;
    case K_JUMBO: case K_SUPER: return MEL_JUMBO;
    case K_TURBOPROP: return MEL_PROP;
    case K_LIGHT: return MEL_LIGHT;
    case K_BIZJET: return MEL_BIZJET;
    case K_HELI: return MEL_HELI;
    case K_FIGHTER: return MEL_FIGHTER;
    case K_MILTRANS: return MEL_MIL;
  }
  return MEL_CHIME;
}

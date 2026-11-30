// sound.h - small, soft sound effects on the buzzer.
//
// Sounds play from their own task, so animation never stalls. Each step can
// glide from one pitch to another (chirps, whooshes), and the buzzer is only
// driven for a short part of each cycle, which keeps it gentle instead of shrill.
// A new sound replaces one that is still playing.
#pragma once

struct Tone { uint16_t f0, f1, ms; };      // f0 = 0: pause, f1 != f0: glide, ms = 0: end

// ---- interface ----
const Tone S_CLICK[]   = { {2500, 3000, 12}, {0, 0, 0} };
const Tone S_BACK[]    = { {3000, 2400, 14}, {0, 0, 0} };
const Tone S_HELLO[]   = { {1500, 3000, 110}, {0, 0, 30}, {3000, 3000, 50}, {0, 0, 0} };
const Tone S_YAWN[]    = { {2500, 1500, 280}, {0, 0, 0} };
const Tone S_OK[]      = { {2093, 2093, 50}, {0, 0, 15}, {3136, 3136, 90}, {0, 0, 0} };
const Tone S_ERR[]     = { {1760, 1760, 70}, {0, 0, 30}, {1319, 1319, 110}, {0, 0, 0} };
// ---- pokes ----
const Tone S_POKE1[]   = { {1800, 2900, 45}, {0, 0, 25}, {2600, 2600, 30}, {0, 0, 0} };                         // boo-ip
const Tone S_POKE2[]   = { {2400, 2400, 22}, {0, 0, 30}, {2900, 2900, 22}, {0, 0, 30}, {3300, 3300, 30}, {0, 0, 0} }; // hehehe
const Tone S_POKE3[]   = { {3300, 1900, 90}, {0, 0, 0} };                                                       // pew
const Tone S_GRUMPY[]  = { {1500, 1300, 120}, {0, 0, 0} };                                                      // hmph
// ---- the mascot moving around ----
const Tone S_HOP[]     = { {1400, 2600, 70}, {2600, 1900, 60}, {0, 0, 0} };                                     // boing
const Tone S_DOCK[]    = { {1200, 2800, 150}, {0, 0, 30}, {3200, 3200, 25}, {0, 0, 0} };                        // whoop-tick
const Tone S_LAND[]    = { {2600, 1400, 110}, {0, 0, 40}, {1600, 1600, 25}, {0, 0, 0} };                        // whee-tup
// ---- moments ----
const Tone S_NEW[]     = { {2093, 2093, 45}, {0, 0, 15}, {2637, 2637, 45}, {0, 0, 15}, {3136, 3136, 45}, {0, 0, 15},
                           {4186, 3700, 140}, {0, 0, 0} };
const Tone S_NARROW[]  = { {2093, 2093, 60}, {0, 0, 20}, {3136, 3136, 90}, {0, 0, 0} };
const Tone S_WIDE[]    = { {2093, 2093, 55}, {0, 0, 15}, {2637, 2637, 55}, {0, 0, 15}, {3136, 3136, 110}, {0, 0, 0} };
const Tone S_JUMBO[]   = { {1568, 1568, 70}, {0, 0, 15}, {2093, 2093, 70}, {0, 0, 15}, {2637, 2637, 70}, {0, 0, 15},
                           {3136, 3136, 70}, {0, 0, 25}, {4186, 3520, 180}, {0, 0, 0} };
const Tone S_PROP[]    = { {2637, 2637, 35}, {0, 0, 30}, {2093, 2093, 35}, {0, 0, 30}, {2637, 2637, 35}, {0, 0, 30},
                           {3136, 3136, 60}, {0, 0, 0} };
const Tone S_LIGHT[]   = { {2800, 3600, 60}, {0, 0, 40}, {3000, 3900, 70}, {0, 0, 0} };                          // tweet tweet
const Tone S_BIZJET[]  = { {3136, 2637, 110}, {0, 0, 25}, {3520, 3520, 70}, {0, 0, 0} };
const Tone S_HELI[]    = { {1900, 1900, 22}, {0, 0, 55}, {1900, 1900, 22}, {0, 0, 55}, {1900, 1900, 22}, {0, 0, 55},
                           {1900, 1900, 22}, {0, 0, 0} };                                                       // whup-whup
const Tone S_FIGHTER[] = { {3900, 1500, 260}, {0, 0, 0} };                                                      // whoosh
const Tone S_MIL[]     = { {1568, 1568, 80}, {0, 0, 25}, {2093, 2093, 120}, {0, 0, 0} };
const Tone S_CARGO[]   = { {2349, 2349, 60}, {0, 0, 20}, {1760, 1760, 60}, {0, 0, 20}, {2349, 2349, 40}, {0, 0, 0} };

const uint8_t SND_DUTY = 220;              // of 255 the pin is HIGH (silent) -> soft
QueueHandle_t sndQ = nullptr;

void soundTask(void *) {
  const Tone *seq;
  for (;;) {
    if (xQueueReceive(sndQ, &seq, portMAX_DELAY) != pdTRUE) continue;
    bool on = false, cut = false;
    for (const Tone *t = seq; t->ms && !cut; t++) {
      if (!t->f0) {                        // pause
        if (on) ledcWrite(BUZZER, 255);
        vTaskDelay(pdMS_TO_TICKS(t->ms));
        continue;
      }
      if (!on) { ledcAttach(BUZZER, t->f0, 8); on = true; }
      bool glide = t->f1 && t->f1 != t->f0;
      int steps = glide ? max(1, t->ms / 6) : 1;
      for (int i = 0; i < steps; i++) {
        uint32_t f = glide ? t->f0 + ((int32_t)t->f1 - (int32_t)t->f0) * i / steps : t->f0;
        ledcChangeFrequency(BUZZER, f, 8);
        ledcWrite(BUZZER, SND_DUTY);
        vTaskDelay(pdMS_TO_TICKS(max(1, t->ms / steps)));
        if (uxQueueMessagesWaiting(sndQ)) { cut = true; break; }   // a newer sound wins
      }
    }
    if (on) ledcDetach(BUZZER);
    pinMode(BUZZER, OUTPUT);
    digitalWrite(BUZZER, HIGH);            // low-trigger module: HIGH = silent
  }
}

void soundBegin() {
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);
  sndQ = xQueueCreate(1, sizeof(const Tone *));
  xTaskCreatePinnedToCore(soundTask, "snd", 2560, nullptr, 2, nullptr, 1);
}

void sndRaw(const Tone *seq) { if (sndQ) xQueueOverwrite(sndQ, &seq); }

bool chimeAllowed();
// Plane moments: only when sound is on and outside quiet hours
void play(const Tone *seq) { if (chimeAllowed()) sndRaw(seq); }
// Interface sounds (you touched something): only when sound is on
void sfx(const Tone *seq) { if (cfg.sound && !standby) sndRaw(seq); }

void click() { sfx(S_CLICK); }

// Single beep (used for WiFi-setup and the BOOT-button reset; plays even when muted)
void buzz(int freq, int ms) {
  static Tone t[2];
  t[0] = { (uint16_t)freq, (uint16_t)freq, (uint16_t)ms };
  t[1] = { 0, 0, 0 };
  sndRaw(t);
}

const Tone *soundFor(int kind, bool cargo) {
  if (cargo) return S_CARGO;
  switch (kind) {
    case K_WIDE: return S_WIDE;
    case K_JUMBO: case K_SUPER: return S_JUMBO;
    case K_TURBOPROP: return S_PROP;
    case K_LIGHT: return S_LIGHT;
    case K_BIZJET: return S_BIZJET;
    case K_HELI: return S_HELI;
    case K_FIGHTER: return S_FIGHTER;
    case K_MILTRANS: return S_MIL;
  }
  return S_NARROW;
}

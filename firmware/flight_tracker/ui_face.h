// ui_face.h - the mascot: two expressive eyes (inspired by minimal "eyes only"
// faces), drawn into two 1-bit layers (main colour + an accent colour) and
// streamed out as a small dirty rectangle each frame.
//
// Every expression is a set of numbers (size, lids, tilt, smile) or a special
// glyph (heart, star, spiral...). The face eases smoothly from one to the next,
// blinks on its own, and swaps glyphs while the eyes are shut.
#pragma once

GFXcanvas1 faceA(SCR_W, FACE_H), faceB(SCR_W, FACE_H);

enum Mood { M_IDLE, M_FOCUS, M_HAPPY, M_JOY, M_WOW, M_STAR, M_LOVE, M_CURIOUS, M_SUSPICIOUS, M_DETERMINED,
            M_ALERT, M_SHOCK, M_SLEEPY, M_ASLEEP, M_SAD, M_DIZZY, M_LAUGH, M_WINK, M_BORED, M_SMUG,
            M_SQUINT, M_COLD, M_HOT, M_WET, M_CUTE, M_YAWN, M_NEW, M_OFFLINE, M_POKED, M_GRUMPY, MOOD_N };
const char *MOOD_NAME[MOOD_N] = { "idle", "focus", "happy", "joy", "wow", "starstruck", "love", "curious",
                                  "suspicious", "determined", "alert", "shock", "sleepy", "asleep", "sad",
                                  "dizzy", "laugh", "wink", "bored", "smug", "squint", "cold", "hot", "wet",
                                  "cute", "yawn", "new", "offline", "poked", "grumpy" };

enum Glyph { G_PILL, G_HEART, G_STAR, G_SPIRAL, G_X, G_CHEVRON, G_CLOSED, G_ARC };
enum Mouth { MO_NONE, MO_SMILE, MO_O, MO_WAVY, MO_FLAT, MO_GRIN };
enum Fx : uint16_t { FX_Z = 1, FX_SPARK = 2, FX_EXCL = 4, FX_QUEST = 8, FX_BLUSH = 16, FX_SWEAT = 32,
                     FX_TEAR = 64, FX_NOTES = 128, FX_HEARTS = 256, FX_STEAM = 512, FX_DOTS = 1024,
                     FX_SHIVER = 2048, FX_BOB = 4096, FX_RAIN = 8192 };

struct EyeP { float x, y, w, h, lidT, tilt, lidB; };
struct Expr { EyeP L, R; uint8_t gL, gR, mouth; uint16_t fx, accent; bool red; float speed; };

static EyeP E(float w, float h, float lidT = 0, float tilt = 0, float lidB = 0, float x = 0, float y = 0) {
  return { x, y, w, h, lidT, tilt, lidB };
}

Expr makeExpr(int m) {
  Expr e;
  e.L = e.R = E(40, 52);
  e.gL = e.gR = G_PILL;
  e.mouth = MO_NONE;
  e.fx = 0;
  e.accent = C_YELLOW;
  e.red = false;
  e.speed = 10;
  switch (m) {
    case M_FOCUS:      e.L = e.R = E(42, 48, 0.14f); break;
    case M_HAPPY:      e.L = e.R = E(46, 46, 0, 0, 0.55f); e.fx = FX_BOB; break;
    case M_JOY:        e.L = e.R = E(48, 46, 0, 0, 0.58f); e.fx = FX_BLUSH | FX_NOTES | FX_BOB; e.accent = C_PINK; e.mouth = MO_SMILE; break;
    case M_WOW:        e.L = e.R = E(52, 60); e.mouth = MO_O; e.fx = FX_SPARK; e.speed = 16; break;
    case M_STAR:       e.gL = e.gR = G_STAR; e.L = e.R = E(58, 58); e.fx = FX_SPARK; e.mouth = MO_GRIN; break;
    case M_LOVE:       e.gL = e.gR = G_HEART; e.L = e.R = E(54, 50); e.fx = FX_HEARTS; e.accent = C_RED; e.mouth = MO_SMILE; break;
    case M_CURIOUS:    e.L = e.R = E(42, 50, 0.18f, -0.3f); e.fx = FX_QUEST; break;
    case M_SUSPICIOUS: e.L = E(46, 44, 0.52f, 0.08f); e.R = E(46, 44, 0.38f, 0.08f); e.mouth = MO_FLAT; break;
    case M_DETERMINED: e.L = e.R = E(46, 46, 0.34f, 0.55f); e.red = true; e.fx = FX_EXCL; e.accent = C_WHITE; break;
    case M_ALERT:      e.L = e.R = E(46, 58); e.fx = FX_EXCL; e.accent = C_RED; e.speed = 18; break;
    case M_SHOCK:      e.L = e.R = E(24, 28); e.mouth = MO_O; e.fx = FX_SHIVER; e.speed = 25; break;
    case M_SLEEPY:     e.L = e.R = E(42, 46, 0.56f, -0.12f); e.speed = 3; break;
    case M_ASLEEP:     e.gL = e.gR = G_CLOSED; e.fx = FX_Z; e.accent = C_CYAN; e.speed = 3; break;
    case M_SAD:        e.L = e.R = E(40, 46, 0.3f, -0.55f, 0, 0, 5); e.speed = 5; break;
    case M_DIZZY:      e.gL = e.gR = G_SPIRAL; e.L = e.R = E(48, 48); e.mouth = MO_WAVY; break;
    case M_LAUGH:      e.gL = e.gR = G_CHEVRON; e.L = e.R = E(40, 40); e.mouth = MO_GRIN; e.fx = FX_BOB | FX_BLUSH; e.accent = C_PINK; break;
    case M_WINK:       e.L = E(44, 50, 0, 0, 0.25f); e.gR = G_ARC; e.R = E(44, 40); e.mouth = MO_SMILE; e.fx = FX_BLUSH; e.accent = C_PINK; break;
    case M_BORED:      e.L = e.R = E(44, 40, 0.5f); e.mouth = MO_FLAT; e.speed = 4; break;
    case M_SMUG:       e.L = e.R = E(46, 42, 0.44f, -0.12f, 0.22f); e.mouth = MO_SMILE; break;
    case M_SQUINT:     e.L = e.R = E(50, 14); e.mouth = MO_FLAT; break;
    case M_COLD:       e.L = e.R = E(38, 46, 0.15f, -0.2f); e.fx = FX_SHIVER; e.mouth = MO_WAVY; break;
    case M_HOT:        e.L = e.R = E(44, 44, 0.36f, -0.3f); e.fx = FX_SWEAT | FX_STEAM; e.accent = C_CYAN; e.mouth = MO_O; break;
    case M_WET:        e.L = e.R = E(40, 50, 0.12f, -0.25f); e.fx = FX_RAIN; e.accent = C_CYAN; break;
    case M_CUTE:       e.L = e.R = E(28, 34); e.fx = FX_BLUSH; e.accent = C_PINK; e.mouth = MO_SMILE; break;
    case M_YAWN:       e.L = e.R = E(46, 12, 0, 0, 0, 0, -4); e.mouth = MO_O; e.speed = 5; break;
    case M_NEW:        e.gL = e.gR = G_STAR; e.L = e.R = E(60, 60); e.fx = FX_SPARK | FX_BOB; e.mouth = MO_GRIN; break;
    case M_OFFLINE:    e.L = e.R = E(40, 44, 0.3f, -0.5f, 0, 0, 5); e.fx = FX_DOTS; e.speed = 4; break;
    case M_POKED:      e.L = e.R = E(44, 40, 0, 0, 0.3f); e.fx = FX_BLUSH; e.accent = C_PINK; e.mouth = MO_SMILE; e.speed = 20; break;
    case M_GRUMPY:     e.L = e.R = E(44, 40, 0.42f, 0.5f); e.red = true; e.mouth = MO_FLAT; break;
  }
  return e;
}

struct FaceRT {
  EyeP L = E(40, 52), R = E(40, 52);
  uint8_t gL = G_PILL, gR = G_PILL, mouth = MO_NONE;
  uint16_t fx = 0, accent = C_YELLOW;
  float red = 0;
  float gx = 0, gy = 0, tgx = 0, tgy = 0;
  float blink = 0;
  int blinkDir = 0;
  uint32_t nextBlink = 2000;
  int mood = M_IDLE;
  bool dim = false;                 // softer colours at night
  int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
  bool needFull = true;
  uint32_t lastT = 0;
} fc;

static int mnx, mny, mxx, mxy;
static inline void mark(float x0, float y0, float x1, float y1) {
  mnx = min(mnx, (int)x0 - 1); mny = min(mny, (int)y0 - 1);
  mxx = max(mxx, (int)x1 + 2); mxy = max(mxy, (int)y1 + 2);
}

// ---------------- drawing primitives ----------------
static void thick(GFXcanvas1 &c, float x0, float y0, float x1, float y1, int r) {
  float dx = x1 - x0, dy = y1 - y0;
  int n = max(1, (int)(sqrtf(dx * dx + dy * dy) / max(0.8f, r * 0.9f)));
  for (int i = 0; i <= n; i++) c.fillCircle((int)(x0 + dx * i / n), (int)(y0 + dy * i / n), r, 1);
  mark(min(x0, x1) - r, min(y0, y1) - r, max(x0, x1) + r, max(y0, y1) + r);
}

static void arcPath(GFXcanvas1 &c, float cx, float cy, float rx, float ry, float a0, float a1, int r) {
  float px = cx + cosf(a0) * rx, py = cy + sinf(a0) * ry;
  for (int i = 1; i <= 12; i++) {
    float a = a0 + (a1 - a0) * i / 12;
    float x = cx + cosf(a) * rx, y = cy + sinf(a) * ry;
    thick(c, px, py, x, y, r);
    px = x; py = y;
  }
}

static void heart(GFXcanvas1 &c, float cx, float cy, float s) {
  float r = s * 0.27f;
  c.fillCircle(cx - r * 0.95f, cy - s * 0.12f, r, 1);
  c.fillCircle(cx + r * 0.95f, cy - s * 0.12f, r, 1);
  c.fillTriangle(cx - s * 0.52f, cy - s * 0.04f, cx + s * 0.52f, cy - s * 0.04f, cx, cy + s * 0.46f, 1);
  mark(cx - s / 2 - 1, cy - s * 0.12f - r, cx + s / 2 + 1, cy + s * 0.46f);
}

static void star(GFXcanvas1 &c, float cx, float cy, float ro, float ri, float rot) {
  for (int i = 0; i < 5; i++) {
    float a = rot - PI / 2 + i * 2 * PI / 5;
    float ox = cx + cosf(a) * ro, oy = cy + sinf(a) * ro;
    float l = a - PI / 5, r = a + PI / 5;
    c.fillTriangle(cx, cy, ox, oy, cx + cosf(l) * ri, cy + sinf(l) * ri, 1);
    c.fillTriangle(cx, cy, ox, oy, cx + cosf(r) * ri, cy + sinf(r) * ri, 1);
  }
  mark(cx - ro, cy - ro, cx + ro, cy + ro);
}

static void sparkle(GFXcanvas1 &c, int x, int y, int s) {
  c.drawFastHLine(x - s, y, 2 * s + 1, 1);
  c.drawFastVLine(x, y - s, 2 * s + 1, 1);
  if (s > 2) { c.drawPixel(x - 1, y - 1, 1); c.drawPixel(x + 1, y - 1, 1); c.drawPixel(x - 1, y + 1, 1); c.drawPixel(x + 1, y + 1, 1); }
  mark(x - s, y - s, x + s, y + s);
}

static void drop(GFXcanvas1 &c, int x, int y, int r) {
  c.fillCircle(x, y, r, 1);
  c.fillTriangle(x - r, y, x + r, y, x, y - r * 2 - 1, 1);
  mark(x - r, y - r * 2 - 1, x + r, y + r);
}

static void note(GFXcanvas1 &c, int x, int y) {
  c.fillCircle(x, y, 2, 1);
  c.drawFastVLine(x + 2, y - 8, 9, 1);
  c.drawLine(x + 2, y - 8, x + 5, y - 5, 1);
  mark(x - 2, y - 8, x + 5, y + 2);
}

static void textGlyph(GFXcanvas1 &c, int x, int y, int size, const char *s) {
  c.setTextSize(size);
  c.setTextColor(1);
  c.setCursor(x, y);
  c.print(s);
  mark(x, y, x + 6 * size * strlen(s), y + 8 * size);
}

// ---------------- eyes ----------------
static float eyeCX(int side, const EyeP &e) { return SCR_W / 2 + side * 58 + e.x + fc.gx * 22; }
static float eyeCY(const EyeP &e) { return FACE_H / 2 + e.y + fc.gy * 9; }

void drawEye(int side, const EyeP &e, uint8_t glyph, uint32_t t) {
  float cx = eyeCX(side, e), cy = eyeCY(e);
  float w = e.w, h = e.h;                          // both eyes stay the same size: they move together
  if (fc.fx & FX_BOB) cy += sinf(t / 140.0f) * 2.5f;
  if (fc.fx & FX_SHIVER) cx += (int)(hash32(t / 45 + side * 7) % 3) - 1;
  float bl = 1 - fc.blink * 0.92f;
  float half = h * 0.5f + 1;                       // keep the eye inside its band when looking up / down
  cy = clampf(cy, half, FACE_H - half);

  switch (glyph) {
    case G_PILL: {
      int W = max(2, (int)w), H = max(2, (int)(h * bl));
      int x0 = (int)(cx - W / 2.0f), y0 = (int)(cy - H / 2.0f);
      faceA.fillRoundRect(x0, y0, W, H, min(W, H) / 2, 1);
      mark(x0, y0, x0 + W, y0 + H);
      if (e.lidT > 0.01f || fabsf(e.tilt) > 0.01f) {
        float ly = y0 + e.lidT * H;
        float d = e.tilt * H * 0.35f;
        float yl = side < 0 ? ly - d : ly + d;          // inner corner is the one nearer the middle
        float yr = side < 0 ? ly + d : ly - d;
        int ax = x0 - 3, bx = x0 + W + 3, top = y0 - 3;
        faceA.fillTriangle(ax, top, bx, top, bx, (int)yr, 0);
        faceA.fillTriangle(ax, top, bx, (int)yr, ax, (int)yl, 0);
      }
      if (e.lidB > 0.01f) {
        float topY = y0 + H * (1 - e.lidB);
        float ry = H * 0.95f, rx = W * 0.62f;
        faceA.fillEllipse((int)cx, (int)(topY + ry), (int)rx, (int)ry, 0);
      }
      break;
    }
    case G_HEART: heart(faceB, cx, cy, min(w, h) * (1 + 0.07f * sinf(t / 110.0f)) * bl); break;
    case G_STAR: {
      float s = min(w, h) * bl;
      star(faceB, cx, cy, s / 2, s / 4.6f, t / 900.0f * side);
      break;
    }
    case G_SPIRAL: {
      float R = min(w, h) / 2 * bl, rot = t / 150.0f * side;
      float px = cx, py = cy;
      for (int i = 1; i <= 40; i++) {
        float a = rot + i * 0.42f, r = R * i / 40;
        float x = cx + cosf(a) * r, y = cy + sinf(a) * r;
        thick(faceA, px, py, x, y, 2);
        px = x; py = y;
      }
      break;
    }
    case G_X: {
      float s = min(w, h) * 0.38f;
      thick(faceA, cx - s, cy - s, cx + s, cy + s, 3);
      thick(faceA, cx - s, cy + s, cx + s, cy - s, 3);
      break;
    }
    case G_CHEVRON: {
      float s = min(w, h) * 0.42f, dir = side < 0 ? 1 : -1;   // > <
      thick(faceA, cx - dir * s, cy - s, cx + dir * s, cy, 3);
      thick(faceA, cx + dir * s, cy, cx - dir * s, cy + s, 3);
      break;
    }
    case G_CLOSED: arcPath(faceA, cx, cy - h * 0.08f, w * 0.48f, h * 0.22f, 0.25f, PI - 0.25f, 3); break;
    case G_ARC:    arcPath(faceA, cx, cy + h * 0.15f, w * 0.48f, h * 0.32f, PI + 0.25f, 2 * PI - 0.25f, 3); break;
  }
}

void drawMouth(uint32_t t) {
  float mx = SCR_W / 2 + fc.gx * 14, my = FACE_H - 10 + fc.gy * 3;
  switch (fc.mouth) {
    case MO_SMILE: arcPath(faceA, mx, my - 4, 9, 5, 0.35f, PI - 0.35f, 1); break;
    case MO_O:
      faceA.fillEllipse(mx, my, 5, 6, 1); faceA.fillEllipse(mx, my, 2, 3, 0);
      mark(mx - 5, my - 6, mx + 5, my + 6);
      break;
    case MO_WAVY: {
      float px = mx - 12, py = my + sinf(t / 90.0f) * 2;
      for (int x = -10; x <= 12; x += 2) {
        float y = my + sinf(x * 0.6f + t / 90.0f) * 2;
        thick(faceA, px, py, mx + x, y, 1);
        px = mx + x; py = y;
      }
      break;
    }
    case MO_FLAT: thick(faceA, mx - 7, my, mx + 7, my, 1); break;
    case MO_GRIN:
      faceA.fillEllipse(mx, my - 4, 11, 8, 1);
      faceA.fillRect(mx - 12, my - 13, 25, 9, 0);
      mark(mx - 11, my - 4, mx + 11, my + 4);
      break;
  }
}

void drawFx(uint32_t t) {
  uint16_t f = fc.fx;
  if (f & FX_Z) {
    for (int i = 0; i < 3; i++) {
      float ph = ((t / 28 + i * 33) % 100) / 100.0f;
      textGlyph(faceB, 250 + (int)(ph * 34) + i * 3, 40 - (int)(ph * 36), i == 1 ? 2 : 1, "z");
    }
  }
  if (f & FX_SPARK) {
    const int P[4][2] = { { 52, 10 }, { 270, 14 }, { 40, 56 }, { 282, 54 } };
    for (int i = 0; i < 4; i++) sparkle(faceB, P[i][0], P[i][1], 1 + (int)(3.5f * fabsf(sinf(t / 260.0f + i * 1.7f))));
  }
  if (f & FX_EXCL) textGlyph(faceB, 284, 4 + (int)(fabsf(sinf(t / 120.0f)) * 3), 3, "!");
  if (f & FX_QUEST) textGlyph(faceB, 278, 6 + (int)(sinf(t / 300.0f) * 3), 3, "?");
  if (f & FX_BLUSH) {
    for (int s = -1; s <= 1; s += 2) {
      int bx = SCR_W / 2 + s * 58 + fc.gx * 22, by = FACE_H / 2 + 25 + fc.gy * 9;
      faceB.fillEllipse(bx + s * 6, by, 9, 3, 1);
      mark(bx + s * 6 - 9, by - 3, bx + s * 6 + 9, by + 3);
    }
  }
  if (f & FX_SWEAT) drop(faceB, SCR_W / 2 + 58 + 30, 12 + (t / 45) % 22, 3);
  if (f & FX_TEAR) drop(faceB, SCR_W / 2 - 58 - 12, 48 + (t / 35) % 18, 2);
  if (f & FX_NOTES) {
    for (int i = 0; i < 2; i++) {
      float ph = ((t / 25 + i * 50) % 100) / 100.0f;
      int x = i ? 280 : 30, y = 62 - (int)(ph * 50);
      note(faceB, x + (int)(sinf(ph * 6) * 4), y);
    }
  }
  if (f & FX_HEARTS) {
    for (int i = 0; i < 2; i++) {
      float ph = ((t / 22 + i * 50) % 100) / 100.0f;
      heart(faceB, i ? 286 : 34, 62 - ph * 52, 10);
    }
  }
  if (f & FX_STEAM) {
    for (int s = -1; s <= 1; s += 2) {
      int bx = SCR_W / 2 + s * 104;
      float ph = (t % 1200) / 1200.0f;
      float px = bx, py = 40;
      for (int k = 1; k <= 8; k++) {
        float y = 40 - k * 4 - ph * 4, x = bx + sinf(k * 0.9f + t / 200.0f) * 3;
        thick(faceB, px, py, x, y, 0);
        px = x; py = y;
      }
    }
  }
  if (f & FX_DOTS) {
    int n = (t / 400) % 4;
    for (int i = 0; i < n; i++) { faceA.fillCircle(150 + i * 10, FACE_H - 8, 2, 1); mark(148 + i * 10, FACE_H - 10, 152 + i * 10, FACE_H - 6); }
  }
  if (f & FX_RAIN) {
    for (int i = 0; i < 10; i++) {
      uint32_t h = hash32(i * 7717);
      int x = 20 + h % 280, y = (int)((t / 9 + h % 97) % (FACE_H + 8)) - 6;
      faceB.drawFastVLine(x, y, 4, 1);
      mark(x, y, x + 1, y + 4);
    }
  }
}

// ---------------- animation ----------------
void faceUpdate(uint32_t now) {
  float dt = fc.lastT ? min(0.1f, (now - fc.lastT) / 1000.0f) : 0.03f;
  fc.lastT = now;
  Expr x = makeExpr(fc.mood);
  float k = 1 - expf(-dt * x.speed);
  EyeP *cur[2] = { &fc.L, &fc.R };
  EyeP tgt[2] = { x.L, x.R };
  for (int i = 0; i < 2; i++) {
    EyeP &c = *cur[i];
    const EyeP &g = tgt[i];
    c.x = approach(c.x, g.x, k); c.y = approach(c.y, g.y, k);
    c.w = approach(c.w, g.w, k); c.h = approach(c.h, g.h, k);
    c.lidT = approach(c.lidT, g.lidT, k); c.tilt = approach(c.tilt, g.tilt, k);
    c.lidB = approach(c.lidB, g.lidB, k);
  }
  fc.mouth = x.mouth;
  fc.fx = x.fx;
  fc.accent = x.accent;
  fc.red = approach(fc.red, x.red ? 1 : 0, k);

  bool swap = x.gL != fc.gL || x.gR != fc.gR;
  if (swap && fc.blinkDir == 0) fc.blinkDir = 1;
  bool plain = fc.gL == G_PILL && fc.gR == G_PILL;
  if (!swap && fc.blinkDir == 0 && plain && now > fc.nextBlink && fc.mood != M_ASLEEP) {
    fc.blinkDir = 1;
    fc.nextBlink = now + ((esp_random() % 6 == 0) ? 260 : 1800 + esp_random() % 4200);   // sometimes a double blink
  }
  if (fc.blinkDir == 1) {
    fc.blink += dt * 16;
    if (fc.blink >= 1) { fc.blink = 1; fc.gL = x.gL; fc.gR = x.gR; fc.blinkDir = -1; }
  } else if (fc.blinkDir == -1) {
    fc.blink -= dt * 10;
    if (fc.blink <= 0) { fc.blink = 0; fc.blinkDir = 0; }
  }
  float gk = 1 - expf(-dt * 14);
  fc.gx = approach(fc.gx, fc.tgx, gk);
  fc.gy = approach(fc.gy, fc.tgy, gk);
}

// Jump straight to an expression (no easing) - used for the expression sheet.
void faceSnap(int mood) {
  fc.mood = mood;
  Expr x = makeExpr(mood);
  fc.L = x.L; fc.R = x.R; fc.gL = x.gL; fc.gR = x.gR;
  fc.mouth = x.mouth; fc.fx = x.fx; fc.accent = x.accent; fc.red = x.red ? 1 : 0;
  fc.blink = 0; fc.blinkDir = 0;
}

void faceRender(uint32_t t) {
  faceA.fillScreen(0);
  faceB.fillScreen(0);
  mnx = SCR_W; mny = FACE_H; mxx = 0; mxy = 0;
  drawEye(-1, fc.L, fc.gL, t);
  drawEye(1, fc.R, fc.gR, t);
  drawMouth(t);
  drawFx(t);
}

uint16_t faceFg() {
  uint16_t base = fc.dim ? rgb565(150, 162, 190) : C_WHITE;
  return fc.red > 0.05f ? blend565(base, C_RED, (int)(fc.red * 256)) : base;
}

// Where the face goes on screen. scale 1 = full size (320 x 70); smaller scales
// are drawn by sampling the full-size layers, so every expression works at any size.
struct FaceView { int x, y, w, h; float scale; };

static inline bool bitAt(const uint8_t *buf, int x, int y) {
  if (x < 0 || y < 0 || x >= SCR_W || y >= FACE_H) return false;
  return buf[y * ((SCR_W + 7) / 8) + (x >> 3)] & (0x80 >> (x & 7));
}

// Streams the face to the sink: only the changed rectangle at full size, the
// whole (small) panel otherwise.
void facePush(Sink &s, bool full, const FaceView &v) {
  uint16_t fg = faceFg(), ac = fc.dim ? blend565(fc.accent, C_BLACK, 70) : fc.accent;
  const uint8_t *A = faceA.getBuffer(), *Bp = faceB.getBuffer();
  if (v.scale >= 0.99f) {
    int x0 = min(mnx, fc.bx0), y0 = min(mny, fc.by0), x1 = max(mxx, fc.bx1), y1 = max(mxy, fc.by1);
    fc.bx0 = mnx; fc.by0 = mny; fc.bx1 = mxx; fc.by1 = mxy;
    if (full || fc.needFull) { x0 = 0; y0 = 0; x1 = SCR_W; y1 = FACE_H; fc.needFull = false; }
    x0 = max(0, x0); y0 = max(0, y0); x1 = min(SCR_W, x1); y1 = min(FACE_H, y1);
    if (x1 <= x0 || y1 <= y0) return;
    const int stride = (SCR_W + 7) / 8;
    s.begin(v.x + x0, v.y + y0, x1 - x0, y1 - y0);
    for (int y = y0; y < y1; y++) {
      const uint8_t *ra = A + y * stride, *rb = Bp + y * stride;
      for (int x = x0; x < x1; x++) {
        uint8_t m = 0x80 >> (x & 7);
        lineBuf[x - x0] = (rb[x >> 3] & m) ? ac : (ra[x >> 3] & m) ? fg : C_BLACK;
      }
      s.row(lineBuf, x1 - x0);
    }
    s.end();
    return;
  }
  // small panel: each output pixel looks at a 3x3 grid inside its source block
  fc.needFull = true;
  float inv = 1.0f / v.scale, d = inv * 0.33f;
  s.begin(v.x, v.y, v.w, v.h);
  for (int oy = 0; oy < v.h; oy++) {
    float sy = FACE_H / 2 + (oy + 0.5f - v.h / 2.0f) * inv;
    for (int ox = 0; ox < v.w; ox++) {
      float sx = SCR_W / 2 + (ox + 0.5f - v.w / 2.0f) * inv;
      int na = 0, nb = 0;
      for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
          int px = (int)(sx + i * d), py = (int)(sy + j * d);
          if (bitAt(Bp, px, py)) nb++;
          else if (bitAt(A, px, py)) na++;
        }
      lineBuf[ox] = nb >= 3 ? ac : na >= 4 ? fg : C_BLACK;
    }
    s.row(lineBuf, v.w);
  }
  s.end();
}

#include "effects.h"
#include <Adafruit_NeoPixel.h>
#include <math.h>

struct RGBf { float r, g, b; };

static inline RGBf rgb(uint32_t c) { return { ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f }; }
static inline RGBf mul(RGBf a, float k) { return { a.r * k, a.g * k, a.b * k }; }
static inline RGBf add(RGBf a, RGBf b) { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
static inline RGBf mix(RGBf a, RGBf b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
static inline RGBf maxc(RGBf a, RGBf b) { return { fmaxf(a.r, b.r), fmaxf(a.g, b.g), fmaxf(a.b, b.b) }; }
static const RGBf WHITE = { 1, 1, 1 };
static const RGBf BLACK = { 0, 0, 0 };

static uint32_t rngState = 0x12345678;
static inline uint32_t rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return rngState; }
static inline float frand() { return (rnd() & 0xFFFFFF) / 16777216.f; }
static inline float frac(float x) { return x - floorf(x); }
static inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

static RGBf hsv(float h, float s, float v) {
  h = frac(h) * 6; int i = (int)h; float f = h - i;
  float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  switch (i) { case 0: return { v, t, p }; case 1: return { q, v, p }; case 2: return { p, v, t };
               case 3: return { p, q, v }; case 4: return { t, p, v }; default: return { v, p, q }; }
}

#define MAXP 12
struct Layer {
  Look look;
  bool active = false;
  uint32_t t0 = 0;
  RGBf trail[MAX_LEDS];
  float px[MAXP], pv[MAXP]; uint8_t pk[MAXP]; bool pon[MAXP];
  float m[6];
  void reset(const Look &l, uint32_t now) {
    look = l; active = true; t0 = now;
    for (int i = 0; i < MAX_LEDS; i++) trail[i] = BLACK;
    for (int i = 0; i < MAXP; i++) pon[i] = false;
    for (int i = 0; i < 6; i++) m[i] = 0;
  }
};

static Adafruit_NeoPixel strip(MAX_LEDS, PIN_LED, NEO_RGB + NEO_KHZ800);
static Layer cur, prev;
static uint32_t transStart = 0;
static bool saberRetract = false;   // prev layer is a lightsaber retracting
static uint32_t lastFrame = 0;
static RGBf outA[MAX_LEDS], outB[MAX_LEDS];

static void fadeTrail(Layer &L, int n, float dt, float tau) {
  float k = expf(-dt / tau);
  for (int i = 0; i < n; i++) L.trail[i] = mul(L.trail[i], k);
}
static void stamp(Layer &L, int n, float pos, float width, RGBf c) {
  int a = (int)floorf(pos - width - 1), b = (int)ceilf(pos + width + 1);
  for (int i = max(a, 0); i <= min(b, n - 1); i++) {
    float v = clamp01(1 - fabsf(i - pos) / width);
    if (v > 0) L.trail[i] = maxc(L.trail[i], mul(c, v));
  }
}
static int spawn(Layer &L) { for (int i = 0; i < MAXP; i++) if (!L.pon[i]) { L.pon[i] = true; return i; } return -1; }

// Render one layer into out[]. retract: <0 none, else 0..1 how far a lightsaber has retracted.
static void render(Layer &L, int n, float dt, const FxInputs &in, RGBf *out, float retract) {
  const Look &k = L.look;
  float t = (millis() - L.t0) / 1000.f;
  float sp = 0.25f + k.speed / 50.f;
  RGBf c1 = rgb(k.c1), c2 = rgb(k.c2);
  float c = (n - 1) / 2.f, half = n / 2.f;

  switch (k.effect) {
  case FX_OFF: for (int i = 0; i < n; i++) out[i] = BLACK; break;

  case FX_SOLID: for (int i = 0; i < n; i++) out[i] = c1; break;

  case FX_BREATHE: {
    float v = 0.06f + 0.94f * (0.5f - 0.5f * cosf(2 * PI * t * sp / 4));
    for (int i = 0; i < n; i++) out[i] = mul(c1, v);
  } break;

  case FX_FLASH: {
    bool on = frac(t * sp) < 0.5f;
    for (int i = 0; i < n; i++) out[i] = on ? c1 : c2;
  } break;

  case FX_FLOW:
    for (int i = 0; i < n; i++) {
      float v = powf(frac((float)i / n * 2 - t * sp * 0.5f), 3);
      out[i] = add(mul(c1, v), mul(c2, 0.06f));
    }
    break;

  case FX_MARQUEE: {
    int s = (int)floorf(t * sp * 8);
    for (int i = 0; i < n; i++) out[i] = ((i + s) % 3 == 0) ? c1 : mul(c2, 0.15f);
  } break;

  case FX_CYCLE: { RGBf h = hsv(t * sp * 0.05f, 1, 1); for (int i = 0; i < n; i++) out[i] = h; } break;

  case FX_RAINBOW: for (int i = 0; i < n; i++) out[i] = hsv((float)i / n + t * sp * 0.1f, 1, 1); break;

  case FX_PROGRESS: {
    float p = clamp01(in.progress) * n;
    float edge = 0.55f + 0.45f * sinf(t * 4 * sp);
    for (int i = 0; i < n; i++) {
      if (i + 1 <= p) out[i] = c1;
      else if (i < p) out[i] = add(mul(c1, (p - i) * edge), mul(c2, 0.08f));
      else out[i] = mul(c2, 0.08f);
    }
    if (p < 0.5f) out[0] = mul(c1, 0.2f + 0.6f * edge);
  } break;

  case FX_SOUND: {
    // level rises from the centre; quiet = cool colours, loud = warm
    L.m[0] = fmaxf(in.sound, L.m[0] * expf(-dt / 0.25f));
    float lvl = L.m[0];
    float len = lvl * half;
    RGBf col = hsv(0.62f - 0.62f * lvl, 1, 1);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c);
      float v = clamp01(len - d + 0.5f);
      out[i] = add(mul(col, v), mul(hsv(0.62f, 1, 1), 0.04f));
    }
  } break;

  case FX_KNIGHT: case FX_CYLON: {
    bool kitt = k.effect == FX_KNIGHT;
    float P = (kitt ? 1.6f : 3.0f) / sp;
    float ph = frac(t / P) * 2; ph = ph > 1 ? 2 - ph : ph;
    if (!kitt) ph = 0.5f - 0.5f * cosf(ph * PI);   // Cylon eye eases at the ends
    float pos = ph * (n - 1);
    fadeTrail(L, n, dt, kitt ? 0.16f : 0.07f);
    stamp(L, n, pos, kitt ? 2.0f : 2.8f, c1);
    for (int i = 0; i < n; i++) out[i] = add(L.trail[i], mul(c1, 0.015f));
  } break;

  case FX_FLUX: {
    // Fast zaps: a bright pulse shoots in from both ends and hits the middle in a white flash.
    // They come in quick pairs (zap zap ... zap zap), a little faster as the print goes on.
    float travel = 0.2f / sp;
    float pause = (0.55f - 0.25f * clamp01(in.progress)) / sp;
    if (t >= L.m[0]) {
      int p = spawn(L);
      if (p >= 0) { L.px[p] = 0; L.pv[p] = 1; L.pk[p] = 255; }
      L.m[5] = L.m[5] > 0 ? 0 : 1;                       // alternate: 1st zap of pair / 2nd zap
      L.m[0] = t + (L.m[5] > 0 ? 0.16f / sp : pause * (0.85f + 0.3f * frand()));
    }
    L.m[1] *= expf(-dt / 0.09f);
    for (int i = 0; i < n; i++) out[i] = mul(c1, 0.05f);
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      L.px[p] += dt / travel;
      if (L.px[p] >= 1) { L.pon[p] = false; L.m[1] = 1; continue; }
      float pos = L.px[p] * c;
      for (int i = 0; i < n; i++) {
        float side[2] = { (float)i, (float)(n - 1 - i) };
        float v = 0;
        for (int sd = 0; sd < 2; sd++) {
          float d = side[sd] - pos;
          v += d < 0 ? expf(d / 1.4f) : expf(-d * d / 0.5f);
        }
        out[i] = add(out[i], mul(mix(c1, WHITE, 0.3f), v));
      }
    }
    RGBf flash = mix(c1, c2, 0.85f);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c);
      out[i] = add(out[i], mul(flash, expf(-d * d / 5.f) * L.m[1]));
    }
  } break;

  case FX_SABER: {
    float lit = clamp01(t / 0.45f);
    if (retract >= 0) lit = 1 - clamp01(retract);
    float len = lit * n;
    if (t >= L.m[1]) { L.m[0] = 0.82f + 0.18f * frand(); L.m[1] = t + 0.04f; }
    L.m[2] += (L.m[0] - L.m[2]) * clamp01(dt * 25);
    float hum = L.m[2] * (0.96f + 0.04f * sinf(t * 37));
    for (int i = 0; i < n; i++) {
      float v = clamp01(len - i);
      RGBf col = mix(c1, WHITE, (i + 1 >= len && len < n) ? 0.5f : 0.08f);
      out[i] = mul(col, v * hum);
    }
  } break;

  case FX_WARP:
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c) / half;
      float w = fmaxf(0, cosf(2 * PI * (d * 1.5f - t * sp * 0.9f)));
      float v = 0.18f + 0.82f * w * w * w * w;
      float core = expf(-d * 5) * (0.7f + 0.3f * sinf(t * sp * 6));
      out[i] = add(mul(c1, v), mul(mix(c1, WHITE, 0.6f), core * 0.6f));
    }
    break;

  case FX_TRACTOR:
    for (int i = 0; i < n; i++) {
      float v = 0.55f + 0.25f * sinf(i * 0.7f + t * 2.2f * sp) + 0.2f * sinf(i * 1.9f - t * 3.3f * sp);
      out[i] = mul(c1, clamp01(v));
    }
    break;

  case FX_HAL: {
    float br = 0.72f + 0.28f * sinf(2 * PI * t * sp / 5);
    RGBf warm = rgb(0xFFC060);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c) / half;
      float v = expf(-(d * 2.2f) * (d * 2.2f)) * br + 0.03f;
      out[i] = mul(mix(c1, warm, expf(-(d * 9) * (d * 9)) * 0.7f), v);
    }
  } break;

  case FX_TRON: {
    if (!L.m[5]) {   // set up three light cycles
      for (int p = 0; p < 3; p++) { L.pon[p] = true; L.px[p] = frand() * n; }
      L.pv[0] = 18; L.pv[1] = 11; L.pv[2] = -14; L.m[5] = 1;
    }
    fadeTrail(L, n, dt, 0.35f);
    for (int p = 0; p < 3; p++) {
      L.px[p] += L.pv[p] * sp * dt;
      if (L.px[p] >= n) L.px[p] -= n;
      if (L.px[p] < 0) L.px[p] += n;
      RGBf col = p == 1 ? c2 : c1;
      stamp(L, n, L.px[p], 1.1f, mix(col, WHITE, 0.25f));
    }
    for (int i = 0; i < n; i++) out[i] = L.trail[i];
  } break;

  case FX_MATRIX: {
    fadeTrail(L, n, dt, 0.4f);
    if (frand() < dt * 3.5f * sp) {
      int p = spawn(L);
      if (p >= 0) { L.px[p] = n - 1 - frand() * n * 0.3f; L.pv[p] = (6 + frand() * 9); }
    }
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      L.px[p] -= L.pv[p] * sp * dt;
      if (L.px[p] < -1) { L.pon[p] = false; continue; }
      stamp(L, n, L.px[p], 1.0f, c1);
    }
    if (frand() < dt * 6) { int i = rnd() % n; L.trail[i] = maxc(L.trail[i], mul(c1, 0.25f)); }
    for (int i = 0; i < n; i++) out[i] = L.trail[i];
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      int i = (int)roundf(L.px[p]);
      if (i >= 0 && i < n) out[i] = mix(c1, WHITE, 0.6f);
    }
  } break;

  case FX_REDALERT: {
    float P = 1.4f / sp, ph = frac(t / P);
    float pulse = sinf(PI * ph); pulse *= pulse;
    float sweep = ph * (half + 2);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c);
      float band = clamp01(1 - fabsf(d - sweep) / 1.6f);
      out[i] = add(mul(c1, 0.1f + 0.9f * pulse), mul(c2, band * 0.5f * pulse));
    }
  } break;

  case FX_ARC: {
    float br = 0.85f + 0.15f * sinf(2 * PI * t * sp / 3);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c) / half;
      float v = (0.35f + 0.65f * expf(-(d * 1.6f) * (d * 1.6f))) * br * (0.95f + 0.05f * frand());
      out[i] = mul(mix(c1, WHITE, expf(-(d * 5) * (d * 5)) * 0.7f), v);
    }
  } break;

  case FX_HYPER: {
    // stars stretch faster and faster, white flash, then the blue hyperspace tunnel
    float P = 7.0f / sp, u = frac(t / P);
    fadeTrail(L, n, dt, 0.1f);
    if (u < 0.4f) {
      float a = u / 0.4f;
      if (frand() < dt * (4 + 40 * a * a)) {
        int p = spawn(L);
        if (p >= 0) { L.px[p] = 0; L.pv[p] = (8 + 90 * a * a) * (frand() < 0.5f ? 1 : -1); }
      }
    }
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      L.px[p] += L.pv[p] * dt * sp;
      if (fabsf(L.px[p]) > half + 1) { L.pon[p] = false; continue; }
      stamp(L, n, c + L.px[p], 1.0f, u < 0.45f ? c1 : mix(c2, WHITE, 0.5f));
    }
    for (int i = 0; i < n; i++) out[i] = L.trail[i];
    if (u >= 0.4f && u < 0.5f) {
      float f = 1 - (u - 0.4f) / 0.1f;
      for (int i = 0; i < n; i++) out[i] = add(out[i], mul(c1, f));
    }
    if (u >= 0.45f) {
      float in2 = clamp01((u - 0.45f) / 0.1f) * clamp01((1 - u) / 0.06f);
      if (frand() < dt * 10) { int p = spawn(L); if (p >= 0) { L.px[p] = 0; L.pv[p] = 60 * (frand() < 0.5f ? 1 : -1); } }
      for (int i = 0; i < n; i++) {
        float d = fabsf(i - c);
        float v = 0.35f + 0.25f * sinf(d * 2.5f - t * 10 * sp) + 0.1f * frand();
        out[i] = add(out[i], mul(c2, v * in2));
      }
    }
  } break;

  case FX_PORTAL:
    for (int i = 0; i < n; i++) {
      bool left = i < c;
      float x = fabsf(i - c) / half;
      float w = fmaxf(0, sinf(2 * PI * (x * 2 + t * sp * 0.8f)));
      float v = 0.4f + 0.6f * w * w;
      out[i] = mul(left ? c1 : c2, v);
      if (fabsf(i - c) < 1.0f) out[i] = add(out[i], mul(WHITE, 0.3f + 0.5f * frand()));
    }
    break;

  case FX_TELEPORT: {
    float P = 4.5f / sp, u = frac(t / P);
    float dens = u < 0.6f ? u / 0.6f : (u < 0.8f ? 1 : 1 - (u - 0.8f) / 0.2f);
    fadeTrail(L, n, dt, 0.15f);
    for (int i = 0; i < n; i++)
      if (frand() < dens * dt * 14) L.trail[i] = maxc(L.trail[i], mul(mix(c1, WHITE, 0.4f), 0.6f + 0.4f * frand()));
    for (int i = 0; i < n; i++) {
      float glow = dens * 0.22f * (0.8f + 0.2f * sinf(i * 1.3f + t * 9));
      out[i] = add(L.trail[i], mul(c2, glow));
    }
  } break;

  case FX_PROTON: {
    // charges up (follows the heat-up when the printer is heating), then crackles
    float charge; bool crackle;
    if (in.heating) { charge = clamp01(in.heat); crackle = charge >= 0.99f; }
    else { float u = frac(t / (4.0f / sp)); charge = clamp01(u / 0.65f); crackle = u >= 0.65f; }
    float lit = charge * n;
    for (int i = 0; i < n; i++) {
      if (crackle) {
        out[i] = mul(c1, 0.35f + 0.65f * frand());
        if (frand() < 0.12f) out[i] = mix(c2, WHITE, 0.5f);
      } else if (i < lit) {
        float v = 0.35f + 0.65f * (i + 1) / fmaxf(lit, 1);
        out[i] = mul(c1, v * clamp01(lit - i));
        if (i + 1 >= lit) out[i] = mix(out[i], WHITE, 0.4f + 0.3f * sinf(t * 20));
      } else out[i] = mul(c1, 0.03f);
    }
  } break;

  default: for (int i = 0; i < n; i++) out[i] = BLACK;
  }
}

void fxBegin() {
  strip.begin();
  strip.clear();
  strip.show();
  rngState ^= esp_random();
  Look off; off.effect = FX_OFF; off.c1 = 0; off.c2 = 0; off.speed = 50; off.bright = 0;
  cur.reset(off, millis());
}

static bool sameLook(const Look &a, const Look &b) {
  return a.effect == b.effect && a.c1 == b.c1 && a.c2 == b.c2 && a.speed == b.speed && a.bright == b.bright;
}

void fxSetLook(const Look &look) {
  if (cur.active && sameLook(cur.look, look)) return;
  uint32_t now = millis();
  if (cur.active && cur.look.effect == look.effect) {   // only colour/speed/brightness changed: no restart
    cur.look = look;
    return;
  }
  prev = cur;
  saberRetract = prev.look.effect == FX_SABER;
  transStart = now;
  cur.reset(look, now + (saberRetract ? 450 : 0));
}

void fxFrame(const FxInputs &in) {
  uint32_t now = millis();
  float dt = lastFrame ? (now - lastFrame) / 1000.f : 0.016f;
  if (dt > 0.1f) dt = 0.1f;
  lastFrame = now;
  int n = cfg.leds;

  float tr = (now - transStart) / 1000.f;
  bool inTrans = prev.active && (saberRetract ? tr < 0.45f : tr < 0.35f);

  if (inTrans && saberRetract) {
    render(prev, n, dt, in, outA, tr / 0.45f);
    float k = prev.look.bright / 100.f;
    for (int i = 0; i < n; i++) outA[i] = mul(outA[i], k);
  } else {
    if ((int32_t)(now - cur.t0) < 0) cur.t0 = now;
    render(cur, n, dt, in, outA, -1);
    float k = cur.look.bright / 100.f;
    for (int i = 0; i < n; i++) outA[i] = mul(outA[i], k);
    if (inTrans) {
      render(prev, n, dt, in, outB, -1);
      float a = tr / 0.35f, kb = prev.look.bright / 100.f;
      for (int i = 0; i < n; i++) outA[i] = mix(mul(outB[i], kb), outA[i], a);
    } else prev.active = false;
  }

  if (in.soundMod) {
    static float sm = 0;
    sm += (clamp01(in.sound) - sm) * clamp01(dt * 12);
    float k = 0.2f + 0.8f * sm;
    for (int i = 0; i < n; i++) outA[i] = mul(outA[i], k);
  }

  // master brightness, gamma, power limit
  float master = cfg.on ? cfg.master / 100.f : 0;
  static uint8_t px[MAX_LEDS][3];
  uint32_t sum = 0;
  for (int i = 0; i < n; i++) {
    float ch[3] = { outA[i].r, outA[i].g, outA[i].b };
    for (int j = 0; j < 3; j++) {
      float v = clamp01(ch[j]) * master;
      v = powf(v, 1.8f);
      px[i][j] = (uint8_t)(v * 255 + 0.5f);
      sum += px[i][j];
    }
  }
  // ~20 mA per channel at full drive
  float ma = sum * 20.f / 255.f;
  float scale = ma > cfg.powerLimitMa ? cfg.powerLimitMa / ma : 1;

  strip.updateLength(n);
  for (int i = 0; i < n; i++) {
    uint8_t r = px[i][0] * scale, g = px[i][1] * scale, b = px[i][2] * scale;
    uint8_t o[3];
    switch (cfg.order) {          // strip is driven as raw RGB; reorder here
      case 0: o[0] = g; o[1] = r; o[2] = b; break;   // GRB
      case 1: o[0] = r; o[1] = g; o[2] = b; break;   // RGB
      case 2: o[0] = b; o[1] = r; o[2] = g; break;   // BRG
      case 3: o[0] = r; o[1] = b; o[2] = g; break;   // RBG
      case 4: o[0] = g; o[1] = b; o[2] = r; break;   // GBR
      default: o[0] = b; o[1] = g; o[2] = r; break;  // BGR
    }
    int idx = cfg.reverse ? n - 1 - i : i;
    strip.setPixelColor(idx, o[0], o[1], o[2]);
  }
  strip.show();
}

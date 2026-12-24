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
static inline float hash01(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return (x & 0xFFFFFF) / 16777216.f; }
static inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

static RGBf hsv(float h, float s, float v) {
  h = frac(h) * 6; int i = (int)h; float f = h - i;
  float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  switch (i) { case 0: return { v, t, p }; case 1: return { q, v, p }; case 2: return { p, v, t };
               case 3: return { p, q, v }; case 4: return { t, p, v }; default: return { v, p, q }; }
}

static void toHsv(RGBf c, float &h, float &s, float &v) {
  float mx = fmaxf(c.r, fmaxf(c.g, c.b)), mn = fminf(c.r, fminf(c.g, c.b)), d = mx - mn;
  v = mx; s = mx > 0 ? d / mx : 0; h = 0;
  if (d > 0) {
    if (mx == c.r) h = fmodf((c.g - c.b) / d, 6.f);
    else if (mx == c.g) h = (c.b - c.r) / d + 2;
    else h = (c.r - c.g) / d + 4;
    h /= 6; if (h < 0) h += 1;
  }
}

#define MAXP 12
struct Layer {
  Look look;
  bool active = false;
  uint32_t t0 = 0;
  RGBf trail[MAX_LEDS];
  float px[MAXP], pv[MAXP]; uint8_t pk[MAXP]; bool pon[MAXP];
  float m[10];
  void reset(const Look &l, uint32_t now) {
    look = l; active = true; t0 = now;
    for (int i = 0; i < MAX_LEDS; i++) trail[i] = BLACK;
    for (int i = 0; i < MAXP; i++) pon[i] = false;
    for (int i = 0; i < 10; i++) m[i] = 0;
  }
};

static Adafruit_NeoPixel strip(MAX_LEDS, PIN_LED, NEO_RGB + NEO_KHZ800);
static Layer cur, prev;
static uint32_t transStart = 0;
static float outro = 0;              // seconds the previous effect gets to finish first (lightsaber retracting, race start, boss blowing up)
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

// Render one layer into out[]. retract: <0 none, else 0..1 how far the ending of the effect is (see outro).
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

  case FX_AMBULANCE: {
    float th = 2 * PI * t * sp * 0.9f;
    float aL = fmaxf(0, sinf(th)); aL *= aL;
    float aR = fmaxf(0, -sinf(th)); aR *= aR;
    for (int i = 0; i < n; i++) {
      float wl = clamp01((c - i) / 3.f + 0.5f);
      out[i] = add(mul(c1, (0.04f + aL) * wl), mul(c2, (0.04f + aR) * (1 - wl)));
    }
  } break;

  case FX_POLICE: {
    float H = 0.55f / sp;
    bool leftTurn = frac(t / (2 * H)) < 0.5f;
    float u = frac(t / H);
    bool on = u < 0.22f || (u >= 0.33f && u < 0.55f);
    for (int i = 0; i < n; i++) {
      bool left = i < n / 2.f;
      float v = (left == leftTurn && on) ? 1.f : 0.03f;
      out[i] = mul(left ? c1 : c2, v);
    }
  } break;

  case FX_FIRETRUCK: {
    float s = 0.5f + 0.5f * sinf(2 * PI * t * sp * 0.6f);
    fadeTrail(L, n, dt, 0.09f);
    stamp(L, n, s * (n - 1), 2.2f, c1);
    stamp(L, n, (1 - s) * (n - 1), 2.2f, c2);
    for (int i = 0; i < n; i++) out[i] = add(L.trail[i], mul(c1, 0.03f));
  } break;

  case FX_HAZARD: {
    bool on = frac(t * sp * 0.75f) < 0.5f;
    for (int i = 0; i < n; i++) out[i] = on ? c1 : mul(c1, 0.02f);
  } break;

  case FX_TURN: {
    float u = frac(t * sp * 0.8f);
    float fill = u < 0.55f ? u / 0.55f * n : (u < 0.8f ? n : 0);
    for (int i = 0; i < n; i++) out[i] = add(mul(c1, clamp01(fill - i)), mul(c1, 0.02f));
  } break;

  case FX_BEACON: {
    float th = 2 * PI * t * sp * 0.7f;
    RGBf hot = mix(c1, WHITE, 0.25f);
    for (int i = 0; i < n; i++) {
      float x = (float)i / (n - 1);
      float v = powf(fmaxf(0, cosf(th - x * PI)), 8);
      out[i] = add(mul(c1, 0.05f), mul(hot, v));
    }
  } break;

  case FX_LIGHTHOUSE: {
    float th = 2 * PI * t * sp * 0.18f;
    float pos = c + (c + 4) * sinf(th);
    float inten = 0.35f + 0.65f * (0.5f + 0.5f * cosf(th));
    for (int i = 0; i < n; i++) {
      float d = i - pos;
      out[i] = add(c2, mul(c1, expf(-d * d / 11.5f) * inten));
    }
  } break;

  case FX_CANDLE: {
    if (t >= L.m[1]) { L.m[0] = 0.55f + 0.45f * frand(); L.m[1] = t + 0.04f + 0.1f * frand(); }
    L.m[2] += (L.m[0] - L.m[2]) * clamp01(dt * 14);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c) / half;
      float g = expf(-(d * 1.9f) * (d * 1.9f));
      out[i] = mul(mix(c1, c2, g * g), (0.04f + g) * L.m[2]);
    }
  } break;

  case FX_CAMPFIRE:
    for (int i = 0; i < n; i++) {
      if (frand() < dt * 9 * sp) L.trail[i].g = 0.15f + 0.85f * frand();
      L.trail[i].r += (L.trail[i].g - L.trail[i].r) * clamp01(dt * 10);
      float dn = fabsf(i - c) / half;
      float v = clamp01(L.trail[i].r * (1.15f - 0.4f * dn));
      out[i] = v < 0.5f ? mul(c1, v * 2) : mix(c1, c2, (v - 0.5f) * 2);
    }
    break;

  case FX_LAVA: {
    float bp[4];
    for (int k2 = 0; k2 < 4; k2++) bp[k2] = c + c * 0.9f * sinf(t * sp * (0.22f + 0.11f * k2) + k2 * 1.9f);
    float w = 1.5f + n * 0.05f;
    for (int i = 0; i < n; i++) {
      float f = 0;
      for (int k2 = 0; k2 < 4; k2++) { float d = i - bp[k2]; f += expf(-d * d / (w * w)); }
      f = clamp01(f * 1.2f);
      out[i] = mix(c2, c1, f * f * (3 - 2 * f));
    }
  } break;

  case FX_AURORA:
    for (int i = 0; i < n; i++) {
      float a = 0.5f + 0.5f * sinf(i * 0.33f + t * sp * 0.45f);
      float b = 0.5f + 0.5f * sinf(i * 0.17f - t * sp * 0.31f + 1.3f);
      out[i] = mul(mix(c1, c2, b), 0.2f + 0.8f * a * a);
    }
    break;

  case FX_OCEAN:
    for (int i = 0; i < n; i++) {
      float w = 0.5f + 0.25f * sinf(i * 0.55f - t * sp * 1.5f) + 0.25f * sinf(i * 0.27f + t * sp * 0.9f);
      float foam = clamp01((w - 0.78f) * 5);
      out[i] = mix(mul(c1, 0.25f + 0.75f * w), c2, foam * 0.85f);
    }
    break;

  case FX_STORM: {
    // Two kinds of strike, picked at random with long random gaps between them:
    //  - fork lightning: a bolt at a random spot runs out both ways in jagged runs with side branches, then re-strikes 0-2 times
    //  - a full bolt: cracks across the bar from one end, the whole bar strobes once or twice, then it snaps back along the same path
    if (L.m[0] == 0) L.m[0] = 1.f + 2.f * frand();
    int ph = (int)L.m[2];
    float since = t - L.m[1];
    float D1 = 0.16f / sp, SB = 0.12f / sp, D3 = 0.12f / sp, D2 = L.m[4] * SB;
    if (ph == 0) fadeTrail(L, n, dt, 0.06f);
    if (ph == 0 && t >= L.m[0]) {
      if (L.m[6] <= 0 && frand() < 0.5f) {              // full bolt across the bar
        ph = 1; L.m[1] = t; since = 0;
        L.m[3] = frand() < 0.5f ? 1.f : -1.f;
        L.m[4] = 1.f + (float)(rnd() % 2); D2 = L.m[4] * SB;
        for (int i = 0; i < n; i++) L.trail[i].r = frand() < 0.15f ? 0.12f : 0.55f + 0.45f * frand();
        for (int f = 0; f < 3; f++) {                    // forks: short bright flares with dark gaps beside them
          int fp = rnd() % n;
          for (int j = -2; j <= 2; j++) { int i = fp + j; if (i >= 0 && i < n) L.trail[i].r = (j == 0) ? 1.f : (abs(j) == 1 ? 0.9f : 0.08f); }
        }
      } else {                                          // fork lightning
        L.m[8] = 1;
        bool fresh = L.m[6] <= 0;
        if (!fresh) L.m[6] -= 1; else { L.m[6] = floorf(frand() * 3.f); L.m[7] = 2 + frand() * (n - 4); }
        L.m[0] = t + (L.m[6] > 0 ? 0.06f + 0.12f * frand() : (2.f + 5.f * frand()) / sp);
        int tips = fresh ? 3 + (int)(rnd() % 3) : 2;
        for (int k2 = 0; k2 < tips; k2++) {
          int p = spawn(L); if (p < 0) break;
          L.px[p] = L.m[7] + (frand() - 0.5f) * 2; L.pv[p] = (frand() < 0.5f ? -1 : 1) * (80 + 140 * frand()); L.pk[p] = 5 + rnd() % 14;
        }
        stamp(L, n, L.m[7], 1.2f, mix(c2, WHITE, 0.8f));
      }
    }
    if (ph == 1 && since >= D1) { ph = 2; L.m[1] = t; since = 0; }
    if (ph == 2 && since >= D2) { ph = 3; L.m[1] = t; since = 0; }
    if (ph == 3 && since >= D3) {
      ph = 0; L.m[0] = t + (2.f + 5.f * frand()) / sp;
      for (int i = 0; i < n; i++) L.trail[i] = BLACK;
    }
    L.m[2] = (float)ph;
    L.m[8] *= expf(-dt / 0.08f);
    RGBf bolt = mix(c2, WHITE, 0.7f), sky = mix(c2, WHITE, 0.4f), core = bolt;
    // fork branches grow along the bar
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      float old = L.px[p]; L.px[p] += L.pv[p] * dt;
      int a = (int)floorf(old), b = (int)floorf(L.px[p]), dn = L.pv[p] > 0 ? 1 : -1;
      for (int i = a + dn; dn > 0 ? i <= b : i >= b; i += dn) {
        if (i < 0 || i >= n || L.pk[p] == 0) { L.pk[p] = 0; break; }
        if (frand() > 0.15f) L.trail[i] = maxc(L.trail[i], mul(core, 0.55f + 0.45f * frand()));
        L.pk[p]--;
        if (frand() < 0.12f) {
          int q = spawn(L);
          if (q >= 0) { L.px[q] = i + (frand() < 0.5f ? -2 : 2); L.pv[q] = (frand() < 0.5f ? -1 : 1) * (70 + 120 * frand()); L.pk[q] = L.pk[p] / 2 + 1; }
        }
      }
      if (L.pk[p] == 0) L.pon[p] = false;
    }
    bool flash = ph == 2 && fmodf(since, SB) < SB * 0.45f;
    for (int i = 0; i < n; i++) {
      float cloud = 0.5f + 0.5f * sinf(i * 0.35f + t * 0.7f);
      RGBf o = mul(c1, 0.12f + 0.16f * cloud);
      int q = L.m[3] > 0 ? i : n - 1 - i;
      float pr = L.trail[i].r;
      if (ph == 0) {
        o = add(add(o, mul(c2, L.m[8] * 0.22f)), L.trail[i]);
      } else if (ph == 1) {
        float head = since / D1 * n;
        if (q <= head) o = add(o, mul(q > head - 2 ? WHITE : bolt, pr));
        o = add(o, mul(sky, 0.08f));
      } else if (ph == 2) {
        o = add(o, flash ? add(mul(sky, 0.75f), mul(bolt, pr * 0.25f)) : mul(bolt, pr * 0.3f));
      } else {
        if (q < (1 - since / D3) * n) o = add(o, mul(bolt, pr * 0.6f));
      }
      out[i] = o;
    }
  } break;

  case FX_RAIN: {
    if (frand() < dt * 5 * sp) { int p = spawn(L); if (p >= 0) { L.px[p] = frand() * (n - 1); L.pv[p] = 0; } }
    for (int i = 0; i < n; i++) out[i] = c2;
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      L.pv[p] += dt * sp * 1.2f;
      if (L.pv[p] >= 1) { L.pon[p] = false; continue; }
      float a = L.pv[p], r = a * 6, inten = (1 - a) * (1 - a);
      for (int i = 0; i < n; i++) {
        float dd = fabsf(i - L.px[p]) - r;
        out[i] = add(out[i], mul(c1, expf(-dd * dd / 0.9f) * inten));
      }
    }
  } break;

  case FX_SNOW:
    fadeTrail(L, n, dt, 0.7f);
    if (frand() < dt * 7 * sp) { int i = rnd() % n; L.trail[i] = maxc(L.trail[i], mul(c1, 0.5f + 0.5f * frand())); }
    for (int i = 0; i < n; i++) out[i] = add(L.trail[i], c2);
    break;

  case FX_SUNRISE: {
    // dark -> red -> yellow as the sun comes up, then the sky turns light blue (edges first, the sun last), then it fades out
    float u = frac(t / (30.f / sp));
    float lvl = clamp01(u / 0.5f);
    lvl = lvl * lvl * (3 - 2 * lvl);
    float sk = clamp01((u - 0.5f) / 0.28f);
    float fade = u < 0.93f ? 1.f : 1 - (u - 0.93f) / 0.07f;
    RGBf sky = rgb(0x70C0FF);
    for (int i = 0; i < n; i++) {
      float dn = fabsf(i - c) / half;
      float v = clamp01(lvl * 1.6f - 0.55f * dn);
      RGBf col = v < 0.5f ? mul(c1, v * 2) : mix(c1, c2, (v - 0.5f) * 2);
      float bl = clamp01(sk * 1.7f - 0.7f * (1 - dn));
      bl = bl * bl * (3 - 2 * bl);
      out[i] = mul(mix(col, mul(sky, 0.85f), bl), fade);
    }
  } break;

  case FX_HEARTBEAT: {
    float ph = frac(t * sp * 0.85f);
    float b1 = (ph - 0.06f) / 0.04f, b2 = (ph - 0.24f) / 0.05f;
    float beat = expf(-b1 * b1) + 0.65f * expf(-b2 * b2);
    for (int i = 0; i < n; i++) {
      float dn = fabsf(i - c) / half;
      out[i] = mul(c1, clamp01(0.04f + beat * (1 - 0.55f * dn)));
    }
  } break;

  case FX_XMAS: {
    RGBf warm = rgb(0xFFC060);
    for (int i = 0; i < n; i++) {
      RGBf col = (i % 3 == 0) ? c1 : ((i % 3 == 1) ? c2 : warm);
      float s = 0.5f + 0.5f * sinf(t * sp * 2.2f + i * 2.399f);
      out[i] = mul(col, 0.2f + 0.8f * s * s);
    }
  } break;

  case FX_HALLOWEEN: {
    if (t >= L.m[1]) { L.m[0] = 0.6f + 0.4f * frand(); L.m[1] = t + 0.05f + 0.12f * frand(); }
    L.m[2] += (L.m[0] - L.m[2]) * clamp01(dt * 12);
    float u = frac(t / (7.f / sp)), pos = u * (n + 12) - 6;
    for (int i = 0; i < n; i++) {
      float band = expf(-((i - pos) * (i - pos)) / 9.f);
      RGBf base = mul(c1, L.m[2] * (0.55f + 0.25f * sinf(i * 0.5f + t * sp * 1.3f)));
      out[i] = mix(base, mul(c2, 0.9f), clamp01(band));
    }
  } break;

  case FX_FIREWORKS: {
    fadeTrail(L, n, dt, 0.3f);
    if (t >= L.m[0] && L.m[3] == 0) {
      int p = spawn(L);
      if (p >= 0) {
        float dir = frand() < 0.5f ? 1.f : -1.f;
        L.px[p] = dir > 0 ? 0 : n - 1; L.pv[p] = dir * (28 + 10 * frand()); L.pk[p] = 0;
        L.m[1] = n * (0.25f + 0.5f * frand()); L.m[3] = 1;
      }
    }
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      L.px[p] += L.pv[p] * dt * sp;
      if (L.pk[p] == 0) {
        bool hit = L.pv[p] > 0 ? L.px[p] >= L.m[1] : L.px[p] <= L.m[1];
        if (hit) {
          float bx = L.px[p];
          L.pon[p] = false; L.m[3] = 0; L.m[0] = t + (0.7f + 1.6f * frand()) / sp;
          uint8_t kind = frand() < 0.5f ? 1 : 2;
          stamp(L, n, bx, 3.f, mix(kind == 1 ? c1 : c2, WHITE, 0.6f));
          for (int s = 0; s < 9; s++) {
            int q = spawn(L); if (q < 0) break;
            L.px[q] = bx; L.pv[q] = (3 + 13 * frand()) * (frand() < 0.5f ? 1 : -1); L.pk[q] = kind;
          }
        } else stamp(L, n, L.px[p], 1.0f, mix(c1, WHITE, 0.7f));
      } else {
        L.pv[p] *= expf(-dt * 1.6f);
        if (fabsf(L.pv[p]) < 1.5f) { L.pon[p] = false; continue; }
        stamp(L, n, L.px[p], 0.9f, L.pk[p] == 1 ? c1 : c2);
      }
    }
    for (int i = 0; i < n; i++) out[i] = L.trail[i];
  } break;

  case FX_DISCO: {
    fadeTrail(L, n, dt, 0.15f);
    if (t >= L.m[0]) {
      L.m[0] = t + 0.2f / sp;
      for (int rep = 0; rep < 2; rep++) {
        int len = 3 + rnd() % 4, st = rnd() % n; RGBf col = hsv(frand(), 1, 1);
        for (int j = 0; j < len; j++) { int i = st + j; if (i < n) L.trail[i] = col; }
      }
    }
    for (int i = 0; i < n; i++) out[i] = L.trail[i];
  } break;

  case FX_STROBE: {
    bool on = frac(t * sp * 6) < 0.12f;
    for (int i = 0; i < n; i++) out[i] = on ? c1 : c2;
  } break;

  case FX_TWINKLE:
    for (int i = 0; i < n; i++) {
      float h = hash01((uint32_t)(i * 7919 + 13));
      float s = 0.5f + 0.5f * sinf(t * sp * (1.2f + 2.2f * h) + h * 40);
      out[i] = mul(h > 0.5f ? c1 : c2, 0.02f + powf(s, 10));
    }
    break;

  case FX_COMET: {
    float pos = frac(t * sp * 0.28f) * (n + 14) - 7;
    fadeTrail(L, n, dt, 0.22f);
    stamp(L, n, pos, 1.6f, c1);
    for (int i = 0; i < n; i++) {
      float v = fmaxf(fmaxf(L.trail[i].r, L.trail[i].g), L.trail[i].b);
      out[i] = mul(mix(c2, c1, clamp01(v * 1.3f)), v);
    }
    int h = (int)roundf(pos);
    if (h >= 0 && h < n) out[h] = mix(c1, WHITE, 0.7f);
  } break;

  case FX_BOUNCE: {
    float tau = frac(t * sp / 7.f) * 7.f + 0.8f;
    float D = 1.6f, amp = 1;
    while (tau >= D && amp > 0.06f) { tau -= D; D *= 0.72f; amp *= 0.52f; }
    float y = amp > 0.06f ? amp * 4 * (tau / D) * (1 - tau / D) : 0;
    fadeTrail(L, n, dt, 0.07f);
    stamp(L, n, y * (n - 1), 1.5f, c1);
    for (int i = 0; i < n; i++) out[i] = add(L.trail[i], mul(c2, i < 2 ? 0.5f : 0.03f));
  } break;

  case FX_PACMAN: {
    float pm = frac(t * sp * 0.11f) * (n + 16) - 6, gh = pm - 7;
    bool open = sinf(t * sp * 14) > 0;
    for (int i = 0; i < n; i++) {
      out[i] = (i % 3 == 1 && i > pm + 1) ? mul(WHITE, 0.3f) : BLACK;
      if (fabsf(i - pm) < (open ? 1.6f : 0.9f)) out[i] = c1;
      if (fabsf(i - gh) < 1.4f) out[i] = c2;
    }
  } break;

  case FX_NEON: {
    if (t >= L.m[1]) { L.m[2] = t + 0.25f + 0.4f * frand(); L.m[1] = L.m[2] + (1.5f + 3 * frand()) / sp; }
    bool flick = t < L.m[2];
    int step = (int)(t * 18);
    RGBf core = mix(c1, WHITE, 0.12f);
    for (int i = 0; i < n; i++) {
      float v = 1;
      if (flick) v = hash01((uint32_t)((i / 5) * 131 + step * 977)) < 0.5f ? 1.f : 0.08f;
      out[i] = add(mul(c2, 0.6f), mul(core, v));
    }
  } break;

  case FX_SONAR: {
    float u = frac(t / (3.2f / sp)), r = u * (half + 3);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c), dd = d - r;
      float ring = expf(-dd * dd / 1.3f) * (1 - u);
      float wake = d < r ? 0.25f * expf(-(r - d) / 3.f) * (1 - u) : 0;
      float dot = expf(-d * d / 1.5f) * powf(1 - u, 4);
      out[i] = add(c2, mul(c1, clamp01(ring + wake + dot)));
    }
  } break;

  case FX_PLASMA:
    for (int i = 0; i < n; i++) {
      float w = 0.5f + 0.25f * sinf(i * 0.31f + t * sp * 0.8f) + 0.25f * sinf(i * 0.17f - t * sp * 0.55f + sinf(t * sp * 0.3f) * 2.f);
      out[i] = mix(c1, c2, w);
    }
    break;

  case FX_METEOR: {
    fadeTrail(L, n, dt, 0.16f);
    if (frand() < dt * 1.3f * sp) {
      int p = spawn(L);
      if (p >= 0) { float dir = frand() < 0.5f ? 1.f : -1.f; L.pv[p] = dir * (22 + 26 * frand()); L.px[p] = dir > 0 ? -1 : n; }
    }
    for (int p = 0; p < MAXP; p++) if (L.pon[p]) {
      L.px[p] += L.pv[p] * dt * sp;
      if (L.px[p] < -2 || L.px[p] > n + 1) { L.pon[p] = false; continue; }
      stamp(L, n, L.px[p], 1.2f, mix(c1, WHITE, 0.4f));
    }
    for (int i = 0; i < n; i++) out[i] = add(L.trail[i], mul(c2, 0.03f));
  } break;

  case FX_BAND: {
    // One bar, three players: drums on the left, other instruments in the middle, cymbals on the right.
    // The colours blend from c1 to c2 across the bar (the middle gets the colour halfway between) so it reads as one light.
    L.m[0] = fmaxf(in.bass, L.m[0] * expf(-dt / 0.16f));
    L.m[1] = fmaxf(in.mid, L.m[1] * expf(-dt / 0.16f));
    L.m[2] = fmaxf(in.high, L.m[2] * expf(-dt / 0.09f));
    L.m[3] += (in.bass - L.m[3]) * clamp01(dt * 2.5f);                       // slow average of the bass
    if (in.bass > L.m[3] * 1.3f + 0.1f && t - L.m[5] > 0.14f) { L.m[4] = 1; L.m[5] = t; }   // a kick
    L.m[4] *= expf(-dt / 0.14f);
    float h1, s1, v1, h2, s2, v2;
    toHsv(c1, h1, s1, v1); toHsv(c2, h2, s2, v2);
    float dh = h2 - h1; if (dh > 0.5f) dh -= 1; if (dh < -0.5f) dh += 1;
    RGBf cm = hsv(h1 + dh * 0.5f, (s1 + s2) * 0.5f, 1);
    fadeTrail(L, n, dt, 0.07f);
    for (int r = 0; r < 2; r++)
      if (frand() < dt * 35 * L.m[2]) {
        int lo = (int)(n * 0.55f), i = lo + rnd() % (n - lo);
        L.trail[i] = maxc(L.trail[i], mix(c2, WHITE, 0.5f));
      }
    float wm = 0.12f + 0.14f * L.m[1];
    for (int i = 0; i < n; i++) {
      float x = (float)i / (n - 1);
      RGBf col = x < 0.5f ? mix(c1, cm, x * 2) : mix(cm, c2, (x - 0.5f) * 2);
      float len = 0.12f + L.m[0] * 0.4f;
      float vb = clamp01((len - x) * 8) * (0.3f + 0.7f * L.m[0]) + L.m[4] * expf(-x * 3) * 0.6f;
      float dm = (x - 0.5f) / wm;
      float vm = expf(-dm * dm) * (0.12f + 0.88f * L.m[1]) * (0.85f + 0.15f * sinf(i * 0.9f - t * 4));
      float dH = (1 - x) / 0.2f;
      float vh = expf(-dH * dH) * L.m[2] * 0.35f;
      out[i] = add(mul(col, clamp01(0.035f + vb + vm + vh)), L.trail[i]);
    }
  } break;

  case FX_VOICE: {
    // talks by itself; when the room is loud enough the microphone takes over for a moment
    if (in.sound > 0.35f) L.m[4] = 1.5f; else L.m[4] = fmaxf(0, L.m[4] - dt);
    if (t >= L.m[1]) {
      L.m[3] -= 1;
      if (L.m[3] < -1) L.m[3] = 6 + rnd() % 12;                 // syllables in the next sentence
      bool gap = L.m[3] < 0;
      L.m[2] = gap ? 0 : 0.25f + 0.75f * frand();
      L.m[1] = t + (gap ? 0.7f + 0.8f * frand() : 0.07f + 0.1f * frand()) / sp;
    }
    float want = L.m[4] > 0 ? clamp01(in.sound * 1.3f) : L.m[2];
    L.m[0] += (want - L.m[0]) * clamp01(dt * (want > L.m[0] ? 35.f : 14.f));
    float len = L.m[0] * (half + 0.5f);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c);
      out[i] = add(mul(c1, clamp01(len - d) * (1 - 0.35f * d / half)), mul(c1, 0.03f));
    }
  } break;

  case FX_GHOST: {
    // the ghost drifts closer and further away; pulses run outwards faster and change from c1 to c2 as it gets close
    float p = 0.5f - 0.5f * cosf(t * sp * 0.55f);
    p = clamp01(p * 0.8f + 0.2f * (0.5f + 0.5f * sinf(t * sp * 1.7f)));
    L.m[0] += dt * sp * (0.5f + 2.6f * p * p);
    RGBf col = mix(c1, c2, clamp01((p - 0.45f) * 2.2f));
    bool alarm = p > 0.85f && frac(t * 5) < 0.5f;
    for (int i = 0; i < n; i++) {
      float dn = fabsf(i - c) / half;
      float v = powf(frac(L.m[0] - dn * 1.3f), 3) * (0.5f + 0.5f * p);
      out[i] = (alarm && dn > 0.8f) ? mix(c2, WHITE, 0.5f) : add(mul(col, v), mul(col, 0.03f));
    }
  } break;

  case FX_DESTRUCT: {
    // blocks go out one at a time, faster and faster, then a flash
    float u = frac(t / (11.f / sp));
    int nb = max(2, n / 3), bw = max(1, n / nb);
    float x = u / 0.76f;
    int left = x < 1 ? (int)ceilf(nb * (1 - x * x)) : 0;
    float fl = u < 0.76f ? 0 : (u < 0.79f ? 1.f : clamp01(1 - (u - 0.79f) / 0.14f));
    int step = (int)(t * 9);
    for (int i = 0; i < n; i++) {
      int b = i / bw;
      bool on = b < left && (bw < 3 || i % bw != bw - 1);
      float v = 0.7f + 0.3f * hash01((uint32_t)(b * 71 + step * 503));
      if (b == left - 1) v = 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 14));
      RGBf fire = mix(c1, c2, fl);
      out[i] = on ? mul(c1, v) : mul(fire, fl * fl);
    }
  } break;

  case FX_FIVETONE: {
    // five notes, low on the left and high on the right, then a quicker answer
    static const uint8_t place[5] = { 3, 4, 2, 0, 1 };
    static const float hue[5] = { 0.78f, 0.60f, 0.36f, 0.11f, 0.0f };
    float T = 6.6f, u = fmodf(t * sp / 1.25f, T);
    fadeTrail(L, n, dt, 0.22f / sp);
    int note = -1; bool answer = u >= 3.7f;
    if (!answer) { float s = u / 0.55f; if (u < 3.3f) note = min(4, (int)s); if (note < 4 && note >= 0 && frac(s) > 0.8f) note = -1; }
    else { float s = (u - 3.7f) / 0.3f; if (u < 5.6f) note = min(4, (int)s); if (note < 4 && note >= 0 && frac(s) > 0.75f) note = -1; }
    if (note >= 0) {
      int z = place[note], a = z * n / 5, b = (z + 1) * n / 5;
      RGBf col = hsv(hue[z], answer ? 0.55f : 1.f, 1);
      for (int i = a; i < b; i++) L.trail[i] = maxc(L.trail[i], col);
    }
    for (int i = 0; i < n; i++) out[i] = add(L.trail[i], mul(hsv(hue[min(4, i * 5 / n)], 1, 1), 0.03f));
  } break;

  case FX_POLICEBOX: {
    // fades in and out as it lands: each pulse is more solid than the last, it stays a while, then it leaves again
    float u = frac(t / (19.f / sp));
    float solid = u < 0.42f ? u / 0.42f : (u < 0.62f ? 1.f : (u < 0.95f ? 1 - (u - 0.62f) / 0.33f : 0.f));
    float pulse = 0.5f - 0.5f * cosf(2 * PI * t * sp / 2.1f);
    float v = solid * solid + (1 - solid) * pulse * (0.25f + 0.75f * solid);
    if (u >= 0.95f) v = 0;
    float lamp = u >= 0.95f ? 0 : (solid >= 1 ? 1.f : pulse);
    for (int i = 0; i < n; i++) {
      float d = fabsf(i - c), dn = d / half;
      RGBf o = mul(c1, v * (0.75f + 0.25f * (1 - dn)));
      out[i] = add(o, mul(c2, lamp * expf(-d * d / 2.2f)));
    }
  } break;

  case FX_RACE: {
    // Five red lights, then lights out and away. While the printer heats up each light is a fifth of the way there,
    // and the start itself is played as the way out of this effect (retract) when the print begins.
    float go = -1, lit = 0;
    if (retract >= 0) go = retract * 1.3f;
    else if (in.live == 1) { L.m[9] = 1; lit = clamp01(in.heat) * 5; }
    else {
      L.m[9] = 0;
      if (L.m[1] == 0) { L.m[0] = t; L.m[1] = 0.6f + 1.4f * frand(); }     // m1: how long all five are held
      float e = (t - L.m[0]) * sp / 1.25f;
      if (e < 5 * 0.85f) lit = floorf(e / 0.85f) + 1;
      else if (e < 5 * 0.85f + L.m[1]) lit = 5;
      else { go = e - 5 * 0.85f - L.m[1]; if (go > 2.f) L.m[1] = 0; }
    }
    fadeTrail(L, n, dt, 0.12f);
    if (go > 0.25f) {
      float g = go - 0.25f, pos = (4 * g + 34 * g * g) * n / 27.f;
      if (pos < n + 4) stamp(L, n, pos, 1.8f, c2);
      if (pos > n) L.m[2] = 1;
    }
    for (int i = 0; i < n; i++) {
      int z = min(4, i * 5 / n), a = z * n / 5, b = (z + 1) * n / 5;
      bool gap = b - a >= 3 && i == b - 1 && z < 4;
      float v = go >= 0 || gap ? 0 : clamp01(lit - z);
      if (v > 0 && v < 1) v *= 0.35f + 0.35f * sinf(t * 5);                 // the light being worked on
      out[i] = add(mul(c1, go >= 0 || gap ? 0.f : fmaxf(0.04f, v)), L.trail[i]);
    }
  } break;

  case FX_STAR: {
    int step = (int)(t * sp * 7);
    for (int i = 0; i < n; i++) {
      RGBf col = hsv((i / 3) * 0.17f + step * 0.13f, 0.95f, 1);
      float s = hash01((uint32_t)(i * 977 + (int)(t * sp * 12) * 131));
      out[i] = s > 0.93f ? WHITE : mul(col, 0.8f);
    }
  } break;

  case FX_SHIELD: {
    // m0 shield left, m1 timer, m2 hit flash, m3 stage: 0 full, 1 being hit, 2 empty, 3 recharging; m4 where it was hit
    if (L.m[5] == 0) { L.m[5] = 1; L.m[0] = 1; L.m[1] = 1.5f; }
    L.m[1] -= dt * sp / 1.25f; L.m[2] *= expf(-dt / 0.09f);
    int stage = (int)L.m[3];
    if (stage == 3) L.m[0] = clamp01(L.m[0] + dt * sp / 1.25f / 1.4f);
    if (stage == 3 ? L.m[0] >= 1 : L.m[1] <= 0) {
      if (stage == 0) { L.m[3] = 1; }
      else if (stage == 1) {
        L.m[0] -= 0.14f + 0.16f * frand(); L.m[2] = 1; L.m[4] = frand(); L.m[1] = 0.2f + 0.5f * frand();
        if (L.m[0] <= 0.05f) { L.m[0] = 0; L.m[3] = 2; L.m[1] = 2.4f; }
      }
      else if (stage == 2) { L.m[3] = 3; }
      else { L.m[3] = 0; L.m[1] = 2.5f; L.m[2] = 0.6f; L.m[4] = 1; }
    }
    float edge = L.m[0] * n;
    bool alarm = (int)L.m[3] == 2 && frac(t * 2.5f) < 0.5f;
    for (int i = 0; i < n; i++) {
      float v = clamp01(edge - i);
      RGBf o = mul(c1, v * (0.7f + 0.15f * sinf(i * 0.6f - t * 3 * sp)));
      if ((int)L.m[3] == 3 && fabsf(i - edge) < 1.2f) o = mix(c1, WHITE, 0.7f);
      float dh = (i - L.m[4] * edge) / 2.f;
      o = add(o, mul(WHITE, L.m[2] * (0.25f * v + expf(-dh * dh))));
      if (alarm) o = add(o, mul(c2, 0.7f)); else o = add(o, mul(c2, 0.03f));
      out[i] = o;
    }
  } break;

  case FX_INVADERS: {
    // m0 front invader, m1 how many are shot, m2 next step, m3 shot (-1 none), m4 next shot, m5 wave size
    if (L.m[5] == 0) {
      L.m[5] = constrain(n / 7, 1, 4); L.m[1] = 0; L.m[3] = -1;
      L.m[0] = n - 1 - (L.m[5] - 1) * 4; L.m[2] = t + 0.5f / sp; L.m[4] = t + 0.9f / sp;
    }
    fadeTrail(L, n, dt, 0.13f);
    int wave = (int)L.m[5], shot = (int)L.m[1];
    if (shot >= wave) { if (t >= L.m[2]) L.m[5] = 0; }
    else {
      if (t >= L.m[2]) { L.m[0] -= 1; L.m[2] = t + 0.62f / sp; }
      float front = L.m[0] + shot * 4;
      if (front < 3) { for (int i = 0; i < n; i++) L.trail[i] = mul(c1, 0.8f); L.m[1] = wave; L.m[2] = t + 1.f / sp; L.m[3] = -1; }
      else if (L.m[3] < 0) { if (t >= L.m[4]) L.m[3] = 1; }
      else {
        L.m[3] += dt * 20 * sp;
        if (L.m[3] >= front) {
          stamp(L, n, front, 2.4f, mix(c1, WHITE, 0.6f));
          L.m[3] = -1; L.m[1] += 1; L.m[4] = t + (0.5f + 0.6f * frand()) / sp;
          if ((int)L.m[1] >= wave) L.m[2] = t + 1.2f / sp;
        }
      }
    }
    for (int i = 0; i < n; i++) out[i] = L.trail[i];
    for (int j = (int)L.m[1]; j < wave; j++)
      for (int w = 0; w < 2; w++) { int i = (int)L.m[0] + j * 4 + w; if (i >= 0 && i < n) out[i] = mul(c1, ((int)L.m[0] + w) & 1 ? 1.f : 0.45f); }
    out[0] = c2; if (n > 12) out[1] = mul(c2, 0.5f);
    int b = (int)L.m[3]; if (b > 0 && b < n) out[b] = WHITE;
  } break;

  case FX_BOSS: {
    // A health bar. While printing it is the part of the print that is left, and the boss blows up when the print is done
    // (as the way out of this effect, or here if the "complete" look is this effect too).
    // m0 health, m1 the old health still draining, m2 next hit, m3 stage: 0 filling, 1 fight, 2 blow up, 3 won; m4 stage start, m5 flash
    float boom = -1;
    if (retract >= 0) boom = retract;
    else {
      if (in.live == 2) {
        float h = 1 - clamp01(in.progress);
        if (L.m[9] == 0) { L.m[9] = 1; L.m[0] = L.m[1] = h; L.m[2] = t + 2; }
        L.m[3] = 1; L.m[0] = h;
        L.m[8] = in.progress;
        if (t >= L.m[2]) { L.m[5] = 1; L.m[2] = t + (2.5f + 3 * frand()) / sp; }
      } else if (in.live == 3) {
        if (L.m[3] < 2) { L.m[3] = 2; L.m[4] = t; }
        if (L.m[3] == 2 && t - L.m[4] > 1.6f) L.m[3] = 3;
      } else {
        L.m[9] = 0;
        float e = (t - L.m[4]) * sp;
        if (L.m[3] == 3) L.m[3] = 0;
        if (L.m[3] == 0) { L.m[0] = L.m[1] = clamp01(e / 1.4f); if (e >= 1.8f) { L.m[3] = 1; L.m[2] = t + 0.4f / sp; } }
        else if (L.m[3] == 1 && t >= L.m[2]) {
          L.m[0] -= 0.07f + 0.15f * frand(); L.m[5] = 1; L.m[2] = t + (0.35f + 0.7f * frand()) / sp;
          if (L.m[0] <= 0.03f) { L.m[0] = L.m[1] = 0; L.m[3] = 2; L.m[4] = t; }
        }
        else if (L.m[3] == 2 && e > 2.4f) { L.m[3] = 0; L.m[4] = t; }
      }
      if (L.m[3] == 2) boom = clamp01((t - L.m[4]) / 1.6f);
    }
    L.m[5] *= expf(-dt / 0.1f);
    L.m[1] = fmaxf(L.m[0], L.m[1] - dt * 0.35f * sp);
    if (boom >= 0) {
      float r = boom * 1.5f * (half + 2), k2 = (1 - boom) * (1 - boom);
      int step = (int)(t * 22);
      for (int i = 0; i < n; i++) {
        float d = fabsf(i - c), dd = d - r;
        float ember = hash01((uint32_t)(i * 313 + step * 7919));
        RGBf o = mul(mix(c1, c2, ember), d < r ? k2 * (0.3f + 0.7f * ember) : 0);
        o = add(o, mul(mix(c2, WHITE, 0.6f), expf(-dd * dd / 3.f) * (1 - boom)));
        out[i] = boom < 0.07f ? WHITE : o;
      }
    } else if (L.m[3] == 3) {
      for (int i = 0; i < n; i++) {
        float h = hash01((uint32_t)(i * 7919 + 13)), s = 0.5f + 0.5f * sinf(t * sp * (1.2f + 2.2f * h) + h * 40);
        out[i] = mul(c2, 0.12f + 0.88f * powf(s, 8));
      }
    } else {
      float hp = L.m[0] * n, old = L.m[1] * n;
      for (int i = 0; i < n; i++) {
        float v = clamp01(hp - i), g = clamp01(old - i) - v;
        RGBf o = add(mul(mix(c1, WHITE, L.m[5] * 0.6f), v * (0.8f + 0.2f * sinf(t * 2.5f + i * 0.4f))), mul(c2, fmaxf(0, g)));
        out[i] = add(o, mul(c1, 0.03f));
      }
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

static bool tripleOn = false;
static Layer zl[3];

void fxSetTriple(const Look *lk) {
  uint32_t now = millis();
  if (!tripleOn) { tripleOn = true; prev.active = false; for (int k = 0; k < 3; k++) zl[k].reset(lk[k], now); return; }
  for (int k = 0; k < 3; k++) { if (zl[k].look.effect != lk[k].effect) zl[k].reset(lk[k], now); else zl[k].look = lk[k]; }
}

static bool sameLook(const Look &a, const Look &b) {
  return a.effect == b.effect && a.c1 == b.c1 && a.c2 == b.c2 && a.speed == b.speed && a.bright == b.bright;
}

void fxSetLook(const Look &look, uint8_t nowLive) {
  if (tripleOn) { tripleOn = false; prev.active = false; cur.reset(look, millis()); return; }
  if (cur.active && sameLook(cur.look, look)) return;
  uint32_t now = millis();
  if (cur.active && cur.look.effect == look.effect) {   // only colour/speed/brightness changed: no restart
    cur.look = look;
    return;
  }
  prev = cur;
  // the race starts and the boss dies only when they were following a real print (m[9]) that got that far
  outro = prev.look.effect == FX_SABER ? 0.45f
        : prev.look.effect == FX_RACE && prev.m[9] > 0 && nowLive == 2 ? 1.3f
        : prev.look.effect == FX_BOSS && prev.m[9] > 0 && nowLive == 3 ? 1.6f : 0;
  transStart = now;
  cur.reset(look, now + (uint32_t)(outro * 1000));
}

static uint8_t shownPx[MAX_LEDS][3];
static int shownN = 0;
int fxLastFrame(uint8_t *dst) { int n = shownN; memcpy(dst, shownPx, n * 3); return n; }

void fxFrame(const FxInputs &in) {
  uint32_t now = millis();
  float dt = lastFrame ? (now - lastFrame) / 1000.f : 0.016f;
  if (dt > 0.1f) dt = 0.1f;
  lastFrame = now;
  int n = cfg.leds;

  if (tripleOn && n >= 3) {
    static float smT = 0;
    smT += (clamp01(in.sound) - smT) * clamp01(dt * 12);
    int z = n / 3, off[4] = { 0, z, 2 * z, n };
    static float sb[3] = { 0, 0, 0 };
    float bl[3] = { in.bass, in.mid, in.high };
    for (int k = 0; k < 3; k++) {
      int zn = off[k + 1] - off[k];
      int bd = zl[k].look.band;
      FxInputs zin = in;
      float lvl = smT;
      if (bd > 0) {   // this third follows one band of the music: it gets that level as its "sound"
        sb[bd - 1] += (bl[bd - 1] - sb[bd - 1]) * clamp01(dt * (bl[bd - 1] > sb[bd - 1] ? 30.f : 10.f));
        lvl = sb[bd - 1]; zin.sound = lvl;
      }
      render(zl[k], zn, dt, zin, outA + off[k], -1);
      float kb = zl[k].look.bright / 100.f * ((zl[k].look.react || bd > 0) ? 0.2f + 0.8f * lvl : 1.f);
      for (int i = off[k]; i < off[k + 1]; i++) outA[i] = mul(outA[i], kb);
    }
  } else {
    float tr = (now - transStart) / 1000.f;
    bool inTrans = prev.active && tr < (outro > 0 ? outro : 0.35f);

    if (inTrans && outro > 0) {
      render(prev, n, dt, in, outA, tr / outro);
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

  }

  if (cfg.lit > 0 && cfg.lit < n) for (int i = cfg.lit; i < n; i++) outA[i] = BLACK;   // only the first N LEDs are used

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
    shownPx[idx][0] = px[i][0] * scale; shownPx[idx][1] = px[i][1] * scale; shownPx[idx][2] = px[i][2] * scale;
    strip.setPixelColor(idx, o[0], o[1], o[2]);
  }
  shownN = n;
  strip.show();
}

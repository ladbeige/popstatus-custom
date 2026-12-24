#include "config.h"
#include <Preferences.h>
#include <ArduinoJson.h>
#include <nvs.h>

Config cfg;

static const char *EFFECT_NAMES[FX_COUNT] = {
  "Off", "Solid", "Breathing", "Flashing", "Flowing", "Marquee", "Colour cycle", "Rainbow",
  "Progress bar", "Sound reactive",
  "Knight Rider", "Cylon eye", "Flux capacitor", "Lightsaber", "Warp core", "Tractor beam",
  "HAL 9000", "Tron light cycles", "Matrix rain", "Red alert", "Arc reactor", "Hyperspace jump",
  "Portal", "Teleporter", "Proton pack",
  "Ambulance", "Police", "Fire engine", "Hazard lights", "Turn signal", "Tow truck beacon", "Lighthouse", "Candle", "Campfire", "Lava lamp", "Aurora", "Ocean waves", "Thunderstorm", "Rain", "Snowfall", "Sunrise", "Heartbeat", "Christmas lights", "Halloween", "Fireworks", "Disco", "Strobe", "Twinkling stars", "Comet", "Bouncing ball", "Pac-Man", "Neon sign", "Sonar", "Plasma", "Meteor shower", "Live band"
};
static const char *STATE_NAMES[ST_COUNT] = {
  "Offline", "Idle", "Heating", "Printing", "Paused", "Complete", "Error"
};

bool isPrivateIp(const String &s) {
  IPAddress ip;
  if (!ip.fromString(s)) return false;           // names like "example.com" are not accepted
  uint8_t a = ip[0], b = ip[1];
  return a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168) || (a == 169 && b == 254);
}

static const uint32_t FX_COLORS[FX_COUNT][2] = {
  {0x000000, 0x000000},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x000000},
  {0x0080FF, 0x000000},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x0040FF},
  {0xFFFFFF, 0x000000},
  {0xFF0000, 0x000000},
  {0xFF0000, 0x000000},
  {0xFFC020, 0xFFFFFF},
  {0x0040FF, 0x000000},
  {0x2080FF, 0x000000},
  {0x40A0FF, 0x000000},
  {0xFF0000, 0x000000},
  {0x00D0FF, 0xFF8000},
  {0x00FF40, 0x000000},
  {0xFF0000, 0xFFFFFF},
  {0x40C0FF, 0x000000},
  {0xFFFFFF, 0x2060FF},
  {0xFF8000, 0x0080FF},
  {0x60A0FF, 0xFFFFFF},
  {0xFF3010, 0x60A0FF},
  {0xFF0000, 0xFFFFFF},
  {0xFF0000, 0x0000FF},
  {0xFF0000, 0xFFFFFF},
  {0xFF8000, 0x000000},
  {0xFF8000, 0x000000},
  {0xFF8000, 0x000000},
  {0xFFF0C0, 0x001028},
  {0xFF9020, 0xFFD080},
  {0xFF4000, 0xFFC000},
  {0xFF4020, 0x300040},
  {0x00FF80, 0xA040FF},
  {0x0060FF, 0xFFFFFF},
  {0x2030A0, 0xC0D0FF},
  {0x60A0FF, 0x001030},
  {0xFFFFFF, 0x001030},
  {0xFF2000, 0xFFD060},
  {0xFF0020, 0x000000},
  {0xFF0000, 0x00FF00},
  {0xFF6000, 0x8000FF},
  {0xFF4040, 0x40A0FF},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x000000},
  {0xFFFFFF, 0x6080FF},
  {0x60C0FF, 0xFF4000},
  {0xFF3000, 0x0040FF},
  {0xFFE000, 0xFF2020},
  {0xFF40C0, 0x100010},
  {0x00FF60, 0x001008},
  {0xFF00A0, 0x0040FF},
  {0x80C0FF, 0x000000},
  {0xFF3000, 0x00A0FF}
};
uint32_t effectColor(uint8_t id, int which) { return id < FX_COUNT ? FX_COLORS[id][which ? 1 : 0] : 0xFFFFFF; }
const char *effectName(uint8_t id) { return id < FX_COUNT ? EFFECT_NAMES[id] : "?"; }
const char *stateName(uint8_t id) { return id < ST_COUNT ? STATE_NAMES[id] : "?"; }

static Look L(uint8_t e, uint32_t c1, uint32_t c2, uint8_t s, uint8_t b) {
  Look l; l.effect = e; l.c1 = c1; l.c2 = c2; l.speed = s; l.bright = b; return l;
}

void configDefaults() {
  cfg = Config();
  cfg.states[ST_OFFLINE]  = L(FX_KNIGHT,   0xFF0000, 0x000000, 50, 100);
  cfg.states[ST_IDLE]     = L(FX_BREATHE,  0xFFFFFF, 0x000000, 40, 50);
  cfg.states[ST_HEATING]  = L(FX_PROTON,   0xFF3010, 0x60A0FF, 50, 100);
  cfg.states[ST_PRINTING] = L(FX_PROGRESS, 0xFFFFFF, 0x0040FF, 50, 100);
  cfg.states[ST_PAUSED]   = L(FX_BREATHE,  0xFF8000, 0x000000, 50, 100);
  cfg.states[ST_COMPLETE] = L(FX_HYPER,    0xFFFFFF, 0x2060FF, 50, 100);
  cfg.states[ST_ERROR]    = L(FX_REDALERT, 0xFF0000, 0xFFFFFF, 60, 100);
  cfg.manualLook          = L(FX_FLUX,     0xFFC020, 0xFFFFFF, 50, 100);
  cfg.tripleLooks[0]      = L(FX_AMBULANCE, 0xFF0000, 0xFFFFFF, 50, 100);
  cfg.tripleLooks[1]      = L(FX_AURORA,   0x00FF80, 0xA040FF, 50, 100);
  cfg.tripleLooks[2]      = L(FX_COMET,    0x60C0FF, 0xFF4000, 50, 100);
}

static String hex6(uint32_t c) { char b[8]; snprintf(b, sizeof b, "%06X", (unsigned)(c & 0xFFFFFF)); return b; }
static uint32_t parseHex(const char *s, uint32_t def) {
  if (!s) return def;
  if (*s == '#') s++;
  char *end; uint32_t v = strtoul(s, &end, 16);
  return end == s ? def : (v & 0xFFFFFF);
}

static void lookTo(JsonObject o, const Look &l) {
  o["effect"] = l.effect; o["c1"] = hex6(l.c1); o["c2"] = hex6(l.c2);
  o["speed"] = l.speed; o["bright"] = l.bright; o["react"] = l.react; o["band"] = l.band;
}
static void lookFrom(JsonVariantConst o, Look &l) {
  if (o.isNull()) return;
  if (o["effect"].is<int>()) l.effect = constrain((int)o["effect"], 0, FX_COUNT - 1);
  if (o["c1"].is<const char *>()) l.c1 = parseHex(o["c1"], l.c1);
  if (o["c2"].is<const char *>()) l.c2 = parseHex(o["c2"], l.c2);
  if (o["speed"].is<int>()) l.speed = constrain((int)o["speed"], 1, 100);
  if (o["bright"].is<int>()) l.bright = constrain((int)o["bright"], 1, 100);
  if (o["react"].is<bool>()) l.react = o["react"];
  if (o["band"].is<int>()) l.band = constrain((int)o["band"], 0, 3);
}

static String toJson(bool withSecrets) {
  JsonDocument d;
  d["on"] = cfg.on; d["master"] = cfg.master; d["reverse"] = cfg.reverse; d["leds"] = cfg.leds; d["lit"] = cfg.lit;
  d["order"] = cfg.order; d["power"] = cfg.powerLimitMa; d["manual"] = cfg.manual;
  d["hold"] = cfg.completeHoldS; d["offMin"] = cfg.offAfterMin; d["mic"] = cfg.micGain;
  lookTo(d["manualLook"].to<JsonObject>(), cfg.manualLook);
  d["triple"] = cfg.triple;
  JsonArray ta = d["tripleLooks"].to<JsonArray>();
  for (int i = 0; i < 3; i++) lookTo(ta.add<JsonObject>(), cfg.tripleLooks[i]);
  JsonArray a = d["states"].to<JsonArray>();
  for (int i = 0; i < ST_COUNT; i++) lookTo(a.add<JsonObject>(), cfg.states[i]);
  d["ssid"] = cfg.ssid; d["host"] = cfg.host;
  d["printerHost"] = cfg.printerHost; d["printerPort"] = cfg.printerPort;
  if (withSecrets) d["pass"] = cfg.pass; else d["hasPass"] = cfg.pass.length() > 0;
  String s; serializeJson(d, s); return s;
}

String configToJson() { return toJson(false); }

bool configFromJson(const String &json) {
  JsonDocument d;
  if (deserializeJson(d, json)) return false;
  if (d["on"].is<bool>()) cfg.on = d["on"];
  if (d["master"].is<int>()) cfg.master = constrain((int)d["master"], 1, 100);
  if (d["reverse"].is<bool>()) cfg.reverse = d["reverse"];
  if (d["leds"].is<int>()) cfg.leds = constrain((int)d["leds"], 1, MAX_LEDS);
  if (d["lit"].is<int>()) cfg.lit = constrain((int)d["lit"], 0, MAX_LEDS);
  if (d["order"].is<int>()) cfg.order = constrain((int)d["order"], 0, 5);
  if (d["power"].is<int>()) cfg.powerLimitMa = constrain((int)d["power"], 100, 2000);
  if (d["manual"].is<bool>()) cfg.manual = d["manual"];
  if (d["hold"].is<int>()) cfg.completeHoldS = constrain((int)d["hold"], 0, 3600);
  if (d["offMin"].is<int>()) cfg.offAfterMin = constrain((int)d["offMin"], 0, 1440);
  if (d["mic"].is<int>()) cfg.micGain = constrain((int)d["mic"], 1, 100);
  lookFrom(d["manualLook"], cfg.manualLook);
  if (d["triple"].is<bool>()) cfg.triple = d["triple"];
  JsonArrayConst ta = d["tripleLooks"];
  for (int i = 0; i < 3 && i < (int)ta.size(); i++) lookFrom(ta[i], cfg.tripleLooks[i]);
  JsonArrayConst a = d["states"];
  for (int i = 0; i < ST_COUNT && i < (int)a.size(); i++) lookFrom(a[i], cfg.states[i]);
  if (d["ssid"].is<const char *>()) cfg.ssid = (const char *)d["ssid"];
  if (d["pass"].is<const char *>()) cfg.pass = (const char *)d["pass"];
  if (d["host"].is<const char *>() && strlen(d["host"]) > 0) cfg.host = (const char *)d["host"];
  if (d["printerHost"].is<const char *>()) {
    String h = (const char *)d["printerHost"];
    if (h.length() == 0 || isPrivateIp(h)) cfg.printerHost = h;   // public addresses are ignored
  }
  if (d["printerPort"].is<int>()) cfg.printerPort = constrain((int)d["printerPort"], 1, 65535);
  return true;
}

// Copy Wi-Fi + printer settings from the stock firmware's storage (namespace app_nvs),
// so the light reconnects without setup. The stock data is left untouched.
static void importStock() {
  nvs_handle_t h;
  if (nvs_open("app_nvs", NVS_READONLY, &h) != ESP_OK) return;
  uint8_t buf[256]; size_t n = sizeof buf;
  if (nvs_get_blob(h, "wifi_info", buf, &n) == ESP_OK && n >= 97) {
    char s[34] = {0}, p[65] = {0};
    memcpy(s, buf, 32); memcpy(p, buf + 33, 64);
    if (s[0]) { cfg.ssid = s; cfg.pass = p; }
  }
  n = sizeof buf;
  if (nvs_get_blob(h, "moonraker_info", buf, &n) == ESP_OK && n >= 16) {
    char host[23] = {0}; memcpy(host, buf, 22);
    if (host[0]) cfg.printerHost = host;
  }
  nvs_close(h);
}

bool configLoad() {
  configDefaults();
  Preferences p;
  p.begin("popx", true);
  String j = p.getString("cfg", "");
  p.end();
  if (j.length() && configFromJson(j)) return true;
  importStock();
  configSave();
  return false;
}

void configSave() {
  Preferences p;
  p.begin("popx", false);
  p.putString("cfg", toJson(true));
  p.end();
}

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <ArduinoJson.h>
#include "config.h"
#include "effects.h"
#include "web_page.h"
#include "quick_page.h"
#include "music_page.h"

static WebServer server(80);
static FxInputs fxin;
static PState pstate = ST_OFFLINE;
static bool printerLink = false;
static uint32_t completeAt = 0;
static bool previewActive = false;
static uint32_t previewUntil = 0;
static Look previewLook;
static bool apMode = false;
static bool rebootPending = false;
static uint32_t rebootAt = 0;
static bool micOk = false;
static bool demoOn = false;            // demo mode: step through the effects on its own
static uint8_t demoIdx = 0;
static uint32_t demoAt = 0, demoMs = 2000;
static float micBand[3] = {0, 0, 0};    // drums / instruments / cymbals from the microphone (loudness only)
static float feedBand[3] = {0, 0, 0};   // the same three numbers, sent by the music page
static uint32_t feedAt = 0;

// ---------------- Microphone (ES8311 over I2C + I2S) ----------------
static bool es8311Write(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(0x18);
  Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}

static void micBegin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission() != 0) return;   // codec not found

  // 4 MHz master clock for the codec from the LEDC peripheral (fs = 15625 Hz x 256)
  ledcSetup(1, 4000000, 1);
  ledcAttachPin(PIN_I2S_MCLK, 1);
  ledcWrite(1, 1);

  i2s_config_t ic = {};
  ic.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  ic.sample_rate = 15625;
  ic.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  ic.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  ic.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  ic.intr_alloc_flags = 0;
  ic.dma_buf_count = 4;
  ic.dma_buf_len = 128;
  if (i2s_driver_install(I2S_NUM_0, &ic, 0, NULL) != ESP_OK) return;
  i2s_pin_config_t pc = {};
  pc.mck_io_num = I2S_PIN_NO_CHANGE;
  pc.bck_io_num = PIN_I2S_BCK;
  pc.ws_io_num = PIN_I2S_WS;
  pc.data_out_num = PIN_I2S_DOUT;
  pc.data_in_num = PIN_I2S_DIN;
  i2s_set_pin(I2S_NUM_0, &pc);

  // ES8311: ADC path only
  es8311Write(0x00, 0x1F); delay(20);
  es8311Write(0x00, 0x00); es8311Write(0x00, 0x80);
  es8311Write(0x01, 0x3F);         // clocks on, MCLK from pin
  es8311Write(0x02, 0x00);         // pre-divider 1, multiplier x1
  es8311Write(0x03, 0x10);
  es8311Write(0x04, 0x20);
  es8311Write(0x05, 0x00);
  es8311Write(0x06, 0x03);
  es8311Write(0x07, 0x00);
  es8311Write(0x08, 0xFF);
  es8311Write(0x09, 0x0C);         // I2S 16 bit in
  es8311Write(0x0A, 0x0C);         // I2S 16 bit out
  es8311Write(0x0D, 0x01);         // power up analog
  es8311Write(0x0E, 0x02);
  es8311Write(0x12, 0x00);
  es8311Write(0x13, 0x10);
  es8311Write(0x1B, 0x0A);
  es8311Write(0x1C, 0x6A);
  es8311Write(0x14, 0x1A);         // analog mic, PGA gain
  es8311Write(0x16, 0x24);         // ADC gain
  es8311Write(0x17, 0xBF);         // ADC volume
  micOk = true;
}

// PRIVACY: the microphone is only used to measure how loud it is. Each block of samples is reduced to a single
// loudness number (fxin.sound) and overwritten by the next read. Audio is never stored, never written to flash,
// and never sent over the network. Nothing about the microphone is exposed on any web page or API.
static void micUpdate() {
  if (!micOk) return;
  static int16_t buf[128];
  size_t got = 0;
  if (i2s_read(I2S_NUM_0, buf, sizeof buf, &got, 0) != ESP_OK || got < 8) return;
  int n = got / 2; float sum = 0;
  for (int i = 0; i < n; i++) sum += (float)buf[i] * buf[i];
  float rms = sqrtf(sum / n);
  static float floorRms = 30;                       // tracks the room's background noise
  if (rms < floorRms) floorRms = rms; else floorRms += (rms - floorRms) * 0.003f;
  float gain = 0.0001f + cfg.micGain * 0.00007f;     // sensitivity slider
  float lvl = (rms - floorRms - 6) * gain; if (lvl < 0) lvl = 0; if (lvl > 1) lvl = 1;
  fxin.sound = fxin.sound * 0.6f + lvl * 0.4f;

  // Split the same block into three bands (bass < 250 Hz, mids to 2.5 kHz, highs above) and keep one loudness number for each.
  static float dc = 0, a1 = 0, a2 = 0, b1 = 0, b2 = 0, fl[3] = {10, 10, 10}, pk[3] = {200, 200, 200};
  float e[3] = {0, 0, 0};
  for (int i = 0; i < n; i++) {
    float x = buf[i]; dc += (x - dc) * 0.002f; x -= dc;
    a1 += 0.0956f * (x - a1); a2 += 0.0956f * (a1 - a2);
    b1 += 0.634f * (x - b1);  b2 += 0.634f * (b1 - b2);
    float bs = a2, md = b2 - a2, hi = x - b2;
    e[0] += bs * bs; e[1] += md * md; e[2] += hi * hi;
  }
  float span = 150.f * 50.f / fmaxf(5.f, (float)cfg.micGain);
  for (int k = 0; k < 3; k++) {
    float r = sqrtf(e[k] / n);
    if (r < fl[k]) fl[k] = r; else fl[k] += (r - fl[k]) * 0.0003f;
    pk[k] = fmaxf(r, pk[k] * 0.9995f);
    float l = (r - fl[k]) / fmaxf(pk[k] - fl[k], span); if (l < 0) l = 0; if (l > 1) l = 1;
    micBand[k] = l > micBand[k] ? micBand[k] * 0.3f + l * 0.7f : micBand[k] * 0.8f + l * 0.2f;
  }
}

// ---------------- Printer (Moonraker over HTTP) ----------------
static bool targetReached(JsonVariantConst o) {
  if (o.isNull()) return true;
  float tgt = o["target"] | 0.f, tmp = o["temperature"] | 0.f;
  return tgt < 1 || tmp >= tgt - 3;
}
static float heatFraction(JsonVariantConst o) {
  if (o.isNull()) return 1;
  float tgt = o["target"] | 0.f, tmp = o["temperature"] | 0.f;
  if (tgt < 1) return 1;
  return constrain(tmp / tgt, 0.f, 1.f);
}

// Local-only: this is the only place the firmware opens a connection (plus the local printer scan).
// Both are limited to private network addresses by isPrivateIp(), so nothing can reach the internet.
static void pollPrinter() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  String host = cfg.printerHost;
  if (WiFi.status() != WL_CONNECTED || host.length() == 0 || !isPrivateIp(host)) { printerLink = false; return; }

  HTTPClient http;
  http.setConnectTimeout(800);
  http.setTimeout(1200);
  String url = "http://" + host + ":" + String(cfg.printerPort) +
    "/printer/objects/query?print_stats&virtual_sdcard&heater_bed&extruder&extruder1&extruder2&extruder3&webhooks";
  if (!http.begin(url)) { printerLink = false; return; }
  int code = http.GET();
  if (code != 200) { http.end(); printerLink = false; return; }
  String body = http.getString();
  http.end();

  JsonDocument d;
  if (deserializeJson(d, body)) { printerLink = false; return; }
  JsonVariantConst s = d["result"]["status"];
  if (s.isNull()) { printerLink = false; return; }
  printerLink = true;

  const char *ps = s["print_stats"]["state"] | "standby";
  const char *wh = s["webhooks"]["state"] | "ready";
  fxin.progress = s["virtual_sdcard"]["progress"] | 0.f;

  bool allReached = targetReached(s["heater_bed"]);
  // only heaters that are switched on count, or the idle nozzles of a multi-tool printer look like progress
  bool bedOn = (float)(s["heater_bed"]["target"] | 0.f) > 0;
  float frac = bedOn ? heatFraction(s["heater_bed"]) : 0; int cnt = bedOn ? 1 : 0;
  const char *ex[] = { "extruder", "extruder1", "extruder2", "extruder3" };
  for (const char *e : ex) {
    JsonVariantConst o = s[e];
    if (o.isNull()) continue;
    if (!targetReached(o)) allReached = false;
    if ((float)(o["target"] | 0.f) > 0) { frac += heatFraction(o); cnt++; }
  }
  fxin.heat = cnt ? frac / cnt : 1;
  fxin.heating = cnt > 0 && !allReached;

  PState ns;
  if (strcmp(wh, "ready") != 0) ns = ST_ERROR;
  else if (!strcmp(ps, "error")) ns = ST_ERROR;
  else if (!strcmp(ps, "paused")) ns = ST_PAUSED;
  else if (!strcmp(ps, "printing")) ns = fxin.heating && fxin.progress < 0.005f ? ST_HEATING : ST_PRINTING;
  else if (!strcmp(ps, "complete")) ns = ST_COMPLETE;
  else ns = fxin.heating ? ST_HEATING : ST_IDLE;

  if (ns != pstate) {
    if (ns == ST_COMPLETE) completeAt = millis();
    pstate = ns;
  }
}

// ---------------- Printer scan (Moonraker on port 7125 across the local /24) ----------------
struct FoundPrinter { String ip, name; };
static FoundPrinter found[8];
static volatile int foundN = 0, scanState = 0, scanDone = 0, workersLeft = 0;   // scanState: 0 idle, 1 scanning, 2 done
static SemaphoreHandle_t scanMx;
static IPAddress scanBase;

static void scanWorker(void *arg) {
  int w = (int)(intptr_t)arg;
  for (int h = 1 + w; h <= 254; h += 4) {
    IPAddress ip(scanBase[0], scanBase[1], scanBase[2], h);
    if (ip != WiFi.localIP()) {
      WiFiClient c;
      if (c.connect(ip, 7125, 150)) {
        c.stop();
        String name = "Printer";
        HTTPClient http;
        http.setConnectTimeout(800); http.setTimeout(1500);
        if (http.begin("http://" + ip.toString() + ":7125/printer/info") && http.GET() == 200) {
          JsonDocument d;
          if (!deserializeJson(d, http.getString())) { const char *hn = d["result"]["hostname"] | ""; if (hn[0]) name = hn; }
        }
        http.end();
        xSemaphoreTake(scanMx, portMAX_DELAY);
        if (foundN < 8) { found[foundN].ip = ip.toString(); found[foundN].name = name; foundN++; }
        xSemaphoreGive(scanMx);
      }
    }
    scanDone = scanDone + 1;
  }
  xSemaphoreTake(scanMx, portMAX_DELAY);
  workersLeft = workersLeft - 1;
  if (workersLeft == 0) scanState = 2;
  xSemaphoreGive(scanMx);
  vTaskDelete(NULL);
}

static void startScan() {
  if (scanState == 1 || apMode || WiFi.status() != WL_CONNECTED || !isPrivateIp(WiFi.localIP().toString())) return;
  if (!scanMx) scanMx = xSemaphoreCreateMutex();
  foundN = 0; scanDone = 0; workersLeft = 4; scanState = 1;
  scanBase = WiFi.localIP();
  for (int w = 0; w < 4; w++) xTaskCreate(scanWorker, "scan", 6144, (void *)(intptr_t)w, 1, nullptr);
}

// ---------------- Web ----------------
static void sendJson(const String &s) { server.send(200, "application/json", s); }

static void setupWeb() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/quick", HTTP_GET, [] { server.send_P(200, "text/html", QUICK_HTML); });
  server.on("/music", HTTP_GET, [] { server.send_P(200, "text/html", MUSIC_HTML); });
  server.on("/api/bands", HTTP_POST, [] {
    int v[3];
    if (sscanf(server.arg("plain").c_str(), "%d,%d,%d", &v[0], &v[1], &v[2]) != 3) { server.send(400, "text/plain", "bad"); return; }
    for (int k = 0; k < 3; k++) feedBand[k] = constrain(v[k], 0, 255) / 255.f;
    feedAt = millis();
    server.send(200, "text/plain", "ok");
  });
  server.on("/manifest.json", HTTP_GET, [] { server.send_P(200, "application/manifest+json", MANIFEST_JSON); });
  server.on("/icon.svg", HTTP_GET, [] { server.send_P(200, "image/svg+xml", ICON_SVG); });
  server.on("/api/meta", HTTP_GET, [] {
    JsonDocument d;
    JsonArray e = d["effects"].to<JsonArray>(); for (int i = 0; i < FX_COUNT; i++) e.add(effectName(i));
    JsonArray s = d["states"].to<JsonArray>(); for (int i = 0; i < ST_COUNT; i++) s.add(stateName(i));
    String o; serializeJson(d, o); sendJson(o);
  });
  server.on("/api/demo", HTTP_POST, [] {
    JsonDocument d;
    if (deserializeJson(d, server.arg("plain"))) { server.send(400, "text/plain", "bad json"); return; }
    demoOn = d["on"] | false;
    demoMs = constrain((int)(d["ms"] | 2000), 500, 60000);
    demoAt = 0;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/frame", HTTP_GET, [] {
    uint8_t b[MAX_LEDS * 3]; int n = fxLastFrame(b);
    String s; s.reserve(n * 6 + 2); char h[8];
    for (int i = 0; i < n; i++) { snprintf(h, sizeof h, "%02x%02x%02x", b[i * 3], b[i * 3 + 1], b[i * 3 + 2]); s += h; }
    server.send(200, "text/plain", s);
  });
  server.on("/api/config", HTTP_GET, [] { sendJson(configToJson()); });
  server.on("/api/config", HTTP_POST, [] {
    String b = server.arg("plain");
    {
      JsonDocument chk;
      bool ok = !deserializeJson(chk, b);
      // choosing any look (effect, mode, printer state, three in one) ends demo mode
      if (ok && (!chk["manual"].isNull() || !chk["manualLook"].isNull() || !chk["triple"].isNull() || !chk["tripleLooks"].isNull() || !chk["states"].isNull())) demoOn = false;
      if (ok && chk["printerHost"].is<const char *>()) {
        String h = (const char *)chk["printerHost"];
        if (h.length() && !isPrivateIp(h)) { server.send(400, "text/plain", "local network addresses only"); return; }
      }
    }
    String oldHost = cfg.host, oldSsid = cfg.ssid, oldPass = cfg.pass;
    if (!configFromJson(b)) { server.send(400, "text/plain", "bad json"); return; }
    JsonDocument d; deserializeJson(d, b);
    // the pages send 1, not true: "| false" would read that as false
    bool saved = true;
    if (d["save"].as<bool>()) {
      saved = configSave();
      if (saved && (cfg.host != oldHost || cfg.ssid != oldSsid || cfg.pass != oldPass)) { rebootPending = true; rebootAt = millis() + 1200; }
    } else if (!d["live"].as<bool>()) saved = configSave();
    server.send(saved ? 200 : 500, "text/plain", saved ? "ok" : "could not save");
  });
  server.on("/api/preview", HTTP_POST, [] {
    JsonDocument d;
    if (deserializeJson(d, server.arg("plain"))) { server.send(400, "text/plain", "bad json"); return; }
    demoOn = false;
    previewLook = cfg.manualLook;
    previewLook.effect = constrain((int)(d["effect"] | 0), 0, FX_COUNT - 1);
    previewLook.c1 = strtoul(d["c1"] | "FFFFFF", nullptr, 16);
    previewLook.c2 = strtoul(d["c2"] | "000000", nullptr, 16);
    previewLook.speed = constrain((int)(d["speed"] | 50), 1, 100);
    previewLook.bright = constrain((int)(d["bright"] | 80), 1, 100);
    previewLook.react = d["react"] | false;
    previewActive = true; previewUntil = millis() + 12000;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/scan", HTTP_POST, [] { startScan(); server.send(200, "text/plain", "ok"); });
  server.on("/api/scan", HTTP_GET, [] {
    JsonDocument d;
    d["state"] = (int)scanState; d["progress"] = scanDone / 254.0f;
    JsonArray a = d["list"].to<JsonArray>();
    if (scanMx) xSemaphoreTake(scanMx, portMAX_DELAY);
    for (int i = 0; i < foundN; i++) { JsonObject o = a.add<JsonObject>(); o["ip"] = found[i].ip; o["name"] = found[i].name; }
    if (scanMx) xSemaphoreGive(scanMx);
    String o; serializeJson(d, o); sendJson(o);
  });
  server.on("/api/status", HTTP_GET, [] {
    JsonDocument d;
    d["state"] = stateName(pstate); d["link"] = printerLink; d["progress"] = fxin.progress;
    d["ip"] = apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
    d["demo"] = demoOn ? effectName(demoIdx) : ""; d["heap"] = ESP.getFreeHeap(); d["fw"] = FW_VERSION;
    String o; serializeJson(d, o); sendJson(o);
  });
  server.on("/api/defaults", HTTP_POST, [] {
    demoOn = false; previewActive = false;
    bool ok = configReset();
    server.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "could not save");
  });
  server.on("/api/reboot", HTTP_POST, [] { server.send(200, "text/plain", "ok"); rebootPending = true; rebootAt = millis() + 500; });

  server.on("/ota", HTTP_POST, [] {
    bool ok = !Update.hasError();
    server.send(200, "text/plain", ok ? "OK, restarting" : "FAILED");
    if (ok) { rebootPending = true; rebootAt = millis() + 800; }
  }, [] {
    HTTPUpload &u = server.upload();
    if (u.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
    else if (u.status == UPLOAD_FILE_WRITE) Update.write(u.buf, u.currentSize);
    else if (u.status == UPLOAD_FILE_END) Update.end(true);
  });
  server.onNotFound([] {
    if (apMode) { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302, "text/plain", ""); }
    else server.send(404, "text/plain", "not found");
  });
  server.begin();
}

// ---------------- Wi-Fi ----------------
static void startAp() {
  apMode = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP("PopStatus-Setup");
}

static void wifiBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(cfg.host.c_str());
  if (cfg.ssid.length() == 0) { startAp(); return; }
  WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  uint32_t t0 = millis();
  Look wait; wait.effect = FX_MARQUEE; wait.c1 = 0x0040FF; wait.c2 = 0; wait.speed = 50; wait.bright = 60;
  fxSetLook(wait);
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { fxFrame(fxin); delay(16); }
  if (WiFi.status() != WL_CONNECTED) startAp();
  else { MDNS.begin(cfg.host.c_str()); MDNS.addService("http", "tcp", 80); }
}

// ---------------- Main ----------------
static void printerTask(void *) {
  for (;;) { pollPrinter(); vTaskDelay(pdMS_TO_TICKS(100)); }
}

void setup() {
  configLoad();
  fxBegin();
  micBegin();
  wifiBegin();
  setupWeb();
  xTaskCreate(printerTask, "printer", 10240, nullptr, 1, nullptr);   // network polling must never stall the lights
}

void loop() {
  server.handleClient();
  if (rebootPending && millis() > rebootAt) ESP.restart();

  if (!apMode && WiFi.status() != WL_CONNECTED) {
    static uint32_t lastTry = 0;
    if (millis() - lastTry > 10000) { lastTry = millis(); WiFi.reconnect(); }
  }
  micUpdate();

  // complete -> idle after the hold time
  PState shown = pstate;
  if (shown == ST_COMPLETE && cfg.completeHoldS > 0 && millis() - completeAt > cfg.completeHoldS * 1000UL) shown = ST_IDLE;
  if (!printerLink && cfg.printerHost.length() == 0) shown = ST_IDLE;

  if (previewActive && millis() > previewUntil) previewActive = false;

  Look apLook; apLook.effect = FX_BREATHE; apLook.c1 = 0xFF8000; apLook.c2 = 0; apLook.speed = 60; apLook.bright = 60;
  const Look *chosen;
  if (previewActive) chosen = &previewLook;
  else if (apMode) chosen = &apLook;
  else if (cfg.manual) chosen = &cfg.manualLook;
  else chosen = &cfg.states[shown];
  // follow-printer mode: some minutes after a print finishes, turn the light off; the next print wakes it
  Look offLook; offLook.effect = FX_OFF; offLook.c1 = 0; offLook.c2 = 0; offLook.speed = 50; offLook.bright = 100;
  if (!previewActive && !apMode && !cfg.manual && !demoOn && cfg.offAfterMin > 0 && pstate == ST_COMPLETE &&
      millis() - completeAt > cfg.offAfterMin * 60000UL) chosen = &offLook;
  Look demoLook;
  if (demoOn && !apMode) {
    if (demoAt == 0 || millis() - demoAt >= demoMs) {
      do { demoIdx = (demoIdx + 1) % FX_COUNT; }
      while (demoIdx == FX_OFF || demoIdx == FX_SOLID || demoIdx == FX_PROGRESS || demoIdx == FX_SOUND || demoIdx == FX_BAND);
      demoAt = millis();
    }
    demoLook.effect = demoIdx; demoLook.c1 = effectColor(demoIdx, 0); demoLook.c2 = effectColor(demoIdx, 1);
    demoLook.speed = 50; demoLook.bright = 100;
    chosen = &demoLook;
  }
  bool trio = !demoOn && !previewActive && !apMode && cfg.manual && cfg.triple;
  // Effects that follow a print get told what the printer is doing. Not in demo mode or a preview, and an effect that is
  // always on does not sit in "done" after a print.
  bool follows = chosen == &cfg.states[shown], always = trio || chosen == &cfg.manualLook;
  fxin.live = 0;
  if (printerLink && (follows || always)) {
    if (pstate == ST_HEATING) fxin.live = 1;
    else if (pstate == ST_PRINTING) fxin.live = 2;
    else if (pstate == ST_COMPLETE && follows) fxin.live = 3;
  }
  if (trio) fxSetTriple(cfg.tripleLooks); else fxSetLook(*chosen, fxin.live);
  fxin.soundMod = !trio && chosen->react && chosen->effect != FX_SOUND;

  bool feed = millis() - feedAt < 1500;   // a song is being sent from the music page: use it instead of the microphone
  fxin.bass = feed ? feedBand[0] : micBand[0];
  fxin.mid  = feed ? feedBand[1] : micBand[1];
  fxin.high = feed ? feedBand[2] : micBand[2];

  static uint32_t lastFx = 0;
  if (millis() - lastFx >= 16) { lastFx = millis(); fxFrame(fxin); }
}

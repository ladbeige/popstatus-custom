#pragma once
#include <Arduino.h>

// ---- Hardware (read out of the stock v1.0.0 firmware) ----
#define PIN_LED        5
#define MAX_LEDS       60
#define DEFAULT_LEDS   27
#define PIN_I2C_SDA    2
#define PIN_I2C_SCL    3
#define PIN_I2S_MCLK   0
#define PIN_I2S_BCK    1
#define PIN_I2S_WS     4
#define PIN_I2S_DOUT   7
#define PIN_I2S_DIN    10

#define FW_VERSION     "1.9.1"

// ---- Effects ----
enum EffectId : uint8_t {
  FX_OFF = 0, FX_SOLID, FX_BREATHE, FX_FLASH, FX_FLOW, FX_MARQUEE, FX_CYCLE, FX_RAINBOW,
  FX_PROGRESS, FX_SOUND,
  FX_KNIGHT, FX_CYLON, FX_FLUX, FX_SABER, FX_WARP, FX_TRACTOR, FX_HAL, FX_TRON, FX_MATRIX,
  FX_REDALERT, FX_ARC, FX_HYPER, FX_PORTAL, FX_TELEPORT, FX_PROTON,
  FX_AMBULANCE, FX_POLICE, FX_FIRETRUCK, FX_HAZARD, FX_TURN, FX_BEACON, FX_LIGHTHOUSE, FX_CANDLE,
  FX_CAMPFIRE, FX_LAVA, FX_AURORA, FX_OCEAN, FX_STORM, FX_RAIN, FX_SNOW, FX_SUNRISE, FX_HEARTBEAT,
  FX_XMAS, FX_HALLOWEEN, FX_FIREWORKS, FX_DISCO, FX_STROBE, FX_TWINKLE, FX_COMET, FX_BOUNCE,
  FX_PACMAN, FX_NEON, FX_SONAR, FX_PLASMA, FX_METEOR, FX_BAND,
  FX_VOICE, FX_GHOST, FX_DESTRUCT, FX_FIVETONE, FX_POLICEBOX, FX_RACE, FX_STAR, FX_SHIELD, FX_INVADERS, FX_BOSS,
  FX_COUNT
};

// ---- Printer states ----
enum PState : uint8_t {
  ST_OFFLINE = 0, ST_IDLE, ST_HEATING, ST_PRINTING, ST_PAUSED, ST_COMPLETE, ST_ERROR,
  ST_COUNT
};

struct Look {
  uint8_t effect;
  uint32_t c1;
  uint32_t c2;
  uint8_t speed;      // 1..100
  uint8_t bright;     // 1..100 (relative to master)
  bool react = false; // brightness follows sound from the microphone
  uint8_t band = 0;   // three-in-one only: this third follows 1 = bass (drums), 2 = mids (instruments), 3 = highs (cymbals)
};

struct Config {
  // lights
  bool on = true;
  uint8_t master = 60;          // 1..100
  bool reverse = true;
  uint8_t leds = DEFAULT_LEDS;
  uint8_t lit = 0;              // only light the first N LEDs, the rest stay off (0 = all of them)
  uint8_t order = 0;            // 0=GRB 1=RGB 2=BRG 3=RBG 4=GBR 5=BGR
  uint16_t powerLimitMa = 550;  // keeps total draw near the stock 3 W
  bool manual = false;          // true = always show `manualLook`
  Look manualLook;
  Look states[ST_COUNT];
  bool triple = false;          // "three in one": the bar is split in three and each third shows its own look (only while Always on)
  Look tripleLooks[3];
  uint16_t completeHoldS = 120; // show "complete" this long, then idle
  uint16_t offAfterMin = 0;     // follow-printer mode: turn the light off this many minutes after a print finishes (0 = never)
  uint8_t micGain = 50;         // 1..100 microphone sensitivity
  // network
  String ssid, pass;
  String host = "popstatus";
  String printerHost;
  uint16_t printerPort = 7125;
};

extern Config cfg;

void configDefaults();
bool configReset();   // light settings back to the defaults, keeps Wi-Fi, device name and printer; false = could not save
bool configLoad();
bool configSave();   // false = not saved
String configToJson();
bool configFromJson(const String &json);

// Local-only guard: the firmware may only connect to private network addresses (10.x, 172.16-31.x, 192.168.x, 169.254.x).
// Anything else, including website names and public IPs, is refused.
bool isPrivateIp(const String &s);

const char *effectName(uint8_t id);
uint32_t effectColor(uint8_t id, int which);   // a good starting colour 1 / 2 for each effect
const char *stateName(uint8_t id);

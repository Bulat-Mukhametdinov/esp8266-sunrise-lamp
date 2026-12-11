/*
  esp8266-sunrise-lamp v0.2
  NodeMCU ESP8266 + DS3231 (HW-084) + WS2812B x117 + KY-040 + MAX98357A

  See pins.h and hardware/wiring.md for complete pinout and power notes.

  Controls (KY-040 Rotary Encoder):
    - Short press : Toggle manual lamp (starts dim & warm at DEF_LAMP_LEVEL),
                    or dismiss active sunrise/alarm hold.
    - Rotate (on) : Coupled warmth + brightness adjustment (dim warm amber <-> bright white).
    - Long press  : Speak current time in English over I2S (works even while lamp is OFF).

  Serial CLI (115200 baud, Newline):
    S                       - print status
    T YYYY-MM-DD HH:MM:SS   - set DS3231 RTC time
    A HH:MM min             - set alarm time and sunrise ramp duration (saved to EEPROM)
    A DEF                   - restore default settings
    B %                     - set max brightness cap 1..100% (saved to EEPROM)
    L [0..100|OFF]          - manual lamp level or turn off
    V %                     - set voice volume 1..100% (saved to EEPROM)
    F 12|24                 - set spoken time format 12h AM/PM or 24h (saved to EEPROM)
    SAY [HH:MM]             - speak current RTC time (or test specific HH:MM)
    M                       - dismiss active sunrise/alarm
    P sec                   - preview full sunrise over sec seconds (X to stop)
    X                       - stop preview / turn off alarm hold
*/

#include <ESP8266WiFi.h>
#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>

#include "pins.h"
#include "encoder.h"
#include "voice.h"

// ===================== Color Curves =====================
struct ColorStop { float pos; uint8_t r, g, b; };

// Sunrise gradient (progress 0..1)
const ColorStop SUNRISE_STOPS[] = {
  {0.00f, 255,  12,   0},   // deep red
  {0.30f, 255,  45,   0},   // red-orange
  {0.60f, 255, 110,  15},   // orange
  {0.85f, 255, 170,  70},   // golden
  {1.00f, 255, 205, 130},   // warm white
};
const int N_SUNRISE_STOPS = sizeof(SUNRISE_STOPS) / sizeof(SUNRISE_STOPS[0]);

// Manual lamp gradient: coupled warmth + brightness (level 0..1)
// Low = cozy dim candle amber; default (0.20) = gentle bedside glow; High = bright neutral white
const ColorStop LAMP_STOPS[] = {
  {0.00f, 255,  70,   8},   // candle amber
  {0.20f, 255, 115,  25},   // soft bedside glow (default turn-on)
  {0.50f, 255, 165,  65},   // warm reading light
  {0.80f, 255, 215, 150},   // soft neutral white
  {1.00f, 255, 245, 230},   // bright crisp white
};
const int N_LAMP_STOPS = sizeof(LAMP_STOPS) / sizeof(LAMP_STOPS[0]);

// ===================== Persistent Settings =====================
struct Settings {
  uint32_t magic;
  uint8_t  alarmHour;
  uint8_t  alarmMin;
  uint16_t sunriseMin;
  uint8_t  maxPercent;
  uint8_t  volume;
  uint8_t  use24h;
};
const uint32_t MAGIC = 0x53554E32;  // "SUN2"

enum LampMode : uint8_t {
  MODE_OFF = 0,
  MODE_MANUAL,
  MODE_SUNRISE_RAMP,
  MODE_ALARM_HOLD,
};

Adafruit_NeoPixel strip(LED_COUNT, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
RTC_DS3231 rtc;
Settings cfg;

bool rtcOk = false;
bool clockBad = true;
uint32_t lastRtcProbeMs = 0;

// Sub-second RTC interpolation
int      lastRtcSec = -1;
uint32_t secStartMs = 0;
uint32_t lastRtcReadMs = 0;
DateTime nowDt;

// Lamp & alarm state
LampMode mode = MODE_OFF;
int16_t  lampLevel = DEF_LAMP_LEVEL; // 0..100
uint32_t activeAlarmUnix = 0;
uint32_t dismissedAlarmUnix = 0;

// Accelerated sunrise preview
bool     previewOn = false;
uint32_t previewStartMs = 0, previewLenMs = 0;

float    lastRenderedVal = -1.0f;
LampMode lastRenderedMode = MODE_OFF;
uint32_t lastShowMs = 0, lastLogMs = 0;
String   rxLine;

// Forward declarations
static inline bool validDt(const DateTime &d);

// ===================== EEPROM Helpers =====================
void loadDefaults() {
  cfg = {
    MAGIC,
    DEF_ALARM_HOUR,
    DEF_ALARM_MIN,
    DEF_SUNRISE_MIN,
    DEF_MAX_PERCENT,
    DEF_VOLUME,
    DEF_USE_24H ? 1 : 0
  };
}

void loadSettings() {
  EEPROM.get(0, cfg);
  if (cfg.magic != MAGIC || cfg.alarmHour > 23 || cfg.alarmMin > 59 ||
      cfg.sunriseMin < 1 || cfg.sunriseMin > 180 ||
      cfg.maxPercent < 1 || cfg.maxPercent > 100 ||
      cfg.volume < 1 || cfg.volume > 100 ||
      cfg.use24h > 1) {
    loadDefaults();
  }
}

void saveSettings() {
  EEPROM.put(0, cfg);
  EEPROM.commit();
}

// ===================== Color & Rendering =====================
static inline float srgbToLinear(uint8_t c) { return powf(c / 255.0f, 2.2f); }

void evalGradient(const ColorStop* stops, int nStops, float p, float &cr, float &cg, float &cb) {
  int i = 0;
  while (i < nStops - 2 && p > stops[i + 1].pos) i++;
  float span = stops[i + 1].pos - stops[i].pos;
  float t = (span > 0.0f) ? constrain((p - stops[i].pos) / span, 0.0f, 1.0f) : 0.0f;
  cr = srgbToLinear(stops[i].r) + (srgbToLinear(stops[i + 1].r) - srgbToLinear(stops[i].r)) * t;
  cg = srgbToLinear(stops[i].g) + (srgbToLinear(stops[i + 1].g) - srgbToLinear(stops[i].g)) * t;
  cb = srgbToLinear(stops[i].b) + (srgbToLinear(stops[i + 1].b) - srgbToLinear(stops[i].b)) * t;
}

void sunriseColor(float p, float &r, float &g, float &b) {
  float cr, cg, cb;
  evalGradient(SUNRISE_STOPS, N_SUNRISE_STOPS, p, cr, cg, cb);
  float k = powf(p, 2.2f) * cfg.maxPercent / 100.0f;
  r = cr * k; g = cg * k; b = cb * k;
}

void manualLampColor(float level01, float &r, float &g, float &b) {
  float cr, cg, cb;
  evalGradient(LAMP_STOPS, N_LAMP_STOPS, level01, cr, cg, cb);
  // Smooth perceptual curve with a gentle 3% floor so level 0 stays a subtle nightlight
  float perceived = 0.03f + 0.97f * powf(level01, 2.0f);
  float k = perceived * cfg.maxPercent / 100.0f;
  r = cr * k; g = cg * k; b = cb * k;
}

static inline uint8_t ditherChannel(float v, float threshold) {
  float x = v * 255.0f;
  if (x <= 0.0f) return 0;
  if (x >= 255.0f) return 255;
  uint8_t n = (uint8_t)x;
  return (x - n > threshold) ? n + 1 : n;
}

void renderRGB(float r, float g, float b) {
  if (r <= 0.0f && g <= 0.0f && b <= 0.0f) {
    strip.clear();
  } else {
    for (int i = 0; i < LED_COUNT; i++) {
      float th = fmodf(i * 0.6180339f, 1.0f);
      strip.setPixelColor(i, ditherChannel(r, th), ditherChannel(g, th), ditherChannel(b, th));
    }
  }
  strip.show();
}

// ===================== Time & Status Printing =====================
void printTime(const DateTime &d) {
  Serial.printf("%04d-%02d-%02d %02d:%02d:%02d",
                d.year(), d.month(), d.day(), d.hour(), d.minute(), d.second());
}

const char* modeName(LampMode m) {
  switch (m) {
    case MODE_OFF:          return "OFF";
    case MODE_MANUAL:       return "MANUAL";
    case MODE_SUNRISE_RAMP: return "SUNRISE_RAMP";
    case MODE_ALARM_HOLD:   return "ALARM_HOLD (button to dismiss)";
    default:                return "UNKNOWN";
  }
}

void printStatus() {
  Serial.print(F("RTC time: "));
  if (rtcOk) printTime(rtc.now()); else Serial.print(F("NOT FOUND"));
  int startMin = (cfg.alarmHour * 60 + cfg.alarmMin - cfg.sunriseMin + 1440) % 1440;
  Serial.printf("\nAlarm: %02d:%02d, sunrise %u min (starts %02d:%02d), hold until dismissed\n",
                cfg.alarmHour, cfg.alarmMin, cfg.sunriseMin, startMin / 60, startMin % 60);
  Serial.printf("Mode: %s | Lamp level: %d%% | Max cap: %u%% | Voice vol: %u%% (%s)\n",
                modeName(mode), (int)lampLevel, cfg.maxPercent, cfg.volume,
                cfg.use24h ? "24h" : "12h");
  if (rtcOk) Serial.printf("RTC temp: %.2f C\n", rtc.getTemperature());
  Serial.println(clockBad || !rtcOk
                 ? F("Clock: INVALID — alarm disabled until time is set with T")
                 : F("Clock: OK"));
}

// ===================== Alarm Dismiss & Speech =====================
void dismissAlarm() {
  if (activeAlarmUnix != 0) {
    dismissedAlarmUnix = activeAlarmUnix;
  }
  mode = MODE_OFF;
  Serial.println(F(">>> Alarm dismissed by user"));
}

void triggerVoiceTime() {
  if (rtcOk && !clockBad && validDt(nowDt)) {
    Serial.print(F("Speaking time: "));
    printTime(nowDt);
    Serial.println();
    speakTime(nowDt.hour(), nowDt.minute(), cfg.volume, cfg.use24h != 0);
  } else {
    Serial.println(F("Speaking error tone (RTC invalid/missing)"));
    speakClockError(cfg.volume);
  }
}

// ===================== Serial CLI =====================
void handleCommand(String s) {
  s.trim();
  if (s.length() == 0) return;

  String upper = s;
  upper.toUpperCase();

  if (upper.startsWith("SAY")) {
    String arg = s.substring(3);
    arg.trim();
    int h, m;
    if (arg.length() == 0) {
      triggerVoiceTime();
    } else if (sscanf(arg.c_str(), "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) {
      Serial.printf("Speaking test time %02d:%02d\n", h, m);
      speakTime((uint8_t)h, (uint8_t)m, cfg.volume, cfg.use24h != 0);
    } else {
      Serial.println(F("Usage: SAY  or  SAY HH:MM"));
    }
    return;
  }

  char c = toupper(s[0]);
  String arg = s.substring(1);
  arg.trim();

  if (c == 'S') {
    printStatus();
  } else if (c == 'T') {
    int Y, M, D, h, m, sec;
    if (sscanf(arg.c_str(), "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec) == 6 &&
        validDt(DateTime(Y, M, D, h, m, sec))) {
      rtc.adjust(DateTime(Y, M, D, h, m, sec));
      nowDt = rtc.now();
      lastRtcSec = nowDt.second();
      secStartMs = millis();
      clockBad = false;
      Serial.print(F("OK time set: ")); printTime(nowDt); Serial.println();
    } else {
      Serial.println(F("Format: T 2026-12-11 20:00:00"));
    }
  } else if (c == 'A') {
    int h, m, d;
    if (arg.equalsIgnoreCase("DEF")) {
      loadDefaults();
      saveSettings();
      Serial.println(F("OK defaults restored"));
      printStatus();
    } else if (sscanf(arg.c_str(), "%d:%d %d", &h, &m, &d) == 3 &&
               h >= 0 && h < 24 && m >= 0 && m < 60 && d >= 1 && d <= 180) {
      cfg.alarmHour = h;
      cfg.alarmMin = m;
      cfg.sunriseMin = d;
      dismissedAlarmUnix = 0;
      saveSettings();
      Serial.println(F("OK alarm saved"));
      printStatus();
    } else {
      Serial.println(F("Format: A 07:00 30  or  A DEF"));
    }
  } else if (c == 'B') {
    int b = arg.toInt();
    if (b >= 1 && b <= 100) {
      cfg.maxPercent = b;
      saveSettings();
      Serial.printf("OK max brightness %d%%\n", b);
    } else {
      Serial.println(F("Format: B 70  (1..100)"));
    }
  } else if (c == 'L') {
    if (arg.equalsIgnoreCase("OFF")) {
      mode = MODE_OFF;
      Serial.println(F("OK lamp OFF"));
    } else if (arg.length() == 0) {
      lampLevel = DEF_LAMP_LEVEL;
      mode = MODE_MANUAL;
      Serial.printf("OK manual lamp ON (level %d%%)\n", (int)lampLevel);
    } else {
      int lvl = arg.toInt();
      if (lvl >= 0 && lvl <= 100) {
        lampLevel = lvl;
        mode = MODE_MANUAL;
        Serial.printf("OK manual lamp level %d%%\n", (int)lampLevel);
      } else {
        Serial.println(F("Format: L [0..100|OFF]"));
      }
    }
  } else if (c == 'V') {
    int v = arg.toInt();
    if (v >= 1 && v <= 100) {
      cfg.volume = v;
      saveSettings();
      Serial.printf("OK voice volume %d%%\n", v);
    } else {
      Serial.println(F("Format: V 50  (1..100)"));
    }
  } else if (c == 'F') {
    int fmt = arg.toInt();
    if (fmt == 12 || fmt == 24) {
      cfg.use24h = (fmt == 24) ? 1 : 0;
      saveSettings();
      Serial.printf("OK voice format %dh\n", fmt);
    } else {
      Serial.println(F("Format: F 12  or  F 24"));
    }
  } else if (c == 'M') {
    if (mode == MODE_SUNRISE_RAMP || mode == MODE_ALARM_HOLD) {
      dismissAlarm();
    } else {
      Serial.println(F("No active alarm to dismiss"));
    }
  } else if (c == 'P') {
    int sec = arg.toInt();
    if (sec < 5) sec = 60;
    previewOn = true;
    previewStartMs = millis();
    previewLenMs = (uint32_t)sec * 1000UL;
    Serial.printf("Sunrise preview over %d s\n", sec);
  } else if (c == 'X') {
    previewOn = false;
    if (mode == MODE_SUNRISE_RAMP || mode == MODE_ALARM_HOLD) {
      dismissAlarm();
    } else {
      mode = MODE_OFF;
    }
    Serial.println(F("Stopped"));
  } else {
    Serial.println(F("Commands: S | T YYYY-MM-DD HH:MM:SS | A HH:MM min | A DEF | B % | L [0..100|OFF] | V % | F 12|24 | SAY [HH:MM] | M | P sec | X"));
  }
}

void readSerial() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      handleCommand(rxLine);
      rxLine = "";
    } else if (rxLine.length() < 64) {
      rxLine += ch;
    }
  }
}

// ===================== RTC Probe & Validation =====================
static inline bool validDt(const DateTime &d) {
  return d.year() >= 2025 && d.year() < 2100 &&
         d.month() >= 1 && d.month() <= 12 &&
         d.day() >= 1 && d.day() <= 31 &&
         d.hour() < 24 && d.minute() < 60 && d.second() < 60;
}

void probeRtc() {
  // Sample idle bus levels before Wire takes over (powered HW-084 pulls both HIGH)
  pinMode(PIN_RTC_SCL, INPUT);
  pinMode(PIN_RTC_SDA, INPUT);
  delayMicroseconds(50);
  int sclIdle = digitalRead(PIN_RTC_SCL);
  int sdaIdle = digitalRead(PIN_RTC_SDA);

  Wire.begin(PIN_RTC_SDA, PIN_RTC_SCL);
  rtcOk = rtc.begin();
  if (!rtcOk) {
    // Fallback: check if SCL and SDA wires were swapped on D6/D7
    Wire.begin(PIN_RTC_SCL, PIN_RTC_SDA);
    if (rtc.begin()) {
      rtcOk = true;
      Serial.println(F("NOTE: DS3231 found with swapped I2C pins (SDA=D6, SCL=D7)"));
    } else {
      Wire.begin(PIN_RTC_SDA, PIN_RTC_SCL);
      Serial.printf("ERROR: DS3231 not found on D6/D7 (idle levels: D6=%d, D7=%d)\n", sclIdle, sdaIdle);
      Serial.print(F("I2C scan: "));
      uint8_t found = 0;
      for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
          if (found > 0) Serial.print(F(", "));
          Serial.printf("0x%02X", addr);
          found++;
        }
      }
      if (found == 0) Serial.print(F("none"));
      Serial.println();
      return;
    }
  }

  DateTime d = rtc.now();
  if (rtc.lostPower() || !validDt(d)) {
    clockBad = true;
    Serial.println(F("WARNING: RTC lost power / invalid time. Alarm disabled until set via T."));
  } else {
    clockBad = false;
    nowDt = d;
    lastRtcSec = d.second();
    secStartMs = millis();
  }
}

// ===================== Setup & Main Loop =====================
void setup() {
  strip.begin();
  strip.clear();
  strip.show();

  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();

  voiceInit();
  encoderInit();

  Serial.begin(115200);
  delay(200);
  Serial.println(F("\n\n=== esp8266-sunrise-lamp v0.2 ==="));

  EEPROM.begin(sizeof(Settings));
  loadSettings();

  Wire.begin(PIN_RTC_SDA, PIN_RTC_SCL);
  probeRtc();
  printStatus();
}

void loop() {
  readSerial();
  uint32_t ms = millis();

  // 1. Poll RTC periodically
  if (!rtcOk && ms - lastRtcProbeMs >= 5000) {
    lastRtcProbeMs = ms;
    probeRtc();
  }

  if (rtcOk && ms - lastRtcReadMs >= 50) {
    lastRtcReadMs = ms;
    DateTime d = rtc.now();
    if (validDt(d)) {
      nowDt = d;
      if (nowDt.second() != lastRtcSec) {
        lastRtcSec = nowDt.second();
        secStartMs = ms;
      }
    }
  }

  // 2. Handle rotary encoder button & rotation
  EncoderButtonEvent btn = encoderPollButton(ms);
  int16_t detents = encoderReadDetents();

  if (btn == ENC_BTN_LONG) {
    triggerVoiceTime();
  } else if (btn == ENC_BTN_SHORT) {
    if (previewOn) {
      previewOn = false;
      Serial.println(F("Preview cancelled"));
    } else if (mode == MODE_SUNRISE_RAMP || mode == MODE_ALARM_HOLD) {
      dismissAlarm();
    } else if (mode == MODE_OFF) {
      lampLevel = DEF_LAMP_LEVEL;
      mode = MODE_MANUAL;
      Serial.printf(">>> Manual lamp ON (level %d%%)\n", (int)lampLevel);
    } else {
      mode = MODE_OFF;
      Serial.println(F(">>> Manual lamp OFF"));
    }
  }

  if (detents != 0 && mode == MODE_MANUAL) {
    lampLevel = constrain((int)lampLevel + detents * 4, 0, 100);
  }

  // 3. Evaluate alarm schedule (stays in MODE_ALARM_HOLD until dismissed)
  float renderVal = 0.0f;
  bool forceUpdate = false;

  if (previewOn) {
    uint32_t el = ms - previewStartMs;
    if (el >= previewLenMs) {
      previewOn = false;
      renderVal = 0.0f;
      Serial.println(F("Preview finished"));
    } else {
      renderVal = (float)el / previewLenMs;
    }
  } else if (rtcOk && !clockBad && lastRtcSec >= 0) {
    const int32_t DAY = 86400L;
    int32_t nowSec = nowDt.hour() * 3600L + nowDt.minute() * 60L + nowDt.second();
    int32_t alarmSec = cfg.alarmHour * 3600L + cfg.alarmMin * 60L;
    int32_t window = cfg.sunriseMin * 60L;
    int32_t untilAlarm = (alarmSec - nowSec + DAY) % DAY; // [0, 86400)
    uint32_t nowUnix = nowDt.unixtime();
    uint32_t targetUnix = nowUnix + (uint32_t)untilAlarm;

    if (mode == MODE_ALARM_HOLD) {
      renderVal = 1.0f;
    } else if (untilAlarm == 0) {
      if (nowUnix != dismissedAlarmUnix) {
        activeAlarmUnix = nowUnix;
        mode = MODE_ALARM_HOLD;
        renderVal = 1.0f;
        Serial.print(F(">>> Alarm peak reached — holding until button press "));
        printTime(nowDt);
        Serial.println();
      }
    } else if (untilAlarm <= window) {
      if (targetUnix != dismissedAlarmUnix) {
        if (mode != MODE_SUNRISE_RAMP) {
          activeAlarmUnix = targetUnix;
          mode = MODE_SUNRISE_RAMP;
          Serial.print(F(">>> Sunrise started "));
          printTime(nowDt);
          Serial.println();
        }
        float frac = min((ms - secStartMs) / 1000.0f, 0.99f);
        renderVal = 1.0f - (untilAlarm - frac) / (float)window;
      }
    } else if (mode == MODE_SUNRISE_RAMP) {
      // Crossed past activeAlarmUnix (e.g. from 23:59:59 to 00:00:01)
      if (activeAlarmUnix != 0 && nowUnix >= activeAlarmUnix &&
          (nowUnix - activeAlarmUnix) < 10 && activeAlarmUnix != dismissedAlarmUnix) {
        mode = MODE_ALARM_HOLD;
        renderVal = 1.0f;
        Serial.println(F(">>> Alarm peak reached — holding until button press"));
      } else {
        mode = MODE_OFF;
      }
    }
  } else if (mode == MODE_SUNRISE_RAMP || mode == MODE_ALARM_HOLD) {
    mode = MODE_OFF;
  }

  if (!previewOn && mode == MODE_MANUAL) {
    renderVal = lampLevel / 100.0f;
  } else if (!previewOn && mode == MODE_OFF) {
    renderVal = 0.0f;
  }

  // 4. Render LED strip
  bool active = previewOn || (mode != MODE_OFF);
  if (mode != lastRenderedMode || (mode == MODE_MANUAL && renderVal != lastRenderedVal)) {
    forceUpdate = true;
  }

  if (forceUpdate || (active && ms - lastShowMs >= 20) || (!active && ms - lastShowMs >= 2000)) {
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (previewOn || mode == MODE_SUNRISE_RAMP || mode == MODE_ALARM_HOLD) {
      if (renderVal > 0.0f) sunriseColor(renderVal, r, g, b);
    } else if (mode == MODE_MANUAL) {
      manualLampColor(renderVal, r, g, b);
    }
    renderRGB(r, g, b);
    lastShowMs = ms;
    lastRenderedVal = renderVal;
    lastRenderedMode = mode;
  }

  // 5. RTC fault indicator: pixel 0 blinks dim red 200 ms every 3 s while OFF
  if (!active && (clockBad || !rtcOk)) {
    static bool blinkOn = false;
    bool want = (ms % 3000) < 200;
    if (want != blinkOn) {
      blinkOn = want;
      strip.clear();
      if (want) strip.setPixelColor(0, 40, 0, 0);
      strip.show();
      lastShowMs = ms;
    }
  }

  // 6. Periodic status log
  if (ms - lastLogMs >= (previewOn ? 1000 : 5000)) {
    lastLogMs = ms;
    if (rtcOk) printTime(nowDt); else Serial.print(F("NO-RTC"));
    Serial.printf("  mode=%s  val=%5.1f%%\n", modeName(mode), renderVal * 100.0f);
  }
}

/*
  Будильник-рассвет: NodeMCU ESP8266 + DS3231 (HW-084) + WS2812B x117

  Подключение:
    RTC  SCL -> D1 (GPIO5), SDA -> D2 (GPIO4), VCC -> 3V3, GND -> GND
    Лента DIN -> D4 (GPIO2) через резистор 330-470 Ом, питание ленты от отдельного БП 5 В,
    GND ленты и GND платы обязательно соединить.

  Логика: за SUNRISE_MIN минут до будильника лента плавно разгорается
  (тёмно-красный -> оранжевый -> тёплый белый), после будильника горит ещё HOLD_MIN минут
  на полной яркости и гаснет (по умолчанию 06:30 -> 07:00 -> гаснет в 07:05).
  Если часы сбиты (RTC терял питание) — будильник не срабатывает, а первый светодиод
  раз в 3 с тускло мигает красным, пока время не задано командой T.
  Состояние каждый раз вычисляется по времени RTC, поэтому после пропадания питания
  посреди рассвета лента продолжит с правильной яркости.

  Команды через Serial (115200, окончание строки \n):
    S                       — статус
    T 2026-11-09 07:00:00   — установить время RTC
    A 07:00 30              — будильник 07:00, рассвет 30 мин (сохраняется в EEPROM)
    A DEF                   — вернуть будильник/яркость к значениям из прошивки
    B 70                    — максимальная яркость, % (сохраняется)
    P 60                    — показать весь рассвет ускоренно за 60 с (X — прервать)
*/

#include <ESP8266WiFi.h>
#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>

// ===================== Настройки по умолчанию =====================
#define LED_PIN    D4
#define LED_COUNT  117

const uint8_t  DEF_ALARM_HOUR  = 7;
const uint8_t  DEF_ALARM_MIN   = 0;
const uint16_t DEF_SUNRISE_MIN = 30;   // длительность рассвета, мин
const uint8_t  DEF_MAX_PERCENT = 70;   // потолок яркости, % (бережёт БП: 100% ~ 4 А)
const uint16_t HOLD_MIN        = 5;    // сколько минут гореть после будильника (0 = погаснуть ровно в срок)
// ==================================================================

// Цвета по ходу рассвета (позиция 0..1, R, G, B в sRGB)
struct ColorStop { float pos; uint8_t r, g, b; };
const ColorStop STOPS[] = {
  {0.00f, 255,  12,   0},   // тёмно-красный
  {0.30f, 255,  45,   0},   // красно-оранжевый
  {0.60f, 255, 110,  15},   // оранжевый
  {0.85f, 255, 170,  70},   // золотистый
  {1.00f, 255, 205, 130},   // тёплый белый
};
const int NSTOPS = sizeof(STOPS) / sizeof(STOPS[0]);

struct Settings {
  uint32_t magic;
  uint8_t  alarmHour, alarmMin;
  uint16_t sunriseMin;
  uint8_t  maxPercent;
};
const uint32_t MAGIC = 0x53554E31;  // "SUN1"

Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
RTC_DS3231 rtc;
Settings cfg;
bool rtcOk = false;
bool clockBad = true;        // время RTC недостоверно — будильник не работает, мигает индикатор
uint32_t lastRtcProbeMs = 0;

// Субсекундная интерполяция: RTC даёт целые секунды, millis() — доли
int      lastRtcSec = -1;
uint32_t secStartMs = 0;
uint32_t lastRtcReadMs = 0;
DateTime nowDt;

// Ускоренный просмотр
bool     previewOn = false;
uint32_t previewStartMs = 0, previewLenMs = 0;

float    lastLevel = -1;
uint32_t lastShowMs = 0, lastLogMs = 0;
String   rxLine;

// ------------------------------------------------------------------
void loadSettings() {
  EEPROM.get(0, cfg);
  if (cfg.magic != MAGIC || cfg.alarmHour > 23 || cfg.alarmMin > 59 ||
      cfg.sunriseMin < 1 || cfg.sunriseMin > 180 || cfg.maxPercent < 1 || cfg.maxPercent > 100) {
    cfg = {MAGIC, DEF_ALARM_HOUR, DEF_ALARM_MIN, DEF_SUNRISE_MIN, DEF_MAX_PERCENT};
  }
}

void saveSettings() {
  EEPROM.put(0, cfg);
  EEPROM.commit();
}

static inline float srgbToLinear(uint8_t c) { return powf(c / 255.0f, 2.2f); }

// Яркость/цвет для прогресса p (0..1). Результат — линейные доли ШИМ 0..1 по каналам.
void sunriseColor(float p, float &r, float &g, float &b) {
  int i = 0;
  while (i < NSTOPS - 2 && p > STOPS[i + 1].pos) i++;
  float t = (p - STOPS[i].pos) / (STOPS[i + 1].pos - STOPS[i].pos);
  t = constrain(t, 0.0f, 1.0f);
  // интерполяция в линейном пространстве
  float cr = srgbToLinear(STOPS[i].r) + (srgbToLinear(STOPS[i + 1].r) - srgbToLinear(STOPS[i].r)) * t;
  float cg = srgbToLinear(STOPS[i].g) + (srgbToLinear(STOPS[i + 1].g) - srgbToLinear(STOPS[i].g)) * t;
  float cb = srgbToLinear(STOPS[i].b) + (srgbToLinear(STOPS[i + 1].b) - srgbToLinear(STOPS[i].b)) * t;
  // воспринимаемая яркость растёт равномерно -> физическая ~ p^2.2
  float k = powf(p, 2.2f) * cfg.maxPercent / 100.0f;
  r = cr * k; g = cg * k; b = cb * k;
}

// Пространственный дизеринг: дробная часть уровня распределяется по пикселям,
// поэтому в самом начале загораются отдельные светодиоды, а не вся лента скачком.
static inline uint8_t ditherChannel(float v, float threshold) {
  float x = v * 255.0f;
  if (x <= 0) return 0;
  if (x >= 255) return 255;
  uint8_t n = (uint8_t)x;
  return (x - n > threshold) ? n + 1 : n;
}

void render(float p) {
  if (p <= 0) {
    strip.clear();
  } else {
    float r, g, b;
    sunriseColor(p, r, g, b);
    for (int i = 0; i < LED_COUNT; i++) {
      // равномерно «перемешанные» пороги по золотому сечению
      float th = fmodf(i * 0.6180339f, 1.0f);
      strip.setPixelColor(i, ditherChannel(r, th), ditherChannel(g, th), ditherChannel(b, th));
    }
  }
  strip.show();
}

// Прогресс рассвета. nowSec — целые секунды с полуночи по RTC, frac — доля текущей секунды.
// Включение/выключение решается по целым секундам RTC, frac только сглаживает яркость.
// 0 = выключено (в том числе ровно в момент будильника).
float progressAt(int32_t nowSec, float frac) {
  const int32_t DAY = 86400;
  int32_t alarmSec = cfg.alarmHour * 3600L + cfg.alarmMin * 60L;
  int32_t window = cfg.sunriseMin * 60L;
  int32_t untilAlarm = (alarmSec - nowSec + DAY) % DAY;   // [0, 86400)
  int32_t sinceAlarm = (nowSec - alarmSec + DAY) % DAY;
  if (HOLD_MIN > 0 && sinceAlarm < HOLD_MIN * 60L) return 1.0f;
  if (untilAlarm > 0 && untilAlarm <= window) return 1.0f - (untilAlarm - frac) / window;
  return 0;
}

void printTime(const DateTime &d) {
  Serial.printf("%04d-%02d-%02d %02d:%02d:%02d", d.year(), d.month(), d.day(), d.hour(), d.minute(), d.second());
}

void printStatus() {
  Serial.print(F("Время RTC: "));
  if (rtcOk) printTime(rtc.now()); else Serial.print(F("RTC НЕ НАЙДЕН"));
  int startMin = (cfg.alarmHour * 60 + cfg.alarmMin - cfg.sunriseMin + 1440) % 1440;
  Serial.printf("\nБудильник: %02d:%02d, рассвет %u мин (начало %02d:%02d), макс. яркость %u%%, после будильника гореть %u мин\n",
                cfg.alarmHour, cfg.alarmMin, cfg.sunriseMin, startMin / 60, startMin % 60, cfg.maxPercent, HOLD_MIN);
  if (rtcOk) Serial.printf("Температура RTC: %.2f C\n", rtc.getTemperature());
  Serial.println(clockBad || !rtcOk ? F("Часы: НЕДОСТОВЕРНЫ — будильник отключён, задайте время командой T")
                                    : F("Часы: OK"));
}

void handleCommand(String s) {
  s.trim();
  if (s.length() == 0) return;
  char c = toupper(s[0]);
  String arg = s.substring(1);
  arg.trim();

  if (c == 'S') {
    printStatus();
  } else if (c == 'T') {
    int Y, M, D, h, m, sec;
    if (sscanf(arg.c_str(), "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec) == 6 &&
        validDt(DateTime(Y, M, D, h, m, sec))) {
      rtc.adjust(DateTime(Y, M, D, h, m, sec));   // заодно сбрасывает флаг OSF
      nowDt = rtc.now();
      lastRtcSec = nowDt.second();
      secStartMs = millis();
      clockBad = false;
      Serial.print(F("OK время установлено: ")); printTime(rtc.now()); Serial.println();
    } else Serial.println(F("Формат: T 2026-11-09 07:00:00"));
  } else if (c == 'A') {
    int h, m, d;
    if (arg.equalsIgnoreCase("DEF")) {
      cfg = {MAGIC, DEF_ALARM_HOUR, DEF_ALARM_MIN, DEF_SUNRISE_MIN, DEF_MAX_PERCENT};
      saveSettings();
      Serial.println(F("OK настройки по умолчанию"));
      printStatus();
    } else if (sscanf(arg.c_str(), "%d:%d %d", &h, &m, &d) == 3 && h >= 0 && h < 24 && m >= 0 && m < 60 && d >= 1 && d <= 180) {
      cfg.alarmHour = h; cfg.alarmMin = m; cfg.sunriseMin = d;
      saveSettings();
      Serial.println(F("OK будильник сохранён"));
      printStatus();
    } else Serial.println(F("Формат: A 07:00 30   или   A DEF"));
  } else if (c == 'B') {
    int b = arg.toInt();
    if (b >= 1 && b <= 100) { cfg.maxPercent = b; saveSettings(); Serial.printf("OK макс. яркость %d%%\n", b); }
    else Serial.println(F("Формат: B 70  (1..100)"));
  } else if (c == 'P') {
    int sec = arg.toInt();
    if (sec < 5) sec = 60;
    previewOn = true; previewStartMs = millis(); previewLenMs = sec * 1000UL;
    Serial.printf("Просмотр рассвета за %d с\n", sec);
  } else if (c == 'X') {
    previewOn = false;
    Serial.println(F("Просмотр остановлен"));
  } else {
    Serial.println(F("Команды: S | T YYYY-MM-DD HH:MM:SS | A HH:MM мин | A DEF | B % | P сек | X"));
  }
}

void readSerial() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { handleCommand(rxLine); rxLine = ""; }
    else if (rxLine.length() < 64) rxLine += ch;
  }
}

static inline bool validDt(const DateTime &d) {
  return d.year() >= 2025 && d.year() < 2100 && d.month() >= 1 && d.month() <= 12 &&
         d.day() >= 1 && d.day() <= 31 && d.hour() < 24 && d.minute() < 60 && d.second() < 60;
}

// Поиск RTC и проверка достоверности времени (при старте и повторно, если RTC не отвечал)
void probeRtc() {
  rtcOk = rtc.begin();
  if (!rtcOk) {
    Serial.println(F("ОШИБКА: DS3231 не найден на D1/D2"));
    return;
  }
  DateTime d = rtc.now();
  if (rtc.lostPower() || !validDt(d)) {
    clockBad = true;
    Serial.println(F("ВНИМАНИЕ: RTC терял питание / время недостоверно. Будильник отключён до установки времени командой T. Проверьте батарейку!"));
  } else {
    clockBad = false;
  }
}

// ------------------------------------------------------------------
void setup() {
  strip.begin();
  strip.clear();
  strip.show();

  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();

  Serial.begin(115200);
  delay(200);
  Serial.println(F("\n\n=== Будильник-рассвет ==="));

  EEPROM.begin(sizeof(Settings));
  loadSettings();

  Wire.begin(D2, D1);  // SDA, SCL
  probeRtc();
  printStatus();
}

void loop() {
  readSerial();
  uint32_t ms = millis();

  if (!rtcOk && ms - lastRtcProbeMs >= 5000) {
    lastRtcProbeMs = ms;
    probeRtc();
  }

  if (rtcOk && ms - lastRtcReadMs >= 50) {
    lastRtcReadMs = ms;
    DateTime d = rtc.now();
    if (validDt(d)) {   // сбойное чтение по I2C просто пропускаем
      nowDt = d;
      if (nowDt.second() != lastRtcSec) { lastRtcSec = nowDt.second(); secStartMs = ms; }
    }
  }

  float p;
  if (previewOn) {
    uint32_t el = ms - previewStartMs;
    if (el >= previewLenMs) { previewOn = false; p = 0; Serial.println(F("Просмотр окончен")); }
    else p = (float)el / previewLenMs;
  } else if (rtcOk && !clockBad && lastRtcSec >= 0) {
    float frac = min((ms - secStartMs) / 1000.0f, 0.99f);
    int32_t nowSec = nowDt.hour() * 3600L + nowDt.minute() * 60L + nowDt.second();
    p = progressAt(nowSec, frac);
  } else {
    p = 0;
  }

  // ~50 кадров/с во время рассвета; в покое обновляем раз в 2 с (защита от помех на линии)
  bool active = p > 0;
  if ((active && ms - lastShowMs >= 20) || (!active && (lastLevel > 0 || ms - lastShowMs >= 2000))) {
    render(p);
    lastShowMs = ms;
    if (active != (lastLevel > 0)) {
      Serial.print(active ? F(">>> Рассвет начался ") : F(">>> Лента выключена "));
      if (rtcOk) printTime(nowDt);
      Serial.println();
    }
    lastLevel = p;
  }

  // Индикатор сбитых часов: первый светодиод тускло-красный 200 мс каждые 3 с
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

  if (ms - lastLogMs >= (previewOn ? 1000 : 5000)) {
    lastLogMs = ms;
    float r = 0, g = 0, b = 0;
    if (p > 0) sunriseColor(p, r, g, b);
    if (rtcOk) printTime(nowDt);
    Serial.printf("  прогресс=%5.1f%%  RGB=(%.1f, %.1f, %.1f)%s\n", p * 100, r * 255, g * 255, b * 255,
                  previewOn ? "  [просмотр]" : "");
  }
}

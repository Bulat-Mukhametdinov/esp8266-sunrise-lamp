#pragma once

#include <Arduino.h>

// ===================== Hardware Pinout (NodeMCU ESP8266 — Variant B) =====================
// KY-040 Rotary Encoder (straight 0-crossing order: CLK-DT-SW-[D4]-+-GND; power from 3V3, NEVER 5V!)
#define PIN_ENC_CLK    D1   // GPIO5
#define PIN_ENC_DT     D2   // GPIO4
#define PIN_ENC_SW     D3   // GPIO0 (active LOW; do not hold down during power-on/reset)

// Set to 1 if rotating clockwise decreases brightness instead of increasing it
#define ENC_INVERT_DIR 0

// WS2812B LED Strip (separates KY-040 and RTC; moved off D4 to free hardware I2S)
#define PIN_LED_DATA   D5   // GPIO14 (via 330-470 Ohm resistor)
#define LED_COUNT      117

// DS3231 RTC (HW-084) over I2C (adjacent D6/D7 + 3V3/GND from bottom pins 14-15 or left row 10-11)
#define PIN_RTC_SCL    D6   // GPIO12
#define PIN_RTC_SDA    D7   // GPIO13

// MAX98357A I2S Amplifier (power VIN from 5V PSU; I2S inputs are 3.3V-safe CMOS)
// Fixed ESP8266 hardware I2S pins (handled by core_esp8266_i2s):
//   MAX98357A LRC  -> D4 (GPIO2)  [I2SO_WS]
//   MAX98357A BCLK -> D8 (GPIO15) [I2SO_BCK]
//   MAX98357A DIN  -> RX (GPIO3)  [I2SO_DATA]
// Optional Shutdown pin (HIGH = active Left channel, LOW = silent 0.6 uA standby).
// Safe to leave MAX98357A SD unconnected if you do not wire D0.
#define PIN_AMP_SD     D0   // GPIO16

// ===================== Default Firmware Settings =====================
const uint8_t  DEF_ALARM_HOUR  = 7;
const uint8_t  DEF_ALARM_MIN   = 0;
const uint16_t DEF_SUNRISE_MIN = 30;    // sunrise ramp duration, minutes
const uint8_t  DEF_MAX_PERCENT = 70;    // brightness cap, % (protects 4 A PSU)
const uint8_t  DEF_LAMP_LEVEL  = 20;    // manual lamp turn-on default (0..100, dim & warm)
const uint8_t  DEF_VOLUME      = 100;   // voice volume, 1..100%
const bool     DEF_USE_24H     = false; // false = 12h AM/PM English, true = 24h

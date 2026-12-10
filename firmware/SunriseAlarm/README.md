# SunriseAlarm Firmware (v0.1)

Current working Arduino sketch for the NodeMCU ESP8266 bedside sunrise alarm lamp: [SunriseAlarm.ino](SunriseAlarm.ino).

## Default Behavior

- **LED strip:** 117 × WS2812B pixels on `D4` (`GPIO2`).
- **RTC:** DS3231 (`HW-084`) over I2C (`SDA -> D2 / GPIO4`, `SCL -> D1 / GPIO5`).
- **Alarm time:** `07:00` daily.
- **Sunrise ramp:** `30` minutes (`06:30:00` → `07:00:00`).
- **Post-alarm hold:** `5` minutes at peak brightness (`07:00:00` → `07:05:00`), then off.
- **Max brightness cap:** `70%` (~3.1 A peak at warm white, leaving safety headroom on a 5 V 4 A PSU).
- **Wi-Fi:** Disabled (`WIFI_OFF` + `forceSleepBegin()`) in v0.1; time is kept exclusively by the DS3231.

## Sunrise Algorithm

1. **5-stop color gradient in linear light:** transitions from deep red `(255, 12, 0)` → red-orange `(255, 45, 0)` → orange `(255, 110, 15)` → gold `(255, 170, 70)` → warm white `(255, 205, 130)` by converting sRGB stops with `pow(c / 255, 2.2)` before interpolating.
2. **Perceptual brightness curve:** scales intensity by `p^2.2 * (maxPercent / 100)` so perceived luminance ramps smoothly from 0% to target brightness.
3. **Golden-ratio spatial dithering:** fractional PWM values are distributed across pixels using `fmod(i * 0.6180339, 1.0)` thresholds, so individual LEDs turn on gently at the very start of dawn instead of jumping all 117 pixels at once.
4. **Sub-second interpolation:** reads integer seconds from the DS3231 and interpolates fractional seconds with `millis()`, updating the strip at ~50 FPS during the ramp.
5. **Power-loss recovery:** brightness and color are computed statelessly from the current RTC time, so a brief power cut mid-sunrise resumes at the exact right level.
6. **RTC fault safeguard:** if the DS3231 is missing, reports `lostPower()`, or returns an invalid date (`year < 2025`), the alarm is suppressed and pixel `0` blinks dim red for 200 ms every 3 s until the time is set.

## Building & Flashing

### Board & Libraries

- **Board package:** ESP8266 (`esp8266:esp8266:nodemcuv2`)
- **Libraries:**
  - `RTClib` (Adafruit)
  - `Adafruit NeoPixel`

### Arduino IDE

1. Install the **esp8266** board core via Boards Manager (`https://arduino.esp8266.com/stable/package_esp8266com_index.json`).
2. Select **NodeMCU 1.0 (ESP-12E Module)**.
3. Install `RTClib` and `Adafruit NeoPixel` from Library Manager.
4. Open `firmware/SunriseAlarm/SunriseAlarm.ino` and click **Upload**.

### `arduino-cli`

```bash
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2 -u -p COMx firmware/SunriseAlarm
```

Replace `COMx` (or `/dev/ttyUSB0`) with your serial port. On Windows with a CH340 clone chip, see [docs/troubleshooting.md](../../docs/troubleshooting.md) if port configuration fails.

## Serial CLI Reference

Open Serial Monitor at **115200 baud** with **Newline (`\n`)** line ending.

| Command | Example | Description |
| --- | --- | --- |
| `S` | `S` | Print RTC time, temperature, alarm schedule, and clock validity status. |
| `T YYYY-MM-DD HH:MM:SS` | `T 2026-12-10 07:00:00` | Set the DS3231 RTC time and clear the oscillator-stop fault flag (`OSF`). |
| `A HH:MM min` | `A 07:00 30` | Set alarm time (`HH:MM`) and sunrise duration (`1..180` min); saved to EEPROM. |
| `A DEF` | `A DEF` | Restore default alarm (`07:00`, `30` min) and max brightness (`70%`) to EEPROM. |
| `B %` | `B 70` | Set max brightness cap (`1..100%`); saved to EEPROM. |
| `P sec` | `P 60` | Run an accelerated sunrise preview over `sec` seconds (default `60` s, min `5` s). |
| `X` | `X` | Stop the accelerated sunrise preview immediately. |

> Note: Serial prompts and status messages inside `SunriseAlarm.ino` are currently printed in Russian.

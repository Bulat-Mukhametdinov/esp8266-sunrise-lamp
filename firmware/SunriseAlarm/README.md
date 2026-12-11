# SunriseAlarm Firmware (v0.2)

Modular Arduino sketch for the NodeMCU ESP8266 bedside sunrise alarm lamp with KY-040 rotary encoder control, indefinite alarm hold until dismissed, and offline English voice time readout over MAX98357A I2S.

## Sketch Structure

| File | Purpose |
| --- | --- |
| [`SunriseAlarm.ino`](SunriseAlarm.ino) | State machine (`OFF`, `MANUAL`, `SUNRISE_RAMP`, `ALARM_HOLD`), sunrise & lamp curves, EEPROM settings, Serial CLI |
| [`pins.h`](pins.h) | Pinout definitions (`D1`/`D2`/`D3` encoder, `D5` LEDs, `D6`/`D7` RTC, `D4`/`D8`/`RX` + optional `D0` MAX98357A) and defaults |
| [`encoder.h`](encoder.h) | Interrupt-driven quadrature KY-040 driver + debounced short/long button press detector (no external library needed) |
| [`voice.h`](voice.h) | 4-bit IMA ADPCM decoder, I2S playback with UART0 RX restoration, natural English time phrasing, error chime |
| [`voice_data.h`](voice_data.h) | Auto-generated `PROGMEM` 16 kHz mono IMA ADPCM voice pack (31 words, ~292 KiB Flash) |

## Controls & Behavior

### Rotary Encoder (`KY-040`)

- **Short press (`< 600 ms`):**
  - If sunrise ramp or alarm hold is active → **dismisses the alarm** for today and turns the strip OFF.
  - If strip is OFF → turns on **Manual Lamp mode** at a gentle, dim warm default (`DEF_LAMP_LEVEL = 20%`, never blinding in the dark).
  - If Manual Lamp mode is active → turns the strip OFF.
- **Rotate (while Manual Lamp is ON):** smoothly adjusts coupled warmth + brightness (`0%` ultra-dim candle amber → `20%` soft bedside glow → `50%` warm reading light → `100%` bright white capped at `maxPercent`). Rotation is ignored while OFF to prevent accidental bumps at night.
- **Long press (`≥ 600 ms`):** speaks the current RTC time in English over I2S (e.g., *"It's three forty two A M"*) without changing the lamp state (works even when the strip stays dark). Plays a two-tone descending chime if the RTC is unset/invalid.

### Sunrise Alarm

- **Default schedule:** 30-minute sunrise ramp (`06:30` → `07:00`) using 5 linear-light color stops, `p^2.2` perceptual brightness, and golden-ratio spatial dithering at ~50 FPS.
- **Hold until dismissed:** upon reaching peak brightness at `07:00`, the lamp stays on in `MODE_ALARM_HOLD` indefinitely until you press the encoder button (or send Serial `M` / `X`).
- **Max brightness cap:** `70%` (~3.1 A peak warm white) to keep a 5 V 4 A PSU safe.
- **RTC fault safeguard:** if the DS3231 is missing or lost power, the alarm is suppressed and pixel `0` blinks dim red for 200 ms every 3 s until time is set via `T`.

## Building & Flashing

### Board & Libraries

- **Board package:** ESP8266 (`esp8266:esp8266:nodemcuv2`)
- **External libraries:**
  - `RTClib` (Adafruit)
  - `Adafruit NeoPixel` (Adafruit)
- **Built-in core headers used:** `ESP8266WiFi`, `Wire`, `EEPROM`, `core_esp8266_i2s.h` (no third-party audio or encoder libraries required).

### `arduino-cli`

```bash
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2 -u -p COMx firmware/SunriseAlarm
```

Replace `COMx` (or `/dev/ttyUSB0`) with your serial port.

## Serial CLI Reference

Open Serial Monitor at **115200 baud** with **Newline (`\n`)** line ending.

| Command | Example | Description |
| --- | --- | --- |
| `S` | `S` | Print RTC time, temperature, alarm schedule, mode, lamp level, and voice volume. |
| `T YYYY-MM-DD HH:MM:SS` | `T 2026-12-11 20:00:00` | Set the DS3231 RTC time and clear `OSF`. |
| `A HH:MM min` | `A 07:00 30` | Set alarm time (`HH:MM`) and sunrise duration (`1..180` min); saved to EEPROM. |
| `A DEF` | `A DEF` | Restore all default settings to EEPROM. |
| `B %` | `B 70` | Set max brightness cap (`1..100%`); saved to EEPROM. |
| `L [0..100\|OFF]` | `L 35` / `L OFF` | Turn manual lamp on at level `0..100%` (or `DEF_LAMP_LEVEL` if omitted) or turn off. |
| `V %` | `V 50` | Set voice volume (`1..100%`); saved to EEPROM. |
| `F 12\|24` | `F 12` | Set spoken English time format (`12` = AM/PM + midnight/noon, `24` = 24-hour). |
| `SAY [HH:MM]` | `SAY` / `SAY 03:42` | Speak the current RTC time or a test time over I2S. |
| `M` | `M` | Dismiss active sunrise ramp or alarm hold. |
| `P sec` | `P 30` | Run an accelerated sunrise preview over `sec` seconds (default `60` s, min `5` s). |
| `X` | `X` | Stop preview or turn off active alarm hold. |

## Regenerating the English Voice Pack (`tools/`)

`voice_data.h` is pre-generated and committed so the sketch compiles out of the box. To regenerate it with another Windows SAPI5 voice or speech rate:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/render_tts_windows.ps1 -OutDir .\tmp_wavs -Rate -1
python tools/generate_voice_header.py --wav-dir .\tmp_wavs --out firmware/SunriseAlarm/voice_data.h
```

# Roadmap

This project is actively being built in iterative milestones:

## v0.1 — Sunrise Alarm Core (Completed)

- [x] NodeMCU ESP8266 + DS3231 (`HW-084`) I2C integration and validity checks
- [x] Smooth 30-minute sunrise curve over 117 × WS2812B LEDs (`06:30` → `07:00`)
- [x] Linear-space sRGB interpolation, gamma scaling (`p^2.2`), and golden-ratio spatial dithering
- [x] Power-loss mid-sunrise state recovery & 70% brightness limit (~3.1 A on a 4 A PSU)
- [x] Persistent alarm settings in EEPROM + Serial CLI (`S`, `T`, `A`, `B`, `P`, `X`)
- [x] RTC fault safeguard (suppresses alarm and blinks pixel `0` dim red if RTC lost power)
- [x] Main enclosure body designed in SolidWorks and initial ABS parts printed

## v0.2 — Encoder Controls, Voice Time Readout & Enclosure Completion (Firmware Ready / Hardware WIP)

- [x] Finalize conflict-free NodeMCU pinout (`D1`/`D2`/`D3` KY-040, `D5` LED strip, `D6`/`D7` RTC, `D4`/`D8`/`RX`/`D0` MAX98357A)
- [x] Implement KY-040 rotary encoder driver: dim warm default on turn-on, coupled warmth + brightness dimming, short press to dismiss alarm
- [x] Change alarm hold behavior to stay on indefinitely until dismissed by button press
- [x] Build offline 16 kHz IMA ADPCM English voice pack (`tools/` → `voice_data.h`) and I2S playback on long press
- [ ] Print and test-fit `shell_adapter.stl` and `shell_cap.stl`
- [ ] Wire KY-040 + MAX98357A + speaker inside the enclosure and test on physical hardware
- [ ] Upload real hardware photos + SolidWorks assembly renders

## v0.3 — Lighting Modes & Web Interface (Planned)

- [ ] Ambient / mood lighting modes (warm candle, fireplace, static color/temperature presets, slow breathing)
- [ ] On-demand Wi-Fi / captive AP mode for web configuration (without keeping Wi-Fi on constantly when not needed)
- [ ] Responsive Web UI:
  - [ ] Fine-grained alarm schedule (time, sunrise duration, peak brightness, enable/disable)
  - [ ] Manual RTC time sync from browser / NTP option
  - [ ] Lighting mode selector and live brightness/color controls
  - [ ] Speaker volume, voice format, and chime configuration

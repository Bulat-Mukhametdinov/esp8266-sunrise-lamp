# Roadmap

This project is actively being built in iterative milestones:

## v0.1 — Sunrise Alarm Core (Completed)

- [x] NodeMCU ESP8266 + DS3231 (`HW-084`) I2C integration and validity checks
- [x] Smooth 30-minute sunrise curve over 117 × WS2812B LEDs (`06:30` → `07:00`, hold until `07:05`)
- [x] Linear-space sRGB interpolation, gamma scaling (`p^2.2`), and golden-ratio spatial dithering
- [x] Power-loss mid-sunrise state recovery & 70% brightness limit (~3.1 A on a 4 A PSU)
- [x] Persistent alarm settings in EEPROM + Serial CLI (`S`, `T`, `A`, `B`, `P`, `X`)
- [x] RTC fault safeguard (suppresses alarm and blinks pixel `0` dim red if RTC lost power)
- [x] Main enclosure body designed in SolidWorks and initial ABS parts printed

## v0.2 — Complete Enclosure, Encoder & Voice Time Readout (In Progress)

- [ ] Print and test-fit `shell_adapter.stl` and `shell_cap.stl`
- [ ] Reassign WS2812B data pin off `D4` (`GPIO2`) to free hardware I2S pins (`RX`/`D8`/`D4`)
- [ ] Wire KY-040 rotary encoder + MAX98357A I2S amplifier + speaker inside the enclosure
- [ ] Implement voice time readout on encoder button press (for checking the time at night without reaching for a phone)
- [ ] Add quick night-light / desk-lamp toggle and rotary brightness dimming via KY-040
- [ ] Finalize full physical assembly and upload real hardware photos + SolidWorks assembly renders

## v0.3 — Lighting Modes & Web Interface (Planned)

- [ ] Ambient / mood lighting modes (warm candle, fireplace, static color/temperature presets, slow breathing)
- [ ] On-demand Wi-Fi / captive AP mode for web configuration (without keeping Wi-Fi on constantly when not needed)
- [ ] Responsive Web UI:
  - [ ] Fine-grained alarm schedule (time, sunrise duration, hold duration, peak brightness, enable/disable)
  - [ ] Manual RTC time sync from browser / NTP option
  - [ ] Lighting mode selector and live brightness/color controls
  - [ ] Speaker volume, voice pack / chime options, and quiet-hours configuration

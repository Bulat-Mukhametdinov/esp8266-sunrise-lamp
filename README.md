# esp8266-sunrise-lamp

A bedside sunrise alarm lamp built around a **NodeMCU ESP8266**, a **DS3231 RTC**, and a **117-LED WS2812B strip** mounted along the bed, housed in a custom 3D-printed modular enclosure.

> **Status: Active WIP** — **v0.1** sunrise alarm firmware is tested and working on hardware. **v0.2** is in progress: finishing the remaining 3D-printed enclosure parts (`shell_adapter.stl`, `shell_cap.stl`) and adding a **KY-040 rotary encoder** + **MAX98357A I2S speaker** for night-time voice time readout, manual night-light/lamp controls, ambient modes, and a web UI.

![Enclosure 3D-printed parts](docs/images/enclosure_parts_grid.png)

## Why This Project?

The LED strip runs directly along the bed, making waking up with a simulated sunrise natural and gentle. However, waking up in the middle of the night when your phone is across the room leaves a simple annoyance: not knowing what time it is without blinding yourself with a screen.

The next hardware & firmware stage solves this by adding a tactile rotary encoder and an I2S speaker: one press in the dark will speak the current time out loud, while turning the knob controls night-light / lamp brightness and ambient modes.

## Features

### Implemented (v0.1)

- **Simulated 30-minute sunrise** (`06:30` → `07:00` by default) with a 5-minute full-brightness hold (`07:00` → `07:05`) before turning off.
- **Smooth color & brightness curve:** 5-stop color ramp (deep red → orange → gold → warm white) interpolated in linear light, scaled with a `p^2.2` perceptual curve and golden-ratio spatial dithering so individual LEDs fade in smoothly at ~50 FPS.
- **Standalone offline timekeeping:** runs off a battery-backed DS3231 (`HW-084`) with Wi-Fi disabled (`WIFI_OFF`) to save power.
- **Power-loss resilience:** LED state is computed directly from RTC time, resuming mid-sunrise at the exact brightness if power flickers.
- **RTC fault safeguard:** suppresses false alarms and blinks pixel `0` dim red if the DS3231 loses power.
- **Persistent EEPROM settings & Serial CLI** (`115200` baud) to configure alarm time, sunrise length, brightness cap, and run accelerated previews.

### Planned (v0.2 – v0.3)

- **Voice time readout:** press the KY-040 encoder button at night to hear the current time spoken through the MAX98357A I2S amplifier and speaker.
- **Tactile lamp controls:** night-light mode, full bedside lamp mode, and ambient/vibe presets via the rotary encoder.
- **Web interface:** browser-based tuning of alarm schedules, RTC time sync, lighting modes, and speaker/audio settings.

## Hardware Overview

| Block | Component | Status | Notes |
| --- | --- | --- | --- |
| MCU | NodeMCU ESP8266 (ESP-12E) | Active | Main controller; CH340 USB-UART |
| RTC | DS3231 (`HW-084`) + CR2032 | Active | I2C on `D1`/`D2` |
| LED Strip | 117 × WS2812B (5 V) | Active | Data on `D4` (moving off `D4` in v0.2 for I2S) |
| Power | 5 V 4 A PSU | Active | Firmware caps peak brightness at 70% (~3.1 A) |
| Strip Plug | GX16 aviation connector | Active | Detachable strip power/data connection |
| Controls | KY-040 rotary encoder | Planned (v0.2) | Button + dimming / mode selection |
| Audio | MAX98357A I2S amp + speaker | Planned (v0.2) | Night-time voice time readout |

See [hardware/bom.md](hardware/bom.md) and [hardware/wiring.md](hardware/wiring.md) for full wiring diagrams, pinouts, and the ESP8266 I2S `D4` pin-reassignment note.

## Repository Layout

| Path | Contents |
| --- | --- |
| [firmware/SunriseAlarm](firmware/SunriseAlarm) | Working v0.1 Arduino sketch (`SunriseAlarm.ino`) and Serial CLI docs |
| [hardware/bom.md](hardware/bom.md) | Bill of materials split by v0.1 core and v0.2 expansion |
| [hardware/wiring.md](hardware/wiring.md) | v0.1 wiring diagram and planned v0.2 pinout (including I2S conflict notes) |
| [hardware/enclosure](hardware/enclosure) | Ready-to-print `.stl` files, native SolidWorks `.SLDPRT` parts, and print guide |
| [docs/roadmap.md](docs/roadmap.md) | Milestone checklist across v0.1, v0.2, and v0.3 |
| [docs/troubleshooting.md](docs/troubleshooting.md) | CH340 clone driver fix, DS3231 `CR2032`/`LIR2032` battery checks, PSU notes |
| [docs/images](docs/images) | 3D STL renders and project visuals |

## Quick Start (v0.1 Firmware)

1. Wire the NodeMCU, DS3231, and WS2812B strip as shown in [hardware/wiring.md](hardware/wiring.md).
2. Open [firmware/SunriseAlarm/SunriseAlarm.ino](firmware/SunriseAlarm/SunriseAlarm.ino) in Arduino IDE (board: **NodeMCU 1.0 (ESP-12E Module)**) with `RTClib` and `Adafruit NeoPixel` installed, then upload.
3. Open Serial Monitor (`115200` baud, `\n` line ending) and sync the clock and test a quick preview:

```text
S                         # Print current RTC time, alarm, and status
T 2026-12-10 07:00:00     # Set RTC date & time
A 07:00 30                # Alarm at 07:00, 30-min sunrise
B 70                      # Cap max brightness at 70%
P 30                      # Preview full sunrise in 30 seconds (X to stop)
```

Full firmware documentation is in [firmware/SunriseAlarm/README.md](firmware/SunriseAlarm/README.md).

## Enclosure

The modular enclosure consists of 7 unique printable ABS parts (`8` printed pieces total, as `shell_side.stl` is printed twice). Both `.stl` meshes and native SolidWorks `.SLDPRT` files are included under [hardware/enclosure/](hardware/enclosure/).

![Adapter and cap detail views](docs/images/enclosure_detail_views.png)

See [hardware/enclosure/README.md](hardware/enclosure/README.md) for the part table, bounding-box dimensions, and notes on excluded third-party COTS component CAD files.

## Roadmap & Troubleshooting

- Next milestones and task checklist: [docs/roadmap.md](docs/roadmap.md)
- Known hardware gotchas (Windows CH340 clone driver `3.5.2019.1`, `HW-084` coin cell issues): [docs/troubleshooting.md](docs/troubleshooting.md)

## License

This project is licensed under the [MIT License](LICENSE).

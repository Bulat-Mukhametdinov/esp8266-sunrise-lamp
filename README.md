# esp8266-sunrise-lamp

A bedside sunrise alarm lamp built around a **NodeMCU ESP8266**, a **DS3231 RTC**, and a **117-LED WS2812B strip** mounted along the bed, housed in a custom 3D-printed modular enclosure.

> **Status: Active WIP (v0.2 firmware compile-verified, hardware assembly in progress)** — **v0.1** sunrise alarm has been tested on hardware. **v0.2** firmware adds KY-040 rotary encoder lamp control (dim warm by default, coupled warmth + brightness curve), button-dismiss alarm hold, and offline English voice time readout over MAX98357A I2S; remaining 3D-printed enclosure parts (`shell_adapter.stl`, `shell_cap.stl`) are being printed for final assembly.

![Enclosure 3D-printed parts](docs/images/enclosure_parts_grid.png)

## Why This Project?

The LED strip runs directly along the bed, making waking up with a simulated sunrise natural and gentle. However, waking up in the middle of the night when your phone is across the room leaves a simple annoyance: not knowing what time it is without blinding yourself with a screen.

With the KY-040 rotary encoder and MAX98357A I2S speaker in v0.2, holding the knob speaks the current time out loud in English while keeping the room dark, a short click toggles a soft warm bedside light (starting dim by default), and turning the knob smoothly sweeps from cozy candle amber to bright neutral white.

## Features

### Implemented (v0.2 Firmware)

- **Simulated 30-minute sunrise** (`06:30` → `07:00` by default) that holds full brightness indefinitely until dismissed by pressing the encoder button.
- **Smooth color & brightness curve:** 5-stop color ramp (deep red → orange → gold → warm white) interpolated in linear light, scaled with a `p^2.2` perceptual curve and golden-ratio spatial dithering at ~50 FPS.
- **Manual bedside lamp via KY-040:** short press toggles the strip starting in a dim, warm bedside glow (`20%` default); rotating sweeps warmth and brightness together from candle amber to bright white.
- **Offline English voice time readout:** long-pressing (`≥ 600 ms`) the encoder speaks the current RTC time (e.g. *"It's three forty two A M"*) through the MAX98357A I2S amplifier using a built-in 16 kHz 4-bit IMA ADPCM `PROGMEM` voice pack — no Wi-Fi or cloud needed.
- **Standalone offline timekeeping & resilience:** runs off a battery-backed DS3231 (`HW-084`) with Wi-Fi disabled (`WIFI_OFF`), resumes mid-sunrise cleanly after brief power cuts, and blinks pixel `0` dim red if the RTC lost power.
- **Persistent EEPROM settings & Serial CLI** (`115200` baud) for alarm schedule, brightness cap, lamp level, voice volume, 12h/24h spoken format, and accelerated previews.

### Planned (v0.3)

- **Ambient / vibe lighting modes** (candle flicker, fireplace, color presets, breathing).
- **On-demand Web UI** for configuring alarms, syncing RTC time, selecting lighting modes, and adjusting speaker settings.

## Hardware Overview

| Block | Component | Pins (NodeMCU) | Notes |
| --- | --- | --- | --- |
| MCU | NodeMCU ESP8266 (ESP-12E) | — | Main controller; CH340 USB-UART |
| RTC | DS3231 (`HW-084`) + CR2032 | `D6` (`SCL`), `D7` (`SDA`), `3V3` | I2C timekeeping |
| LED Strip | 117 × WS2812B (5 V) | `D5` (`GPIO14`) via 330–470 Ω | Moved off `D4` in v0.2 to free hardware I2S |
| Power | 5 V 4 A PSU | Direct `+5V` & common `GND` | Firmware caps peak brightness at 70% (~3.1 A) |
| Strip Plug | GX16 aviation connector | — | Detachable strip power/data feed |
| Controls | KY-040 rotary encoder | `D1` (`CLK`), `D2` (`DT`), `D3` (`SW`), `3V3` | Straight 0-crossing order; must use `3V3`, never `5V` |
| Audio | MAX98357A I2S amp + 3 W speaker | `D4` (`LRC`), `D8` (`BCLK`), `RX` (`DIN`), `D0` (`SD`) | Hardware I2S; `5 V` `VIN` safe; `GAIN` left floating (`9 dB`) |

See [hardware/bom.md](hardware/bom.md) and [hardware/wiring.md](hardware/wiring.md) for the complete wiring diagram and power/boot-pin safety notes.

## Repository Layout

| Path | Contents |
| --- | --- |
| [firmware/SunriseAlarm](firmware/SunriseAlarm) | v0.2 Arduino sketch (`SunriseAlarm.ino`, `pins.h`, `encoder.h`, `voice.h`, `voice_data.h`) and docs |
| [tools](tools) | PowerShell SAPI5 TTS renderer & Python IMA ADPCM voice pack generator |
| [hardware/bom.md](hardware/bom.md) | Bill of materials split by v0.1 core and v0.2 expansion |
| [hardware/wiring.md](hardware/wiring.md) | Complete ESP8266 pinout, ASCII wiring diagram, and power safety rules |
| [hardware/enclosure](hardware/enclosure) | Ready-to-print `.stl` files, native SolidWorks `.SLDPRT` parts, and print guide |
| [docs/roadmap.md](docs/roadmap.md) | Milestone checklist across v0.1, v0.2, and v0.3 |
| [docs/troubleshooting.md](docs/troubleshooting.md) | CH340 clone driver fix, DS3231 `CR2032`/`LIR2032` battery checks, PSU notes |
| [docs/images](docs/images) | 3D STL renders and project visuals |

## Quick Start (v0.2 Firmware)

1. Wire all modules as shown in [hardware/wiring.md](hardware/wiring.md) (remember to power KY-040 from `3V3` and move WS2812B `DIN` to `D5`).
2. Open [firmware/SunriseAlarm/SunriseAlarm.ino](firmware/SunriseAlarm/SunriseAlarm.ino) in Arduino IDE (board: **NodeMCU 1.0 (ESP-12E Module)**) with `RTClib` and `Adafruit NeoPixel` installed, then upload.
3. Open Serial Monitor (`115200` baud, `\n` line ending) to set time and test voice/lamp/sunrise:

```text
S                         # Print current RTC time, alarm, mode, and voice settings
T 2026-12-11 20:00:00     # Set RTC date & time
A 07:00 30                # Alarm at 07:00, 30-min sunrise (holds until button press)
SAY                       # Speak current time in English over MAX98357A
L 25                      # Test manual lamp at 25% warmth/brightness (L OFF to turn off)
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

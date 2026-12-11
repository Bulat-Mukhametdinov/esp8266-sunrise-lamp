# Bill of Materials (BOM)

## v0.1 — Sunrise Alarm Core (Assembled & Tested)

| Component | Spec / Model | Qty | Status | Notes |
| --- | --- | --- | --- | --- |
| Microcontroller | NodeMCU v2 / v3 (ESP8266, ESP-12E, CH340) | 1 | Assembled & running | Main MCU; Wi-Fi off in v0.1–v0.2 |
| Real-Time Clock | DS3231 (`HW-084` module) + CR2032 cell | 1 | Assembled & running | Keeps time across power outages |
| Addressable LED Strip | WS2812B, 117 LEDs, 5 V | 1 | Assembled & running | Mounted along the bed |
| Power Supply | 5 V DC, 4 A regulated PSU | 1 | Assembled & running | Firmware caps peak brightness at 70% (~3.1 A) |
| Data Line Resistor | 330–470 Ω, 1/4 W | 1 | Recommended | Series protection on `DIN` |
| Strip Connector | GX16 aviation plug | 1 | Integrated in enclosure | Detachable power + data feed to LED strip |
| 3D-Printed Enclosure | Custom ABS parts (`hardware/enclosure/stl/`) | 8 pcs | Printing / updating | See [enclosure README](enclosure/README.md) |

## v0.2 — Controls & Voice Expansion (Firmware Ready, Assembly In Progress)

| Component | Spec / Model | Qty | Status | Notes |
| --- | --- | --- | --- | --- |
| Rotary Encoder | KY-040 (with push button) | 1 | Firmware & wiring ready | Power from `3V3`; controls lamp & voice trigger |
| I2S Amplifier | MAX98357A breakout | 1 | Firmware & wiring ready | Mono Class-D I2S DAC/amp (`RX`/`D8`/`D4` + optional `D0`) |
| Speaker | Compact 4 Ω / 8 Ω 3 W speaker | 1 | Firmware & wiring ready | Mounted inside `shell_cap.stl` |

> Note on `HW-084` battery: Many `HW-084` boards ship with a rechargeable `LIR2032` cell and a diode charging circuit designed for 5 V. When powered at `3.3 V`, an `LIR2032` will not charge properly. Use a fresh standard `CR2032` (and verify the holder contact).

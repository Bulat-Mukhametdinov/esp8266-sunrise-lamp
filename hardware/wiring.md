# Wiring & Pinout (Variant B)

All modules connect to the **NodeMCU ESP8266 (ESP-12E)** right-hand header in a **straight, low-crossing physical order**:
- **KY-040 (`CLK`–`DT`–`SW`–`+`–`GND`)** aligns straight top-to-bottom on `D1`–`D2`–`D3`–`3V3`–`GND` with **0 wire crossings** (with `D4` passing cleanly between `SW` and `+`).
- **WS2812B (`DIN`)** sits in the middle on `D5`, separating the encoder and RTC.
- **DS3231 (`SCL`–`SDA`)** sits on adjacent pins `D6`–`D7`, with power taken from the bottom `GND`/`3V3` pins (14–15) or directly across on the left row (`GND` pin 10 / `3V3` pin 11).
- **MAX98357A (`LRC`–`BCLK`–`DIN`)** maps straight top-to-bottom to ESP8266's fixed hardware I2S pins `D4`–`D8`–`RX`.

## Finalized v0.2 Pinout

```text
                        +---------------------------------------+
                        |           NodeMCU ESP8266             |
                        |                                       |
                        |  1: D0  +-----> MAX98357A SD   (opt.) |
                        |  2: D1  +-----> KY-040 CLK            |  <- Straight KY-040 order
                        |  3: D2  +-----> KY-040 DT             |     (0 crossings!)
                        |  4: D3  +-----> KY-040 SW             |
                        |  5: D4  +-----> MAX98357A LRC  (I2S)  |
   KY-040 (+)  <--------+  6: 3V3 |                             |
   KY-040 GND  <--------+  7: GND |                             |
                        |  8: D5  +---[ 330-470 Ohm ]---> WS2812B DIN
                        |  9: D6  +-----> DS3231 SCL            |  <- Adjacent I2C pins
                        | 10: D7  +-----> DS3231 SDA            |
                        | 11: D8  +-----> MAX98357A BCLK (I2S)  |  <- Adjacent I2S pins
                        | 12: RX  +-----> MAX98357A DIN  (I2S)  |
                        | 13: TX  |       (free for Serial)     |
   DS3231 GND  <--------+ 14: GND |   (or Left Row pin 10)      |
   DS3231 VCC  <--------+ 15: 3V3 |   (or Left Row pin 11)      |
                        +---------------------------------------+
                           ^
   5V 4A PSU (+) ----------+------------------------------------> WS2812B +5V (via GX16) & MAX98357A VIN
   5V 4A PSU (-) -----------------------------------------------> Common GND (NodeMCU, LEDs, RTC, KY-040, Amp)
```

| Pin # (Right Row) | NodeMCU Pin | GPIO | Module & Signal | Notes |
| --- | --- | --- | --- | --- |
| 1 | `D0` | `GPIO16` | MAX98357A `SD` (Optional) | `HIGH` = amp active (Left channel), `LOW` = silent 0.6 µA standby between announcements |
| 2 | `D1` | `GPIO5` | KY-040 `CLK` | Rotary encoder channel A (`INPUT_PULLUP`) |
| 3 | `D2` | `GPIO4` | KY-040 `DT` | Rotary encoder channel B (`INPUT_PULLUP`) |
| 4 | `D3` | `GPIO0` | KY-040 `SW` | Push button, active LOW (`INPUT_PULLUP`; do not hold down while powering on) |
| 5 | `D4` | `GPIO2` | MAX98357A `LRC` | Fixed hardware `I2SO_WS` (CMOS input; keeps onboard boot pull-up intact) |
| 6 | `3V3` | — | KY-040 `+` | **Must be `3V3`, never `5V`** |
| 7 | `GND` | — | KY-040 `GND` | Encoder ground |
| 8 | `D5` | `GPIO14` | WS2812B `DIN` | Via 330–470 Ω series resistor (moved off `D4` to free hardware I2S) |
| 9 | `D6` | `GPIO12` | DS3231 `SCL` | I2C clock (boot-safe) |
| 10 | `D7` | `GPIO13` | DS3231 `SDA` | I2C data (boot-safe) |
| 11 | `D8` | `GPIO15` | MAX98357A `BCLK` | Fixed hardware `I2SO_BCK` (CMOS input; keeps onboard boot pull-down intact) |
| 12 | `RX` | `GPIO3` | MAX98357A `DIN` | Fixed hardware `I2SO_DATA` (firmware restores UART0 RX after each speech clip) |
| 13 | `TX` | `GPIO1` | USB Serial TX | Remains free for Serial debug output |
| 14 | `GND` | — | DS3231 `GND` | Or use Left Row pin 10 (`GND`) directly across from `D7` |
| 15 | `3V3` | — | DS3231 `VCC` | Or use Left Row pin 11 (`3V3`) directly across from `D8` |

## Power, `MAX98357A` & Boot Safety Rules

1. **Power KY-040 from `3V3`, NEVER `5V`:** Most KY-040 breakouts have onboard 10 kΩ pull-up resistors to `+`. Feeding `+` from 5 V puts 5 V on `D1`/`D2`/`D3`, which can damage ESP8266 GPIOs. Always connect `KY-040 +` to `3V3`.
2. **Powering MAX98357A from `5V` is optimal and 3.3 V-safe:**
   - The MAX98357A operates from `2.5 V` to `5.5 V`; powering `VIN` from the **5 V PSU** gives full ~3 W output into a 4 Ω speaker without stressing the NodeMCU's onboard 3.3 V regulator.
   - Its I2S digital inputs (`DIN`, `BCLK`, `LRC`) are high-impedance CMOS inputs accepting 1.8 V / 3.3 V logic (`V_IH >= 1.3 V`) with **no pull-ups to `VIN`**, so connecting them directly to 3.3 V ESP8266 pins is 100% safe.
   - `SD` is also safe to drive from `D0` (`3.3 V` > `1.4 V` threshold enables Left channel; `0 V` enters 0.6 µA shutdown), or can be left unconnected.
3. **MAX98357A `GAIN` pin (do NOT connect to ESP8266):** `GAIN` is a hardware strapping pin on the amplifier breakout itself to set fixed analog gain:
   - **Unconnected (floating):** **`9 dB`** (default, recommended — fine volume `1..100%` is controlled in firmware)
   - Connected to **`GND`**: `12 dB`
   - Connected to **`GND` via `100 kΩ` resistor**: `15 dB`
   - Connected to **`VIN`**: `6 dB`
   - Connected to **`VIN` via `100 kΩ` resistor**: `3 dB`
4. **Power WS2812B from the external 5 V 4 A PSU:** Never draw LED strip power through the NodeMCU `VIN` trace or USB port. Feed `+5V` and `GND` directly from the PSU to the GX16 LED strip connector and `MAX98357A VIN`.
5. **Common ground is mandatory:** Tie PSU `-`, NodeMCU `GND`, DS3231 `GND`, KY-040 `GND`, MAX98357A `GND`, and WS2812B `GND` together.
6. **USB flashing note (`RX` and `D3` pins):** Because `MAX98357A DIN` is a high-impedance CMOS *input*, keeping it wired to `RX` normally does not block USB-UART uploads (if an upload ever stalls, unplug `MAX98357A DIN` from `RX` temporarily). Do not hold the KY-040 button (`D3/GPIO0`) pressed while powering on or resetting the board.
7. **Legacy v0.1 note:** In v0.1 (without MAX98357A), WS2812B `DIN` was on `D4` and DS3231 was on `D1`/`D2`. In v0.2 (Variant B), move WS2812B `DIN` to `D5`, move DS3231 to `D6`/`D7`, and wire KY-040 to `D1`/`D2`/`D3`.

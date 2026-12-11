# Wiring & Pinout

All modules are designed to connect directly to a **NodeMCU ESP8266 (ESP-12E)** without pin conflicts between I2C (RTC), NeoPixel data, the rotary encoder, and hardware I2S audio.

## Finalized v0.2 Pinout

```text
                        +---------------------------------------+
                        |           NodeMCU ESP8266             |
                        |                                       |
   DS3231 VCC <---------+ 3V3                               D1  +-----> DS3231 SCL (GPIO5)
   KY-040 (+) <---------+ 3V3                               D2  +-----> DS3231 SDA (GPIO4)
   Common GND <---------+ GND                                   |
                        |                                   D5  +---[ 330-470 Ohm ]---> WS2812B DIN (GPIO14)
                        |                                       |
                        |                                   D6  +-----> KY-040 CLK (GPIO12)
                        |                                   D7  +-----> KY-040 DT  (GPIO13)
                        |                                   D3  +-----> KY-040 SW  (GPIO0)
                        |                                       |
                        |                                   RX  +-----> MAX98357A DIN  (GPIO3 / I2SO_DATA)
                        |                                   D8  +-----> MAX98357A BCLK (GPIO15 / I2SO_BCK)
                        |                                   D4  +-----> MAX98357A LRC  (GPIO2 / I2SO_WS)
                        |                                   D0  +-----> MAX98357A SD   (GPIO16, optional)
                        +---------------------------------------+
                           ^
   5V 4A PSU (+) ----------+------------------------------------------> WS2812B +5V (via GX16) & MAX98357A VIN
   5V 4A PSU (-) -----------------------------------------------------> Common GND (NodeMCU, LEDs, RTC, KY-040, Amp)
```

| NodeMCU Pin | GPIO | Module & Signal | Notes |
| --- | --- | --- | --- |
| `D1` | `GPIO5` | DS3231 `SCL` | I2C clock (boot-safe) |
| `D2` | `GPIO4` | DS3231 `SDA` | I2C data (boot-safe) |
| `D5` | `GPIO14` | WS2812B `DIN` | Via 330–470 Ω series resistor (moved off `D4` to free hardware I2S) |
| `D6` | `GPIO12` | KY-040 `CLK` | Rotary encoder channel A (`INPUT_PULLUP`) |
| `D7` | `GPIO13` | KY-040 `DT` | Rotary encoder channel B (`INPUT_PULLUP`) |
| `D3` | `GPIO0` | KY-040 `SW` | Push button, active LOW (`INPUT_PULLUP`; do not hold down while powering on) |
| `RX` | `GPIO3` | MAX98357A `DIN` | ESP8266 hardware `I2SO_DATA` (firmware restores UART0 RX after each speech clip) |
| `D8` | `GPIO15` | MAX98357A `BCLK` | ESP8266 hardware `I2SO_BCK` (CMOS input; keeps NodeMCU's onboard boot pulldown intact) |
| `D4` | `GPIO2` | MAX98357A `LRC` | ESP8266 hardware `I2SO_WS` (CMOS input; keeps onboard pullup intact) |
| `D0` | `GPIO16` | MAX98357A `SD` | Optional: `HIGH` = amp active (Left channel), `LOW` = silent 0.6 µA standby between announcements |
| `TX` | `GPIO1` | USB Serial TX | Remains free for Serial debug output |

## Power & Boot Safety Rules

1. **Power KY-040 from `3V3`, NEVER `5V`:** Most KY-040 breakouts have onboard 10 kΩ pull-up resistors to the `+` pin. Feeding `+` from 5 V puts 5 V on `D6`/`D7`/`D3`, which can damage ESP8266 GPIOs. Always connect `KY-040 +` to NodeMCU `3V3`.
2. **Power WS2812B & MAX98357A from the external 5 V 4 A PSU:** Never draw LED strip power through the NodeMCU `VIN` trace or USB port. Feed `+5V` and `GND` directly from the PSU to the GX16 LED strip connector and `MAX98357A VIN`.
3. **Common ground is mandatory:** Tie PSU `-`, NodeMCU `GND`, DS3231 `GND`, KY-040 `GND`, MAX98357A `GND`, and WS2812B `GND` together.
4. **MAX98357A `GAIN` and `SD`:** Leave `GAIN` unconnected for the default `9 dB` gain (software volume in firmware scales `1..100%`). Wiring `SD` to `D0` eliminates idle speaker hiss at night; if you prefer to leave `SD` floating on the breakout, the firmware still works.
5. **USB flashing note (`RX` pin):** Because `MAX98357A DIN` is a high-impedance CMOS *input*, keeping it wired to `RX` normally does not interfere with USB-UART uploads. If an upload ever stalls, temporarily unplug `MAX98357A DIN` from `RX`. Also do not hold the KY-040 button (`D3/GPIO0`) while resetting/powering on, or the ESP8266 will enter bootloader flash mode.
6. **Legacy v0.1 note:** In v0.1 (without MAX98357A), WS2812B `DIN` was wired to `D4`. In v0.2, move that single data wire from `D4` to `D5`.

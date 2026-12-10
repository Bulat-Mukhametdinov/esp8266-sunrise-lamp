# Wiring & Pinout

## Current v0.1 Pinout (Tested & Running)

```text
                  +-------------------------------+
                  |        NodeMCU ESP8266        |
                  |                               |
  DS3231 VCC <----+ 3V3                       D1  +----> DS3231 SCL (GPIO5)
  DS3231 GND <----+ GND                       D2  +----> DS3231 SDA (GPIO4)
                  |                               |
  5V PSU (-) <----+ GND                       D4  +---[ 330-470 Ohm ]---> WS2812B DIN (GPIO2)
                  +-------------------------------+
                     ^
  5V PSU (+) --------+--------------------------------------------------> WS2812B +5V
  5V PSU (-) -----------------------------------------------------------> WS2812B GND
```

| NodeMCU Pin | GPIO | Connected To | Notes |
| --- | --- | --- | --- |
| `D1` | `GPIO5` | DS3231 `SCL` | I2C clock |
| `D2` | `GPIO4` | DS3231 `SDA` | I2C data |
| `D4` | `GPIO2` | WS2812B `DIN` | Via 330–470 Ω series resistor (117 LEDs) |
| `3V3` | — | DS3231 `VCC` | 3.3 V logic-compatible supply |
| `GND` | — | DS3231 `GND`, PSU `-`, LED `GND` | Common ground is mandatory |

> **Power rule:** Do not power the 117-LED strip through the NodeMCU `VIN` trace or USB port. Feed `+5V` and `GND` directly from the 5 V 4 A PSU to the strip (and through the GX16 connector), sharing only `GND` and `DIN` with the NodeMCU.

---

## Planned v0.2 Expansion (KY-040 + MAX98357A)

When adding the **MAX98357A I2S amplifier** and **KY-040 rotary encoder**, note an important ESP8266 hardware constraint:

> [!IMPORTANT]
> **ESP8266 Hardware I2S Pin Conflict on `D4` (`GPIO2`):**
> On ESP8266, hardware I2S outputs audio on fixed pins:
> - `RX` (`GPIO3`) → `MAX98357A DIN` (I2S Data)
> - `D8` (`GPIO15`) → `MAX98357A BCLK` (Bit Clock)
> - `D4` (`GPIO2`) → `MAX98357A LRC` (Word Select / LRCLK)
>
> Because `D4` (`GPIO2`) is required by hardware I2S `LRCLK`, the WS2812B data line **must be moved off `D4`** (for example to `D5 / GPIO14` or `D6 / GPIO12`) in firmware v0.2 when MAX98357A is wired up.

### Candidate v0.2 Pin Allocation

| Pin | GPIO | Planned Function | Notes |
| --- | --- | --- | --- |
| `D1` | `GPIO5` | DS3231 `SCL` | Shared I2C |
| `D2` | `GPIO4` | DS3231 `SDA` | Shared I2C |
| `RX` | `GPIO3` | MAX98357A `DIN` | Hardware I2S Data (avoid Serial RX while playing audio) |
| `D8` | `GPIO15` | MAX98357A `BCLK` | Hardware I2S BCLK (keep boot pull-down intact) |
| `D4` | `GPIO2` | MAX98357A `LRC` | Hardware I2S LRCLK (has onboard LED / pull-up; safe for output) |
| `D5` | `GPIO14` | WS2812B `DIN` | Reassigned from `D4` in v0.2 |
| `D6` | `GPIO12` | KY-040 `CLK` | Rotary encoder A |
| `D7` | `GPIO13` | KY-040 `DT` | Rotary encoder B |
| `D3` / `D0` | `GPIO0` / `GPIO16` | KY-040 `SW` | Push button (check boot strapping if using `D3`) |

> Note: `KY-040` and `MAX98357A` wiring is not finalized in code yet and will be validated during the v0.2 bring-up.

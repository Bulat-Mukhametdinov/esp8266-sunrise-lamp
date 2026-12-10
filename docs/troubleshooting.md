# Troubleshooting & Hardware Notes

## 1. Windows CH340 Clone Serial Driver Failure

**Symptom:** The NodeMCU appears in Device Manager (`COMx`), and the port may even open briefly, but uploading or configuring `115200` baud fails with:
- *"A device attached to the system is not functioning"* or
- *"The specified options are not supported by this serial device"*.

**Cause:** Many NodeMCU clones use third-party CH340 USB-UART chips that reject newer WCH drivers (e.g. `3.9.2024.x` installed automatically by Windows Update).

**Fix:**
1. Download and install an older official driver: **CH341SER v3.5.2019.1** (or `3.4.2014.08`).
2. Reconnect the USB cable and verify the driver version in Device Manager → Ports (`COM & LPT`).

---

## 2. DS3231 (`HW-084`) Stops Advancing Without USB Power

**Symptom:** The RTC keeps the last stored timestamp in memory, or falls behind by days whenever the lamp is unplugged, even though `lostPower()` may still read `0`.

**Causes & Fixes:**
1. **`LIR2032` vs `CR2032`:** Many `HW-084` modules ship with a rechargeable `LIR2032` coin cell. Its charging circuit expects 5 V and will not keep an `LIR2032` charged when the module is powered from `3.3 V`. A reading of `~3.0 V` on an `LIR2032` means it is nearly depleted and can sag under load. Replace with a fresh **CR2032** (non-rechargeable).
2. **Holder contact:** Measure voltage between the **positive face of the battery** and **`GND` on the `HW-084` board** (with USB unplugged). If it reads much lower than on the cell itself, gently bend the battery holder spring tab for firmer contact.
3. **Syncing after battery swap:** After replacing the cell, connect via Serial (`115200` baud) and set the current time using `T YYYY-MM-DD HH:MM:SS`.

**Indicator:** If the firmware detects an invalid RTC or power loss (`clockBad`), pixel `0` of the LED strip blinks dim red every 3 seconds and the morning alarm is safely disabled until time is re-set.

---

## 3. LED Strip Power & Brownouts

- **Do not run 117 × WS2812B off USB or NodeMCU `VIN`.** Full white on 117 LEDs draws close to ~4–6 A depending on color/efficiency.
- The firmware defaults to `DEF_MAX_PERCENT = 70` (~3.1 A peak warm white) to protect a **5 V 4 A** power supply.
- Always connect `GND` of the 5 V PSU, `GND` of the LED strip, and `GND` of the NodeMCU together; otherwise the strip may flicker or show random colors.

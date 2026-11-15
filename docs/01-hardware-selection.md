# 01 — Hardware selection

The model is free to revise these; this is a sensible, beginner-friendly, well-documented
default chosen to maximize *learning* and *documentation availability*.

## Microcontroller: Raspberry Pi Pico (RP2040)

| Why                         | Detail                                                                 |
|-----------------------------|-----------------------------------------------------------------------|
| First-class C SDK           | Official **Pico SDK** is C, CMake-based, extremely well documented.    |
| Cheap & ubiquitous          | ~$4; easy to buy two (one is the debug probe).                         |
| Great for RF replay         | **PIO** blocks can generate/measure precise pulse timing in hardware — ideal for OOK capture/replay without CPU jitter. A superb thing to learn. |
| Easy flashing fallback      | USB **BOOTSEL** mass-storage drag-and-drop if the debug probe isn't set up yet. |
| On-chip flash               | 2 MB QSPI flash for storing captures.                                  |

Alternatives considered: ESP32 (adds Wi-Fi/BLE but messier C story for a beginner),
STM32 "blue pill" (great but steeper toolchain). RP2040 wins for a first firmware project.

## Radio: CC1101 sub-GHz transceiver module

| Why                         | Detail                                                                 |
|-----------------------------|-----------------------------------------------------------------------|
| The teaching standard       | Huge amount of hobbyist documentation and example drivers.            |
| SPI interface               | Teaches a real, non-trivial SPI peripheral from a datasheet.          |
| Flexible ISM bands          | 300–348 / 387–464 / 779–928 MHz — covers 433/868/915 MHz ISM.         |
| OOK + 2-FSK                 | OOK (on-off keying) is exactly what cheap fixed-code remotes use.     |
| GDO pins                    | Configurable digital outputs (sync detect, clock/data) → easy capture.|

Put the datasheet in `hardware/datasheets/` (not committed — see `.gitignore`).

## Display: SSD1306 128×64 OLED (I²C)

Cheap, tiny, 2-wire, trivial libraries, great for learning framebuffers and I²C.

## Inputs / misc

- 2–3 tactile push buttons (capture, transmit, menu).
- 1 status LED (plus the Pico's onboard LED).
- Antenna: a correctly-cut whip/helical for the chosen band (⁓17 cm quarter-wave for 433 MHz).
- Power (later): LiPo + a charge/boost board, or just USB power for bench work.

## Debug / programming: second Pico as `debugprobe`

- Flash one Pico with the official **`debugprobe`** firmware → it becomes an SWD + UART probe.
- Wire its SWD pins to the target Pico's `SWCLK`/`SWDIO`/`GND`.
- Forward it from Windows into WSL2 with **`usbipd-win`** (see `scripts/windows-usb-setup.ps1`).
- Then **OpenOCD + GDB** give you breakpoints and single-stepping on real hardware.

## Wiring

```
RP2040 (target)        CC1101            Notes
---------------        ------            -----
3V3 OUT (pin 36) -->   VCC               CC1101 is 3.3 V - do NOT use 5 V
GND              -->   GND
GPIO18 (SPI0 SCK)-->   SCLK
GPIO19 (SPI0 TX) -->   MOSI (SI)
GPIO16 (SPI0 RX) <--   MISO (SO)
GPIO17           -->   CSn               driven by hand, not by the SPI peripheral
GPIO20           -->   GDO0              transmit data: carrier is on while high
GPIO21           <--   GDO2              receive data: high while a carrier is heard

RP2040                 SSD1306 OLED
GPIO4 (I2C0 SDA) <->   SDA
GPIO5 (I2C0 SCL) -->   SCL

Buttons to GND, internal pull-ups, debounced in firmware:
GPIO14 = CAPTURE, GPIO15 = SEND, GPIO13 = MENU
```

The full table with physical pin numbers and the reasoning is in
[`hardware/pinout.md`](../hardware/pinout.md), mirrored in `firmware/include/board.h`.

## Decisions made while writing the firmware

| Decision | Why |
|----------|-----|
| **Three buttons**, not two | One job each (capture, send, menu) keeps the state machine and the on-screen hints simple. |
| **GDO0 for transmit, GDO2 for receive** | The chip requires TX data on GDO0. Giving RX its own pin means each wire has exactly one driver, so no firmware bug can make two outputs fight. |
| **Capture with a GPIO interrupt, replay with PIO** | Replay timing must be exact, which is what PIO is for. Capture only needs a timestamp per edge, and an interrupt plus ring buffer is the more broadly useful pattern to learn first. |
| **SPI at 1 MHz** | Far below the chip's limit; tolerant of long breadboard wires. Nothing here needs speed. |
| **One frequency, chosen at build time** | A CC1101 module is tuned for one band anyway. Fewer settings, fewer ways to transmit somewhere you should not. |
| **Fixed 0 dBm transmit power** | Plenty for a room, well inside license-free limits, and nothing to get wrong. |

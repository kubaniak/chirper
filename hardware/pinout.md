# Pinout (prototype)

The single source of truth for wiring. `firmware/include/board.h` must match this table; if
you move a wire, change both.

| Function            | Pico GPIO | Pico pin | Direction      | Connects to            |
|---------------------|-----------|----------|----------------|------------------------|
| I2C0 SDA            | 4         | 6        | both           | OLED SDA               |
| I2C0 SCL            | 5         | 7        | Pico → OLED    | OLED SCL               |
| Button MENU         | 13        | 17       | input, pull-up | Button to GND          |
| Button CAPTURE      | 14        | 19       | input, pull-up | Button to GND          |
| Button SEND         | 15        | 20       | input, pull-up | Button to GND          |
| SPI0 RX (MISO)      | 16        | 21       | radio → Pico   | CC1101 SO (also "GDO1")|
| SPI0 CSn            | 17        | 22       | Pico → radio   | CC1101 CSn             |
| SPI0 SCK            | 18        | 24       | Pico → radio   | CC1101 SCLK            |
| SPI0 TX (MOSI)      | 19        | 25       | Pico → radio   | CC1101 SI              |
| Radio TX data       | 20        | 26       | Pico → radio   | CC1101 GDO0            |
| Radio RX data       | 21        | 27       | radio → Pico   | CC1101 GDO2 (read by PIO1, or an edge interrupt) |
| Status LED          | 25        | onboard  | output         | –                      |
| 3V3 OUT             | –         | 36       | power          | CC1101 VCC, OLED VCC   |
| GND                 | –         | 23, 38   | power          | CC1101 GND, OLED GND, buttons |

Any GND pin on the Pico will do (3, 8, 13, 18, 23, 28, 33, 38); they are all connected.

## Why these pins

- **SPI0 on GP16–19 and I2C0 on GP4–5** are the SDK's default pins for those peripherals, so
  examples you find online will match.
- **GDO0 carries transmit data, GDO2 receive data.** The CC1101 only accepts transmit data on
  GDO0, so that choice is forced. Using GDO2 for receive means each wire only ever has one
  driver. (Both directions *can* share GDO0, which saves a pin, but then the Pico and the
  radio take turns driving one wire, and a firmware bug could have both driving at once.)
- **Buttons to GND with internal pull-ups** need no external resistors.

## Electrical notes

- **The CC1101 is a 3.3 V device.** Power it from pin 36 (3V3 OUT). Never from VBUS (pin 40)
  or VSYS (pin 39): those are 5 V.
- 3V3 OUT can supply roughly 300 mA. The radio draws under 20 mA and the OLED about 20 mA,
  so there is ample margin.
- After reset, and until the firmware has configured it, the CC1101 drives a clock signal out
  of GDO0. The firmware therefore keeps GP20 as an input until the radio is configured
  (`app_init` in `app.c`).
- The OLED module and the CC1101 module both carry their own decoupling capacitors, and the
  OLED its own I²C pull-ups. On a custom PCB you must add these yourself; see
  [schematic/README.md](schematic/README.md).
- Keep the SPI wires short (under 10 cm) and the antenna away from the Pico and the display.

## Debug probe (second Pico running `debugprobe`)

| Probe Pico     | Target Pico             |
|----------------|-------------------------|
| GP2            | SWCLK (debug header)    |
| GP3            | SWDIO (debug header)    |
| GND            | GND (debug header)      |
| GP4 (UART TX)  | GP1 (optional, unused by this firmware) |
| GP5 (UART RX)  | GP0 (optional, unused by this firmware) |

Chirper prints over USB, not UART, so the two UART wires are not needed.

On a Pico H the debug header is a 3-pin JST-SH socket, so these three wires need a JST-SH to
Dupont cable.

**With the official Raspberry Pi Debug Probe** there is nothing to wire: plug its JST-SH cable
from the port marked `D` into the Pico H's debug socket. The other port (`U`) is UART and
stays empty. `scripts/flash.sh` and the usbipd steps work unchanged.

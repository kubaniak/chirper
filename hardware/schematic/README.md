# Schematic

There is no KiCad project here yet. Drawing it is milestone 11, and worth doing yourself:
schematic capture is a skill, and this circuit is a gentle first one. This page is everything
you need to draw it: the block diagram, the complete netlist, and the parts a breadboard lets
you get away without but a PCB does not.

Install KiCad on Windows (not in WSL) and save the project in this directory.

## Block diagram

```
                       USB (5 V, data)
                            |
                 +----------+-----------+
                 |  Raspberry Pi Pico   |
                 |       (RP2040)       |
   +--------+    |                      |    +----------------------+
   | SSD1306|<===| I2C0   GP4, GP5      |    |  CC1101 module       |      antenna
   |  OLED  |    |                      |    |  (26 MHz crystal,    |     (17.3 cm wire
   +--------+    | SPI0   GP16-GP19 ====|===>|   balun and matching |===>  for 433 MHz)
                 | GP20 ----------------|--->| GDO0   on the module)|
   [CAPTURE]---->| GP14           GP21 <|----| GDO2                 |
   [SEND]------->| GP15                 |    +----------------------+
   [MENU]------->| GP13                 |
                 |          3V3 OUT ----+----> VCC of OLED and CC1101
                 +----------------------+
```

## Netlist

Every electrical connection in the prototype. A *net* is a set of pins that are all wired
together; in KiCad you will give each of these a label.

| Net        | Pico pin (GPIO)   | Connects to                                   |
|------------|-------------------|-----------------------------------------------|
| `+3V3`     | 36 (3V3 OUT)      | CC1101 VCC, OLED VCC                          |
| `GND`      | 23, 38 (any GND)  | CC1101 GND, OLED GND, one side of each button |
| `SPI_SCK`  | 24 (GP18)         | CC1101 SCLK                                   |
| `SPI_MOSI` | 25 (GP19)         | CC1101 SI                                     |
| `SPI_MISO` | 21 (GP16)         | CC1101 SO                                     |
| `RADIO_CS` | 22 (GP17)         | CC1101 CSn                                    |
| `RADIO_TX` | 26 (GP20)         | CC1101 GDO0                                   |
| `RADIO_RX` | 27 (GP21)         | CC1101 GDO2                                   |
| `I2C_SDA`  | 6 (GP4)           | OLED SDA                                      |
| `I2C_SCL`  | 7 (GP5)           | OLED SCL                                      |
| `BTN_MENU` | 17 (GP13)         | MENU button, other side to GND                |
| `BTN_CAP`  | 19 (GP14)         | CAPTURE button, other side to GND             |
| `BTN_SEND` | 20 (GP15)         | SEND button, other side to GND                |

## What a PCB needs that the breadboard hides

On the breadboard, the Pico board and the two modules each bring their own support parts. If
you keep using them as modules on your PCB (recommended for a first board: it becomes a
"carrier board" with three sockets and three buttons), most of this is still taken care of.
The list matters more the further you go towards bare chips.

| Part | Value | Where | Why |
|------|-------|-------|-----|
| Decoupling capacitor | 100 nF ceramic | Across VCC/GND, right at the CC1101 module's pins | Chips draw current in sharp spikes. A small capacitor next to the pins supplies those spikes locally so they do not disturb the supply rail (and, here, the radio). |
| Bulk capacitor | 10 µF | On `+3V3` near the radio | The radio jumps from about 2 mA to over 15 mA when it starts receiving or transmitting. This evens out the dip. |
| I²C pull-ups | 4.7 kΩ to `+3V3` | `I2C_SDA`, `I2C_SCL` | Only if your OLED module has none (most do). I²C devices can only pull the lines low; resistors pull them high. |
| Pull-down | 10 kΩ to `GND` | `RADIO_TX` | If the Pico resets in the middle of a transmission, its pins float until the firmware restarts and resets the radio. This holds GDO0 low, and so the carrier off, for that moment. |
| Button capacitors | 100 nF across each button | optional | Hardware debouncing. Not needed: the firmware debounces. |
| Test points | – | `SPI_*`, `RADIO_TX`, `RADIO_RX`, `GND` | Somewhere to clip a logic analyzer. You will want them. |

## Layout rules of thumb (for the RF part)

- **Keep copper away from the antenna.** No ground plane, traces or components under or
  beside the module's antenna connection and the antenna itself.
- **Put the radio at a board edge**, as far as practical from the Pico's switching regulator
  and the display.
- **Solid ground plane** under everything else; connect the module's ground pins straight
  into it.
- If you ever lay out the CC1101 chip itself rather than a module, copy TI's reference design
  exactly (the balun and matching network between the chip and the antenna are tuned to the
  board), and that is a project of its own.

## Antenna

A quarter-wavelength wire: length = 75 / frequency in MHz, in metres, shortened about 5 % for
a real wire.

| Band      | Quarter wave | Cut to     |
|-----------|--------------|------------|
| 315 MHz   | 23.8 cm      | about 22.6 cm |
| 433.92 MHz| 17.3 cm      | about 16.4 cm |
| 868 MHz   | 8.6 cm       | about 8.2 cm  |

Most modules ship with a small coiled (helical) antenna. It works across a room; a straight
wire of the right length works noticeably better.

## Power, later (Phase 4)

The Pico accepts 1.8–5.5 V on VSYS (pin 39) and makes 3.3 V itself, so a single LiPo cell
(3.0–4.2 V) can feed VSYS directly through a charger/protection board. Things to design in:

- a LiPo charger with protection (never charge or discharge a bare cell unprotected);
- a diode or power-path circuit so USB and battery can both be connected;
- a resistor divider from the battery to an ADC pin (GP26–28) for a battery gauge;
- a power switch.

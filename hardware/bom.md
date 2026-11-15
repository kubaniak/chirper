# Bill of materials — breadboard prototype

| Qty | Part                                             | Notes                                      |
|-----|--------------------------------------------------|--------------------------------------------|
| 1–2 | Raspberry Pi Pico (with headers: "Pico H")       | One target. A second one is the debug probe, or a spare if you buy the official probe |
| 1   | CC1101 module, 433 MHz version, with antenna     | 3.3 V only. 868/915 MHz versions use a different matching network — buy for your region/band |
| 1   | SSD1306 128x64 OLED, I2C, 0.96"                  | Address usually 0x3C                       |
| 3   | Tactile push buttons (6 mm)                      | CAPTURE, SEND, MENU                        |
| 1   | Breadboard + jumper wires                        |                                            |
| 2   | Micro-USB data cables                            |                                            |
| 1   | Cheap fixed-code 433 MHz remote + receiver/socket set | Your own test target                  |
| opt | Raspberry Pi Debug Probe                         | Instead of a second Pico as probe. Its cable plugs straight into the Pico H's debug socket |
| opt | 8-channel USB logic analyzer (24 MHz)            | Hugely useful for SPI and pulse debugging  |
| opt | RTL-SDR dongle                                   | Lets you see what you transmit and receive |

Notes:

- The CC1101 module's antenna connector is SMA female. A separately bought antenna must be
  **SMA male** (pin in the centre), not RP-SMA.
- Keep jumper wires short: 10 cm, not 20 cm.
- The Pico H has a small 3-pin JST-SH debug socket instead of bare pads. A second Pico used
  as a probe needs a JST-SH to Dupont cable to reach it; the official Debug Probe includes one.

The enclosure needs a few more parts (M2 screws, perfboard); see
[`enclosure/README.md`](enclosure/README.md).

# 07 — Bring-up guide: from bare Pico to a working Chirper

"Bring-up" is the process of getting new hardware working one piece at a time. The golden
rule: **add one thing, prove it works, then add the next.** If you wire everything at once and
it fails, you have six suspects. If you add the display to a system you already trust, you
have one.

The firmware is built for this. It runs with any subset of the parts attached, and tells you
over USB serial which ones it found.

> **Status of the firmware:** it compiles cleanly against the Pico SDK and its logic passes
> the host tests, but it was written without access to hardware and **has not yet run on a
> real Pico and CC1101**. Expect to find something that needs adjusting. The troubleshooting
> table at the end lists the likeliest places. Finding and fixing those *is* the learning.

## Step 0 — Tools, tests, and a first build (no hardware)

```bash
./scripts/install-deps.sh      # once; asks for sudo. Then open a NEW terminal.
./scripts/check-deps.sh        # everything should say [ok]

./scripts/test.sh              # host unit tests: "0 failed"
./scripts/test.sh --preview    # the device's screens, drawn in your terminal

cmake -S firmware -B firmware/build -G Ninja
cmake --build firmware/build   # produces firmware/build/chirper.uf2
```

`--preview` runs the real UI code on your PC. Try changing a string in
[ui.c](../firmware/src/ui.c) and running it again.

Build options, if you need them:

| Option | Default | Meaning |
|--------|---------|---------|
| `-DCHIRPER_REGION=EU\|US` | `EU` | Which transmit allow-list to compile in |
| `-DCHIRPER_FREQ_HZ=...` | `433920000` | Carrier frequency. Must suit your CC1101 module |
| `-DPICO_BOARD=pico\|pico_w\|...` | `pico` | Which board. On a Pico W the status LED is unused |
| `-DCMAKE_BUILD_TYPE=Debug` | Release | Unoptimized, for stepping in the debugger |

## Step 1 — A bare Pico: flash it and talk to it

**Wire:** nothing. Just the Pico and a USB cable.

**Flash:** hold the **BOOTSEL** button while plugging the Pico in. It appears in Windows as a
drive called `RPI-RP2`. Copy `chirper.uf2` onto it; from WSL, for example:

```bash
cp firmware/build/chirper.uf2 /mnt/c/Users/<your-windows-name>/Desktop/
```

then drag it onto the drive in Explorer. The Pico reboots into the firmware by itself.

**Expect:** the onboard LED gives a brief blink every 2 seconds. That heartbeat means the main
loop is running.

**Talk to it:** the Pico is now a USB serial port.

- *Easiest:* on Windows, find the new COM port in Device Manager and open it with the VS Code
  Serial Monitor extension or PuTTY (any baud rate).
- *From WSL:* forward the Pico with `usbipd` exactly as you do the debug probe
  ([windows-usb-setup.ps1](../scripts/windows-usb-setup.ps1)), then `minicom -D /dev/ttyACM0`
  (quit with Ctrl-A, X).

Press `i`:

```
Chirper status
  region    EU, 433.92 MHz
  radio     NOT WORKING (version register read 0xff; ...
  display   not found (check wiring / I2C address)
  storage   ok
  state     idle
  slot      1 of 8
  capture   none (slot is empty)
```

"Not working" and "not found" are correct: nothing is connected yet. You have proved the
toolchain, the flashing process, USB serial and the main loop. Milestones 0 and 1 done.

## Step 2 — Buttons

**Wire** (unplug USB first, every time you change wiring):

| Button  | Between            |
|---------|--------------------|
| CAPTURE | GP14 (pin 19) and GND |
| SEND    | GP15 (pin 20) and GND |
| MENU    | GP13 (pin 17) and GND |

No resistors: the firmware turns on the Pico's internal pull-ups. Tactile buttons have four
legs joined in two pairs. If a button seems permanently pressed, rotate it 90°.

**Expect:** tap MENU, then press `i`: the slot number has advanced. Press SEND: the serial
port prints `[chirper] No radio: see wiring`.

**Read:** [debounce.c](../firmware/drivers/debounce.c) and its test. Then try setting
`BUTTON_DEBOUNCE_MS` to 0 in `config.h` and see whether one tap ever counts as two.

## Step 3 — The display

**Wire:**

| OLED pin | Pico               |
|----------|--------------------|
| VCC      | 3V3 OUT (pin 36)   |
| GND      | GND (pin 38)       |
| SDA      | GP4 (pin 6)        |
| SCL      | GP5 (pin 7)        |

**Expect:** the idle screen: `CHIRPER`, the frequency, `Slot 1 of 8`, `(empty)`, and a
`No radio` message for a moment. `i` now says `display found`. MENU cycles the slot number.

## Step 4 — The radio

This is the one that takes patience. Eight wires, and the module's pins are usually on a 2 mm
or 2×4 header that does not fit a breadboard directly: use jumper wires.

**Check before powering:** the CC1101 is a **3.3 V** part. Connect VCC to pin 36 (3V3 OUT),
never to VBUS or VSYS (5 V), which destroys it.

| CC1101 pin  | Pico               | Purpose                        |
|-------------|--------------------|--------------------------------|
| VCC         | 3V3 OUT (pin 36)   | Power                          |
| GND         | GND (pin 23)       | Ground                         |
| SCK         | GP18 (pin 24)      | SPI clock                      |
| MOSI / SI   | GP19 (pin 25)      | SPI data, Pico to radio        |
| MISO / SO   | GP16 (pin 21)      | SPI data, radio to Pico        |
| CSN         | GP17 (pin 22)      | SPI chip select                |
| GDO0        | GP20 (pin 26)      | Transmit data, Pico to radio   |
| GDO2        | GP21 (pin 27)      | Receive data, radio to Pico    |

Pin order on the module varies between sellers. **Go by the labels printed on your module**,
or the seller's diagram, not by a picture from the internet.

**Expect:** `i` reports `radio     CC1101 found, version 0x14` (0x04 on some older chips).
That one line proves power, ground, all four SPI wires, and that all 30 configuration
registers read back as written.

If you have a logic analyzer, this is the moment to use it: clip onto SCK, MOSI, MISO and CSN,
reset the Pico, and find the transaction that reads `VERSION` (the header byte `0xF1`, then
the answer `0x14`). Seeing your own driver's bytes on the wire is worth an hour of reading.

## Step 5 — Listening

Press CAPTURE. The screen changes to `LISTENING` with a signal-strength bar, and the LED stays
on while the receiver is.

**Expect:**

- With nothing transmitting: about **−90 to −100 dBm**, the bar nearly empty.
- Hold your remote's button a hand's width from the antenna: the bar jumps past the tick mark.

If the bar reacts, the receive chain works: antenna, tuning, RSSI, SPI. If it does not, see
the troubleshooting table.

## Step 6 — Capturing

In `LISTENING`, hold the remote close, press its button and **keep it held for about a
second**. The screen shows `RECORDING`, then `CAPTURED` with a pulse count.

A typical remote gives 200–512 pulses and 300–600 ms. Now look at what you caught. Close any
serial terminal first (only one program can hold the port), then:

```bash
./tools/analyze_capture.py --port /dev/ttyACM0 --save my-remote.txt
```

(On the Windows side, press `d` in the serial monitor instead, copy the output into a file,
and run the tool on the file.) You want the verdict to say several frames carry the same
code. Compare against `tools/examples/fixed-code-remote.txt` to see what good looks like.

## Step 7 — Replaying, and saving

With the receiver socket plugged in and the capture on screen, press **SEND**. The socket
should switch. Then press **CAPTURE** to save it to the slot, unplug the Pico, plug it back
in: the capture is still there, and SEND still works.

Before your first transmit, read [03-legal-and-ethics.md](03-legal-and-ethics.md). If you hit
`Duty limit: wait Ns`, that is the firmware's transmit budget doing its job, not a bug.

If the socket ignores the replay, capture again from closer, and check with the analyzer that
the frames agree with each other. An RTL-SDR dongle, if you have one, shows whether anything
is transmitted at all.

## Step 8 — The debugger

Wire the second Pico as a debug probe ([hardware/pinout.md](../hardware/pinout.md)), attach it
with `usbipd`, and press F5 in VS Code. Good first breakpoints:

- `on_button` in `app.c`: press a button and step through the state machine.
- `capture_finish` in `capture.c`: inspect `app.capture` after a recording.

Do **not** put a breakpoint in `edge_isr` while a signal is arriving. Stopping inside an
interrupt that fires thousands of times a second teaches you only that it fires a lot.

## Troubleshooting

| Symptom | Likely cause | What to do |
|---------|--------------|------------|
| No `RPI-RP2` drive | Charge-only USB cable | Use a data cable. Hold BOOTSEL *before* plugging in |
| No LED heartbeat | Pico W (LED is wired differently) | Expected on a W. Use serial `i` instead |
| No serial port | Cable, or WSL has not been given the device | Try the Windows COM port first |
| Radio: version `0xff` or `0x00` | No answer at all | Power, ground, CSN, MISO. Is VCC really 3.3 V? |
| Radio: other version, still "not working" | Registers do not read back | Loose MOSI or SCK. Shorten wires; lower `RADIO_SPI_HZ` |
| Display blank, `display not found` | Wiring, or address `0x3D` | Swap SDA/SCL; try `OLED_I2C_ADDR 0x3D` in `board.h` |
| Display upside down | Module mounted the other way | Swap `0xA1`/`0xC8` for `0xA0`/`0xC0` in `ssd1306.c` |
| Display found but garbled | SH1106 controller, not SSD1306 | Common on 1.3" modules; needs a different driver |
| RSSI bar never moves | Antenna, or wrong-band module | Check the module is the 433 MHz type and has its antenna |
| RSSI stuck high, records junk at once | Interference, or threshold too low | Move away from PC and monitor; raise the threshold |
| Bar jumps but never records | Remote too far, or data pin | Hold it closer; check the GDO2 wire |
| `Too short, try again` | Released the button too soon | Hold the remote's button for a full second |
| Captures, but replay does nothing | Rolling-code remote | Analyzer shows frames that never agree. Out of scope, by design |
| Captures, replay does nothing, frames agree | Transmit path | Check the GDO0 wire. Look with an SDR. Try closer to the receiver |
| Replay works only sometimes | Noise recorded in the gaps | See limitation 1 in [06](06-how-it-works.md) |
| `storage DISABLED` | Firmware grew into the slot area | It would need to exceed 1.9 MB; something is very wrong with the build |

### If the radio's numbers need tuning

The register values in `cc1101.c` are TI's published recommendations for OOK, but RF always
needs a little adjustment on real hardware. The knobs, in the order to try them:

1. `CAPTURE_RSSI_THRESHOLD_DBM` in `config.h`: when recording triggers.
2. `CAPTURE_MIN_PULSE_US` in `config.h`: how aggressively glitches are removed.
3. `MDMCFG4` in `cc1101.c`: receive bandwidth. `0x88` narrows it to 203 kHz (less noise, but
   the remote must be closer to nominal frequency).
4. `AGCCTRL2/1/0`: how the gain control behaves. TI design note DN022 is the reference.

Change one thing at a time and write down what it did.

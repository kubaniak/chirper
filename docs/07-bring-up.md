# 07 — Bring-up guide: from bare Pico to a working Chirper

"Bring-up" is the process of getting new hardware working one piece at a time. The golden
rule: **add one thing, prove it works, then add the next.** If you wire everything at once and
it fails, you have six suspects. If you add the display to a system you already trust, you
have one.

The firmware is built for this. It runs with any subset of the parts attached, and tells you
over USB serial which ones it found.

> **Status of the firmware:** steps 1–7 have been done on a real Pico and CC1101 with the
> Phase 1 firmware: it works. The Phase 3 firmware (steps 9–14 below) compiles cleanly and
> passes the host tests, but **has not yet run on the board**. Expect to find something that
> needs adjusting. The troubleshooting tables list the likeliest places. Finding and fixing
> those *is* the learning.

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
| `-DCHIRPER_FREQ_HZ=...` | `433920000` | Listening frequency at power-up (the menu can change it). Must suit your CC1101 module |
| `-DCHIRPER_PULSE_RX=PIO\|IRQ` | `PIO` | How pulses are captured: PIO state machine + DMA, or the Phase 2 edge interrupt |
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
| SCK      | GP5 (pin 7)        |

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

## Phase 3 — the improvements

The Phase 3 firmware adds PIO capture, a noise gate, frame trimming, decoding with clean
replay, a frequency menu, a band scan and a waveform picture. How each works:
[08-phase-3.md](08-phase-3.md). Like Phase 1, it is written and tested on the PC but **has not
run on your board yet**, so go one step at a time again. No wiring changes: everything uses the
pins you already have.

Rebuild first. CMake remembers options in `firmware/build`, so if you ever built with
different ones, say which you want:

```bash
./scripts/test.sh                                         # host tests: "0 failed"
cmake -S firmware -B firmware/build -G Ninja -DCHIRPER_PULSE_RX=PIO
cmake --build firmware/build
```

### Step 9 — It still boots, and knows your old capture

Flash it. Press `i`.

**Expect:** a new line `capture   by PIO state machine + DMA`, and `listen    433.92 MHz`.
Your slot from step 7 is still there (the storage format did not change), and now also says
`code      24 bits, 0x..., in 10 of 12 frames` or similar: it was decoded on loading. The idle
screen shows `Code ... (24 bit)` and, below it, a small barcode-like picture of one frame.

### Step 10 — Capture with PIO

CAPTURE, hold the remote close, hold its button, as in step 6.

**Expect:** `CAPTURED`, the code line, the waveform, and `10 frames, clean` (the number varies).
The serial port prints what happened to the recording:

```
[chirper] recorded 511 pulses, gate at -79 dBm removed 2 noise pulses
[chirper] trimmed to 10 whole frames, 499 pulses
[chirper] decoded: 24-bit code in 10 of 10 frames
```

Then look at it with the analyzer, raw and clean:

```bash
./tools/analyze_capture.py --port /dev/ttyACM0             # the recording (key d)
./tools/analyze_capture.py --port /dev/ttyACM0 --clean     # the rebuilt copy (key c)
```

**Expect:** the recording now starts with a whole frame (no 2-pulse scrap at the top, as in your
Phase 2 dump), every frame carries the same code, and the clean copy has exactly two ON lengths
and two OFF lengths. Compare the ON-pulse spread of this capture with your Phase 2 one: the PIO
measures to half a microsecond.

If captures fail here but worked in Phase 2, rebuild with `-DCHIRPER_PULSE_RX=IRQ` (the Phase 2
driver) and try again. If that works, the problem is in `pulse_rx_pio.c` or `pulse_rx.pio`:
see the table below.

### Step 11 — Clean and raw replay

SEND the fresh capture. The socket should switch, as before, but this time from the clean copy.
Then hold MENU, move to `Replay: clean` (MENU moves down, SEND moves up), press CAPTURE to make it
`Replay: raw`, hold MENU to go back, and SEND again. Both should work. Save the capture with
CAPTURE as before. Leave it on clean unless your receiver prefers raw.

### Step 12 — The frequency menu

Hold MENU, choose `Frequency`. The list shows `TX ok` next to the frequencies your region
allows. Pick `433.42 MHz`: the title bar changes. Try capturing your remote: it gets much harder
to hear, because it is 500 kHz away and the receive filter is only 325 kHz wide. Now pick
`315.00 MHz  RX only`, capture anything, and press SEND: `Frequency not allowed`. That is the
allow-list working. Set it back to `433.92`. (The frequency resets to 433.92 at power-up.)

### Step 13 — Scan the band

Hold MENU, choose `Scan 300-464 MHz`. The LED stays on: the receiver is running.

**Expect:**

- Within a second, low bars across the screen (the noise floor), with a hatched block in the
  left-middle: 348–387 MHz, which the CC1101 cannot tune.
- A few bars that stand taller and never go away: Chirper's own electronics (the Pico's crystal
  harmonics, USB, the display). Note where they are. They are *not* marked as finds.
- Hold your remote and press its button: a tall bar near 433.9 MHz, a small triangle under it,
  and `Peak 433.9xMHz -4xdBm`.

Press CAPTURE to zoom: 2.56 MHz around the peak. Press the remote again; the peak is sharper,
and the number is your remote's real frequency, typically a few tens of kHz off 433.92. Press
CAPTURE once more: Chirper starts listening on exactly that frequency. Record it as usual.

SEND clears the picture. MENU goes back (zoom to scan, scan to idle).

### Step 14 — Write down what you saw

In [05-roadmap.md](05-roadmap.md), tick what worked. Where something needed changing, write
down what and why, as for Phase 2. The numbers worth recording: the gate threshold and how many
pulses it removed, your remote's real frequency from the zoom, and where your own spurs are.

### Phase 3 troubleshooting

| Symptom | Likely cause | What to do |
|---------|--------------|------------|
| `i` says `capture by GPIO edge interrupt` | `firmware/build` remembers `CHIRPER_PULSE_RX=IRQ` | Configure again with `-DCHIRPER_PULSE_RX=PIO` |
| PIO build: always `Too short, try again`, IRQ build works | The state machine is not seeing GDO2 | Check `PULSE_RX_PIO` / the pin in `pulse_rx_init`; a logic analyzer on GP21 should show the data; a breakpoint in `pulse_rx_pop` shows whether words arrive |
| PIO build: durations all about double or half | The PIO clock is not 2 MHz | `sm_config_set_clkdiv` in `pulse_rx_pio.c`; check `clock_get_hz(clk_sys)` |
| `warning: N pulses dropped` | The main loop fell 1000 pulses behind | Should not happen in RECORD. Tell the model what you were doing |
| Gate removes dozens of pulses and the capture is broken | Real pulses judged as noise | Raise `CAPTURE_GATE_MARGIN_DB`, or `CAPTURE_GATE_LAG_US`. Look at the `gate at X dBm` line: X should be well below your remote's level on the LISTEN bar |
| `no repeating frames found: kept as recorded` | No two pieces of equal length: noisy capture, or a remote whose frame gaps are shorter than 8 T | Capture closer. Raw replay still works. The analyzer shows the gaps |
| `Code` never shown, always `N pulses, M ms` | Not pulse-width code (or too noisy) | Fine: SEND plays the recording as is. The analyzer's verdict says the same |
| Raw replay works, clean does not | The receiver dislikes the averaged timings | Set `Replay: raw`. Compare `d` and `c` with the analyzer and tell the model what differs |
| Scan: every column at the bottom, nothing ever rises | RSSI read before the gain settled, or the radio is not in RX | Raise `SCAN_SETTLE_US`; check `i` says the radio is found |
| Scan: a tall bar that never goes away, never marked | Your own device's spur | Working as intended. Move the antenna away from the Pico and display and watch it shrink |
| Scan finds the remote but the zoom does not | Remote released before zooming, or it is outside the 2.56 MHz window | Press the remote during the zoom; SEND to clear; or MENU back and zoom again |
| Zoom peak 20–80 kHz off 433.92 | Real: remote resonator and module crystal tolerances | Normal. The 325 kHz capture filter covers it either way |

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

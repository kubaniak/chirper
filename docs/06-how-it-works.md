# 06 — How it works, end to end

This follows one button press on your remote all the way through Chirper and back out of the
antenna. Each section names the file to open alongside it.

```
 CAPTURE                                                      REPLAY

 remote ))) antenna                                           antenna ))) your socket
             |                                                   ^
          CC1101  receive: "is there a carrier?"              CC1101  transmit: carrier on
             | GDO2 pin goes high/low                            ^    while GDO0 is high
             v                                                   | GDO0 pin
       edge interrupt   timestamps every change               PIO program   holds each level
        pulse_rx.c                                             pulse_tx.pio  for an exact time
             | ring buffer                                       ^
             v                                                   | a list of durations
       capture builder  drops glitches       flash           app.c  checks the guardrails,
         capture.c  ------------------->  storage.c  ------> then plays the list
                        a list of durations
```

## 1. What a remote actually sends

A cheap 433 MHz remote has no "data line" to the receiver, only a radio carrier it can switch
**on** and **off**. That is **OOK**, on-off keying. Everything it says is in the *timing*:

```
        ___         _________     ___
    ___|   |_______|         |___|   |_______ ...
       350    1050     1050   350  350  1050      microseconds
       \_________/  \___________/  \_________/
         bit "0"       bit "1"       bit "0"
```

- Short-on then long-off is a 0; long-on then short-off is a 1. (The most common scheme. There
  are others, and Chirper does not care which.)
- About 24 bits make a **frame**. A frame ends with a long silence, roughly 10 ms.
- The remote **repeats the frame** for as long as you hold the button. Receivers usually want
  two identical frames in a row before they act, to ignore noise.

A **fixed-code** remote sends the identical frame every time. So if you record the on/off
timings and play them back, the receiver cannot tell the difference. That is all Chirper does:
it never works out the bits, it copies the shape.

That is also why Chirper is useless against anything that matters. Car keys and modern garage
doors use **rolling codes**: each press sends a different, cryptographically chained frame, and
the receiver rejects any frame it has seen before. A replay is rejected by design. See
[03-legal-and-ethics.md](03-legal-and-ethics.md).

Run `./tools/analyze_capture.py tools/examples/fixed-code-remote.txt` to see a frame taken
apart.

## 2. The radio: CC1101 in "asynchronous serial" mode

*Files: [cc1101.c](../firmware/drivers/cc1101.c), [cc1101_regs.h](../firmware/drivers/cc1101_regs.h),
[cc1101_calc.h](../firmware/drivers/cc1101_calc.h)*

The CC1101 is designed to send and receive packets of bytes. Our remote does not speak its
packet format, so we switch all that off and use the chip as a plain on/off radio:

| Direction | Pin  | Meaning                                               |
|-----------|------|-------------------------------------------------------|
| Receive   | GDO2 | The chip drives it high while it hears a carrier      |
| Transmit  | GDO0 | The Pico drives it; the carrier is on while it is high |

The Pico configures the chip over **SPI** by writing about 30 one-byte registers. Most are
"use the value the datasheet recommends". The ones worth understanding:

| Register | Value | What it decides |
|----------|-------|-----------------|
| `PKTCTRL0` | `0x32` | Asynchronous serial mode: bypass the packet engine. The single most important setting. |
| `MDMCFG2` | `0x30` | Modulation = OOK, and do not look for a sync word. |
| `IOCFG2` | `0x0D` | GDO2 outputs the demodulated data. |
| `IOCFG0` | `0x2E` | GDO0 is high-impedance, i.e. an input, so the Pico can drive it. |
| `FREQ2..0` | `0x10B071` | The carrier frequency: 433.92 MHz = 26 MHz ÷ 65536 × 0x10B071. |
| `MDMCFG4` | `0x58` | Receive filter 325 kHz wide. Wide, because cheap remotes are off-frequency. |
| `FREND0` + `PATABLE` | `0x11`, `{0x00, 0x60}` | Transmit power: "off" for a 0, about 1 mW for a 1. |
| `MCSM0` | `0x18` | Re-calibrate the synthesizer each time we leave idle. |

**Exercise:** open the CC1101 datasheet (SWRS061) at the `PKTCTRL0` register description and
decode `0x32` bit by bit. Then do `MDMCFG4`. Reading a register table is the core skill of
driver writing, and these two are a gentle start.

### Signal strength (RSSI) and why we need it

With nothing on the air, the receiver turns its amplification all the way up looking for a
signal, and GDO2 chatters randomly: it is demodulating noise. That is normal and unavoidable.
So we cannot start recording on "the pin moved". Instead the main loop keeps asking the chip
for its **RSSI** (received signal strength, in dBm; more negative is weaker):

- about −95 dBm: nothing but noise;
- about −40 dBm: your remote, half a metre away.

Recording starts when RSSI rises above −60 dBm (`CAPTURE_RSSI_THRESHOLD_DBM` in
[config.h](../firmware/include/config.h)). The threshold is deliberately high: Chirper only
hears things right next to it, which also keeps it from recording the neighbours.

## 3. Capture: from pin wiggles to a list of numbers

*Files: [pulse_rx.c](../firmware/drivers/pulse_rx.c), [capture.c](../firmware/src/capture.c),
`step_listen` / `step_record` in [app.c](../firmware/src/app.c)*

**Step 1, the interrupt.** Pulses are a few hundred microseconds long. The main loop is
sometimes busy for 25 ms updating the display, so it cannot watch the pin itself. Instead the
RP2040 raises an **interrupt** on every edge of GDO2: the CPU drops what it is doing, runs
`edge_isr()`, and resumes. The handler does the bare minimum: read the microsecond clock,
subtract the previous timestamp, store `(level, duration)`.

**Step 2, the ring buffer.** The handler stores into a **ring buffer**, a fixed array that the
interrupt writes at one end and the main loop reads from the other. It is the standard way to
hand data from an interrupt to normal code, and the comments in `pulse_rx.c` explain why it
needs no locking and what `volatile` is for.

**Step 3, the builder.** The main loop pulls pulses out and feeds them to `capture_add()`,
which tidies up:

- everything before the first real ON pulse is dropped;
- any pulse shorter than 80 µs is treated as a glitch and absorbed into its neighbours;
- durations are clipped to fit 16 bits.

**Step 4, knowing when to stop.** While recording, the loop keeps polling RSSI. Each time the
signal is strong it notes "everything up to here is real". When the signal has been gone for
120 ms (longer than the pause between frames), recording ends and everything after that note,
which is noise, is cut off.

The result is a `capture_t`: a frequency plus up to 512 durations, alternating ON, OFF, ON...

## 4. Storage: surviving power-off

*Files: [storage.c](../firmware/src/storage.c), [flash_store.c](../firmware/drivers/flash_store.c)*

Captures are saved in the last 32 KB of the Pico's flash chip, one 4 KB sector per slot. A
slot holds a 16-byte header (a magic number, a version, the pulse count, the frequency and a
**CRC-32** checksum) followed by the durations.

Reading a slot back checks all of that, so an erased slot, a save interrupted by unplugging,
or a slot written by a future incompatible version all read as "empty" rather than as garbage
that then gets transmitted. `flash_store.c` explains the one genuinely scary part: code runs
*from* the flash chip, so interrupts must be off while it is being erased.

## 5. Replay: from a list of numbers back to radio

*Files: `transmit()` in [app.c](../firmware/src/app.c), [pulse_tx.c](../firmware/drivers/pulse_tx.c),
[pulse_tx.pio](../firmware/drivers/pulse_tx.pio)*

`transmit()` first runs the guardrails (allowed frequency, burst length, duty-cycle budget; all
described in [03](03-legal-and-ethics.md)). Then it puts the radio into transmit, where the
carrier simply follows the GDO0 pin, and plays the list.

Timing is what matters here. A receiver decides 0 or 1 by measuring pulse widths, so a
350 µs pulse must come out as 350 µs. If the CPU did this with `gpio_put()` and `sleep_us()`,
a USB interrupt landing mid-pulse would stretch it. So the job goes to **PIO**, a tiny
programmable state machine inside the RP2040 that runs one instruction per clock tick with
nothing able to interrupt it. Our whole program is three instructions:

```
    out pins, 1      ; put the next level on the pin
    out x, 31        ; load how long to hold it
delay:
    jmp x-- delay    ; count down
```

The C code just pushes `(level, duration)` words into the state machine's queue.

## 6. The main loop and the state machine

*Files: [main.c](../firmware/src/main.c), [app.c](../firmware/src/app.c), [ui.c](../firmware/src/ui.c)*

There is no operating system. `main()` loops forever calling `app_step()`, and each pass
checks the buttons, does a little work for the current **state**, and redraws the screen if
something changed:

```
            CAP                signal seen            signal gone
   IDLE ----------> LISTEN ------------------> RECORD ----------------> REVIEW
    ^  ^              |                           |                       |
    |  |    MENU      |           MENU            |    CAP = save         |
    |  +--------------+---------------------------+    MENU = discard     |
    +---------------------------------------------------------------------+
        SEND transmits from IDLE (the slot) or REVIEW (the new capture)
```

The rule that makes a loop like this work is that **nothing may block**: no long `sleep`, no
waiting for a button. Each function does a small step and returns. There are two deliberate
exceptions, each a few lines you can find and reason about: redrawing the display (25 ms) and
transmitting (up to 2 s, during which nothing else needs attention).

The screen is drawn into a **framebuffer**, a 1 KB array with one bit per pixel, and then
copied to the OLED over I²C in one go ([framebuffer.c](../firmware/drivers/framebuffer.c),
[ssd1306.c](../firmware/drivers/ssd1306.c)).

## 7. Known limitations, and things to try

These are honest gaps, left because the simple version teaches more. Each is a good exercise.

1. **Noise inside the gaps.** During the 10 ms silence between frames, the receiver's gain
   creeps up and an occasional noise blip longer than 80 µs gets recorded and replayed.
   Receivers shrug it off because most frames are clean. *Try:* gate each pulse on the RSSI at
   the moment it happened, or tune `CAPTURE_MIN_PULSE_US`.
2. **The first frame is usually cut off**, because recording starts when RSSI is noticed,
   slightly after the remote began. Harmless: the remote repeats. *Try:* trim the capture to
   whole frames by cutting at the long gaps (the analyzer already finds them).
3. **Raw replay, not re-synthesis.** We replay measured timings, jitter included. *Try:* port
   the analyzer's `decode_pwm` idea to C and regenerate perfect timings from the bits.
4. **One frequency per build.** *Try:* add a frequency menu. `region_tx_allowed()` already
   guards transmit, so the UI is the only work.
5. **Capture uses an interrupt, not PIO.** Good to a few microseconds, which is plenty.
   *Try:* write a PIO program that measures pulse lengths, the mirror image of `pulse_tx.pio`.
6. **No battery, no sleep.** The radio idles at about 1.7 mA and the Pico never sleeps. See the
   roadmap.

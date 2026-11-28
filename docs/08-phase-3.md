# 08 — Phase 3: how the improvements work

Phase 2 proved the simple version on the bench. Phase 3 fixes the gaps listed under "Known
limitations" in [06-how-it-works.md](06-how-it-works.md) and adds a band scan. This page explains
each piece: the idea, where the code is, and what to tune. To try them on the hardware, follow
the Phase 3 steps in [07-bring-up.md](07-bring-up.md#phase-3--the-improvements).

> **Status:** written, builds without warnings, and the hardware-free parts pass the host
> tests. The trim and decode logic was also run on a real Phase 2 capture: 511 pulses became
> 10 whole frames that all decode to the same 24-bit code. **None of it has run on the
> board yet.** The PIO program and the scan's radio timing are reasoned from datasheets, the
> same way Phase 1 was.

What happens to a recording now, in order:

```
 radio GDO2 ──> PIO + DMA ──> noise gate ──> capture builder ──> trim ──> decode ──> REVIEW
                pulse_rx_pio.c  rssi_gate.c    capture.c          frames.c  decode.c
                (times each     (drops ON      (merges glitches,  (whole    (reads the bits,
                 level, 0.5 us)  pulses with    as before)         frames    if it can)
                                 no carrier)                       only)
                                                                               │
                         SEND: transmit() ──> plays the recording, or a copy rebuilt
                                              from the bits with clean timing
```

## 1. Capture with PIO and DMA

*Files: [pulse_rx.pio](../firmware/drivers/pulse_rx.pio), [pulse_rx_pio.c](../firmware/drivers/pulse_rx_pio.c)*

The Phase 2 capture used an interrupt on every edge: the CPU stops, reads the clock, stores a
number. It works, but every pulse costs the CPU an interruption, and the measurement is only
as good as the interrupt's latency on that occasion.

Now a PIO state machine (the same kind of tiny processor that plays pulses back) does the
measuring. Its whole job is a countdown loop that runs until the pin changes:

```
low_loop:
    jmp pin low_done   ; pin went high? the low level is over
    jmp x-- low_loop   ; no: count one more
```

Each pass takes exactly 2 ticks of a 2 MHz clock, so the count is the duration to half a
microsecond, whatever the CPU is doing. When the pin changes, the program pushes the count
into its FIFO and starts timing the other level.

**The top-bit trick.** A LOW level is counted down from `0x7FFFFFFF` and a HIGH one from
`0xFFFFFFFF`. A real pulse never counts down far enough to change the top bit (that would take
half an hour), so the top bit of each word says which level it was. Every word is
self-describing, so a lost word cannot shift the meaning of all the words after it.

**Exact sums.** The bookkeeping instructions between the two loops take 3 or 4 extra ticks.
`decode_word()` adds them back, so the durations add up to exactly the time that passed. That
matters because the noise gate (next section) needs to know *when* each pulse happened, and
the driver works that out by adding up durations from the moment it started. A cycle-by-cycle
simulation of the program agreed to the tick over 400 random pulses.

**DMA** (direct memory access) is a separate engine that copies data without the CPU. Here it
waits for a word in the PIO's FIFO, copies it into a 4 KB ring buffer in RAM, and moves on.
Its "ring" mode wraps the write address every 4 KB, which is why the buffer is declared
`aligned(4096)`. The CPU learns how far DMA has got from DMA's own transfer counter. Compare
the interrupt version's ring buffer: same idea, but now the "head" is maintained by hardware.

**Listening no longer measures at all.** In Phase 2, the receiver's noise kept the interrupt
busy the whole time you were waiting for the remote, and the main loop threw it all away.
Now LISTEN only watches the RSSI, and measuring starts at the moment the signal appears.

**The old way is still there.** `cmake -S firmware -B firmware/build -DCHIRPER_PULSE_RX=IRQ`
builds `pulse_rx_irq.c` instead. Both implement [pulse_rx.h](../firmware/drivers/pulse_rx.h);
nothing else can tell them apart. The serial `i` command says which one you are running. If
captures misbehave with PIO, build with IRQ: if the problem goes away, it is in the new driver.

## 2. The noise gate

*Files: [rssi_gate.c](../firmware/src/rssi_gate.c), `drain_pulses` in [app.c](../firmware/src/app.c)*

In the 10 ms silence between two frames, the receiver turns its gain up and the data pin
occasionally flicks high on noise. Those blips were recorded and replayed.

While recording, the main loop reads the RSSI every ~60 µs anyway (to notice the end of the
signal). Now it also keeps the last 256 readings with a timestamp. For each ON pulse, it looks
at the readings taken *while that pulse lasted*:

```
real pulse:   RSSI  ____|'''''''''''|____     at least one strong reading -> keep
noise blip:   RSSI  _____________________     all readings weak            -> it was noise
data pin:           ____|'''''''''''|____
```

A pulse judged to be noise is recorded as more OFF time instead, so it disappears into the gap
it interrupted.

Three details make this safe:

- **The threshold adapts.** While listening, a slow running average learns what quiet air
  reads like on your bench. The gate sits halfway between that and the trigger level
  (−60 dBm), but never closer than 10 dB below the trigger, so a real pulse that fades a
  little is not mistaken for noise.
- **The lag.** The RSSI takes a moment to rise after the carrier comes on, and one of our
  readings takes ~50 µs. So readings in the first 100 µs of a pulse are ignored.
- **No evidence, no verdict.** A pulse can only be judged once a reading has been taken *after*
  it ended (until then the app holds it back, `app.pending`). A pulse with no readings at all
  during it is kept. So is everything if the driver ever lost a pulse, because then the
  timestamps can no longer be trusted.

The serial port reports what it did after each recording, for example
`gate at -79 dBm removed 3 noise pulses`.

*Tune:* `CAPTURE_GATE_MARGIN_DB` and `CAPTURE_GATE_LAG_US` in
[config.h](../firmware/include/config.h).

## 3. Trimming to whole frames

*File: [frames.c](../firmware/src/frames.c)*

A recording starts mid-frame (when the RSSI was first noticed) and ends mid-frame (when the
buffer filled, or you let go). Cut it at the long gaps and you get pieces:

```
| cut-off | gap | frame | gap | frame | gap | ... | frame | gap | cut-off |
   piece 0         1           2                   N             N+1
```

The rule for "long gap" is the analyzer's: an OFF pulse at least 8 time units long, where the
unit T is the typical length of the shortest common ON pulse (`frames_unit_us`, which sorts the
ON pulses and groups similar ones, like the analyzer's `cluster`).

Which pieces are whole? The ones with the **most common length**, provided at least two pieces
share it. Trimming keeps everything from the first such piece to the last, gaps included,
and drops the cut-off ends. If no length repeats, the capture is left exactly as recorded:
the code never guesses.

On your Phase 2 capture this turns 511 pulses into 499: ten whole 49-pulse frames and the
nine gaps between them.

## 4. Decoding, and replaying with clean timing

*File: [decode.c](../firmware/src/decode.c), `capture_to_play` and `transmit` in
[app.c](../firmware/src/app.c)*

**Reading the bits.** In pulse-width code, each bit is an ON pulse followed by an OFF pulse,
and *the longer half says the bit*: short-on/long-off is 0, long-on/short-off is 1. That one
rule works whether the remote uses 1:3 or 1:2 timing. A pair whose halves are within 1.5× of
each other is not this encoding, and the piece does not decode. (Manchester code, for example,
is full of equal pairs.) Each frame is N pairs plus one lone ON pulse at the end, the "tail",
before the gap.

**The vote.** Every piece is decoded, and the code carried by the most pieces wins. The
cut-off pieces and any frame hit by noise just lose. At least two frames must agree.

**Clean timings.** For the winning code, the average length of each kind of pulse is worked
out: ON of a 0 bit, OFF of a 0 bit, ON of a 1 bit, OFF of a 1 bit, the tail, and the gap. This
is done twice: the second time leaves out any frame with a pulse more than 35 % off the first
averages, so one stretched pulse cannot drag the result.

**Re-synthesis.** `decode_synthesize()` builds a fresh capture from the bits, with every pulse
at its average length, as many whole frames as were recorded. SEND plays that copy when
**Replay: clean** is selected in the menu (the default) and the capture decodes. Otherwise it
plays the recording as before. The REVIEW screen says which (`10 frames, clean` or `raw`), and
the serial `c` command prints the clean copy so you can compare it with `d` in the analyzer.

**What it does not do.** The bits always come from the recording: there is no way to type in,
edit or generate a code, and a host test (`synthesis_never_changes_the_code`) checks that
decoding the rebuilt copy gives back exactly the bits that were heard. Re-synthesis changes
*when* each edge happens by a few microseconds, never *what* is sent. The guardrails in
`transmit()` check the copy that is actually played.

**Something to notice.** On your capture, ON pulses average 358 / 1050 µs and OFF pulses
340 / 1033 µs: the ON pulses come out about 15 µs longer. That is the receiver, not the
remote: the CC1101's OOK detector switches on a little faster than it switches off. The clean
copy keeps that bias, because it uses the measured averages. *Exercise:* try making the ON and
OFF lengths of each bit add up to exactly 4 T and see if your socket still cares.

## 5. The frequency menu

*Files: [presets.c](../firmware/src/presets.c), `STATE_FREQ` in [app.c](../firmware/src/app.c)*

Hold MENU, choose **Frequency**, pick one. It changes where Chirper *listens*; the title bar
shows it. Each line also says `TX ok` or `RX only` for the region this firmware was built for.

Changing the frequency cannot get around the transmit allow-list. A capture keeps the frequency
it was recorded on, SEND transmits on that one, and `transmit()` checks it against
[region.c](../firmware/src/region.c) at the moment of sending, as before. Record at 315 MHz on
an EU build and you can look at it, dump it and save it, but SEND says
`Frequency not allowed`.

Remember the module is built for one band. A 433 MHz module hears 315 MHz poorly and 868 MHz
hardly at all, whatever the chip is tuned to.

## 6. The band scan

*Files: [spectrum.c](../firmware/src/spectrum.c), `cc1101_measure_rssi_dbm` in
[cc1101.c](../firmware/drivers/cc1101.c), `step_scan` in [app.c](../firmware/src/app.c)*

Hold MENU, choose **Scan**. Chirper sweeps 300–464 MHz over and over, one screen column per
1.28 MHz, and draws a bar for the strongest signal recently seen in each column. It only ever
receives.

```
SCAN                 300-464MHz
|            ////////                  |    bars: signal strength per column
|            ////////             █    |    ////: 348-387 MHz, the CC1101 cannot tune there
|▄▄▄▄▄▄▄▄▄▄▄▄////////▄▄▄▄▄▄▄▄▄▄▄██▄▄▄▄|
                                  ▲        the strongest signal found
Peak 433.89MHz -42dBm
```

**One step**, in the driver: tune, enter RX (the synthesizer calibrates, ~0.8 ms), wait
`SCAN_SETTLE_US` for the gain control to settle, then keep the strongest of a few RSSI
readings. About 1.4 ms. The main loop does a few steps at a time and then returns, so the
buttons still work.

**Filter wider than the step.** If the receive filter were narrower than the distance between
two steps, a remote sitting between them would be missed. The wide scan uses the CC1101's
widest filter (812 kHz) with steps 640 kHz apart. `cc1101_set_rx_bandwidth()` picks the filter
setting from the datasheet formula (the arithmetic is in
[cc1101_calc.h](../firmware/drivers/cc1101_calc.h), with tests).

**The hole.** The CC1101's synthesizer covers 300–348 and 387–464 MHz (and 779–928), but not
348–387 MHz. The scan skips those steps and hatches those columns. That is a property of the
chip, written down in `cc1101_freq_supported()`.

**Peak hold.** A remote's carrier is on only about half of the time, so any one reading may
miss it. Each bar shows the strongest recent reading and sinks by 3 dB per sweep once the
signal is gone.

**Your own device is the loudest thing in the room.** Expect a few spikes that never go away:
harmonics of the Pico's 12 MHz crystal (432 MHz is 36 × 12), USB, the display. They are not
remotes. So each column also tracks its own quiet level, following quieter readings at once and
louder ones only slowly. A signal counts as *found* by how far it rises above that background
(at least 12 dB), not by how strong it is. A constant spike becomes background within seconds;
a remote you press for a second stands out by 30–50 dB.

**Zoom.** CAP zooms in on the strongest signal: 2.56 MHz around it, 20 kHz per column, with a
narrow 102 kHz filter so the peak is sharp. Now you can read your remote's real frequency,
usually a few tens of kHz away from the nominal 433.92. CAP again sets the listening frequency
to that peak and starts listening, ready to record. SEND clears the picture; MENU goes back.

**Legal note.** The scan sees every nearby transmitter in the range, including ones that are
not yours and services that are not remotes. It only measures signal strength: nothing is
recorded, decoded or stored. Recording still needs a strong signal right next to the antenna
(−60 dBm), as before. See [03-legal-and-ethics.md](03-legal-and-ethics.md).

## 7. The waveform

*File: `draw_waveform` in [ui.c](../firmware/src/ui.c)*

IDLE and REVIEW now draw one whole frame as a strip across the screen: each ON pulse a solid
bar, each OFF a gap, scaled so the frame fills the width. A 24-bit frame comes out at about
1.3 pixels per time unit, so short and long pulses are just distinguishable. It is a
fingerprint for telling slots apart at a glance, not an oscilloscope. Positions come from the
running total of time rather than pulse by pulse, so rounding errors cannot pile up across the
frame. `./scripts/test.sh --preview` shows it.

## Buttons, after Phase 3

| Screen | CAPTURE | SEND | MENU | hold MENU |
|--------|---------|------|------|-----------|
| Idle | Start listening | Transmit this slot | Next slot | Open the menu |
| Listening / Recording | – | – | Cancel | Cancel |
| Captured | Save to the slot | Transmit it, to test | Discard | Discard |
| Menu / Frequency list | Choose | Move up | Move down | Back |
| Scan | Zoom in on the peak | Clear | Exit | Exit |
| Zoom | Listen on the peak | Clear | Back to the scan | Back to the scan |

**Erase moved:** it used to be "hold MENU" in Idle; it is now **Erase slot N** in the menu.
SEND transmits only in Idle and Captured, as before; everywhere else it moves the highlight or
clears the scan.

## What is still left (ideas for Phase 3½)

- **Name slots** (deliberately left out): a small on-screen keyboard driven by three buttons
  is a good state-machine exercise, and the storage format needs a version 2 with a name field.
  Read the comments in [storage.c](../firmware/src/storage.c) on why the version field exists.
- **Remember the frequency and replay mode** across power-off. Needs one more flash sector
  that is *not* one of the eight slots, and a careful look at `STORE_OFFSET` in
  [flash_store.c](../firmware/drivers/flash_store.c) so existing slots do not move.
- **Decode more encodings.** Only pulse-width code is decoded; anything else is replayed as
  recorded, which still works. Manchester code is the obvious next one.
- **A faster scan.** Each step recalibrates the synthesizer (0.8 ms of the 1.4). The CC1101
  datasheet describes storing calibration results per channel and skipping recalibration
  ("frequency hopping" in the calibration section).

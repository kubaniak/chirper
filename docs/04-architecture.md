# 04 — Firmware architecture

For the story of how a signal flows through all this, read
[06-how-it-works.md](06-how-it-works.md). This page is the map.

```
  +---------------------------- app (firmware/src) -----------------------------+
  |  main.c       the super-loop                                                |
  |  app.c        state machine: IDLE/LISTEN/RECORD/REVIEW, MENU/FREQ/SCAN;     |
  |               transmit() and its guardrails                                 |
  |  console.c    read-only USB serial commands (status, dump)                  |
  |  ui.c         draws each screen from a "view" struct             [P]        |
  |  capture.c    the capture data model + glitch-removing builder   [P]        |
  |  rssi_gate.c  noise gate: was there a carrier during this pulse? [P]        |
  |  frames.c     time unit, frame gaps, trim to whole frames        [P]        |
  |  decode.c     pulse-width decode, vote, clean re-synthesis       [P]        |
  |  spectrum.c   band-scan plan, peak hold, background, peak find   [P]        |
  |  presets.c    the frequency menu's list                          [P]        |
  |  storage.c    record format for a saved capture (header + CRC)   [P]        |
  |  tx_budget.c  duty-cycle limiter (token bucket)                  [P]        |
  |  region.c     per-region transmit frequency allow-list           [P]        |
  |  crc32.c      checksum                                           [P]        |
  +--------------------------------------+--------------------------------------+
                                         |
  +------------------------- drivers (firmware/drivers) ------------------------+
  |  cc1101.c       radio: SPI registers, OOK config, RX / TX / idle, filter    |
  |                 width, RSSI-at-a-frequency for the scan                     |
  |  cc1101_calc.h  frequency word, RSSI, power code, filter width   [P]        |
  |  pulse_rx.h     pin -> pulse durations, two implementations:                |
  |    pulse_rx_pio.c + .pio   PIO times each level, DMA copies (default)       |
  |    pulse_rx_irq.c          edge interrupt + ring buffer (build option IRQ)  |
  |  pulse_tx.c/.pio  PIO program: pulse durations -> pin                       |
  |  ssd1306.c      OLED transport over I2C                                     |
  |  framebuffer.c  1-bit drawing: pixels, rectangles, text          [P]        |
  |  font5x7.c      the font                                         [P]        |
  |  buttons.c      reads the three button pins                                 |
  |  debounce.c     press / long-press detection                     [P]        |
  |  flash_store.c  erase / program / read storage slots                        |
  |  led.c          status LED                                                  |
  +--------------------------------------+--------------------------------------+
                                         |
          Pico SDK: pico_stdlib, hardware_spi, hardware_i2c, hardware_pio,
                    hardware_dma, hardware_flash, hardware_sync, hardware_clocks

  [P] = "pure": no hardware access, so it also compiles and is tested on a PC.

  firmware/include/board.h    every pin number (the wiring)
  firmware/include/config.h   every tunable (thresholds, limits, frequency)
  firmware/tests/             host unit tests, fixtures.c (made-up remotes), ui_preview
```

## Rules

- **Drivers know nothing about the app.** A driver exposes what its hardware can do; it never
  includes a header from `src/`.
- **The app never touches a peripheral directly.** No `hardware/*.h` include appears in
  `src/`. If the app needs something from the hardware, a driver gets a new function.
- **Pins live in `board.h`, behaviour lives in `config.h`.** No magic numbers elsewhere.
- **Interrupt handlers do the minimum**: timestamp, store, return. The main loop does the work.
- **No dynamic allocation.** No `malloc`. Every buffer has a fixed size decided at compile
  time, so the firmware cannot run out of memory after three weeks of uptime.
- **Nothing in the main loop blocks**, apart from three documented exceptions (a display
  refresh, a transmission, and one ~5 ms turn of the band scan).
- **Separate logic from hardware** wherever possible. Everything marked `[P]` was written so
  that it can be tested without a Pico. This is the single most useful habit in embedded work:
  the bugs you can catch on your PC are the cheap ones.

## Why split "pure" code out?

Take the buttons. `debounce.c` contains all the thinking: given the raw reading and the time,
has a press happened? `buttons.c` is ten lines that read three pins and call it. The test in
`tests/test_debounce.c` can then replay a recorded contact bounce, a 49-day timer wraparound,
or a one-second hold in a few microseconds, with no fingers involved.

The same split gives `flash_store.c` (hardware) and `storage.c` (format), and `ssd1306.c`
(hardware) and `framebuffer.c` (drawing). For the tests, `tests/fake_flash_store.c` and
`tests/fake_ssd1306.c` stand in for the hardware halves.

## Data formats

**A capture in RAM** (`capture_t`, [capture.h](../firmware/src/capture.h)): a frequency, a
count, and up to 512 `uint16_t` durations in microseconds, alternating carrier-on, carrier-off,
starting with on.

**A capture in flash** ([storage.c](../firmware/src/storage.c)): one 4 KB sector per slot.

| Offset | Size | Field |
|--------|------|-------|
| 0  | 4 | magic `"CHRP"` |
| 4  | 2 | format version (1) |
| 6  | 2 | sample count N |
| 8  | 4 | frequency in Hz |
| 12 | 4 | CRC-32 of bytes 0–11 and the samples |
| 16 | 2·N | samples |

**A capture as text** (console `d` command, read by `tools/analyze_capture.py`): a
`# chirper capture v1` line, `freq_hz` and `count` lines, one `<level> <microseconds>` line
per pulse, then `end`. The `c` command prints the clean re-synthesized copy in the same format
(`analyze_capture.py --clean`).

The flash format did not change in Phase 3: trimming and decoding happen before saving, and a
slot is decoded again each time it is loaded.

## Memory budget

About 66 KB of the 2 MB flash and 22 KB of the 264 KB RAM. The biggest RAM users are the
4 KB pulse ring buffer (aligned to 4 KB for DMA), the 4 KB flash staging buffer, the 1.5 KB
RSSI history for the noise gate, and a few 1 KB buffers (the capture, its clean copy, the
framebuffer, the display frame).

Several pure modules keep a `static` scratch buffer rather than a local array: the Pico gives
the main program only 2 KB of stack, and a capture is half that.

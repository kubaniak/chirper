# 04 — Firmware architecture

For the story of how a signal flows through all this, read
[06-how-it-works.md](06-how-it-works.md). This page is the map.

```
  +---------------------------- app (firmware/src) -----------------------------+
  |  main.c       the super-loop                                                |
  |  app.c        state machine: IDLE -> LISTEN -> RECORD -> REVIEW; transmit   |
  |  console.c    read-only USB serial commands (status, dump)                  |
  |  ui.c         draws each screen from a "view" struct             [P]        |
  |  capture.c    the capture data model + glitch-removing builder   [P]        |
  |  storage.c    record format for a saved capture (header + CRC)   [P]        |
  |  tx_budget.c  duty-cycle limiter (token bucket)                  [P]        |
  |  region.c     per-region transmit frequency allow-list           [P]        |
  |  crc32.c      checksum                                           [P]        |
  +--------------------------------------+--------------------------------------+
                                         |
  +------------------------- drivers (firmware/drivers) ------------------------+
  |  cc1101.c       radio: SPI register access, OOK config, RX / TX / idle      |
  |  cc1101_calc.h  frequency word, RSSI and power-code arithmetic   [P]        |
  |  pulse_rx.c     edge interrupt + ring buffer: pin -> pulse durations        |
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
                    hardware_flash, hardware_sync, hardware_clocks

  [P] = "pure": no hardware access, so it also compiles and is tested on a PC.

  firmware/include/board.h    every pin number (the wiring)
  firmware/include/config.h   every tunable (thresholds, limits, frequency)
  firmware/tests/             host unit tests + ui_preview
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
- **Nothing in the main loop blocks**, apart from two documented exceptions (a display refresh
  and a transmission).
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
per pulse, then `end`.

## Memory budget

About 52 KB of the 2 MB flash and 17 KB of the 264 KB RAM. The biggest RAM users are the
4 KB pulse ring buffer, the 4 KB flash staging buffer, and a few 1 KB buffers (the capture,
the framebuffer, the display frame).

# 02 — Learning path

The firmware now exists in full, so the path is no longer "write each piece" but
"**understand, verify and then improve** each piece". For every milestone:

1. Read the concept (the file's header comment, then the code).
2. Predict what it will do on hardware *before* you try it.
3. Do the matching step in [07-bring-up.md](07-bring-up.md) and compare.
4. Change something small and see if you predicted the effect.

Do them in order; do not skip ahead to the radio.

| # | Milestone | C / firmware concepts | Hardware concepts | Read |
|---|-----------|-----------------------|-------------------|------|
| 0 | Toolchain builds a `.uf2` | Cross-compiling, CMake, what a `.elf` is | BOOTSEL flashing | `firmware/CMakeLists.txt` |
| 1 | Heartbeat LED + serial console | `main` loop, SDK init, `stdint.h` types | GPIO as output | `main.c`, `led.c`, `console.c` |
| 2 | Buttons | Polling vs. interrupts, debouncing, pure-logic modules | Pull-ups, switch bounce | `buttons.c`, `debounce.c`, `tests/test_debounce.c` |
| 3 | Debug with GDB over SWD | Breakpoints, stepping, inspecting memory | SWD wiring, debug probe | `.vscode/launch.json` |
| 4 | OLED status screen | I²C transactions, framebuffers, bit manipulation | Bus pull-ups, addresses | `ssd1306.c`, `framebuffer.c`, `font5x7.h`, `ui.c` |
| 5 | CC1101: read VERSION | SPI modes, chip select, register maps, header/driver split | 3.3 V logic, reading a datasheet | `cc1101.h`, `cc1101_regs.h`, top of `cc1101.c` |
| 6 | CC1101: configure and read RSSI | Config tables, `struct`s, integer maths without overflow | Frequency, bandwidth, dBm | `ook_async_config` in `cc1101.c`, `cc1101_calc.h` |
| 7 | Capture pulse timings | ISRs, `volatile`, lock-free ring buffers, code in RAM | OOK modulation, logic analyzer | `pulse_rx.c`, `capture.c`, `step_record` in `app.c` |
| 8 | Save / load a capture | Flash erase/program, struct layout, checksums, validating input | QSPI flash, wear | `flash_store.c`, `storage.c`, `crc32.c` |
| 9 | Replay on a button press | State machines, PIO, rate limiting | Duty cycle and power limits (doc 03) | `pulse_tx.pio`, `pulse_tx.c`, `transmit` in `app.c`, `tx_budget.c` |
| 10 | Improve it | Module boundaries, testing your own change | – | "Known limitations" in doc 06 |
| 11 | Design a PCB in KiCad | – | Schematic capture, layout, RF basics | `hardware/schematic/README.md` |

## Experiments that teach a lot for little effort

- **Break a test on purpose.** In `capture.c`, delete `is_glitch ||` from the merge rule and
  run `./scripts/test.sh`. Read what fails and why. Then put it back.
- **Remove `volatile`** from `head` in `pulse_rx.c`, build in Release, and look at whether
  `pulse_rx_pop` still re-reads it (`arm-none-eabi-objdump -d firmware/build/chirper.elf`).
- **Watch SPI on a logic analyzer** while the Pico boots, and match the bytes against
  `ook_async_config`.
- **Measure the replay.** Capture your remote, replay it, and capture the replay with a second
  receiver or an SDR. How close are the pulse widths?
- **Make the heartbeat blink twice.** A two-line change in `app_step`, and a good first
  exercise in non-blocking timing (no `sleep_ms` allowed).

## Recommended references

- *Getting started with Raspberry Pi Pico-series* and *Raspberry Pi Pico-series C/C++ SDK* (official PDFs)
- RP2040 datasheet (the PIO chapter is excellent)
- TI CC1101 datasheet (SWRS061) and TI design note DN022 (OOK with CC1101)
- *Modern C* (Jens Gustedt) or K&R for the language itself
- KiCad "Getting Started" guide

## How to ask the model for help

- "Explain what this line does at the register level."
- "Review my change; don't rewrite it, point out the bugs."
- "Give me a hint for the frame-trimming exercise, not the solution."
- "The RSSI bar never moves. Here is what `i` prints. What should I measure next?"

# Chirper

A learning project for **C firmware development** and **hardware design**, built around a
small handheld device that can capture a short-range radio signal and re-transmit it on a
button press. The name is a nod to the "Flipper"-style multitool, but this is an original,
from-scratch educational build.

> **Why this project exists:** The author is learning how to write embedded C firmware and
> how to design the surrounding hardware (schematic, MCU + radio peripheral, power, buttons,
> display). A sub-GHz capture/replay device is a classic teaching vehicle because it exercises
> almost every core embedded skill at once: SPI peripheral drivers, interrupts, timing, state
> machines, flash storage, buttons/debouncing, a display, power management, and a real-world
> RF datasheet. See [`docs/00-project-brief.md`](docs/00-project-brief.md).

## Scope and intended use

This is a **personal learning project** for operating on **radios the author owns**, on the
license-free **ISM bands** (e.g. 433 MHz garage/remote fobs, 868/915 MHz sensors), for
interoperability, repair, and education. It is **not** a tool for defeating security systems,
and the design deliberately targets commodity, unencrypted ISM remotes used for teaching.
Please read [`docs/03-legal-and-ethics.md`](docs/03-legal-and-ethics.md) before transmitting.

## Status

**Phase 2 (bench bring-up) is done: capture, replay and storage work on the real board.
Phase 3 (the improvements) is written but has not yet run on it.**

| | |
|---|---|
| Compiles against Pico SDK 2.3.1, Release and Debug, PIO and IRQ capture, zero warnings | yes |
| Host unit tests for all hardware-free logic (10,000+ checks) | passing |
| Phase 1 firmware on a real Pico + CC1101 + OLED | **working** (steps 1–7) |
| Phase 3 firmware on the board | **not yet: steps 9–14 of the bring-up guide** |

Phase 3 added PIO + DMA capture, a noise gate, trimming to whole frames, decoding with clean
replay, a frequency menu, a 300–464 MHz band scan and a waveform picture. How they work:
[`docs/08-phase-3.md`](docs/08-phase-3.md). To try them: [`docs/07-bring-up.md`](docs/07-bring-up.md#phase-3--the-improvements).

## Platform

- **Dev environment:** Windows + WSL2 (Ubuntu) + VS Code (Remote-WSL).
- **MCU:** Raspberry Pi Pico (RP2040), C via the official Pico SDK.
- **Radio:** CC1101 sub-GHz transceiver module over SPI.
- **Display:** SSD1306 128×64 OLED over I²C.
- **Debug probe:** a second Pico flashed as `debugprobe` (SWD), forwarded into WSL2 via `usbipd-win`.

Full rationale in [`docs/01-hardware-selection.md`](docs/01-hardware-selection.md); wiring in
[`hardware/pinout.md`](hardware/pinout.md).

## Getting started

```bash
# 1. See what's already installed and what's missing
./scripts/check-deps.sh

# 2. Install the toolchain (asks for sudo; review it first), then open a NEW terminal
./scripts/install-deps.sh

# 3. Run the host tests and look at the UI, no hardware needed
./scripts/test.sh
./scripts/test.sh --preview

# 4. Build the firmware -> firmware/build/chirper.uf2
cmake -S firmware -B firmware/build -G Ninja
cmake --build firmware/build

# 5. Flash it and bring the hardware up step by step
#    -> docs/07-bring-up.md
```

## Using the device

Three buttons: **CAPTURE**, **SEND**, **MENU**.

| Screen | CAPTURE | SEND | MENU |
|--------|---------|------|------|
| Idle (browsing 8 slots) | Start listening | Transmit this slot | Next slot. Hold: open the menu |
| Listening / Recording | – | – | Cancel |
| Captured (not yet saved) | Save to the slot | Transmit it, to test | Discard |
| Menu, frequency list | Choose | Move up | Move down. Hold: back |
| Scan / zoom | Zoom in / listen on the peak | Clear | Back |

The menu holds **Frequency**, **Scan 300-464 MHz**, **Replay: clean/raw** and **Erase slot**.
SEND only ever transmits from Idle and Captured.

To copy a remote: press CAPTURE, hold the remote close to the antenna, press and **hold** its
button for a second. Then SEND to test, CAPTURE to save.

Over USB serial the device answers single keys: `i` status, `s` list slots, `d` dump the
capture as text, `c` dump its clean re-synthesized copy, `h` help. The console is read-only by
design.

```bash
./tools/analyze_capture.py tools/examples/fixed-code-remote.txt   # try the analyzer now
./tools/analyze_capture.py --port /dev/ttyACM0                    # ...or on your own capture
```

## Where to start reading

1. [`docs/06-how-it-works.md`](docs/06-how-it-works.md): the whole signal path, in plain words.
2. [`firmware/src/main.c`](firmware/src/main.c), then [`app.c`](firmware/src/app.c): the main loop and state machine.
3. [`docs/02-learning-path.md`](docs/02-learning-path.md): which file teaches which concept.

## Repository layout

| Path               | What's in it                                                          |
|--------------------|-----------------------------------------------------------------------|
| `docs/`            | Brief, hardware choice, learning path, legal/ethics, architecture, how it works, bring-up, Phase 3 |
| `firmware/src/`    | Application: state machine, capture logic, UI, storage format         |
| `firmware/drivers/`| One file per piece of hardware: radio, pulses in/out, display, buttons, flash |
| `firmware/include/`| `board.h` (pins) and `config.h` (tunables)                            |
| `firmware/tests/`  | Host unit tests and the terminal UI preview                           |
| `hardware/`        | Pinout, bill of materials, wiring netlist; future KiCad design        |
| `scripts/`         | Dependency check/install, test runner, flashing, USB-over-WSL setup   |
| `tools/`           | `analyze_capture.py` and an example capture                           |
| `.vscode/`         | Tasks, debug launch config, recommended extensions                    |

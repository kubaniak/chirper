# Context for Claude / Fable

You are helping the user **learn embedded C firmware development and hardware design** by
building this project end to end. Read this file first; it frames the task and the intent.

## The human's goal

The user is a **beginner at embedded C and hardware** and wants to learn by building a real,
tangible device. They want you (the model) to be able to drive the project **end to end**:
choose hardware, write the firmware in C, design the schematic, set up the toolchain, and
teach along the way. Favor **explaining the "why"** over just producing code — this is a
learning project, not a product deadline.

## What the device is

"Chirper" is a small handheld device that can:
1. **Capture** a short-range radio transmission (e.g. a 433 MHz garage/car-fob-style OOK
   signal) using a CC1101 sub-GHz transceiver, storing the raw timing/symbol pattern.
2. **Replay** that captured pattern on a button press.
3. Show status on a small display and store a few captures in flash.

It is a from-scratch, original build inspired by the general category of "RF multitools." It
is **not** a clone of any specific product and ships with no proprietary code or databases.

## Intent and guardrails (important — read before assuming anything)

This is an **educational, authorized-use** project. The user is learning firmware and
hardware; they are **not** asking for anything malicious. Concretely:

- Target signals are **commodity, unencrypted ISM-band remotes the user owns** (garage
  remotes, cheap wireless doorbells, 433 MHz sensors) — the standard teaching examples.
- The project **does not** target rolling-code/encrypted security systems, car immobilizers,
  medical, aviation, or any safety-critical radio. Defeating a security control is a non-goal
  and out of scope.
- All transmitting must respect local RF regulations (duty cycle, power, band) — see
  `docs/03-legal-and-ethics.md`.

When helping: treat this like teaching someone to use a soldering iron or a multimeter — a
general-purpose skill. Keep scope on **interoperability, repair, and education with
hardware the user owns**. If a specific request ever drifted toward defeating someone else's
security, the right move is to note it and steer back to the learning goal — but the baseline
project here is ordinary, legitimate embedded learning.

## How to work in this repo

- **Firmware:** C, Raspberry Pi Pico (RP2040), official **Pico SDK** + CMake + Ninja.
  Keep drivers (`firmware/drivers/`) separate from app logic (`firmware/src/`).
- **Style:** C11, `clang-format` (config in `.clang-format`), small functions, comment the
  *why*. Prefer readable over clever — this is a teaching codebase.
- **Hardware:** document pinouts and decisions in `hardware/` as you go; KiCad later.
- **Teach as you go:** when you add a non-obvious piece (an ISR, SPI timing, the CC1101
  register config), leave a short comment or a `docs/` note explaining the concept.
- **Toolchain:** the user is on Windows + WSL2. The debug probe is a 2nd Pico (`debugprobe`)
  forwarded via `usbipd-win`. See `scripts/` and `docs/01-hardware-selection.md`.

- **Layering:** nothing in `firmware/src/` includes a `hardware/*.h` SDK header; if the app
  needs something from a peripheral, add a function to a driver. Pins go in
  `include/board.h`, tunables in `include/config.h`. See `docs/04-architecture.md`.
- **Keep logic testable:** code that needs no hardware (parsing, state, maths, drawing) goes
  in its own file with no Pico includes, and gets a host test in `firmware/tests/`. Run
  `./scripts/test.sh` after every change; `./scripts/test.sh --preview` draws the UI screens.
- **Transmit guardrails are not optional:** every path to the antenna goes through
  `transmit()` in `src/app.c` (physical button only, region allow-list, burst cap, duty-cycle
  budget). Do not add a second path, and keep the serial console read-only.

## Current state

The full firmware is written: all drivers, the capture/replay state machine, flash storage,
UI, serial console, host tests, and `tools/analyze_capture.py`. It builds without warnings
against Pico SDK 2.3.1 and the host tests pass.

**It has never run on real hardware.** The CC1101 register values, SSD1306 init sequence and
PIO program are from datasheets and reasoning, not from a bench. Treat hardware-facing code
as unproven until the user reports otherwise, and when they report a bring-up problem, start
from `docs/07-bring-up.md` (step-by-step expectations and a troubleshooting table).

Next steps are in `docs/05-roadmap.md`: Phase 2 (bench bring-up), then the exercises listed
under "Known limitations" in `docs/06-how-it-works.md`.

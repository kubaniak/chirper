# 00 — Project brief

## One sentence

Build a small handheld device ("Chirper") that captures a short-range ISM-band radio signal
and replays it on a button press, as a vehicle for learning **C firmware** and **hardware
design** from scratch.

## Who this is for

The author, who is new to embedded systems and wants to learn by building something real and
motivating. Depth and explanation matter more than speed.

## Why this particular device

A capture/replay RF tool is a well-known "teaches everything at once" project. Building it
forces you to learn, in increasing order of difficulty:

1. **GPIO + buttons** — reading inputs, debouncing, interrupts.
2. **A display** — driving an SSD1306 OLED over I²C/SPI; framebuffers.
3. **SPI peripheral driver** — talking to the CC1101 radio chip from a datasheet.
4. **Timing & interrupts** — measuring/replaying pulse widths precisely (PIO or timers).
5. **State machines** — idle → listening → captured → transmitting.
6. **Non-volatile storage** — saving captures to the RP2040's flash.
7. **Power & hardware design** — battery, regulation, antenna, board layout.
8. **Debugging on real silicon** — SWD, GDB, OpenOCD, logic analysis.

## Functional requirements (learning milestones, not a spec)

- **FR1** Blink an LED and print over USB serial (toolchain "hello world").
- **FR2** Read a button press and toggle an LED / log an event.
- **FR3** Bring up the OLED display and show a status screen.
- **FR4** Initialize the CC1101 over SPI and read back its part/version registers.
- **FR5** Enter receive mode and detect that *a* signal is present (RSSI / sync).
- **FR6** Capture the raw OOK pulse timing of a signal into a buffer.
- **FR7** Store/recall a capture from flash.
- **FR8** Re-transmit a stored capture on a button press.
- **FR9** Polish: menu UI, multiple slots, battery indicator.

## Explicit non-goals / out of scope

- Not a clone of any commercial product; no proprietary firmware, art, or signal databases.
- No rolling-code / encrypted / security-system defeat. Teaching targets are **unencrypted
  fixed-code ISM remotes the author owns**.
- No RF amplification beyond the module's stock low power; no out-of-band transmitting.

## Definition of "done" for the groundwork phase

The repo builds a firmware image from a clean checkout after running the dependency scripts,
VS Code IntelliSense resolves the Pico SDK, and the docs explain the hardware and the plan.
Real-hardware bring-up is the *next* phase. See [`05-roadmap.md`](05-roadmap.md).

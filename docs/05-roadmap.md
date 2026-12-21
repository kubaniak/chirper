# 05 — Roadmap

## Phase 0 — groundwork
- [x] Repo layout, docs, VS Code config
- [x] Dependency check / install scripts
- [X] Run `scripts/install-deps.sh`, confirm `scripts/check-deps.sh` is all green
- [X] First successful build of `chirper.uf2` on your machine

## Phase 1 — firmware (written; needs hardware to prove)

All of this exists in the repo, compiles without warnings against Pico SDK 2.3.1 (Release and
Debug), and the hardware-free parts pass the host tests. **None of it has run on a real board
yet.** That is Phase 2.

- [x] Drivers: CC1101 (SPI, OOK async config), pulse capture (interrupt + ring buffer),
      pulse playback (PIO), SSD1306 + framebuffer + font, buttons + debounce, flash slots, LED
- [x] App: state machine, capture builder with glitch removal, 8 storage slots with CRC,
      UI screens, read-only serial console
- [x] Guardrails: region allow-list, fixed low power, burst cap, duty-cycle budget
- [x] Host unit tests and `ui_preview`
- [x] `tools/analyze_capture.py` for inspecting captures

## Phase 2 — bench bring-up (follow [07-bring-up.md](07-bring-up.md))

One part at a time; tick each when you have seen it work with your own eyes.

- [X] Buy parts (see `hardware/bom.md`)
- [X] Step 1: bare Pico flashes, heartbeat LED, serial console answers `i`
- [X] Step 2: buttons (MENU changes the slot)
- [X] Step 3: OLED shows the idle screen
- [X] Step 4: CC1101 found, version `0x14`
- [X] Step 5: RSSI bar reacts to your remote
- [X] Step 6: capture, and the analyzer shows repeated identical frames
- [X] Step 7: replay switches your socket; capture survives a power cycle
- [ ] Step 8: breakpoint in `on_button` with the debug probe
- [ ] Tune the radio settings if needed, and write down what you changed and why

## Phase 3 — make it better (written; needs your bench to prove)

How each piece works: [08-phase-3.md](08-phase-3.md). It all compiles without warnings
(Release, Debug, PIO and IRQ capture, EU and US) and the hardware-free parts pass the host
tests. The trim and decode logic also ran on your real Phase 2 capture. **None of it has run on
the board yet.** That is the second list.

Written:

- [x] Trim captures to whole frames (`frames.c`)
- [x] Frequency selection menu (`presets.c`, hold MENU)
- [x] Gate recorded pulses on RSSI to remove noise in the gaps (`rssi_gate.c`)
- [x] Decode to bits and re-synthesize clean timings (`decode.c`, menu: Replay clean/raw)
- [x] PIO-based capture, with DMA (`pulse_rx.pio`, `pulse_rx_pio.c`; `-DCHIRPER_PULSE_RX=IRQ`
      keeps the Phase 2 driver)
- [x] Show a tiny waveform on the review screen (and on idle)
- [x] Band scan 300–464 MHz with zoom (`spectrum.c`, `cc1101_measure_rssi_dbm`)
- [ ] Name slots (left out on purpose; see "What is still left" in 08)

On the bench (follow steps 9–14 in [07-bring-up.md](07-bring-up.md#phase-3--the-improvements)):

- [X] Step 9: Phase 3 firmware boots, `i` says PIO capture, the old slot shows its code
- [X] Step 10: PIO capture works; the dump starts on a whole frame; gate and trim lines on serial
- [X] Step 11: clean replay and raw replay both switch the socket
- [X] Step 12: frequency menu changes the title; a 315 MHz capture is refused for SEND
- [X] Step 13: scan shows the noise floor, the hole, your own spurs, and finds the remote; zoom
      reads its real frequency; CAP there records it
- [ ] Step 14: write down the gate threshold, your remote's real frequency and your spurs

## Phase 4 — a real device

- [ ] Battery: LiPo + charger, battery-voltage reading on an ADC pin, low-power sleep
- [ ] KiCad schematic from [hardware/schematic/README.md](../hardware/schematic/README.md)
- [ ] PCB layout (the RF section is the hard part: keep the module's antenna clear of copper)
- [ ] Enclosure for the PCB version
- [x] Enclosure for the module-based build designed
      ([hardware/enclosure](../hardware/enclosure/README.md)); not yet printed
- [ ] Measure the real parts, test-print, and correct the estimated dimensions

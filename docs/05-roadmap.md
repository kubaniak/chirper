# 05 — Roadmap

## Phase 0 — groundwork
- [x] Repo layout, docs, VS Code config
- [x] Dependency check / install scripts
- [ ] Run `scripts/install-deps.sh`, confirm `scripts/check-deps.sh` is all green
- [ ] First successful build of `chirper.uf2` on your machine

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

- [ ] Buy parts (see `hardware/bom.md`)
- [ ] Step 1: bare Pico flashes, heartbeat LED, serial console answers `i`
- [ ] Step 2: buttons (MENU changes the slot)
- [ ] Step 3: OLED shows the idle screen
- [ ] Step 4: CC1101 found, version `0x14`
- [ ] Step 5: RSSI bar reacts to your remote
- [ ] Step 6: capture, and the analyzer shows repeated identical frames
- [ ] Step 7: replay switches your socket; capture survives a power cycle
- [ ] Step 8: breakpoint in `on_button` with the debug probe
- [ ] Tune the radio settings if needed, and write down what you changed and why

## Phase 3 — make it better (exercises, roughly in order of difficulty)

See "Known limitations" in [06-how-it-works.md](06-how-it-works.md) for the reasoning.

- [ ] Trim captures to whole frames
- [ ] Frequency selection menu
- [ ] Gate recorded pulses on RSSI to remove noise in the gaps
- [ ] Decode to bits and re-synthesize clean timings
- [ ] PIO-based capture
- [ ] Name slots; show a tiny waveform on the review screen

## Phase 4 — a real device

- [ ] Battery: LiPo + charger, battery-voltage reading on an ADC pin, low-power sleep
- [ ] KiCad schematic from [hardware/schematic/README.md](../hardware/schematic/README.md)
- [ ] PCB layout (the RF section is the hard part: keep the module's antenna clear of copper)
- [ ] Enclosure for the PCB version
- [x] Enclosure for the module-based build designed
      ([hardware/enclosure](../hardware/enclosure/README.md)); not yet printed
- [ ] Measure the real parts, test-print, and correct the estimated dimensions

# Hardware

- [`bom.md`](bom.md): parts to buy for the breadboard prototype
- [`pinout.md`](pinout.md): the single source of truth for wiring (mirrored in `firmware/include/board.h`)
- [`schematic/README.md`](schematic/README.md): block diagram, netlist and PCB notes, the input
  for the KiCad project you will draw there (Phase 4). Install KiCad on Windows, not in WSL.
- [`enclosure/`](enclosure/README.md): 3D-printable case for the module-based build, with
  print files, the parametric OpenSCAD source and an assembly guide
- `datasheets/`: PDFs you download (git-ignored). Get at least the CC1101 datasheet (TI SWRS061),
  TI design note DN022, the SSD1306 datasheet and the Pico datasheet.

Wire things up in the order given in [`docs/07-bring-up.md`](../docs/07-bring-up.md), one part
at a time.

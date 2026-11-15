#!/usr/bin/env bash
# Flash the built firmware through the debug probe (SWD).
# Without a probe: hold BOOTSEL while plugging the Pico in, then copy
# firmware/build/chirper.uf2 onto the RPI-RP2 drive from Windows Explorer.
set -euo pipefail
elf="$(dirname "$0")/../firmware/build/chirper.elf"
[ -f "$elf" ] || { echo "Build first: cmake --build firmware/build"; exit 1; }
openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg -c "adapter speed 5000" \
        -c "program $elf verify reset exit"

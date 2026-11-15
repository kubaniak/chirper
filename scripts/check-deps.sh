#!/usr/bin/env bash
# Reports which tools the Chirper toolchain needs and whether they are installed.
# Read-only: changes nothing.
set -u

ok=0; missing=0
check() { # name, command, why
    if command -v "$2" >/dev/null 2>&1; then
        printf '  [ok]      %-22s %s\n' "$1" "$("$2" --version 2>&1 | head -1)"
        ok=$((ok+1))
    else
        printf '  [MISSING] %-22s %s\n' "$1" "$3"
        missing=$((missing+1))
    fi
}

echo "Build tools"
check git               git               "version control"
check gcc               gcc               "host compiler (builds picotool, host tests)"
check make              make              "build-essential"
check cmake             cmake             "Pico SDK build system"
check ninja             ninja             "fast build backend"
check python3           python3           "SDK helper scripts"

echo "ARM cross toolchain"
check arm-none-eabi-gcc arm-none-eabi-gcc "compiles C for the RP2040 (Cortex-M0+)"
check gdb-multiarch     gdb-multiarch     "debugger"

echo "Flash / debug"
check openocd           openocd           "talks SWD to the target through the debug probe"
check lsusb             lsusb             "shows USB devices forwarded into WSL"
check minicom           minicom           "serial terminal"

echo "Code quality"
check clang-format      clang-format      "formatter"
check cppcheck          cppcheck          "static analysis"

echo "Pico SDK"
sdk="${PICO_SDK_PATH:-$HOME/pico/pico-sdk}"
if [ -f "$sdk/pico_sdk_init.cmake" ]; then
    printf '  [ok]      %-22s %s\n' "pico-sdk" "$sdk"; ok=$((ok+1))
else
    printf '  [MISSING] %-22s %s\n' "pico-sdk" "expected at $sdk (set PICO_SDK_PATH)"; missing=$((missing+1))
fi
[ -n "${PICO_SDK_PATH:-}" ] || echo "  note: PICO_SDK_PATH is not set in this shell"

echo "Windows side (USB passthrough to WSL2)"
if command -v usbipd.exe >/dev/null 2>&1; then
    printf '  [ok]      %-22s %s\n' "usbipd-win" "$(usbipd.exe --version 2>/dev/null | tr -d '\r')"; ok=$((ok+1))
else
    printf '  [MISSING] %-22s %s\n' "usbipd-win" "see scripts/windows-usb-setup.ps1"; missing=$((missing+1))
fi

echo
echo "$ok ok, $missing missing"
[ "$missing" -eq 0 ] || echo "Run ./scripts/install-deps.sh to install the Linux-side tools."
[ "$missing" -eq 0 ]

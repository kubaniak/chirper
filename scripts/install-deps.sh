#!/usr/bin/env bash
# Installs the Linux-side toolchain for Chirper inside WSL2 (Ubuntu).
# Uses sudo for apt and one udev rule. Safe to re-run.
set -euo pipefail

PICO_DIR="${PICO_DIR:-$HOME/pico}"
SDK_TAG="${SDK_TAG:-master}"   # 'master' of pico-sdk is the latest stable release

echo "==> apt packages"
sudo apt-get update
sudo apt-get install -y \
    build-essential cmake ninja-build pkg-config git python3 python3-venv \
    gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
    gdb-multiarch openocd \
    libusb-1.0-0-dev usbutils minicom \
    clang-format clang-tidy cppcheck

echo "==> Pico SDK -> $PICO_DIR/pico-sdk"
mkdir -p "$PICO_DIR"
if [ ! -d "$PICO_DIR/pico-sdk/.git" ]; then
    git clone --branch "$SDK_TAG" --depth 1 https://github.com/raspberrypi/pico-sdk.git "$PICO_DIR/pico-sdk"
fi
git -C "$PICO_DIR/pico-sdk" submodule update --init --depth 1

echo "==> PICO_SDK_PATH in ~/.bashrc"
if ! grep -q 'PICO_SDK_PATH' "$HOME/.bashrc"; then
    echo "export PICO_SDK_PATH=\"$PICO_DIR/pico-sdk\"" >> "$HOME/.bashrc"
fi

echo "==> udev rule so OpenOCD can use the debug probe without sudo"
sudo tee /etc/udev/rules.d/60-pico.rules >/dev/null <<'RULES'
# Raspberry Pi Debug Probe (CMSIS-DAP), Pico in BOOTSEL mode, Pico USB serial
SUBSYSTEM=="usb", ATTRS{idVendor}=="2e8a", MODE="0666"
RULES
sudo udevadm control --reload-rules 2>/dev/null || true
sudo usermod -aG dialout "$USER"

echo
echo "Done. Open a NEW terminal (for PICO_SDK_PATH and the dialout group), then run:"
echo "  ./scripts/check-deps.sh"
echo "  cmake -S firmware -B firmware/build -G Ninja && cmake --build firmware/build"

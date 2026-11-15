#!/usr/bin/env bash
# Build and run the host-side unit tests on this PC (no Pico needed).
#
#   ./scripts/test.sh             run the tests
#   ./scripts/test.sh --preview   draw every UI screen in the terminal
#   ./scripts/test.sh --font      draw the font
#
# Any -D... arguments are passed on to CMake, e.g. -DCHIRPER_SANITIZE=OFF.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="$root/firmware/tests/build"

mode=test
cmake_args=()
for arg in "$@"; do
    case "$arg" in
        --preview) mode=preview ;;
        --font)    mode=font ;;
        -D*)       cmake_args+=("$arg") ;;
        *) echo "unknown argument: $arg" >&2; exit 2 ;;
    esac
done

cmake -S "$root/firmware/tests" -B "$build" -G Ninja "${cmake_args[@]}" >/dev/null
cmake --build "$build"

case "$mode" in
    test)    "$build/chirper_tests" ;;
    preview) "$build/ui_preview" ;;
    font)    "$build/ui_preview" --font ;;
esac

#!/usr/bin/env bash
# Regenerate the printable enclosure files from the OpenSCAD source.
#
#   ./scripts/build-enclosure.sh            STL + 3MF for every part
#   ./scripts/build-enclosure.sh --check    also prove that nothing collides
#   ./scripts/build-enclosure.sh --preview  also render PNG pictures
#
# Any -D... arguments are passed on to OpenSCAD, which lets you try a
# dimension without editing the file, e.g. -Dsw_h=4.3 or -Dlabels=false.
#
# Needs OpenSCAD:  sudo apt install openscad   (and xvfb for --preview)
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
src="$root/hardware/enclosure/chirper-enclosure.scad"
out="$root/hardware/enclosure/print"
openscad="${OPENSCAD:-openscad}"

check=0
preview=0
defines=()
for arg in "$@"; do
    case "$arg" in
        --check)   check=1 ;;
        --preview) preview=1 ;;
        -D*)       defines+=("$arg") ;;
        *) echo "unknown argument: $arg" >&2; exit 2 ;;
    esac
done

if ! command -v "$openscad" >/dev/null 2>&1; then
    echo "OpenSCAD not found. Install it with: sudo apt install openscad" >&2
    exit 1
fi

mkdir -p "$out"

# OpenSCAD prints a lot while it works; keep only warnings and errors.
run() {
    local log
    log="$(mktemp)"
    if ! "$@" >"$log" 2>&1; then
        cat "$log" >&2
        rm -f "$log"
        return 1
    fi
    grep -E 'WARNING|ERROR' "$log" >&2 || true
    rm -f "$log"
}

for part in front back retainer cap plate; do
    for ext in stl 3mf; do
        echo "==> chirper-$part.$ext"
        run "$openscad" -o "$out/chirper-$part.$ext" -D "part=\"$part\"" "${defines[@]}" "$src"
    done
done

if [ "$check" -eq 1 ]; then
    # The "check" part is the overlap between things that must not collide:
    # the printed parts with each other and with dummy components. Parts that
    # merely touch leave zero-thickness faces behind, so "is it empty" is not
    # a usable test; measure the volume of the overlap instead.
    echo "==> collision check"
    tmp="$(mktemp --suffix=.stl)"
    "$openscad" -o "$tmp" -D 'part="check"' "${defines[@]}" "$src" >/dev/null 2>&1 || true
    volume="$(python3 - "$tmp" <<'PY'
import re, sys
v = [tuple(map(float, m.groups()))
     for m in re.finditer(r"vertex\s+(\S+)\s+(\S+)\s+(\S+)", open(sys.argv[1]).read())]
vol = 0.0
for a, b, c in zip(v[0::3], v[1::3], v[2::3]):  # signed volume of each triangle's tetrahedron
    vol += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0])
            + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
print(f"{abs(vol):.2f}")
PY
)"
    if [ "${volume%.*}" -gt 0 ]; then
        mv "$tmp" "$out/collisions.stl"
        echo "COLLISION: $volume mm3 overlap, open $out/collisions.stl to see where" >&2
        exit 1
    fi
    rm -f "$tmp" "$out/collisions.stl"
    echo "    no collisions"
fi

if [ "$preview" -eq 1 ]; then
    # OpenSCAD needs a display to draw pictures; xvfb provides a fake one.
    x=()
    if [ -z "${DISPLAY:-}" ]; then
        command -v xvfb-run >/dev/null 2>&1 || {
            echo "--preview needs a display: sudo apt install xvfb" >&2; exit 1; }
        x=(xvfb-run -a)
    fi
    shot() { # name, part, camera (translate x,y,z, rotate x,y,z, distance)
        echo "==> $1.png"
        run "${x[@]}" "$openscad" -o "$out/$1.png" -D "part=\"$2\"" "${defines[@]}" \
            --imgsize=1400,1100 --camera="$3" --colorscheme=Tomorrow "$src"
    }
    shot preview-inside   assembly "0,0,10,30,0,15,300"
    shot preview-front    assembly "0,0,10,150,0,165,300"
    shot preview-plate    plate    "20,0,10,40,0,20,480"
fi

echo
echo "Files are in hardware/enclosure/print/"

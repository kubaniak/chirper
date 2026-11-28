#!/usr/bin/env python3
"""Look inside a Chirper capture.

Chirper itself never tries to understand a signal: it records pulse lengths
and plays them back. This tool is for *you* to understand it. Given a capture
it shows:

  * the pulse lengths that occur (a remote only uses two or three);
  * the basic time unit all of them are multiples of;
  * where one frame ends and its repeat begins;
  * a picture of the waveform;
  * and, for the most common encoding, the bits of each frame.

Usage:

    # 1. Fetch the capture in view straight from the device (press nothing):
    ./tools/analyze_capture.py --port /dev/ttyACM0

    # 2. ...or save it to a file first and analyze that:
    ./tools/analyze_capture.py --port /dev/ttyACM0 --save my-remote.txt
    ./tools/analyze_capture.py my-remote.txt

    # 2b. The copy the firmware rebuilt from the decoded bits with clean
    #     timing (what SEND plays in "Replay: clean" mode), for comparison:
    ./tools/analyze_capture.py --port /dev/ttyACM0 --clean

    # 3. Try it right now, with no hardware, on the bundled example:
    ./tools/analyze_capture.py tools/examples/fixed-code-remote.txt

Needs only the Python standard library.
"""

import argparse
import statistics
import sys
import time

# ---------------------------------------------------------------------------
# Reading a capture
# ---------------------------------------------------------------------------
#
# The format is what the firmware's console prints for the 'd' command:
#
#     # chirper capture v1
#     freq_hz 433920000
#     count 5
#     1 350          <- level (1 = carrier on), duration in microseconds
#     0 1050
#     ...
#     end


class Capture:
    def __init__(self, freq_hz, pulses):
        self.freq_hz = freq_hz
        self.pulses = pulses  # list of (level, duration_us)

    @property
    def marks(self):
        return [d for level, d in self.pulses if level == 1]

    @property
    def spaces(self):
        return [d for level, d in self.pulses if level == 0]


def parse_capture(lines):
    """Turn the text format into a Capture. Ignores anything around it."""
    freq_hz = 0
    declared_count = None
    pulses = []
    started = False

    for raw in lines:
        line = raw.strip()
        if line.startswith("# chirper capture"):
            started = True
            continue
        if not started or not line:
            continue
        if line == "end":
            break

        fields = line.split()
        if fields[0] == "freq_hz":
            freq_hz = int(fields[1])
        elif fields[0] == "count":
            declared_count = int(fields[1])
        elif len(fields) == 2 and fields[0] in ("0", "1"):
            pulses.append((int(fields[0]), int(fields[1])))

    if not started:
        raise ValueError("no '# chirper capture' header found - is this a Chirper dump?")
    if declared_count is not None and declared_count != len(pulses):
        raise ValueError(
            f"header says {declared_count} pulses but {len(pulses)} were read - "
            "the dump is incomplete, try again"
        )
    if not pulses:
        raise ValueError("the capture is empty")
    return Capture(freq_hz, pulses)


def fetch_from_device(port, command=b"d", timeout_s=5.0):
    """Send a dump command ('d' recording, 'c' clean copy) and collect the reply."""
    import os
    import termios
    import tty

    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        # "Raw" mode: stop the terminal driver from echoing or rewriting bytes.
        tty.setraw(fd)
        termios.tcflush(fd, termios.TCIOFLUSH)
        os.write(fd, command)

        received = b""
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            try:
                chunk = os.read(fd, 4096)
            except BlockingIOError:
                chunk = b""
            if chunk:
                received += chunk
                if b"\nend" in received or b"nothing to dump" in received:
                    break
            else:
                time.sleep(0.01)
    finally:
        os.close(fd)

    text = received.decode("ascii", errors="replace")
    if "nothing to dump" in text:
        reason = text[text.index("nothing to dump"):].splitlines()[0]
        raise ValueError(f"the device says: {reason}")
    if "\nend" not in text:
        raise ValueError(
            f"no complete dump received from {port} within {timeout_s:.0f} s "
            "(is Chirper idle, and is nothing else holding the port open?)"
        )
    return text


# ---------------------------------------------------------------------------
# Analysis
# ---------------------------------------------------------------------------


def cluster(durations, tolerance=0.25):
    """Group similar durations.

    Sort them, then start a new group whenever a value is more than
    `tolerance` (25 %) above the running average of the current group.
    Returns a list of (average, how_many), shortest first.
    """
    groups = []
    for d in sorted(durations):
        if groups and d <= groups[-1][0] * (1 + tolerance):
            avg, n = groups[-1]
            groups[-1] = ((avg * n + d) / (n + 1), n + 1)
        else:
            groups.append((float(d), 1))
    return groups


def estimate_unit(capture):
    """The basic time unit: the typical length of the shortest common pulse.

    Remotes build everything from multiples of one unit (often called T):
    a short pulse is 1T, a long one 3T, the gap between frames 31T, etc.
    """
    groups = cluster(capture.marks)
    # Ignore tiny groups: a couple of odd pulses are noise, not the unit.
    significant = [g for g in groups if g[1] >= max(3, len(capture.marks) // 20)]
    chosen = significant[0] if significant else max(groups, key=lambda g: g[1])
    return chosen[0]


def split_frames(capture, unit):
    """Cut the capture at long gaps. Each piece is one frame (one repeat)."""
    gap_threshold = unit * 8
    frames, current = [], []
    for level, duration in capture.pulses:
        current.append((level, duration))
        if level == 0 and duration >= gap_threshold:
            frames.append(current)
            current = []
    if current:
        frames.append(current)
    return frames


def decode_pwm(frame, unit):
    """Decode the most common fixed-code encoding, if the frame fits it.

    Each bit is a mark followed by a space, three units long in total:
        short mark + long space (1T + 3T)  ->  0
        long mark + short space (3T + 1T)  ->  1
    A lone short mark before a very long space is the sync marker that
    separates frames; it carries no data.

    Returns a string of bits, or None if the frame does not look like this.
    """
    bits = []
    i = 0
    while i < len(frame):
        level, mark = frame[i]
        if level != 1:
            return None
        if i + 1 >= len(frame):
            break  # the capture ended on this mark: an incomplete bit, ignore it
        space = frame[i + 1][1]
        mark_units = round(mark / unit)

        if space >= unit * 8:
            # A mark followed by the long inter-frame gap is the sync marker.
            if mark_units != 1:
                return None
        else:
            space_units = round(space / unit)
            if (mark_units, space_units) == (1, 3):
                bits.append("0")
            elif (mark_units, space_units) == (3, 1):
                bits.append("1")
            else:
                return None
        i += 2
    return "".join(bits) if bits else None


def draw_waveform(frame, unit, width=96):
    """Render one frame as text, one character per time unit."""
    line = ""
    for level, duration in frame:
        units = max(1, round(duration / unit))
        if level == 0 and units > 12:
            line += "_" * 4 + f"/{units}T/" + "_" * 4  # squash long gaps
        else:
            line += ("█" if level else "_") * units
    return [line[i : i + width] for i in range(0, len(line), width)]


# ---------------------------------------------------------------------------
# Report
# ---------------------------------------------------------------------------


def describe_groups(title, durations, unit):
    print(f"\n{title}")
    for avg, n in cluster(durations):
        print(f"  {avg:7.0f} us  x{n:<4d} = {avg / unit:5.1f} T")


def report(capture):
    total_us = sum(d for _, d in capture.pulses)
    print(f"Frequency   {capture.freq_hz / 1e6:.2f} MHz")
    print(f"Pulses      {len(capture.pulses)} ({len(capture.marks)} on, {len(capture.spaces)} off)")
    print(f"Duration    {total_us / 1000:.1f} ms")

    unit = estimate_unit(capture)
    print(f"Time unit   T = {unit:.0f} us   (the shortest common ON pulse)")

    describe_groups("ON pulse lengths (carrier on)", capture.marks, unit)
    describe_groups("OFF pulse lengths (carrier off)", capture.spaces, unit)

    frames = split_frames(capture, unit)
    print(f"\nFrames      {len(frames)} (split wherever the carrier is off for 8 T or more)")

    decoded = [decode_pwm(frame, unit) for frame in frames]
    for number, (frame, bits) in enumerate(zip(frames, decoded), start=1):
        frame_ms = sum(d for _, d in frame) / 1000
        if bits:
            as_hex = f"{int(bits, 2):0{(len(bits) + 3) // 4}X}"
            print(f"  frame {number:2d}: {len(frame):3d} pulses {frame_ms:6.1f} ms  "
                  f"{len(bits)} bits  0x{as_hex}")
        else:
            print(f"  frame {number:2d}: {len(frame):3d} pulses {frame_ms:6.1f} ms  (not decodable)")

    # The code most frames agree on (cut-off first/last frames will differ).
    codes = [bits for bits in decoded if bits]
    most_common = max(set(codes), key=codes.count) if codes else None

    # Which frame to draw: one carrying that code, else simply the longest.
    sample = frames[decoded.index(most_common)] if codes else max(frames, key=len)
    print("\nWaveform of one frame (one character = 1 T):")
    for line in draw_waveform(sample, unit):
        print("  " + line)

    print("\nVerdict")
    if not codes:
        print("  This does not look like simple short/long pulse-width encoding.")
        print("  It can still be replayed as-is; this tool just cannot name the bits.")
        return
    agree = codes.count(most_common)
    print(f"  {agree} of {len(frames)} frames carry the same {len(most_common)}-bit code.")
    if agree >= 2:
        print("  Consistent repeats: this is a fixed-code remote, the kind Chirper is for.")
    else:
        print("  Too few clean repeats to be sure. Re-capture closer to the remote.")
    if agree < len(frames):
        print("  (Frames that differ are usually the cut-off first/last frame, or noise.)")


def main():
    parser = argparse.ArgumentParser(description="Analyze a Chirper capture dump.")
    parser.add_argument("file", nargs="?", help="dump file to read ('-' for stdin)")
    parser.add_argument("--port", help="fetch from the device, e.g. /dev/ttyACM0")
    parser.add_argument("--save", metavar="FILE", help="with --port: also save the raw dump")
    parser.add_argument(
        "--clean",
        action="store_true",
        help="with --port: fetch the clean re-synthesized copy instead of the recording",
    )
    args = parser.parse_args()

    try:
        if args.port:
            text = fetch_from_device(args.port, b"c" if args.clean else b"d")
            if args.save:
                with open(args.save, "w", encoding="ascii") as out:
                    out.write(text[text.index("# chirper capture"):].replace("\r", ""))
                print(f"Saved to {args.save}\n")
            lines = text.splitlines()
        elif args.file == "-":
            lines = sys.stdin.read().splitlines()
        elif args.file:
            with open(args.file, encoding="ascii", errors="replace") as source:
                lines = source.read().splitlines()
        else:
            parser.error("give a dump file, or --port to read from the device")

        report(parse_capture(lines))
    except (OSError, ValueError) as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()

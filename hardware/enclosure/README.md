# Enclosure

A 3D-printable handheld case for the module-based Chirper: the same Pico H, CC1101 module,
OLED and buttons you use on the breadboard, moved into a box and wired with Dupont jumpers.

![Inside, back cover transparent](print/preview-inside.png)

| | |
|---|---|
| Size | 55.8 × 92.8 × 30.2 mm, plus the antenna |
| Printed parts | front, back, retainer, 3 × button cap |
| Source | [`chirper-enclosure.scad`](chirper-enclosure.scad) (OpenSCAD, fully parametric) |
| Print files | [`print/`](print/), as STL and 3MF |

> **Status: designed and checked on the computer, never printed.** The geometry builds, every
> part is a closed solid, and a collision check against dummy components passes. But several
> part dimensions are estimates (marked below), because modules from different sellers differ
> and yours had not arrived when this was drawn. **Measure before you print.**

## How it goes together

Everything mounts on the **front**, component side facing forwards and header pins pointing
back at you. With the back off, the device lies face-down on the desk and every pin is
reachable, just like on the breadboard. The **back** is only a cover.

| Part | Held by |
|------|---------|
| Pico H | 4 × M2 screws into standoffs. USB socket sits in a slot in the bottom wall |
| OLED | 4 × M2 screws through its own corner holes. Glass looks through the window |
| CC1101 module | SMA connector drops into a notch in the top wall; the antenna screws on from outside. The pin end is clamped by the retainer |
| Button board | Drops into a frame; the retainer clamps its edges |
| Button caps | Loose in their holes, kept in by a flange, pressed by the switches behind |

The two halves split exactly on the centre line of the SMA connector. That is why the
connector hole is half in each part: the radio drops straight in, instead of having to be
threaded through a hole.

### Why is it 30 mm thick?

Because of the jumper wires. A Dupont connector is 14 mm long and the wire needs room to bend
behind it:

```
front face          2.4
standoff            4.6   room for the parts on the Pico (the debug socket is 4.3 tall)
Pico board          1.0
header spacer       2.5
Dupont housing     14.0   <-- half the thickness of the device
wire bend           3.5
back face           2.0
                   ----
                   30.2 mm
```

This is the price of a build with almost no soldering that you can take apart again. A custom
PCB (roadmap Phase 4) removes the jumpers and would roughly halve the thickness. If you ever
solder wires directly to the pins instead, set `dupont_len = 0` and regenerate.

## Extra parts to buy

| Qty | Part | Notes |
|-----|------|-------|
| 4 | M2 × 4 mm screw | OLED. **No longer than 4 mm**, or it comes out through the front |
| 6 | M2 × 6 mm screw | Pico (4), retainer (2). No longer than 6 mm in the Pico standoffs |
| 4 | M2 × 8 mm screw | Case. No longer than 8 mm |
| 1 | Perfboard, 2.54 mm pitch, single-sided | At least 7 × 18 holes |
| 10 | Female-female jumper, 10 cm | Radio and OLED to the Pico |
| 7 | Jumper to cut up, any kind with a female end | Pigtails for the button board |
| – | Soldering iron, solder, side cutters | For the button board only |
| – | Calipers | To measure your parts |

A mixed box of M2 pan-head screws covers all three lengths. Self-tapping screws for plastic
are ideal; ordinary M2 machine screws also cut their own thread in the 1.7 mm pilot holes.

## Measure before you print

Open `chirper-enclosure.scad` and compare these parameters with your parts. Everything else
is derived from them.

| What to measure | Parameter | Default | Confidence |
|-----------------|-----------|---------|------------|
| Pico LED position | `pico_led` | −6.2, 4.9 | **estimate** |
| Pico BOOTSEL button position | `pico_bootsel` | −3.6, 12.6 | **estimate** |
| OLED board width × height | `oled_w`, `oled_h` | 27.3 × 27.8 | typical, varies by seller |
| OLED hole spacing | `oled_hole_dx`, `oled_hole_dy` | 23.3 × 23.6 | typical, varies by seller |
| OLED board top edge to glass | `oled_glass_top` | 4.8 | **estimate** |
| OLED board top edge to centre of lit area | `oled_aa_center` | 12.6 | **estimate** |
| OLED glass height above board | `oled_glass_t` | 1.7 | **estimate** |
| Radio board width × length (without connector) | `radio_w`, `radio_l` | 15 × 30 | from seller listings |
| Radio: height of the tallest part on top | `radio_standoff_h` | 3.0 (must be larger) | **estimate** |
| Radio: SMA body thickness | `sma_flange_t` | 1.8 | **estimate** |
| Radio: pin header to board end | `radio_header_from_end` | 1.0 | **estimate** |
| Tact switch height, board to tip | `sw_h` | 5.0 | as ordered |

Pico positions are measured on the component side with USB at the top: X from the centre
line (negative = left), Y down from the USB-end edge. For the lit area of the OLED, power it
up on the breadboard first and measure to the middle of what actually lights.

The Pico's outline and mounting holes are from the official drawing and do not need checking.

**Cheap test print:** in your slicer, cut the front off at 5 mm height and print only that
(a short print). It has the window, the LED and BOOTSEL holes and the OLED standoffs. Hold
your OLED and Pico against it. If something is off, fix the number and regenerate before
printing the real thing.

## Regenerating the files

```bash
sudo apt install openscad xvfb
./scripts/build-enclosure.sh --check --preview
```

`--check` proves nothing collides, `--preview` renders the pictures. To try a value without
editing the file: `./scripts/build-enclosure.sh -Dsw_h=4.3`.

For interactive work, install OpenSCAD on Windows and open the `.scad` file: `part =
"assembly"` shows everything with dummy components, F5 previews, F6 renders, F7 exports.

## Printing

| | |
|---|---|
| Material | PLA or PETG. Both are transparent to 433 MHz |
| Layer height | 0.2 mm |
| Walls | 3 perimeters |
| Infill | 20 % |
| Supports | **none**; every part is designed to print without |

The files are already oriented for printing: front face down (it gets the smooth bed finish,
and the lettering comes out crisp), back with the open side up, retainer with its feet up,
caps with the flange down. Print the cap three times. `chirper-plate` has everything laid out
on one bed.

If the lettering looks ragged, turn it off with `labels = false`.

## Building the button board

The only soldering in the project, and a good first job: about 20 joints, nothing delicate.

**Cut the board.** You need 5 × 16 usable holes. Score and snap *through the centre of the
next row of holes* on all four sides. That gives a board exactly 15.24 × 43.18 mm, which is
what the frame expects. If it is tight, file the edges.

**Place the switches** on the plain side, legs through to the copper side. Columns are
numbered 1–5 across, rows 1–16 from the top:

```
        col  1 2 3 4 5
   row  1    G[o . o].      CAPTURE   legs at rows 1 and 4, columns 2 and 4
        2    . |   | .
        3    . |   | .
        4    . [o . o]S     -> GP14
        5    . . . . .
        6    G[o . o].      SEND      legs at rows 6 and 9
        7    . |   | .
        8    . |   | .
        9    . [o . o]S     -> GP15
       10    . . . . .
       11    G[o . o].      MENU      legs at rows 11 and 14
       12    . |   | .
       13    . |   | .
       14    . [o . o]S     -> GP13
       15    . . . . .
       16    . V V V .      3V3 splice
```

A 6 mm tact switch only fits one way round on this grid: 3 holes apart in one direction, 2 in
the other. Its four legs are two pairs joined inside, and pressing connects the pairs. Using
**diagonally opposite legs** always gives you one from each pair, so you cannot get it wrong.

**Solder, on the copper side:**

1. All 12 switch legs.
2. **GND bus:** at each `G`, bridge column 1 to the switch leg beside it in column 2, and run
   a bare wire down column 1 joining rows 1, 6 and 11.
3. **Signals:** at each `S`, bridge column 5 to the leg beside it in column 4.
4. **Pigtails:** cut 7 jumpers to about 9 cm, keeping one female end. Push the stripped end
   in *from the copper side* and solder it there, so that every wire leaves from the back:
   one on the GND bus, one at each `S`, and three side by side in row 16, bridged together.

Row 16 has nothing to do with buttons. The Pico has only one 3V3 pin and two things need it,
so this is where one wire becomes two.

Check with a multimeter before installing: no continuity between GND and each `S` until you
press that button, and none between row 16 and anything else.

## Assembly

Work with the front lying face-down. In this view the radio and buttons are on the left, the
OLED and Pico on the right, and the Pico's pin labels face you.

1. **Caps:** drop the three caps into their holes.
2. **Button board:** switches down into the frame. It should lie flat on the ledge.
3. **Radio:** lower it in, SMA connector into the notch in the top wall, pin end between the
   two rails. From outside, screw the antenna on finger-tight; that pulls it home.
4. **Retainer:** over the button board, prongs either side of the radio's pins. Two 6 mm
   screws. Stop when snug: you are threading into plastic.
5. **OLED:** glass down into the window, four 4 mm screws. If the holes on your module are
   too small for an M2 screw to pass, open them with a 2 mm drill, turning it by hand.
6. **Pico:** USB socket into the slot in the bottom wall, four 6 mm screws.
7. **Wire it** (table below). Then plug in USB and check everything works *before* closing.
8. **Close:** fold the wires over the Pico, lower the back on, four 8 mm screws down the deep
   holes in the corners.

### Wiring

Same nets as [`../pinout.md`](../pinout.md). The ground pins are chosen so each group of
wires lands on neighbouring Pico pins.

| From | To Pico pin | Wire |
|------|-------------|------|
| OLED SDA | 6 (GP4) | jumper |
| OLED SCL | 7 (GP5) | jumper |
| OLED GND | 8 (GND) | jumper |
| Button MENU | 17 (GP13) | pigtail |
| Button GND bus | 18 (GND) | pigtail |
| Button CAPTURE | 19 (GP14) | pigtail |
| Button SEND | 20 (GP15) | pigtail |
| Radio MISO | 21 (GP16) | jumper |
| Radio CSN | 22 (GP17) | jumper |
| Radio GND | 23 (GND) | jumper |
| Radio SCK | 24 (GP18) | jumper |
| Radio MOSI | 25 (GP19) | jumper |
| Radio GDO0 | 26 (GP20) | jumper |
| Radio GDO2 | 27 (GP21) | jumper |
| 3V3 splice, wire 1 | 36 (3V3 OUT) | pigtail |
| 3V3 splice, wire 2 | – | pigtail to OLED VCC |
| 3V3 splice, wire 3 | – | pigtail to radio VCC |

Read the pin names printed on your OLED and radio; do not go by position. OLED modules exist
with VCC and GND in either order.

## Known limitations

- **The debug socket is not reachable** once the Pico is screwed down, because it faces the
  front. Debug on the breadboard; in the case, flash over USB. A toothpick through the larger
  hole in the front presses BOOTSEL.
- **No battery.** Power is the USB socket. A battery is roadmap Phase 4 and needs a different
  case.
- **Tolerances are untested.** `fit` (0.25 mm) is the gap between the two halves; raise it if
  they are tight on your printer.
- This case is for the jumper-wire build. A custom PCB will need a new, much thinner one;
  most of this file's ideas (split on the SMA axis, parts on the front) carry over.

// Chirper enclosure - parametric OpenSCAD source.
//
// A two-part handheld case for the *module-based* build: a Pico H, a CC1101
// module with SMA connector, a 0.96" SSD1306 OLED and three 6 mm tact switches
// on a strip of perfboard, wired together with Dupont jumper wires.
//
// HOW IT IS BUILT
//   front    Shallow tray. Everything mounts on it, component side facing the
//            front, header pins pointing at you. With the back off, the wiring
//            is as accessible as on a breadboard.
//   back     Deep cover. Only there to protect the jumper wires.
//   retainer Flat frame that clamps the button board and the radio's pin end.
//   cap      Button cap, print three.
//
// COORDINATES (this is also the print orientation of the front)
//   Z = 0 is the outside of the front face, +Z goes into the device.
//   X/Y are seen from the INSIDE (from the back, looking at the tray):
//   +Y is the antenna end, and X is mirrored compared to looking at the
//   finished device from the front.
//
// All dimensions in millimetres. Everything a real part can change is a
// parameter below; measure your parts with calipers before printing. See
// README.md in this directory for what to measure and why.

/* [What to draw] */
// assembly = preview with dummy components. The others are print-ready.
part = "assembly"; // [assembly, front, back, retainer, cap, plate, check]

/* [Printer fit] */
// Gap left between parts that slide into each other.
fit = 0.25;
// Pilot hole for an M2 screw cutting its own thread into the plastic.
m2_pilot_d = 1.7;
// Hole an M2 screw passes through freely.
m2_clear_d = 2.4;
// Bore that lets an M2 pan head (and a small screwdriver) through.
m2_head_d = 4.6;

/* [Shell] */
wall     = 2.4;  // side walls
front_t  = 2.4;  // front face thickness
back_t   = 2.0;  // back face thickness
corner_r = 6;    // outside radius of the vertical corners
inner_w  = 51;   // cavity width  (X)
inner_l  = 88;   // cavity length (Y)
front_chamfer = 1.0;
back_chamfer  = 1.5;
// Debossed button names and logo on the front face.
labels = true;
label_depth = 0.4;

/* [Dupont jumper wires] */
// These three set how thick the device is. See "Why is it 30 mm thick?" in
// the README. If you ever solder wires straight to the pins, set
// dupont_len = 0 and the case gets 14 mm thinner.
header_plastic = 2.54; // the black spacer on a pin header
dupont_len     = 14;   // length of a Dupont female housing
wire_bend      = 3.5;  // room for the wire to turn 90 degrees behind it

/* [Raspberry Pi Pico H] */
pico_w = 21;
pico_l = 51;
pico_t = 1.0;
pico_hole_dx = 11.4;     // mounting hole spacing across the board
pico_hole_end = 2.0;     // hole centre to the short edge
pico_standoff_h = 4.6;   // must clear the tallest part on the Pico (debug socket, 4.3)
pico_standoff_d = 4.0;
pico_usb_w = 8.0;        // micro-USB socket shell
pico_usb_h = 2.7;
pico_usb_overhang = 1.3; // how far the socket sticks out past the board edge
// Opening for the *plug's* plastic body, not just the metal tip.
usb_open_w = 12.4;
usb_open_h = 7.6;
// LED and BOOTSEL positions: X from the board centre line, Y from the USB-end
// edge, looking at the component side with USB at the top.
// ESTIMATES - check against your board (README, "Measure before you print").
pico_led     = [-6.2, 4.9];
pico_bootsel = [-3.6, 12.6];
led_hole_d     = 2.4;
bootsel_hole_d = 4.0;

/* [OLED module, 0.96 inch SSD1306, 4-pin I2C] */
oled_w = 27.3;           // PCB width
oled_h = 27.8;           // PCB height (pin header edge is "top")
oled_t = 1.2;            // PCB thickness
oled_hole_dx = 23.3;     // mounting hole spacing, horizontal
oled_hole_dy = 23.6;     // mounting hole spacing, vertical
oled_glass_w = 26.7;
oled_glass_h = 19.3;
oled_glass_t = 1.7;      // how far the glass stands proud of the PCB
oled_glass_top = 4.8;    // PCB top edge to glass top edge
oled_aa_center = 12.6;   // PCB top edge to the centre of the lit area
oled_window_w = 25;      // lit area is 21.7 x 10.9; the rest is margin
oled_window_h = 14;
oled_standoff_d = 4.4;

/* [CC1101 module with SMA connector, e.g. E07-M1101D-SMA] */
radio_w = 15;
radio_l = 30;            // PCB only, without the connector
radio_t = 1.6;
radio_standoff_h = 3.0;  // room for the parts on the module's top side
sma_flange   = 6.35;     // square body of the connector
sma_flange_t = 1.8;      // its thickness, PCB edge to start of thread
sma_hole_d   = 6.7;      // thread is 6.35
sma_recess_d = 11;       // thinned ring so the antenna nut screws fully home
sma_recess   = 0.9;
radio_header_w = 10.16;  // 2x4 pin header, 4 pins wide
radio_header_l = 5.08;
radio_header_from_end = 1.0;

/* [Button board: 3 tact switches on perfboard] */
// 5 holes x 16 holes of 2.54 mm perfboard, snapped through the next row of
// holes on every side, which makes it exactly 6 x 17 pitches.
btn_w = 15.24;
btn_l = 43.18;
btn_t = 1.6;
btn_pitch = 12.7;        // 5 holes between switch centres
btn_first = 6.35;        // board top edge to the first switch centre
sw_h = 5.0;              // tact switch total height, board to plunger tip
sw_body = 6.2;
sw_body_h = 3.5;
cap_d = 7.0;
cap_proud = 1.0;         // how far the cap stands out of the front
cap_flange_d = 9.0;
cap_flange_t = 1.6;
retainer_t = 2.0;

/* [Hidden] */
$fn = 48;
eps = 0.01;

// ---------------------------------------------------------------------------
// Derived dimensions. Nothing below here should need editing.
// ---------------------------------------------------------------------------
outer_w = inner_w + 2 * wall;
outer_l = inner_l + 2 * wall;
inner_r = corner_r - wall;

// Positions are easiest to reason about as "distance from a wall".
function xl(v) = v - inner_w / 2; // v mm from the left inner wall
function yt(v) = inner_l / 2 - v; // v mm below the top inner wall
function yb(v) = v - inner_l / 2; // v mm above the bottom inner wall

// --- Z stack, front to back -------------------------------------------------
z_in = front_t; // inside surface of the front face

// OLED: glass almost touches the window, PCB sits on four standoffs.
oled_standoff_h = oled_glass_t + 0.2;
oled_pcb_z = z_in + oled_standoff_h;

// Pico: component side faces the front.
pico_pcb_z = z_in + pico_standoff_h;
pico_back_z = pico_pcb_z + pico_t;
usb_zc = pico_pcb_z - pico_usb_h / 2; // centre of the USB socket

// Radio: the SMA connector straddles the board edge, so its axis is the
// middle of the PCB. The case splits exactly there, so the connector drops
// into a half-round notch instead of having to be threaded through a hole.
radio_pcb_z = z_in + radio_standoff_h;
radio_back_z = radio_pcb_z + radio_t;
z_split = radio_pcb_z + radio_t / 2;

// Buttons: cap flange sits against the inside of the front; the switch
// plunger starts 0.2 below the cap.
z_plunger = z_in + cap_flange_t + 0.2;
btn_pcb_z = z_plunger + sw_h;
btn_back_z = btn_pcb_z + btn_t;

// The Pico's jumper wires are the tallest thing in the case.
z_wires = pico_back_z + header_plastic + dupont_len + wire_bend;
z_back_in = max(z_wires, btn_back_z + retainer_t + 3) + 0.15;
total_h = z_back_in + back_t;

// Lap joint between the halves: a tongue on the front slips inside a skirt
// on the back.
tongue_t = 1.1;
tongue_h = 1.6;

// Case screws: M2x8 from the back, head at the bottom of a deep bore.
boss_d = 4.8;
boss_inset = 2.4; // boss centre from the two walls of its corner
tube_d = m2_head_d + 2.4;
z_boss = z_split + tongue_h; // top of the bosses on the front
z_tube = z_boss + 0.2;       // bottom of the tubes on the back
screw_shoulder = 2.0;        // plastic left under the screw head
boss_reach = boss_inset + boss_d / 2;
tube_reach = boss_inset + tube_d / 2;

// --- XY layout (inside view) -------------------------------------------------
// Left column: radio at the top, button board under it.
// Right column: OLED at the top, Pico under it with USB at the bottom wall.

radio_cx = xl(boss_reach + 0.2 + radio_w / 2);
radio_top = yt(sma_flange_t + 0.3);
radio_bot = radio_top - radio_l;

// Button board pocket: a frame the board drops into.
btn_cx = radio_cx; // buttons line up with the antenna
board_gap = 0.3;
frame_fence = 1.2;
frame_end = 5.0;   // solid block at each end, takes the retainer screw
frame_hw = btn_w / 2 + board_gap + frame_fence;
frame_top = radio_bot - 0.5;
board_top = frame_top - frame_end - board_gap;
board_bot = board_top - btn_l;
frame_bot = board_bot - board_gap - frame_end;
frame_cy = (frame_top + frame_bot) / 2;
frame_z = btn_back_z - 0.3; // 0.3 lower than the board, so the retainer clamps
cavity_hw = 6.0;            // half width of the space the switches live in
ret_post_top = frame_top - frame_end / 2;
ret_post_bot = frame_bot + frame_end / 2;
function btn_y(i) = board_top - btn_first - i * btn_pitch; // 0 = CAPTURE

oled_cx = xl(inner_w - 1.5 - oled_w / 2);
oled_top = yt(boss_reach + 0.2);
oled_cy = oled_top - oled_h / 2;
oled_window_cy = oled_top - oled_aa_center;

pico_cx = xl(inner_w - tube_reach - 0.7 - pico_w / 2);
pico_usb_edge = yb(0.5);
pico_cy = pico_usb_edge + pico_l / 2;

// Sanity checks: fail loudly instead of producing a case that cannot work.
assert(frame_bot > yb(0.5), "button board does not fit: increase inner_l");
assert(pico_usb_edge + pico_l < oled_top - oled_h - 1,
       "Pico and OLED overlap: increase inner_l");
assert(pico_cx - pico_w / 2 > btn_cx + frame_hw + 1,
       "Pico and button board overlap: increase inner_w");
assert(z_split - sma_flange / 2 > z_in,
       "SMA connector touches the front: increase radio_standoff_h");
assert(usb_zc - usb_open_h / 2 > front_chamfer,
       "USB opening breaks through the front face: increase pico_standoff_h");

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
module rrect(w, l, r) {
    offset(r) square([w - 2 * r, l - 2 * r], center = true);
}

module box(x0, x1, y0, y1, z0, z1) {
    translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]);
}

// Rounded slab with a chamfer on its z = 0 edge.
module chamfered_slab(w, l, r, h, c) {
    hull() {
        linear_extrude(eps) rrect(w - 2 * c, l - 2 * c, r - c);
        translate([0, 0, c]) linear_extrude(h - c) rrect(w, l, r);
    }
}

// A through hole in the front face, slightly flared at the bed side so the
// first-layer squish ("elephant foot") does not make it too tight.
module front_hole(d) {
    translate([0, 0, -eps]) cylinder(d = d, h = front_t + 2 * eps);
    translate([0, 0, -eps]) cylinder(d1 = d + 0.8, d2 = d, h = 0.4);
}

module at_corners() {
    for (sx = [-1, 1], sy = [-1, 1])
        translate([sx * (inner_w / 2 - boss_inset), sy * (inner_l / 2 - boss_inset), 0])
            children();
}

module at_oled_holes() {
    for (sx = [-1, 1], sy = [-1, 1])
        translate([oled_cx + sx * oled_hole_dx / 2, oled_cy + sy * oled_hole_dy / 2, 0])
            children();
}

module at_pico_holes() {
    for (sx = [-1, 1], y = [pico_hole_end, pico_l - pico_hole_end])
        translate([pico_cx + sx * pico_hole_dx / 2, pico_usb_edge + y, 0])
            children();
}

module at_buttons() {
    for (i = [0:2]) translate([btn_cx, btn_y(i), 0]) children();
}

// ---------------------------------------------------------------------------
// Openings shared by both halves
// ---------------------------------------------------------------------------
module usb_opening() {
    translate([pico_cx, -inner_l / 2 + 0.3, usb_zc])
        rotate([90, 0, 0]) linear_extrude(wall + 2) rrect(usb_open_w, usb_open_h, 1.5);
}

module sma_opening() {
    // The hole itself...
    translate([radio_cx, inner_l / 2 - eps, z_split])
        rotate([-90, 0, 0]) cylinder(d = sma_hole_d, h = wall + 1);
    // ...and a shallow ring on the outside. It thins the wall around the
    // connector so enough thread sticks out for the antenna to screw home.
    translate([radio_cx, outer_l / 2 - sma_recess, z_split])
        rotate([-90, 0, 0]) cylinder(d = sma_recess_d, h = sma_recess + 1);
}

// ---------------------------------------------------------------------------
// Front (tray)
// ---------------------------------------------------------------------------
module front_shell() {
    difference() {
        union() {
            chamfered_slab(outer_w, outer_l, corner_r, z_split, front_chamfer);
            translate([0, 0, z_split - eps]) linear_extrude(tongue_h + eps)
                rrect(inner_w + 2 * tongue_t, inner_l + 2 * tongue_t, inner_r + tongue_t);
        }
        translate([0, 0, z_in]) linear_extrude(total_h) rrect(inner_w, inner_l, inner_r);
    }
}

module oled_standoffs() {
    difference() {
        at_oled_holes() translate([0, 0, z_in - eps])
            cylinder(d = oled_standoff_d, h = oled_standoff_h + eps);
        // Flatten the side that would otherwise press on the glass.
        box(oled_cx - oled_glass_w / 2 - 0.2, oled_cx + oled_glass_w / 2 + 0.2,
            oled_top - oled_glass_top - oled_glass_h - 0.2, oled_top - oled_glass_top + 0.2,
            z_in, z_in + 10);
    }
}

module oled_cuts() {
    // Window, bevelled on the outside so the bezel does not shadow the pixels.
    translate([oled_cx, oled_window_cy, 0]) {
        translate([0, 0, -eps]) linear_extrude(front_t + 2 * eps)
            rrect(oled_window_w, oled_window_h, 1);
        hull() {
            translate([0, 0, -eps]) linear_extrude(eps)
                rrect(oled_window_w + 2.4, oled_window_h + 2.4, 2);
            translate([0, 0, 1.2]) linear_extrude(eps)
                rrect(oled_window_w, oled_window_h, 1);
        }
    }
    // The soldered ends of the four header pins stick out of the front of the
    // OLED board. This pocket gives them somewhere to go.
    box(oled_cx - 6.6, oled_cx + 6.6, oled_top - 3.8, oled_top - 0.2, z_in - 1.0, z_in + eps);
    at_oled_holes() translate([0, 0, 0.8])
        cylinder(d = m2_pilot_d, h = oled_pcb_z, $fn = 24);
}

module pico_standoffs() {
    difference() {
        at_pico_holes() translate([0, 0, z_in - eps])
            cylinder(d = pico_standoff_d, h = pico_standoff_h + eps);
        // The two standoffs beside the USB socket lose the side facing it.
        box(pico_cx - pico_usb_w / 2 - 0.2, pico_cx + pico_usb_w / 2 + 0.2,
            pico_usb_edge - 1, pico_usb_edge + 6.5, z_in, z_in + 10);
    }
}

module pico_cuts() {
    at_pico_holes() translate([0, 0, 1.0])
        cylinder(d = m2_pilot_d, h = pico_pcb_z, $fn = 24);
    translate([pico_cx + pico_led[0], pico_usb_edge + pico_led[1], 0])
        front_hole(led_hole_d);
    translate([pico_cx + pico_bootsel[0], pico_usb_edge + pico_bootsel[1], 0])
        front_hole(bootsel_hole_d);
}

// Two L-shaped rails under the pin end of the radio: the low part carries the
// board, the high part stops it sliding sideways. The SMA connector in its
// notch holds the other end.
module radio_cradle() {
    for (s = [-1, 1]) {
        x_in = radio_cx + s * (radio_header_w / 2 + 0.6);
        x_edge = radio_cx + s * (radio_w / 2 + 0.3);
        x_out = radio_cx + s * (radio_w / 2 + 0.3 + 1.2);
        box(min(x_in, x_edge), max(x_in, x_edge), radio_bot + 0.2, radio_bot + 6.5,
            z_in - eps, radio_pcb_z);
        box(min(x_edge, x_out), max(x_edge, x_out), frame_top - eps, radio_bot + 6.5,
            z_in - eps, radio_back_z + 0.4);
    }
}

module button_frame() {
    difference() {
        box(btn_cx - frame_hw, btn_cx + frame_hw, frame_bot, frame_top, z_in - eps, frame_z);
        // The board lies on a ledge all round...
        box(btn_cx - btn_w / 2 - board_gap, btn_cx + btn_w / 2 + board_gap,
            board_bot - board_gap, board_top + board_gap, btn_pcb_z, total_h);
        // ...above the space for the switches and the cap flanges.
        box(btn_cx - cavity_hw, btn_cx + cavity_hw, board_bot + 1.0, board_top - 1.0,
            z_in, total_h);
    }
}

module button_cuts() {
    at_buttons() front_hole(cap_d + 0.6);
    for (y = [ret_post_top, ret_post_bot])
        translate([btn_cx, y, frame_z - 7]) cylinder(d = m2_pilot_d, h = 7 + eps, $fn = 24);
}

module case_bosses() {
    at_corners() translate([0, 0, z_in - eps]) cylinder(d = boss_d, h = z_boss - z_in + eps);
}

module front_labels() {
    names = ["CAP", "SEND", "MENU"];
    for (i = [0:2])
        translate([btn_cx + cap_d / 2 + 2.5, btn_y(i), -eps])
            linear_extrude(label_depth + eps) mirror([1, 0, 0])
                text(names[i], size = 3.2, font = "Liberation Sans:style=Bold",
                     halign = "right", valign = "center");
    // Logo under the display.
    translate([oled_cx, oled_window_cy - oled_window_h / 2 - 6.5, -eps])
        linear_extrude(label_depth + eps) mirror([1, 0, 0])
            text("CHIRPER", size = 3.2, font = "Liberation Sans:style=Bold",
                 halign = "center", valign = "center");
}

module front() {
    difference() {
        union() {
            front_shell();
            oled_standoffs();
            pico_standoffs();
            radio_cradle();
            button_frame();
            case_bosses();
        }
        oled_cuts();
        pico_cuts();
        button_cuts();
        at_corners() translate([0, 0, 1.0])
            cylinder(d = m2_pilot_d, h = z_boss, $fn = 24);
        // Connector openings become U-shaped slots, open towards the back,
        // so the Pico and the radio simply drop in.
        usb_opening();
        box(pico_cx - usb_open_w / 2, pico_cx + usb_open_w / 2,
            -outer_l / 2 - 1, -inner_l / 2 + 0.3, usb_zc, total_h);
        sma_opening();
        box(radio_cx - sma_hole_d / 2, radio_cx + sma_hole_d / 2,
            inner_l / 2 - eps, outer_l / 2 + 1, z_split, total_h);
        // Room for the screw tubes of the back.
        at_corners() translate([0, 0, z_boss + eps]) cylinder(d = tube_d + 0.8, h = total_h);
        if (labels) front_labels();
    }
}

// ---------------------------------------------------------------------------
// Back (cover)
// ---------------------------------------------------------------------------
module back() {
    difference() {
        union() {
            difference() {
                translate([0, 0, total_h]) mirror([0, 0, 1])
                    chamfered_slab(outer_w, outer_l, corner_r, total_h - z_split, back_chamfer);
                // Main cavity.
                translate([0, 0, z_tube]) linear_extrude(z_back_in - z_tube)
                    rrect(inner_w, inner_l, inner_r);
                // Skirt: the wall is thinner here to take the front's tongue.
                translate([0, 0, z_split - eps]) linear_extrude(z_tube - z_split + 2 * eps)
                    rrect(inner_w + 2 * (tongue_t + fit), inner_l + 2 * (tongue_t + fit),
                          inner_r + tongue_t + fit);
            }
            at_corners() translate([0, 0, z_tube])
                cylinder(d = tube_d, h = z_back_in - z_tube + eps);
        }
        at_corners() {
            translate([0, 0, z_tube - eps]) cylinder(d = m2_clear_d, h = total_h, $fn = 24);
            // A cone instead of a flat step: prints without support, and
            // the screw head centres itself on it.
            translate([0, 0, z_tube + screw_shoulder])
                cylinder(d1 = m2_clear_d, d2 = m2_head_d, h = (m2_head_d - m2_clear_d) / 2 + eps);
            translate([0, 0, z_tube + screw_shoulder + (m2_head_d - m2_clear_d) / 2])
                cylinder(d = m2_head_d, h = total_h);
        }
        usb_opening();
        sma_opening();
    }
}

// ---------------------------------------------------------------------------
// Retainer: clamps the button board all round its edge, and reaches up with
// two prongs to hold down the pin end of the radio.
// ---------------------------------------------------------------------------
module retainer() {
    prong_top = radio_bot + radio_header_from_end + radio_header_l + 1;
    difference() {
        union() {
            // Frame over the edge of the button board. The window in the
            // middle is where the solder joints and the wires are.
            translate([btn_cx, frame_cy, btn_back_z]) linear_extrude(retainer_t)
                difference() {
                    square([2 * frame_hw, frame_top - frame_bot], center = true);
                    translate([0, (board_top + board_bot) / 2 - frame_cy])
                        square([13, btn_l - 2.0], center = true);
                }
            for (s = [-1, 1]) {
                x_in = radio_cx + s * (radio_header_w / 2 + 0.6);
                x_edge = radio_cx + s * radio_w / 2;
                x_out = radio_cx + s * frame_hw;
                // Prong, level with the frame...
                box(min(x_in, x_out), max(x_in, x_out), frame_top - eps, prong_top,
                    btn_back_z, btn_back_z + retainer_t);
                // ...and its foot, standing on the radio board beside the pins.
                box(min(x_in, x_edge), max(x_in, x_edge), radio_bot + 0.2, prong_top,
                    radio_back_z, btn_back_z + eps);
            }
        }
        for (y = [ret_post_top, ret_post_bot])
            translate([btn_cx, y, btn_back_z - eps])
                cylinder(d = m2_clear_d, h = retainer_t + 2 * eps, $fn = 24);
        at_corners() translate([0, 0, z_boss]) cylinder(d = tube_d + 0.8, h = total_h);
    }
}

// ---------------------------------------------------------------------------
// Button cap. The flange keeps it from falling out of the front.
// ---------------------------------------------------------------------------
module cap() {
    hull() {
        translate([0, 0, -cap_proud]) cylinder(d = cap_d - 1.0, h = eps);
        translate([0, 0, -cap_proud + 0.5]) cylinder(d = cap_d, h = eps);
        translate([0, 0, z_in]) cylinder(d = cap_d, h = eps);
    }
    translate([0, 0, z_in]) cylinder(d = cap_flange_d, h = cap_flange_t);
}

// ---------------------------------------------------------------------------
// Dummy components, for the preview and for the collision check only.
// ---------------------------------------------------------------------------
module dupont(nx, ny) { // a block of jumper housings on an nx x ny pin header
    w = nx * 2.54;
    l = ny * 2.54;
    translate([-w / 2, -l / 2, 0]) cube([w, l, header_plastic]);
    color("dimgray") translate([-w / 2, -l / 2, header_plastic]) cube([w, l, dupont_len]);
}

module mock_pico() {
    color("seagreen") box(pico_cx - pico_w / 2, pico_cx + pico_w / 2, pico_usb_edge,
                          pico_usb_edge + pico_l, pico_pcb_z, pico_back_z);
    color("silver") box(pico_cx - pico_usb_w / 2, pico_cx + pico_usb_w / 2,
                        pico_usb_edge - pico_usb_overhang, pico_usb_edge + 4.3,
                        pico_pcb_z - pico_usb_h, pico_pcb_z);
    // debug socket at the far end
    color("ivory") box(pico_cx - 2.5, pico_cx + 2.5, pico_usb_edge + pico_l - 4.5,
                       pico_usb_edge + pico_l - 0.5, pico_pcb_z - 4.3, pico_pcb_z);
    for (s = [-1, 1])
        translate([pico_cx + s * 8.89, pico_cy, pico_back_z]) dupont(1, 20);
}

module mock_oled() {
    color("royalblue") box(oled_cx - oled_w / 2, oled_cx + oled_w / 2, oled_top - oled_h,
                           oled_top, oled_pcb_z, oled_pcb_z + oled_t);
    color("black") box(oled_cx - oled_glass_w / 2, oled_cx + oled_glass_w / 2,
                       oled_top - oled_glass_top - oled_glass_h, oled_top - oled_glass_top,
                       oled_pcb_z - oled_glass_t, oled_pcb_z);
    translate([oled_cx, oled_top - 2.2, oled_pcb_z + oled_t]) dupont(4, 1);
}

module mock_radio() {
    color("green") box(radio_cx - radio_w / 2, radio_cx + radio_w / 2, radio_bot, radio_top,
                       radio_pcb_z, radio_back_z);
    color("gold") {
        box(radio_cx - sma_flange / 2, radio_cx + sma_flange / 2, radio_top,
            radio_top + sma_flange_t, z_split - sma_flange / 2, z_split + sma_flange / 2);
        translate([radio_cx, radio_top + sma_flange_t, z_split])
            rotate([-90, 0, 0]) cylinder(d = 6.35, h = 7.5);
    }
    translate([radio_cx, radio_bot + radio_header_from_end + radio_header_l / 2, radio_back_z])
        dupont(4, 2);
}

module mock_button_board() {
    color("peru") box(btn_cx - btn_w / 2, btn_cx + btn_w / 2, board_bot, board_top,
                      btn_pcb_z, btn_back_z);
    at_buttons() {
        color("dimgray") translate([-sw_body / 2, -sw_body / 2, btn_pcb_z - sw_body_h])
            cube([sw_body, sw_body, sw_body_h]);
        color("black") translate([0, 0, z_plunger]) cylinder(d = 3.5, h = sw_h - sw_body_h);
    }
}

module mock() {
    mock_pico();
    mock_oled();
    mock_radio();
    mock_button_board();
}

// ---------------------------------------------------------------------------
// Print layouts: every part lying on the bed the way it should be printed.
// ---------------------------------------------------------------------------
module print_front() { front(); }

module print_back() { // open side up
    translate([0, 0, total_h]) rotate([180, 0, 0]) back();
}

module print_retainer() { // flat side down, feet up
    translate([0, 0, btn_back_z + retainer_t]) rotate([180, 0, 0])
        translate([-btn_cx, -frame_cy, 0]) retainer();
}

module print_cap() { // flange down
    translate([0, 0, z_in + cap_flange_t]) rotate([180, 0, 0]) cap();
}

module plate() {
    print_front();
    translate([outer_w + 8, 0, 0]) print_back();
    translate([-outer_w / 2 - 20, 12, 0]) print_retainer();
    for (i = [0:2]) translate([-outer_w / 2 - 20, -30 - i * 13, 0]) print_cap();
}

module assembly() {
    color("gainsboro") front();
    color("orange") retainer();
    color("tomato") at_buttons() cap();
    mock();
    %back();
}

// Everything that must NOT overlap. An empty result means no collisions.
module check() {
    intersection() {
        union() { front(); back(); retainer(); at_buttons() cap(); }
        mock();
    }
    intersection() { front(); back(); }
    intersection() { retainer(); union() { front(); back(); } }
    intersection() { at_buttons() cap(); union() { front(); retainer(); } }
}

if (part == "front") print_front();
else if (part == "back") print_back();
else if (part == "retainer") print_retainer();
else if (part == "cap") print_cap();
else if (part == "plate") plate();
else if (part == "check") check();
else assembly();

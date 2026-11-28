/*
 * config.h - behaviour tunables. Wiring lives in board.h.
 *
 * Every number here is a judgement call, and the comment says what it trades
 * off, so you can change it knowingly.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ---- Radio ----------------------------------------------------------------
 * The frequency Chirper listens on at power-up. The menu (hold MENU) and the
 * band scan can change it while running. Override the default at configure
 * time:  cmake -DCHIRPER_FREQ_HZ=315000000 -DCHIRPER_REGION=US ...
 * A capture is transmitted on the frequency it was recorded on, and only if
 * that is inside the region's allow-list (src/region.c). It should match the
 * band your CC1101 module was built for.
 */
#ifndef CHIRPER_FREQ_HZ
#define CHIRPER_FREQ_HZ 433920000u
#endif

/* Receive filter width while capturing. Wide, because a cheap remote can be
 * 100 kHz off its nominal frequency; wider still lets in more noise. */
#define CAPTURE_RX_BANDWIDTH_HZ 325000u

/* ---- Capture --------------------------------------------------------------
 * Recording starts when the received signal strength rises above this.
 * -60 dBm means "a remote within roughly a metre". Deliberately deaf: it
 * keeps Chirper from recording a neighbour's weather station by accident.
 * The noise floor with nothing transmitting reads around -95 dBm.
 */
#define CAPTURE_RSSI_THRESHOLD_DBM (-60)

/* Pulses shorter than this are treated as noise glitches and merged away.
 * Real remotes use pulses of roughly 150..1500 us. Raise it if replays are
 * unreliable because of noise recorded in the gaps between frames; lower it
 * if your remote turns out to use unusually short pulses. */
#define CAPTURE_MIN_PULSE_US 80

/* A recording with fewer pulses than this was noise, not a remote. */
#define CAPTURE_MIN_SAMPLES 16

/* Recording stops once the signal has been gone this long. Must be longer
 * than the pause a remote leaves between repeated frames (typically 5..40 ms)
 * or we would stop after the first frame. */
#define CAPTURE_SILENCE_MS 120

/* Hard cap on one recording, and how long to wait for a signal at all. */
#define CAPTURE_MAX_MS    4000
#define LISTEN_TIMEOUT_MS 30000

/* The noise gate (src/rssi_gate.h): an ON pulse during which every RSSI
 * reading was below the gate threshold is noise, and is recorded as OFF.
 * The threshold is set halfway between the quiet-air level measured while
 * listening and CAPTURE_RSSI_THRESHOLD_DBM, and never closer than
 * CAPTURE_GATE_MARGIN_DB below the latter: a real pulse that fades a little
 * must not be mistaken for noise. Readings in the first CAPTURE_GATE_LAG_US
 * of a pulse are ignored: the RSSI takes a moment to catch up with the
 * carrier, and our reading takes ~50 us itself. */
#define CAPTURE_GATE_MARGIN_DB 10
#define CAPTURE_GATE_LAG_US    100
#define NOISE_FLOOR_START_DBM  (-100) /* a guess until listening has measured it */

/* ---- Replay ----------------------------------------------------------------
 * If a capture decodes as pulse-width code (src/decode.h), SEND can play a
 * copy rebuilt from its bits with exact average timings, instead of the
 * recording with its jitter and noise. Switchable in the menu, so you can
 * compare the two on your own receiver.
 */
#define REPLAY_CLEAN_DEFAULT true

/* ---- Band scan (hold MENU, "Scan") -----------------------------------------
 * The scan only ever receives. It sweeps the CC1101's lower bands, which
 * have a hole from 348 to 387 MHz the chip cannot tune (shown hatched).
 *
 * 128 columns of 1.28 MHz, each measured at SCAN_STEPS_PER_COLUMN points,
 * with a receive filter wider than the step so no signal can fall between
 * two steps. About 1.4 ms per step, so one sweep takes about 270 ms.
 */
#define SCAN_LOW_HZ           300000000u
#define SCAN_HIGH_HZ          464000000u
#define SCAN_STEPS_PER_COLUMN 2
#define SCAN_RX_BANDWIDTH_HZ  800000u /* gives the 812 kHz filter */

/* The zoom (CAP while scanning): 2.56 MHz around the strongest signal, one
 * 20 kHz step per column, with a narrow filter for a sharp peak. */
#define SCAN_ZOOM_SPAN_HZ         2560000u
#define SCAN_ZOOM_RX_BANDWIDTH_HZ 100000u /* gives the 102 kHz filter */

/* After tuning, wait this long for the gain control to settle before
 * reading the RSSI, then keep the strongest of this many readings (a
 * remote's carrier is only on about half the time). */
#define SCAN_SETTLE_US 300
#define SCAN_READS     3

/* Scan for at most this long per turn of the main loop, so buttons stay
 * responsive (the debounce needs a look every few milliseconds). */
#define SCAN_STEP_BUDGET_US 5000

/* ---- Transmit guardrails (see docs/03-legal-and-ethics.md) -----------------
 * One button press never keeps the transmitter on longer than this.
 */
#define TX_MAX_BURST_MS 2000

/* Long-run share of time we may spend transmitting (EU 433 MHz rule: 10 %),
 * and how much air time can be saved up for a burst. See src/tx_budget.h. */
#define TX_DUTY_PERCENT       10
#define TX_BUDGET_CAPACITY_MS 4000

/* ---- UI ------------------------------------------------------------------- */
#define UI_MESSAGE_MS        1500 /* how long a status message stays up */
#define UI_LISTEN_REFRESH_MS 200  /* RSSI bar update rate while listening */
#define UI_SCAN_REFRESH_MS   150  /* spectrum update rate while scanning */
#define BUTTON_DEBOUNCE_MS   20
#define BUTTON_LONG_PRESS_MS 1000

#endif /* CONFIG_H */

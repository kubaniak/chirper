/*
 * config.h - behaviour tunables. Wiring lives in board.h.
 *
 * Every number here is a judgement call, and the comment says what it trades
 * off, so you can change it knowingly.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ---- Radio ----------------------------------------------------------------
 * The one frequency Chirper listens and transmits on. Override at configure
 * time:  cmake -DCHIRPER_FREQ_HZ=315000000 -DCHIRPER_REGION=US ...
 * It must be inside the region's allow-list (src/region.c) or transmitting is
 * refused, and it must match the band your CC1101 module was built for.
 */
#ifndef CHIRPER_FREQ_HZ
#define CHIRPER_FREQ_HZ 433920000u
#endif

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

/* ---- Transmit guardrails (see docs/03-legal-and-ethics.md) -----------------
 * One button press never keeps the transmitter on longer than this.
 */
#define TX_MAX_BURST_MS 2000

/* Long-run share of time we may spend transmitting (EU 433 MHz rule: 10 %),
 * and how much air time can be saved up for a burst. See src/tx_budget.h. */
#define TX_DUTY_PERCENT       10
#define TX_BUDGET_CAPACITY_MS 4000

/* ---- UI ------------------------------------------------------------------- */
#define UI_MESSAGE_MS         1500 /* how long a status message stays up */
#define UI_LISTEN_REFRESH_MS  200  /* RSSI bar update rate while listening */
#define BUTTON_DEBOUNCE_MS    20
#define BUTTON_LONG_PRESS_MS  1000

#endif /* CONFIG_H */

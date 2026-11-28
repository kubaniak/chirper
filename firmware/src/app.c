#include "app.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "buttons.h"
#include "cc1101.h"
#include "cc1101_calc.h"
#include "config.h"
#include "decode.h"
#include "frames.h"
#include "led.h"
#include "pico/stdlib.h"
#include "presets.h"
#include "pulse_rx.h"
#include "pulse_tx.h"
#include "region.h"
#include "rssi_gate.h"
#include "spectrum.h"
#include "ssd1306.h"
#include "storage.h"
#include "tx_budget.h"
#include "ui.h"

typedef enum {
    STATE_IDLE,   /* browsing slots; radio off */
    STATE_LISTEN, /* receiver on, waiting for a strong signal */
    STATE_RECORD, /* signal present, collecting pulses */
    STATE_REVIEW, /* holding a fresh capture that is not saved yet */
    STATE_MENU,   /* the settings menu */
    STATE_FREQ,   /* choosing the listening frequency */
    STATE_SCAN,   /* sweeping the band for signals; receive only */
} state_t;

/* The settings menu, in the order it is shown. */
typedef enum {
    MENU_FREQUENCY,
    MENU_SCAN,
    MENU_REPLAY,
    MENU_ERASE,
    MENU_ITEM_COUNT,
} menu_item_t;

/* Everything the app remembers, in one place. `static` = private to this file. */
static struct {
    state_t state;
    uint32_t state_entered_ms;

    bool radio_ok;
    bool display_ok;

    uint32_t freq_hz;  /* where we listen: from the menu or a scan */
    bool clean_replay; /* SEND plays re-synthesized timings when it can */

    unsigned slot;
    /* IDLE: a copy of what is stored in the selected slot (count 0 = empty).
     * RECORD / REVIEW: the new capture. One buffer serves both, saving 1 KB. */
    capture_t capture;
    /* What we worked out about `capture`. describe_capture() refreshes these
     * every time the capture changes, so they always belong together. */
    frames_info_t frames;
    decoded_t decoded;
    bool decoded_ok;

    /* Recording */
    capture_builder_t builder;
    uint32_t last_signal_ms;  /* last time the signal was above the threshold */
    uint16_t keep_count;      /* samples known to belong to the signal, not noise */
    int rssi_dbm;             /* latest reading */
    int rssi_peak_dbm;        /* strongest reading since the last screen refresh */
    int32_t noise_floor_x256; /* quiet-air RSSI while listening, in 1/256 dB */
    rssi_gate_t gate;         /* recent RSSI readings, for the noise gate */
    pulse_t pending;          /* an ON pulse waiting for an RSSI reading after its end */
    bool has_pending;
    unsigned gated; /* noise pulses the gate removed from this recording */

    /* Menus */
    unsigned cursor; /* highlighted line in STATE_MENU / STATE_FREQ */

    /* Scan */
    spectrum_t spectrum;
    bool zoomed;

    tx_budget_t tx_budget;

    char message[FB_TEXT_COLUMNS + 1];
    uint32_t message_until_ms;

    bool redraw; /* the screen is out of date */
    uint32_t last_draw_ms;
} app;

static uint32_t now_ms(void)
{
    return to_ms_since_boot(get_absolute_time());
}

/* "433.92" (no unit) into buf. */
static void format_mhz_short(char *buf, unsigned size, uint32_t freq_hz)
{
    ui_format_mhz(buf, size, freq_hz);
    size_t len = strlen(buf);
    if (len > 3) {
        buf[len - 3] = '\0'; /* drop "MHz" */
    }
}

/* ---- The capture in view ------------------------------------------------- */

/* Work out frames and code for app.capture. Call after every change to it. */
static void describe_capture(void)
{
    frames_analyze(&app.capture, &app.frames);
    app.decoded_ok = app.capture.count > 0 && decode_pwm(&app.capture, &app.decoded);
}

/* How many whole frames the capture holds, and so how many a clean replay
 * sends: the same number the remote did. (Counting frames, not pieces: a
 * noise blip inside a gap makes an extra piece, but it is not a frame.) */
static unsigned replay_frames(void)
{
    return app.frames.frame_count >= 2 ? app.frames.frame_count : 0;
}

/*
 * The capture SEND will play. Either the recording itself, or - when clean
 * replay is on and its bits could be read - a copy rebuilt from those bits
 * with every pulse at its average length (src/decode.h). The bits always come
 * from the recording: there is no way to choose or change them.
 */
static const capture_t *capture_to_play(void)
{
    static capture_t clean; /* 1 KB: not on the stack */
    if (app.clean_replay && app.decoded_ok &&
        decode_synthesize(&app.decoded, replay_frames(), app.capture.freq_hz, &clean) > 0) {
        return &clean;
    }
    return &app.capture;
}

/* ---- Screen ----------------------------------------------------------------- */

/* Text for list screens. `static`: the view only points at it. Longer than a
 * screen line on purpose, so snprintf can never cut a number in half; the UI
 * trims each line to fit. */
#define LIST_MAX_ITEMS 16
static char list_text[LIST_MAX_ITEMS][32];
static const char *list_items[LIST_MAX_ITEMS];

static unsigned build_menu(void)
{
    char mhz[16];
    format_mhz_short(mhz, sizeof mhz, app.freq_hz);
    snprintf(list_text[MENU_FREQUENCY], sizeof list_text[0], "Frequency  %s", mhz);
    snprintf(list_text[MENU_SCAN], sizeof list_text[0], "Scan %u-%u MHz",
             (unsigned)(SCAN_LOW_HZ / 1000000u), (unsigned)(SCAN_HIGH_HZ / 1000000u));
    snprintf(list_text[MENU_REPLAY], sizeof list_text[0], "Replay: %s",
             app.clean_replay ? "clean" : "raw");
    snprintf(list_text[MENU_ERASE], sizeof list_text[0], "Erase slot %u", app.slot + 1);
    for (unsigned i = 0; i < MENU_ITEM_COUNT; i++) {
        list_items[i] = list_text[i];
    }
    return MENU_ITEM_COUNT;
}

static unsigned build_frequency_list(void)
{
    unsigned count = presets_count() < LIST_MAX_ITEMS ? presets_count() : LIST_MAX_ITEMS;
    for (unsigned i = 0; i < count; i++) {
        char mhz[16];
        uint32_t hz = presets_hz(i);
        format_mhz_short(mhz, sizeof mhz, hz);
        /* Say up front which ones this build will refuse to transmit on. */
        snprintf(list_text[i], sizeof list_text[0], "%s MHz  %s", mhz,
                 region_tx_allowed(hz) ? "TX ok" : "RX only");
        list_items[i] = list_text[i];
    }
    return count;
}

static void render(ui_screen_t screen)
{
    ui_view_t view = {
        .screen = screen,
        .freq_hz = app.freq_hz,
        .slot = app.slot,
        .slot_count = STORAGE_SLOT_COUNT,
        .pulse_count = app.capture.count,
        .duration_ms = capture_total_us(&app.capture) / 1000u,
        .capture_freq_hz = app.capture.freq_hz,
        .frames = (uint16_t)replay_frames(),
        .decoded = app.decoded_ok,
        .code_bits = app.decoded.bits,
        .code = app.decoded.code,
        .clean = app.clean_replay && app.decoded_ok,
        .rssi_dbm = app.rssi_peak_dbm,
        .rssi_threshold_dbm = CAPTURE_RSSI_THRESHOLD_DBM,
        .spectrum = &app.spectrum,
        .zoomed = app.zoomed,
        .message = app.message[0] != '\0' ? app.message : NULL,
    };

    /* The waveform: one whole frame if there is one, else the first few
     * pulses (capped so they stay at least a pixel each). */
    if (app.frames.frame_count > 0) {
        view.wave = &app.capture.samples[app.frames.first_frame.start];
        view.wave_count = app.frames.first_frame.count;
    } else if (app.capture.count > 0) {
        view.wave = app.capture.samples;
        view.wave_count = app.capture.count < 63u ? app.capture.count : 63u;
    }

    if (app.state == STATE_MENU) {
        view.list_title = "MENU";
        view.item_count = build_menu();
    } else if (app.state == STATE_FREQ) {
        view.list_title = "FREQUENCY";
        view.item_count = build_frequency_list();
    }
    view.items = list_items;
    view.cursor = app.cursor;

    ui_render(&view);

    app.redraw = false;
    app.last_draw_ms = now_ms();
    app.rssi_peak_dbm = app.rssi_dbm;
}

static ui_screen_t screen_for_state(void)
{
    switch (app.state) {
    case STATE_LISTEN:
        return UI_SCREEN_LISTEN;
    case STATE_RECORD:
        return UI_SCREEN_RECORD;
    case STATE_REVIEW:
        return UI_SCREEN_REVIEW;
    case STATE_MENU:
    case STATE_FREQ:
        return UI_SCREEN_LIST;
    case STATE_SCAN:
        return UI_SCREEN_SCAN;
    case STATE_IDLE:
    default:
        return UI_SCREEN_IDLE;
    }
}

/* Show a one-line message for a moment, and log it to the serial port. The
 * format attribute lets the compiler check the arguments like it does printf's. */
__attribute__((format(printf, 1, 2))) static void show_message(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(app.message, sizeof app.message, format, args);
    va_end(args);

    app.message_until_ms = now_ms() + UI_MESSAGE_MS;
    app.redraw = true;
    printf("[chirper] %s\n", app.message);
}

static void set_state(state_t state)
{
    app.state = state;
    app.state_entered_ms = now_ms();
    app.redraw = true;
}

/* ---- Idle ------------------------------------------------------------------- */

/* Radio off, and show whatever the selected slot holds. */
static void enter_idle(void)
{
    if (app.radio_ok) {
        pulse_rx_stop();
        cc1101_idle();
    }
    storage_load(app.slot, &app.capture); /* leaves the capture empty on failure */
    describe_capture();
    set_state(STATE_IDLE);
}

static void select_next_slot(void)
{
    app.slot = (app.slot + 1u) % STORAGE_SLOT_COUNT;
    enter_idle();
}

static void erase_slot(void)
{
    if (app.capture.count == 0) {
        enter_idle();
        show_message("Slot is empty");
        return;
    }
    bool ok = storage_erase(app.slot);
    enter_idle();
    if (ok) {
        show_message("Slot %u erased", app.slot + 1);
    } else {
        show_message("Erase failed!");
    }
}

/* ---- Listen and record ------------------------------------------------------ */

/*
 * Is a strong signal on the air right now? Updates app.rssi_dbm.
 *
 * The register is read twice and the weaker reading used: an SPI read that
 * happens to land while the chip is updating the register can return garbage,
 * and one bad sample must not start a recording.
 */
static bool signal_present(void)
{
    int first = cc1101_read_rssi_dbm();
    int second = cc1101_read_rssi_dbm();
    app.rssi_dbm = first < second ? first : second;
    if (app.rssi_dbm > app.rssi_peak_dbm) {
        app.rssi_peak_dbm = app.rssi_dbm;
    }
    return app.rssi_dbm >= CAPTURE_RSSI_THRESHOLD_DBM;
}

static void start_listen(void)
{
    if (!app.radio_ok) {
        show_message("No radio: see wiring");
        return;
    }
    cc1101_set_rx_bandwidth(CAPTURE_RX_BANDWIDTH_HZ); /* the scan may have changed it */
    if (!cc1101_set_frequency(app.freq_hz) || !cc1101_start_rx()) {
        cc1101_idle();
        show_message("Radio RX failed");
        return;
    }
    app.rssi_dbm = -128;
    app.rssi_peak_dbm = -128;
    app.noise_floor_x256 = NOISE_FLOOR_START_DBM * 256;
    set_state(STATE_LISTEN);
}

/* The noise gate's threshold: halfway between quiet air, as measured while
 * listening, and the level that started the recording - but always well
 * below the latter, in case "quiet air" was really the remote, further off. */
static int gate_threshold_dbm(void)
{
    int floor_dbm = (int)(app.noise_floor_x256 / 256);
    int gate_dbm = (floor_dbm + CAPTURE_RSSI_THRESHOLD_DBM) / 2;
    int highest_dbm = CAPTURE_RSSI_THRESHOLD_DBM - CAPTURE_GATE_MARGIN_DB;
    return gate_dbm < highest_dbm ? gate_dbm : highest_dbm;
}

static void start_record(void)
{
    capture_begin(&app.builder, &app.capture, app.freq_hz, CAPTURE_MIN_PULSE_US);
    rssi_gate_init(&app.gate, gate_threshold_dbm(), CAPTURE_GATE_LAG_US);
    app.has_pending = false;
    app.gated = 0;

    /* Start measuring pulses now. Everything before this was noise anyway,
     * which is why listening does not measure at all: it only watches RSSI. */
    pulse_rx_start();

    app.last_signal_ms = now_ms();
    app.keep_count = 1;
    set_state(STATE_RECORD);

    /* Draw once, now. The display is not touched again until recording ends:
     * a refresh blocks for 25 ms, and although the driver keeps collecting
     * pulses meanwhile, we would be blind to the signal ending. */
    render(UI_SCREEN_RECORD);
}

static void step_listen(void)
{
    if (signal_present()) {
        start_record();
        return;
    }
    /* Learn what quiet air reads like here, for the noise gate: a slow
     * running average, moving 1/256 of the way to each new reading. */
    app.noise_floor_x256 += (app.rssi_dbm * 256 - app.noise_floor_x256) / 256;

    if (now_ms() - app.state_entered_ms > LISTEN_TIMEOUT_MS) {
        enter_idle();
        show_message("No signal: stopped");
    }
}

/*
 * Move finished pulses from the driver into the capture. Each ON pulse first
 * goes through the noise gate: if every RSSI reading taken while it lasted
 * was weak, there was no carrier behind it, and it is recorded as more OFF
 * time instead. Returns false once the capture is full.
 */
static bool drain_pulses(void)
{
    /* After a lost pulse the timestamps are off, and the gate could judge
     * the wrong readings: better to keep every pulse than to guess. */
    bool gate_usable = pulse_rx_overruns() == 0;

    for (;;) {
        pulse_t pulse;
        if (app.has_pending) {
            pulse = app.pending;
        } else if (!pulse_rx_pop(&pulse)) {
            return true;
        }

        bool level = pulse.level;
        if (level && gate_usable) {
            if (!rssi_gate_covers(&app.gate, pulse.end_us)) {
                /* No RSSI reading since it ended yet: judge it next time
                 * round, and keep everything after it waiting too. */
                app.pending = pulse;
                app.has_pending = true;
                return true;
            }
            uint32_t start_us = pulse.end_us - pulse.duration_us;
            if (rssi_gate_check(&app.gate, start_us, pulse.end_us) == GATE_NOISE) {
                level = false;
                app.gated++;
            }
        }
        app.has_pending = false;
        if (!capture_add(&app.builder, level, pulse.duration_us)) {
            return false;
        }
    }
}

static void finish_record(void)
{
    uint32_t dropped = pulse_rx_overruns();
    pulse_rx_stop();
    cc1101_idle();
    if (app.has_pending) {
        capture_add(&app.builder, app.pending.level, app.pending.duration_us);
        app.has_pending = false;
    }
    capture_finish(&app.builder, app.keep_count);

    if (app.capture.count < CAPTURE_MIN_SAMPLES) {
        start_listen();
        show_message("Too short, try again");
        return;
    }

    /* Tidy up: keep whole frames only, then see if the bits can be read. */
    unsigned recorded = app.capture.count;
    unsigned kept = frames_trim(&app.capture);
    describe_capture();

    printf("[chirper] recorded %u pulses, gate at %d dBm removed %u noise pulses\n", recorded,
           app.gate.threshold_dbm, app.gated);
    if (kept > 0) {
        printf("[chirper] trimmed to %u whole frames, %u pulses\n", kept,
               (unsigned)app.capture.count);
    } else {
        printf("[chirper] no repeating frames found: kept as recorded\n");
    }
    if (app.decoded_ok) {
        printf("[chirper] decoded: %u-bit code in %u of %u frames\n", app.decoded.bits,
               app.decoded.frames, app.decoded.pieces);
    }
    if (dropped > 0) {
        printf("[chirper] warning: %u pulses dropped while recording\n", (unsigned)dropped);
    }

    set_state(STATE_REVIEW);
    if (app.decoded_ok) {
        show_message("Got a %u-bit code", app.decoded.bits);
    } else {
        show_message("Got %u pulses", (unsigned)app.capture.count);
    }
}

static void step_record(void)
{
    bool full = !drain_pulses();

    uint32_t now = now_ms();
    if (signal_present()) {
        app.last_signal_ms = now;
        /*
         * The carrier is on at this instant, so the pulse in progress is
         * real even though it has not ended (and so has not been stored)
         * yet: that is the +1, plus one more for a pulse still waiting on
         * the gate. Once the remote stops, this number stops growing, and
         * everything recorded after it is the noise that follows.
         */
        app.keep_count = (uint16_t)(app.capture.count + (app.has_pending ? 1u : 0u) + 1u);
    }
    /* Timestamp the reading once it is complete: the RSSI it shows is at
     * least that old, which is the safe direction to be wrong in. */
    rssi_gate_add(&app.gate, time_us_32(), app.rssi_dbm);

    bool gone_quiet = now - app.last_signal_ms > CAPTURE_SILENCE_MS;
    bool too_long = now - app.state_entered_ms > CAPTURE_MAX_MS;
    if (full || gone_quiet || too_long) {
        finish_record();
    }
}

/* ---- Review ----------------------------------------------------------------- */

static void save_capture(void)
{
    bool ok = storage_save(app.slot, &app.capture);
    enter_idle(); /* reloads from flash, so the screen shows what was really stored */
    if (ok) {
        show_message("Saved to slot %u", app.slot + 1);
    } else {
        show_message("Save failed!");
    }
}

/* ---- Menus ------------------------------------------------------------------ */

static void open_menu(void)
{
    app.cursor = 0;
    set_state(STATE_MENU);
}

/* MENU moves down a list, SEND moves up; both wrap around. */
static void move_cursor(unsigned count, bool down)
{
    app.cursor = down ? (app.cursor + 1u) % count : (app.cursor + count - 1u) % count;
    app.redraw = true;
}

static void open_frequency_list(void)
{
    app.cursor = presets_nearest(app.freq_hz);
    set_state(STATE_FREQ);
}

static void choose_frequency(void)
{
    char mhz[16];
    app.freq_hz = presets_hz(app.cursor);
    ui_format_mhz(mhz, sizeof mhz, app.freq_hz);
    enter_idle();
    if (region_tx_allowed(app.freq_hz)) {
        show_message("Tuned to %s", mhz);
    } else {
        show_message("%s: RX only", mhz);
    }
}

static void start_scan(void);

static void menu_select(void)
{
    switch ((menu_item_t)app.cursor) {
    case MENU_FREQUENCY:
        open_frequency_list();
        break;
    case MENU_SCAN:
        start_scan();
        break;
    case MENU_REPLAY:
        app.clean_replay = !app.clean_replay;
        show_message(app.clean_replay ? "Replay clean timing" : "Replay as recorded");
        break;
    case MENU_ERASE:
        erase_slot();
        break;
    case MENU_ITEM_COUNT:
        break;
    }
}

/* ---- Scan ------------------------------------------------------------------- */

static bool radio_can_tune(uint32_t freq_hz)
{
    return cc1101_freq_supported(freq_hz);
}

/* The whole band, from scratch. */
static void start_scan(void)
{
    if (!app.radio_ok) {
        enter_idle();
        show_message("No radio: see wiring");
        return;
    }
    cc1101_set_rx_bandwidth(SCAN_RX_BANDWIDTH_HZ);
    spectrum_init(&app.spectrum, SCAN_LOW_HZ, SCAN_HIGH_HZ - SCAN_LOW_HZ, SCAN_STEPS_PER_COLUMN,
                  radio_can_tune, SPECTRUM_NO_DATA);
    app.zoomed = false;
    set_state(STATE_SCAN);
}

/* A close-up around the strongest signal found so far. */
static void start_zoom(void)
{
    if (!app.spectrum.found) {
        show_message("No signal found yet");
        return;
    }
    /* Start from the background the wide scan measured there, so a remote
     * that is still transmitting stands out on the very first sweep. */
    int background = spectrum_background_dbm(&app.spectrum, app.spectrum.best_column);
    uint32_t centre_hz = app.spectrum.best_hz;

    cc1101_set_rx_bandwidth(SCAN_ZOOM_RX_BANDWIDTH_HZ);
    spectrum_init(&app.spectrum, centre_hz - SCAN_ZOOM_SPAN_HZ / 2u, SCAN_ZOOM_SPAN_HZ, 1,
                  radio_can_tune, background);
    app.zoomed = true;
    app.redraw = true;
}

/* Forget what has been seen (SEND), keeping the same view. */
static void clear_scan(void)
{
    spectrum_t *s = &app.spectrum;
    spectrum_init(s, s->start_hz, s->column_hz * SPECTRUM_COLUMNS, s->steps, s->tunable,
                  SPECTRUM_NO_DATA);
    app.redraw = true;
}

/* CAP in the zoom: listen on the strongest signal, ready to record it. */
static void listen_on_peak(void)
{
    if (!app.spectrum.found) {
        show_message("No signal found yet");
        return;
    }
    /* Round to 10 kHz, the resolution the screen shows. */
    app.freq_hz = (app.spectrum.best_hz + 5000u) / 10000u * 10000u;
    start_listen();
}

static void step_scan(void)
{
    /* Measure for a few milliseconds, then return so that the buttons and
     * the screen get their turn. Each measurement blocks for ~1.4 ms. */
    uint32_t started_us = time_us_32();
    do {
        uint32_t hz = spectrum_next_hz(&app.spectrum);
        if (hz == 0) {
            return; /* nothing tunable in this view */
        }
        spectrum_record(&app.spectrum, cc1101_measure_rssi_dbm(hz, SCAN_SETTLE_US, SCAN_READS));
    } while (time_us_32() - started_us < SCAN_STEP_BUDGET_US);
}

/* ---- Transmit --------------------------------------------------------------- */

/*
 * Replay the capture in view. Every guardrail from docs/03 is in this one
 * function, so it is easy to audit:
 *   - only ever called from a physical button press (see on_button);
 *   - only on a frequency in the region's allow-list;
 *   - at most TX_MAX_BURST_MS per press;
 *   - only if the duty-cycle budget can afford it.
 * The checks are made on exactly what is about to be played (the recording,
 * or its clean copy), never on something else.
 */
static void transmit(void)
{
    if (!app.radio_ok) {
        show_message("No radio: see wiring");
        return;
    }
    if (app.capture.count == 0) {
        show_message("Slot is empty");
        return;
    }
    const capture_t *capture = capture_to_play();

    if (!region_tx_allowed(capture->freq_hz)) {
        show_message("Frequency not allowed");
        return;
    }

    uint32_t burst_ms = capture_total_us(capture) / 1000u + 1u;
    if (burst_ms > TX_MAX_BURST_MS) {
        burst_ms = TX_MAX_BURST_MS;
    }
    uint32_t wait_ms = tx_budget_wait_ms(&app.tx_budget, now_ms(), burst_ms);
    if (wait_ms > 0) {
        show_message("Duty limit: wait %us", (unsigned)((wait_ms + 999u) / 1000u));
        return;
    }
    tx_budget_take(&app.tx_budget, now_ms(), burst_ms);

    app.message[0] = '\0';
    render(UI_SCREEN_SEND);
    led_set(true);

    bool ok = cc1101_set_frequency(capture->freq_hz) && cc1101_start_tx();
    uint32_t played_us = 0;
    if (ok) {
        played_us = pulse_tx_play(capture->samples, capture->count, TX_MAX_BURST_MS * 1000u);
    }
    /* Always return the radio to idle, whether or not the above worked. */
    cc1101_idle();
    led_set(false);

    if (ok) {
        show_message("Sent, %u ms on air", (unsigned)(played_us / 1000u));
    } else {
        show_message("Radio TX failed");
    }
}

/* ---- Buttons ---------------------------------------------------------------- */

static void on_button(button_event_t event)
{
    bool is_long = event.press == PRESS_LONG;
    bool menu = event.button == BUTTON_MENU;
    bool cap = event.button == BUTTON_CAPTURE;
    bool send = event.button == BUTTON_SEND;

    switch (app.state) {
    case STATE_IDLE:
        if (cap) {
            start_listen();
        } else if (send) {
            transmit(); /* one of only two places that can transmit */
        } else if (menu && is_long) {
            open_menu();
        } else if (menu) {
            select_next_slot();
        }
        break;

    case STATE_LISTEN:
    case STATE_RECORD:
        if (menu) {
            enter_idle();
            show_message("Cancelled");
        }
        break;

    case STATE_REVIEW:
        if (cap) {
            save_capture();
        } else if (send) {
            transmit(); /* the other one */
        } else if (menu) {
            enter_idle();
            show_message("Discarded");
        }
        break;

    /* In the menus SEND only moves the highlight up: nothing here transmits. */
    case STATE_MENU:
        if (menu && is_long) {
            enter_idle();
        } else if (menu || send) {
            move_cursor(MENU_ITEM_COUNT, menu);
        } else if (cap) {
            menu_select();
        }
        break;

    case STATE_FREQ:
        if (menu && is_long) {
            app.cursor = MENU_FREQUENCY;
            set_state(STATE_MENU);
        } else if (menu || send) {
            move_cursor(presets_count(), menu);
        } else if (cap) {
            choose_frequency();
        }
        break;

    /* The scan only receives. SEND here clears the picture. */
    case STATE_SCAN:
        if (menu && app.zoomed) {
            start_scan();
        } else if (menu) {
            enter_idle();
        } else if (cap && app.zoomed) {
            listen_on_peak();
        } else if (cap) {
            start_zoom();
        } else if (send) {
            clear_scan();
        }
        break;
    }
}

/* ---- Main loop -------------------------------------------------------------- */

void app_init(void)
{
    led_init();
    buttons_init();
    app.display_ok = ssd1306_init();

    app.radio_ok = cc1101_init();
    if (app.radio_ok) {
        /* Only take over the data pins once the radio is known to be
         * configured: until then the chip itself drives GDO0, and two
         * outputs fighting over one wire is how pins get damaged. */
        pulse_rx_init(PIN_RADIO_GDO2_RX_DATA);
        pulse_tx_init(PIN_RADIO_GDO0_TX_DATA);
    }

    tx_budget_init(&app.tx_budget, TX_DUTY_PERCENT, TX_BUDGET_CAPACITY_MS, now_ms());

    app.freq_hz = CHIRPER_FREQ_HZ;
    app.clean_replay = REPLAY_CLEAN_DEFAULT;
    app.slot = 0;
    enter_idle();
    if (!app.radio_ok) {
        show_message("No radio: see wiring");
    }
}

void app_step(void)
{
    button_event_t event;
    if (buttons_poll(&event)) {
        on_button(event);
    }

    switch (app.state) {
    case STATE_LISTEN:
        step_listen();
        break;
    case STATE_RECORD:
        step_record();
        break;
    case STATE_SCAN:
        step_scan();
        break;
    case STATE_IDLE:
    case STATE_REVIEW:
    case STATE_MENU:
    case STATE_FREQ:
        break;
    }

    uint32_t now = now_ms();

    /* The signed cast makes the comparison survive the millisecond counter
     * wrapping around (after 49 days). */
    if (app.message[0] != '\0' && (int32_t)(now - app.message_until_ms) >= 0) {
        app.message[0] = '\0';
        app.redraw = true;
    }

    /* LED: solid while the receiver is on, a short blink every 2 s otherwise
     * as an "I have not crashed" heartbeat. */
    bool receiving =
        app.state == STATE_LISTEN || app.state == STATE_RECORD || app.state == STATE_SCAN;
    led_set(receiving || (now % 2000u) < 40u);

    if (app.state == STATE_LISTEN && now - app.last_draw_ms >= UI_LISTEN_REFRESH_MS) {
        app.redraw = true; /* keep the signal-strength bar moving */
    }
    if (app.state == STATE_SCAN && now - app.last_draw_ms >= UI_SCAN_REFRESH_MS) {
        app.redraw = true; /* keep the spectrum moving */
    }
    if (app.redraw && app.state != STATE_RECORD) {
        render(screen_for_state());
    }
}

/* ---- Serial console support -------------------------------------------------- */

bool app_is_busy(void)
{
    return app.state == STATE_LISTEN || app.state == STATE_RECORD;
}

const capture_t *app_capture(void)
{
    return &app.capture;
}

const capture_t *app_clean_capture(void)
{
    static capture_t clean;
    if (!app.decoded_ok ||
        decode_synthesize(&app.decoded, replay_frames(), app.capture.freq_hz, &clean) == 0) {
        return NULL;
    }
    return &clean;
}

void app_print_status(void)
{
    /* One per line reads better than clang-format's packed columns. */
    /* clang-format off */
    static const char *const state_names[] = {
        [STATE_IDLE] = "idle",
        [STATE_LISTEN] = "listening",
        [STATE_RECORD] = "recording",
        [STATE_REVIEW] = "reviewing an unsaved capture",
        [STATE_MENU] = "in the menu",
        [STATE_FREQ] = "choosing a frequency",
        [STATE_SCAN] = "scanning",
    };
    /* clang-format on */

    char mhz[16];

    printf("\nChirper status\n");
    printf("  region    %s\n", region_name());
    format_mhz_short(mhz, sizeof mhz, app.freq_hz);
    printf("  listen    %s MHz%s\n", mhz,
           region_tx_allowed(app.freq_hz) ? "" : " (receive only in this region)");
    if (app.radio_ok) {
        printf("  radio     CC1101 found, version 0x%02x\n", cc1101_version());
    } else {
        printf("  radio     NOT WORKING (version register read 0x%02x; 0x00/0xff = no answer,\n"
               "            anything else = config did not read back: check the wiring)\n",
               cc1101_version());
    }
    printf("  capture   by %s\n", pulse_rx_method());
    printf("  display   %s\n", app.display_ok ? "found" : "not found (check wiring / I2C address)");
    printf("  storage   %s\n",
           flash_store_layout_ok() ? "ok" : "DISABLED: firmware image overlaps the storage area");
    printf("  replay    %s\n",
           app.clean_replay ? "clean (re-synthesized when decodable)" : "raw (always as recorded)");
    printf("  state     %s\n", state_names[app.state]);
    printf("  slot      %u of %u\n", app.slot + 1, (unsigned)STORAGE_SLOT_COUNT);
    if (app.capture.count > 0) {
        format_mhz_short(mhz, sizeof mhz, app.capture.freq_hz);
        printf("  capture   %u pulses, %u ms, %u frames, %s MHz\n", (unsigned)app.capture.count,
               (unsigned)(capture_total_us(&app.capture) / 1000u), replay_frames(), mhz);
        if (app.decoded_ok) {
            printf("  code      %u bits, 0x%0*llX, in %u of %u frames\n", app.decoded.bits,
                   (int)((app.decoded.bits + 3u) / 4u), (unsigned long long)app.decoded.code,
                   app.decoded.frames, app.decoded.pieces);
        } else {
            printf("  code      not decodable: SEND plays the recording as is\n");
        }
    } else {
        printf("  capture   none (slot is empty)\n");
    }
    if (app.spectrum.found) {
        format_mhz_short(mhz, sizeof mhz, app.spectrum.best_hz);
        printf("  scan      strongest signal %s MHz, %d dBm\n", mhz, app.spectrum.best_dbm);
    }
}

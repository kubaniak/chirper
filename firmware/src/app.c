#include "app.h"

#include <stdarg.h>
#include <stdio.h>

#include "board.h"
#include "buttons.h"
#include "cc1101.h"
#include "config.h"
#include "led.h"
#include "pico/stdlib.h"
#include "pulse_rx.h"
#include "pulse_tx.h"
#include "region.h"
#include "ssd1306.h"
#include "storage.h"
#include "tx_budget.h"
#include "ui.h"

typedef enum {
    STATE_IDLE,   /* browsing slots; radio off */
    STATE_LISTEN, /* receiver on, waiting for a strong signal */
    STATE_RECORD, /* signal present, collecting pulses */
    STATE_REVIEW, /* holding a fresh capture that is not saved yet */
} state_t;

/* Everything the app remembers, in one place. `static` = private to this file. */
static struct {
    state_t state;
    uint32_t state_entered_ms;

    bool radio_ok;
    bool display_ok;

    unsigned slot;
    /* IDLE: a copy of what is stored in the selected slot (count 0 = empty).
     * RECORD / REVIEW: the new capture. One buffer serves both, saving 1 KB. */
    capture_t capture;

    /* Recording */
    capture_builder_t builder;
    uint32_t last_signal_ms; /* last time the signal was above the threshold */
    uint16_t keep_count;     /* samples known to belong to the signal, not noise */
    int rssi_dbm;            /* latest reading */
    int rssi_peak_dbm;       /* strongest reading since the last screen refresh */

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

/* ---- Screen ----------------------------------------------------------------- */

static void render(ui_screen_t screen)
{
    ui_view_t view = {
        .screen = screen,
        .freq_hz = CHIRPER_FREQ_HZ,
        .slot = app.slot,
        .slot_count = STORAGE_SLOT_COUNT,
        .pulse_count = app.capture.count,
        .duration_ms = capture_total_us(&app.capture) / 1000u,
        .rssi_dbm = app.rssi_peak_dbm,
        .rssi_threshold_dbm = CAPTURE_RSSI_THRESHOLD_DBM,
        .message = app.message[0] != '\0' ? app.message : NULL,
    };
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
    if (!cc1101_set_frequency(CHIRPER_FREQ_HZ) || !cc1101_start_rx()) {
        cc1101_idle();
        show_message("Radio RX failed");
        return;
    }
    pulse_rx_start();
    app.rssi_dbm = -128;
    app.rssi_peak_dbm = -128;
    set_state(STATE_LISTEN);
}

static void start_record(void)
{
    capture_begin(&app.builder, &app.capture, CHIRPER_FREQ_HZ, CAPTURE_MIN_PULSE_US);
    app.last_signal_ms = now_ms();
    app.keep_count = 1;
    set_state(STATE_RECORD);

    /* Draw once, now. The display is not touched again until recording ends:
     * a refresh blocks for 25 ms, and although the interrupt keeps collecting
     * pulses meanwhile, we would be blind to the signal ending. */
    render(UI_SCREEN_RECORD);
}

static void step_listen(void)
{
    /*
     * With no signal on the air, the receiver turns its gain all the way up
     * and the data pin chatters with random noise. That is normal. Throw it
     * away until the signal strength says something real is there.
     */
    pulse_t noise;
    while (pulse_rx_pop(&noise)) {
    }

    if (signal_present()) {
        start_record();
    } else if (now_ms() - app.state_entered_ms > LISTEN_TIMEOUT_MS) {
        enter_idle();
        show_message("No signal: stopped");
    }
}

static void finish_record(void)
{
    uint32_t dropped = pulse_rx_overruns();
    pulse_rx_stop();
    cc1101_idle();
    capture_finish(&app.builder, app.keep_count);

    if (app.capture.count < CAPTURE_MIN_SAMPLES) {
        start_listen();
        show_message("Too short, try again");
        return;
    }
    if (dropped > 0) {
        printf("[chirper] warning: %u pulses dropped while recording\n", (unsigned)dropped);
    }
    set_state(STATE_REVIEW);
    show_message("Got %u pulses", (unsigned)app.capture.count);
}

static void step_record(void)
{
    bool full = false;
    pulse_t pulse;
    while (pulse_rx_pop(&pulse)) {
        if (!capture_add(&app.builder, pulse.level, pulse.duration_us)) {
            full = true;
            break;
        }
    }

    uint32_t now = now_ms();
    if (signal_present()) {
        app.last_signal_ms = now;
        /*
         * The carrier is on at this instant, so the ON pulse in progress is
         * real even though it has not ended (and so has not been stored) yet:
         * that is the +1. Once the remote stops, this number stops growing,
         * and everything recorded after it is the noise that follows.
         */
        app.keep_count = (uint16_t)(app.capture.count + 1u);
    }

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

/* ---- Transmit --------------------------------------------------------------- */

/*
 * Replay the capture in view. Every guardrail from docs/03 is in this one
 * function, so it is easy to audit:
 *   - only ever called from a physical button press (see on_button);
 *   - only on a frequency in the region's allow-list;
 *   - at most TX_MAX_BURST_MS per press;
 *   - only if the duty-cycle budget can afford it.
 */
static void transmit(void)
{
    const capture_t *capture = &app.capture;

    if (!app.radio_ok) {
        show_message("No radio: see wiring");
        return;
    }
    if (capture->count == 0) {
        show_message("Slot is empty");
        return;
    }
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

    switch (app.state) {
    case STATE_IDLE:
        if (event.button == BUTTON_CAPTURE) {
            start_listen();
        } else if (event.button == BUTTON_SEND) {
            transmit();
        } else if (event.button == BUTTON_MENU && is_long) {
            erase_slot();
        } else if (event.button == BUTTON_MENU) {
            select_next_slot();
        }
        break;

    case STATE_LISTEN:
    case STATE_RECORD:
        if (event.button == BUTTON_MENU) {
            enter_idle();
            show_message("Cancelled");
        }
        break;

    case STATE_REVIEW:
        if (event.button == BUTTON_CAPTURE) {
            save_capture();
        } else if (event.button == BUTTON_SEND) {
            transmit();
        } else if (event.button == BUTTON_MENU) {
            enter_idle();
            show_message("Discarded");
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
    case STATE_IDLE:
    case STATE_REVIEW:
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
    bool receiving = app.state == STATE_LISTEN || app.state == STATE_RECORD;
    led_set(receiving || (now % 2000u) < 40u);

    if (app.state == STATE_LISTEN && now - app.last_draw_ms >= UI_LISTEN_REFRESH_MS) {
        app.redraw = true; /* keep the signal-strength bar moving */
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

void app_print_status(void)
{
    static const char *const state_names[] = {
        [STATE_IDLE] = "idle",
        [STATE_LISTEN] = "listening",
        [STATE_RECORD] = "recording",
        [STATE_REVIEW] = "reviewing an unsaved capture",
    };

    printf("\nChirper status\n");
    printf("  region    %s, %u.%02u MHz\n", region_name(), (unsigned)(CHIRPER_FREQ_HZ / 1000000u),
           (unsigned)(CHIRPER_FREQ_HZ % 1000000u / 10000u));
    if (!region_tx_allowed(CHIRPER_FREQ_HZ)) {
        printf("            NOT in the region's allow-list: transmit is disabled\n");
    }
    if (app.radio_ok) {
        printf("  radio     CC1101 found, version 0x%02x\n", cc1101_version());
    } else {
        printf("  radio     NOT WORKING (version register read 0x%02x; 0x00/0xff = no answer,\n"
               "            anything else = config did not read back: check the wiring)\n",
               cc1101_version());
    }
    printf("  display   %s\n", app.display_ok ? "found" : "not found (check wiring / I2C address)");
    printf("  storage   %s\n",
           flash_store_layout_ok() ? "ok" : "DISABLED: firmware image overlaps the storage area");
    printf("  state     %s\n", state_names[app.state]);
    printf("  slot      %u of %u\n", app.slot + 1, (unsigned)STORAGE_SLOT_COUNT);
    if (app.capture.count > 0) {
        printf("  capture   %u pulses, %u ms\n", (unsigned)app.capture.count,
               (unsigned)(capture_total_us(&app.capture) / 1000u));
    } else {
        printf("  capture   none (slot is empty)\n");
    }
}

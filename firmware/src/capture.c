#include "capture.h"

uint32_t capture_total_us(const capture_t *capture)
{
    uint32_t total = 0;
    for (uint16_t i = 0; i < capture->count; i++) {
        total += capture->samples[i];
    }
    return total;
}

void capture_begin(capture_builder_t *builder, capture_t *capture, uint32_t freq_hz,
                   uint16_t min_pulse_us)
{
    builder->capture = capture;
    builder->min_pulse_us = min_pulse_us;
    capture->freq_hz = freq_hz;
    capture->count = 0;
}

/* Make the most recent sample longer, clipping at what 16 bits can hold. */
static void extend_last(capture_t *capture, uint32_t extra_us)
{
    uint32_t extended = capture->samples[capture->count - 1] + extra_us;
    if (extended > CAPTURE_MAX_DURATION_US) {
        extended = CAPTURE_MAX_DURATION_US;
    }
    capture->samples[capture->count - 1] = (uint16_t)extended;
}

bool capture_add(capture_builder_t *builder, bool level, uint32_t duration_us)
{
    capture_t *capture = builder->capture;
    bool is_glitch = duration_us < builder->min_pulse_us;

    if (capture->count == 0) {
        /* A capture starts at the first real ON pulse. */
        if (!level || is_glitch) {
            return true;
        }
    } else {
        /* Index 0 is ON, 1 is OFF, ... so the last stored sample is ON
         * exactly when the count is odd. */
        bool last_level = (capture->count % 2u) == 1u;

        /*
         * Glitch removal, in one rule: a pulse extends the previous sample
         * instead of starting a new one if it is too short to be real, OR if
         * it has the same level as the previous sample.
         *
         * Why that works: suppose a 400 us ON pulse is split by a 20 us
         * dropout. We are fed ON 200, OFF 20, ON 180.
         *   ON 200  -> stored as a new sample
         *   OFF 20  -> too short: added to the ON sample (now 220)
         *   ON 180  -> same level as the last sample: added to it (now 400)
         * and the pulse is whole again.
         */
        if (is_glitch || level == last_level) {
            extend_last(capture, duration_us);
            return true;
        }
    }

    if (capture->count >= CAPTURE_MAX_SAMPLES) {
        return false;
    }
    if (duration_us > CAPTURE_MAX_DURATION_US) {
        duration_us = CAPTURE_MAX_DURATION_US;
    }
    capture->samples[capture->count] = (uint16_t)duration_us;
    capture->count++;
    return true;
}

void capture_finish(capture_builder_t *builder, uint16_t keep_count)
{
    capture_t *capture = builder->capture;

    if (capture->count > keep_count) {
        capture->count = keep_count;
    }
    /* An even count means the last sample is an OFF: drop it. */
    if (capture->count > 0 && (capture->count % 2u) == 0u) {
        capture->count--;
    }
}

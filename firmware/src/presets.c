#include "presets.h"

/*
 * Lowest to highest. All are inside the CC1101's tuning range, but a module
 * is built (its antenna and matching parts) for one band: a 433 MHz module
 * hears 315 MHz poorly and 868 MHz hardly at all.
 */
static const uint32_t presets[] = {
    300000000u, /* older US garage openers */
    303875000u, /* US ceiling fans, garage openers */
    310000000u, /* US garage openers */
    315000000u, /* the usual US remote frequency */
    318000000u, /* US alarm sensors */
    390000000u, /* US garage openers */
    418000000u, /* UK remotes */
    433420000u, /* EU remotes, often "433.42" */
    433920000u, /* the usual EU (and common US) remote frequency */
    434420000u, /* EU remotes */
    868350000u, /* EU 868 MHz band: needs an 868 MHz module */
    915000000u, /* US 915 MHz band: needs a 915 MHz module */
};

#define PRESET_COUNT (sizeof presets / sizeof presets[0])

unsigned presets_count(void)
{
    return PRESET_COUNT;
}

uint32_t presets_hz(unsigned index)
{
    return index < PRESET_COUNT ? presets[index] : presets[0];
}

unsigned presets_nearest(uint32_t freq_hz)
{
    unsigned best = 0;
    uint32_t best_distance = UINT32_MAX;
    for (unsigned i = 0; i < PRESET_COUNT; i++) {
        uint32_t distance = presets[i] > freq_hz ? presets[i] - freq_hz : freq_hz - presets[i];
        if (distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }
    return best;
}

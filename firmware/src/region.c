#include "region.h"

#include <stddef.h>

typedef struct {
    uint32_t low_hz;
    uint32_t high_hz;
} band_t;

#if defined(CHIRPER_REGION_US)

/* FCC Part 15: the two customary remote-control frequencies (15.231) and the
 * 902-928 MHz ISM band (15.249). */
static const char name[] = "US";
static const band_t bands[] = {
    {314900000u, 315100000u},
    {433820000u, 434020000u},
    {902000000u, 928000000u},
};

#else /* CHIRPER_REGION_EU is the default */

/* ETSI EN 300 220 short-range device bands. */
static const char name[] = "EU";
static const band_t bands[] = {
    {433050000u, 434790000u},
    {868000000u, 868600000u},
};

#endif

const char *region_name(void)
{
    return name;
}

bool region_tx_allowed(uint32_t freq_hz)
{
    for (size_t i = 0; i < sizeof bands / sizeof bands[0]; i++) {
        if (freq_hz >= bands[i].low_hz && freq_hz <= bands[i].high_hz) {
            return true;
        }
    }
    return false;
}

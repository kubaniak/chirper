#include "cc1101_calc.h"
#include "presets.h"
#include "test.h"

void test_presets(void)
{
    CHECK(presets_count() >= 8);

    for (unsigned i = 0; i < presets_count(); i++) {
        /* Every preset must be one the radio can actually tune... */
        CHECK(cc1101_freq_supported(presets_hz(i)));
        /* ...and the list must be in order, for the menu. */
        if (i > 0) {
            CHECK(presets_hz(i) > presets_hz(i - 1));
        }
    }

    /* The default build frequency is in the list. */
    CHECK_EQ(presets_hz(presets_nearest(433920000u)), 433920000u);
    CHECK_EQ(presets_hz(presets_nearest(315000000u)), 315000000u);
    /* A scan result lands on the closest one. */
    CHECK_EQ(presets_hz(presets_nearest(433890000u)), 433920000u);
    CHECK_EQ(presets_hz(presets_nearest(0)), presets_hz(0));
    CHECK_EQ(presets_hz(presets_nearest(4000000000u)), presets_hz(presets_count() - 1));
    /* Out of range is harmless. */
    CHECK_EQ(presets_hz(presets_count()), presets_hz(0));
}

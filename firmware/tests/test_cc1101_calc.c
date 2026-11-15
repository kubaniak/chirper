#include "cc1101_calc.h"
#include "test.h"

void test_cc1101_calc(void)
{
    /* Frequency words for a 26 MHz crystal. The first is the famous one: you
     * will find "0x10, 0xB0, 0x71" in every 433.92 MHz CC1101 example. Check
     * the others by hand: word = freq * 65536 / 26000000, rounded. */
    CHECK_EQ(cc1101_freq_to_word(433920000u), 0x10B071);
    CHECK_EQ(cc1101_freq_to_word(315000000u), 0x0C1D8A);
    CHECK_EQ(cc1101_freq_to_word(868300000u), 0x21656A);
    CHECK_EQ(cc1101_freq_to_word(915000000u), 0x23313B);

    /* Band edges. */
    CHECK(cc1101_freq_supported(300000000u));
    CHECK(cc1101_freq_supported(433920000u));
    CHECK(cc1101_freq_supported(928000000u));
    CHECK(!cc1101_freq_supported(299999999u));
    CHECK(!cc1101_freq_supported(370000000u)); /* in the gap between bands */
    CHECK(!cc1101_freq_supported(500000000u));
    CHECK(!cc1101_freq_supported(2400000000u));

    /* RSSI: the datasheet's formula, including the two's-complement wrap. */
    CHECK_EQ(cc1101_rssi_to_dbm(0), -74);
    CHECK_EQ(cc1101_rssi_to_dbm(40), -54);   /* 40 / 2 - 74 */
    CHECK_EQ(cc1101_rssi_to_dbm(127), -11);  /* strongest positive value */
    CHECK_EQ(cc1101_rssi_to_dbm(128), -138); /* -128 / 2 - 74 */
    CHECK_EQ(cc1101_rssi_to_dbm(216), -94);  /* -40 / 2 - 74: a typical noise floor */

    /* One power code per band. */
    CHECK_EQ(cc1101_pa_code_0dbm(315000000u), 0x51);
    CHECK_EQ(cc1101_pa_code_0dbm(433920000u), 0x60);
    CHECK_EQ(cc1101_pa_code_0dbm(868300000u), 0x50);
    CHECK_EQ(cc1101_pa_code_0dbm(915000000u), 0x8E);
}

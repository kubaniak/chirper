#include <string.h>

#include "region.h"
#include "test.h"

/* The tests are built for the default region, EU. */
void test_region(void)
{
    CHECK(strcmp(region_name(), "EU") == 0);

    CHECK(region_tx_allowed(433920000u)); /* the usual remote frequency */
    CHECK(region_tx_allowed(433050000u)); /* band edges are inclusive */
    CHECK(region_tx_allowed(434790000u));
    CHECK(region_tx_allowed(868300000u));

    CHECK(!region_tx_allowed(433049999u)); /* 1 Hz below the band */
    CHECK(!region_tx_allowed(434790001u));
    CHECK(!region_tx_allowed(315000000u)); /* a US frequency: not allowed in the EU */
    CHECK(!region_tx_allowed(915000000u));
    CHECK(!region_tx_allowed(0u));
}

#include <string.h>

#include "crc32.h"
#include "test.h"

void test_crc32(void)
{
    /* The standard check value: every correct CRC-32 gives this for "123456789". */
    const char *check = "123456789";
    CHECK_EQ(crc32_update(0, check, strlen(check)), 0xCBF43926u);

    CHECK_EQ(crc32_update(0, "", 0), 0);

    /* Feeding the data in two pieces must give the same answer as in one. */
    uint32_t in_pieces = crc32_update(0, "1234", 4);
    in_pieces = crc32_update(in_pieces, "56789", 5);
    CHECK_EQ(in_pieces, 0xCBF43926u);

    /* A single flipped bit changes the result. */
    CHECK(crc32_update(0, "123456788", 9) != 0xCBF43926u);
}

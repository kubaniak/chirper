#include "test.h"

int test_checks;
int test_failures;

#define RUN(test)                                                                                  \
    do {                                                                                           \
        int failures_before = test_failures;                                                       \
        test();                                                                                    \
        printf("  %-18s %s\n", #test, test_failures == failures_before ? "ok" : "FAILED");         \
    } while (0)

int main(void)
{
    printf("Chirper host tests\n");
    RUN(test_capture);
    RUN(test_cc1101_calc);
    RUN(test_crc32);
    RUN(test_debounce);
    RUN(test_decode);
    RUN(test_frames);
    RUN(test_framebuffer);
    RUN(test_presets);
    RUN(test_region);
    RUN(test_rssi_gate);
    RUN(test_spectrum);
    RUN(test_storage);
    RUN(test_tx_budget);
    RUN(test_ui);

    printf("%d checks, %d failed\n", test_checks, test_failures);
    return test_failures == 0 ? 0 : 1;
}

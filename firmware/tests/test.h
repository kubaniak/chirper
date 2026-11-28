/*
 * test.h - the world's smallest unit-test framework.
 *
 * A test is a function full of CHECKs. A CHECK that fails prints where and
 * why, and the run carries on so you see every failure at once.
 */
#ifndef TEST_H
#define TEST_H

#include <stdio.h>

extern int test_checks;
extern int test_failures;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        test_checks++;                                                                             \
        if (!(condition)) {                                                                        \
            test_failures++;                                                                       \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
        }                                                                                          \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                 \
    do {                                                                                           \
        long long actual_ = (long long)(actual);                                                   \
        long long expected_ = (long long)(expected);                                               \
        test_checks++;                                                                             \
        if (actual_ != expected_) {                                                                \
            test_failures++;                                                                       \
            printf("    FAIL %s:%d: %s is %lld, expected %lld\n", __FILE__, __LINE__, #actual,     \
                   actual_, expected_);                                                            \
        }                                                                                          \
    } while (0)

/* One function per test file; test_main.c calls them all. */
void test_capture(void);
void test_cc1101_calc(void);
void test_crc32(void);
void test_debounce(void);
void test_decode(void);
void test_frames(void);
void test_framebuffer(void);
void test_presets(void);
void test_region(void);
void test_rssi_gate(void);
void test_spectrum(void);
void test_storage(void);
void test_tx_budget(void);
void test_ui(void);

#endif /* TEST_H */

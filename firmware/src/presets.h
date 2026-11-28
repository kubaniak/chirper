/*
 * presets.h - the frequencies offered by the frequency menu.
 *
 * Remotes cluster on a handful of customary frequencies. The menu offers
 * those; the scan (SCAN in the menu) finds anything in between.
 *
 * Choosing a frequency only changes where Chirper *listens*. Whether it may
 * transmit there is a separate question, answered by region_tx_allowed() at
 * the moment of sending, so the menu cannot be used to get around it. Most
 * entries are receive-only in any one region.
 *
 * Pure data, no hardware: tested by tests/test_presets.c.
 */
#ifndef PRESETS_H
#define PRESETS_H

#include <stdint.h>

unsigned presets_count(void);
uint32_t presets_hz(unsigned index);

/* The index of the preset closest to freq_hz. */
unsigned presets_nearest(uint32_t freq_hz);

#endif /* PRESETS_H */

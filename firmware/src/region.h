/*
 * region.h - which frequencies this build is allowed to transmit on.
 *
 * Chirper refuses to transmit outside a short allow-list of license-free
 * remote-control bands for the region chosen at build time
 * (cmake -DCHIRPER_REGION=EU or US). This is a guardrail, not legal advice:
 * see docs/03-legal-and-ethics.md and check your own country's rules.
 */
#ifndef REGION_H
#define REGION_H

#include <stdbool.h>
#include <stdint.h>

/* "EU" or "US". */
const char *region_name(void);

/* True if freq_hz lies inside one of the region's allowed bands. */
bool region_tx_allowed(uint32_t freq_hz);

#endif /* REGION_H */

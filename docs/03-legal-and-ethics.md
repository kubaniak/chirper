# 03 — Legal and ethical ground rules

This is not legal advice. Radio rules differ by country; check yours before transmitting.

## Receiving

Listening to your own devices on ISM bands is fine essentially everywhere. Do not capture,
store, or share other people's transmissions.

## Transmitting

- **Stay in a license-free band for your region.** EU: 433.05–434.79 MHz and 868 MHz SRD
  bands (ETSI EN 300 220). US: 315 / 433.92 MHz periodic operation under FCC Part 15.231,
  902–928 MHz under Part 15.247/15.249. Other regions differ.
- **Respect power and duty-cycle limits** (e.g. 10 mW ERP and 10 % duty cycle on EU 433 MHz).
  Use the bare module at modest power settings; no external amplifier.
- **Use a matched antenna** and keep transmissions short.
- Home-built transmitters are not type-approved. Keep tests brief, low power, on the bench.

## What this device is used on

- Devices **you own**: your own doorbell, your own 433 MHz sockets, your own weather sensor,
  a spare fixed-code remote bought for the purpose.
- Never: someone else's gate, garage, car, alarm, or any system you lack permission to test.
- Rolling-code and encrypted systems are out of scope for this project. Replaying against
  them is both pointless as a lesson and can desynchronise a legitimate remote.
- Never transmit near safety-critical receivers (medical, aviation, emergency services).

## Engineering guardrails built into the firmware

Good intentions are easier to keep when the device helps. Each rule above that firmware can
enforce, it does, and each lives in one small, readable place:

| Guardrail | How | Where |
|-----------|-----|-------|
| Transmit needs a finger | `transmit()` is only reachable from a physical SEND press. The serial console is read-only. One press sends one burst; holding the button does not repeat it. | `on_button` in [app.c](../firmware/src/app.c), [console.c](../firmware/src/console.c) |
| Frequency allow-list | A capture is only transmitted if its frequency is inside the build's regional band list. | [region.c](../firmware/src/region.c) |
| Low, fixed power | About 0 dBm (1 mW), a tenth of the EU 433 MHz limit. There is no setting to raise it. | `cc1101_pa_code_0dbm` in [cc1101_calc.h](../firmware/drivers/cc1101_calc.h) |
| Burst length cap | At most 2 seconds on air per press. | `TX_MAX_BURST_MS` in [config.h](../firmware/include/config.h) |
| Duty-cycle cap | A token bucket limits on-air time to 10 % in the long run. When it runs out, SEND shows `Duty limit: wait Ns`. | [tx_budget.c](../firmware/src/tx_budget.c) |
| Short reach on receive | Recording only triggers on a strong signal (−60 dBm, roughly within a metre), so Chirper does not pick up the neighbours' devices. | `CAPTURE_RSSI_THRESHOLD_DBM` in [config.h](../firmware/include/config.h) |
| Carrier always ends off | Playback appends a final "off", and the radio is returned to idle even if something failed. | [pulse_tx.c](../firmware/drivers/pulse_tx.c), `transmit()` |

The allow-list and duty-cycle logic are covered by host tests
(`tests/test_region.c`, `tests/test_tx_budget.c`), including a simulated hour of someone
hammering the SEND button.

These are guardrails, not guarantees. They are in source code you can edit, and the firmware
cannot know what a signal is *for* or whose receiver is listening. That part stays with you.

### What the firmware deliberately does not have

- No signal database, no protocol decoders that "know" commercial products.
- No brute-forcing or code generation: it can only send what it has just heard, unchanged.
- No handling of rolling codes. A replayed rolling-code frame is rejected by the receiver, and
  nothing here tries to get around that.
- No jamming, no continuous-carrier mode.

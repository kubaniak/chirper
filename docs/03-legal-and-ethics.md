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
| Frequency allow-list | A capture is only transmitted if its frequency is inside the build's regional band list. The frequency menu and the scan change only where Chirper *listens*; the check happens at the moment of sending, on the frequency the capture was recorded on. The menu labels each frequency `TX ok` or `RX only`. | [region.c](../firmware/src/region.c), `transmit()` |
| Low, fixed power | About 0 dBm (1 mW), a tenth of the EU 433 MHz limit. There is no setting to raise it. | `cc1101_pa_code_0dbm` in [cc1101_calc.h](../firmware/drivers/cc1101_calc.h) |
| Burst length cap | At most 2 seconds on air per press. | `TX_MAX_BURST_MS` in [config.h](../firmware/include/config.h) |
| Duty-cycle cap | A token bucket limits on-air time to 10 % in the long run. When it runs out, SEND shows `Duty limit: wait Ns`. | [tx_budget.c](../firmware/src/tx_budget.c) |
| Short reach on receive | Recording only triggers on a strong signal (−60 dBm, roughly within a metre), so Chirper does not pick up the neighbours' devices. | `CAPTURE_RSSI_THRESHOLD_DBM` in [config.h](../firmware/include/config.h) |
| Carrier always ends off | Playback appends a final "off", and the radio is returned to idle even if something failed. | [pulse_tx.c](../firmware/drivers/pulse_tx.c), `transmit()` |
| Clean replay sends the same bits | Re-synthesis rebuilds a capture from the bits it decoded *from that capture*, with averaged timing. There is no way to enter, edit or generate a code, and a host test checks that decoding the rebuilt copy gives back exactly the bits heard. Every guardrail above is applied to the copy actually played. | [decode.h](../firmware/src/decode.h), `capture_to_play()`, `tests/test_decode.c` |
| The scan only receives | The band scan measures signal strength and nothing else: no transmitting, no recording, no decoding, nothing stored. | `cc1101_measure_rssi_dbm` in [cc1101.c](../firmware/drivers/cc1101.c) |

The allow-list, duty-cycle and re-synthesis logic are covered by host tests
(`tests/test_region.c`, `tests/test_tx_budget.c`, `tests/test_decode.c`), including a
simulated hour of someone hammering the SEND button.

### About the scan

The scan covers 300–464 MHz, which is far more than the remote-control bands: in most
countries parts of it belong to other services (in Europe, for example, emergency-service
radio sits around 380–400 MHz). Chirper only measures how much energy is on each frequency,
which shows *that* something is transmitting, not *what* it says. Recording still needs a
signal within about a metre (the −60 dBm trigger), and transmitting stays limited to the
allow-list. Use the scan to find your own remote's frequency, and leave other people's
transmissions alone, as for receiving in general.

These are guardrails, not guarantees. They are in source code you can edit, and the firmware
cannot know what a signal is *for* or whose receiver is listening. That part stays with you.

### What the firmware deliberately does not have

- No signal database, no protocol decoders that "know" commercial products. The one decoder
  reads generic short/long pulse widths and knows nothing about who made the remote.
- No brute-forcing or code generation: it can only send what it has heard, either as recorded
  or re-timed with exactly the same bits.
- No handling of rolling codes. A replayed rolling-code frame is rejected by the receiver, and
  nothing here tries to get around that.
- No jamming, no continuous-carrier mode.

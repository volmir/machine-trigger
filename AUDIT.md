# Firmware review

Baseline: commit [3439742](https://github.com/volmir/machine-trigger/commit/3439742db08fe0ae1f21cdf1b0715deac627429d)
(2020-12-01), including the original sketch, wiring drawing and MIT license.

## Confirmed defects in the historical sketch

| Priority | Finding | Correction |
| --- | --- | --- |
| High | On D11 → D5 reversal, D5 went HIGH before D11 went LOW; both HIGH for 100 ms. | Both outputs LOW before each direction change and a nonblocking 100 ms dead time. |
| High | Keeping the start/stop button LOW toggled the motion flag every 300 ms. | Debounced start and release; a new press stops once, not repeatedly. |
| High | A continuously HIGH sensor toggled direction every 800 ms even without a new endpoint. | Filtered release/activation sequence; fault if the sensor does not clear or an endpoint occurs too early. |
| High | No maximum travel time if a sensor fails LOW or no endpoint is encountered. | Configurable operational watchdog, default 60 seconds; zero explicitly inhibits starting. |
| Medium | delay(100) blocked the button during direction changes. | Nonblocking state machine; stop cancels pending direction. |
| Medium | Button press at power-up could start motion after 300 ms; stop/restart retained implicit direction state. | Release/new press required; deterministic initial direction from any position. |
| Medium | Schematic relay numbers and variable names disagreed. | Name commands by direction, preserving D5/D11. |

Unsigned elapsed-time subtraction already worked across millis() rollover in
the historical code. The revised implementation preserves that property using
explicit uint32_t values and tests wraparound.

## Verified

Native C++11 compilation (warnings treated as errors) and tests using the actual
sketch with a fake Arduino API. Checks include held/bouncing buttons, startup
inhibition with an explicit zero timeout, sensor glitches, repeated reversals and dead time at each GPIO
write, stopping while moving or during dead time, a stuck HIGH sensor,
premature endpoints, early arrival during the initial partial stroke, restart from mid-stroke, unsettled sensor at startup, reset during motion, clock wrap, maximum travel timeout,
fault LED indication without energizing the relays, and a deterministic 100,000-iteration noisy-input test.

## Remaining hardware checks

- Confirm the D5/D11 physical directions; starting from any position is
  supported, but the single sensor cannot establish absolute location or
  guarantee that an initial command moves away from an already active endpoint.
- Confirm the exact sensor type, voltage range and compatible electrical
  interface. The original drawing and representative SN04-N2 datasheet differ.
- Validate the provisional 60-second timeout for the actual adjustment range;
  confirm sensor release, debounce and relay/hydraulic switching times.
- Verify relay contacts, coil/valve behavior and de-energized stopping state;
  software GPIO mutual exclusion is not hardware interlocking.
- Ensure independent, suitably designed emergency stop and overtravel protection.
- Perform Nano/AVR compilation and bench tests with actuator energy isolated,
  then have the full electrical and hydraulic system assessed before service.

No hardware or AVR build was available during this review. The revised firmware
is a proposed replacement, not a claim that the actual machine is safe.

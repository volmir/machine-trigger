# Machine Trigger — universal reciprocating motion controller

[Русская документация](README.ru.md) · [MIT License](LICENSE)

**A universal controller for cyclic switching of two mutually exclusive outputs
in response to a sensor signal, regardless of the actuator's physical operating
principle.**

Arduino firmware provides automatic back-and-forth motion between two travel
endpoints: a shared endpoint signal triggers direction reversal, and a momentary
button starts or stops the cycle. No position measurement, homing, or speed regulation
is required by the controller.

Applications include grinding and milling table feeds, linear traverses,
reciprocating mechanisms and cycling/test rigs. A suitable external drive
interface is required; the controller does not directly drive a motor, valve
or power load. It is not a full CNC or safety controller.

## Connections

![Functional connection diagram](docs/wiring.svg)

The default pinout and levels match the original Arduino Nano installation.

| Arduino Nano pin | Function | Default |
| --- | --- | --- |
| D2 | Shared endpoint signal | INPUT_PULLUP, active HIGH |
| D3 | Momentary start/stop button | INPUT_PULLUP, pressed LOW |
| D5 | Direction A (initial direction) | Active HIGH |
| D11 | Direction B | Active HIGH |
| D13 | Status LED | Steady: running; blinking: fault; off: stopped |

Use a compatible sensor interface that produces a stable activation at each
endpoint and releases between endpoints. The software accepts one logical
endpoint input, not two independent endstop channels. Different electrical
interfaces, relay modules or direction drivers may require adaptation.
Only connect signals compatible with the board's input voltage and output
current ratings. The direction outputs must command an external driver or
interface; they are not power outputs.

## How it works

1. After power-up the controller is stopped. A held button cannot start it.
2. A fresh press starts direction A from any position; a stable endpoint level
   (active or inactive) is accepted. No homing is required.
3. At an endpoint, after the 10 ms input filter, the current direction is
   switched off. Both commands stay inactive for 100 ms before the opposite
   direction is enabled.
4. The endpoint input must become inactive before another activation is
   accepted. The initial partial stroke may be shorter than the minimum
   reversal interval. Subsequent commands must be at least 800 ms apart.
   This interval includes the 100 ms dead time and is not an extra endpoint dwell.
5. The cycle repeats until the button is pressed again or a fault is detected.
   After release of the start button, the next press stops immediately in
   software, including during the dead time.
6. A stuck active input, an unexpectedly early activation, or exceeding the
   maximum travel time latches a fault and commands both outputs inactive.
   The LED blinks. Reset only after investigating the cause.

The firmware only switches direction commands. The physical pause, stopping
distance, and achievable stroke duration depend on the actuator and mechanics.
The single endpoint signal cannot identify the physical end or establish an
absolute position.

## Configuration and build

Open [machine_trigger/machine_trigger.ino](machine_trigger/machine_trigger.ino)
in Arduino IDE, select the board and processor (originally Arduino Nano).
No third-party Arduino libraries are required. The defaults are usable without
editing the firmware for a compatible setup.

All wiring and timing settings are in [config.h](machine_trigger/config.h).

| Setting | Default | Meaning |
| --- | ---: | --- |
| SENSOR_PIN | D2 | Shared endpoint input |
| BUTTON_PIN | D3 | Momentary active-low button |
| DIRECTION_A_PIN | D5 | First direction on each start |
| DIRECTION_B_PIN | D11 | Opposite direction |
| MACHINE_SENSOR_ACTIVE_LEVEL | HIGH | Configurable HIGH/LOW |
| MACHINE_OUTPUT_ACTIVE_LEVEL | HIGH | Configurable HIGH/LOW for both direction outputs |
| BUTTON_DEBOUNCE_MS | 30 ms | Start and rearming filter |
| SENSOR_DEBOUNCE_MS | 10 ms | Endpoint filter |
| RELAY_DEAD_TIME_MS | 100 ms | Both direction outputs inactive before enabling one |
| MIN_REVERSAL_INTERVAL_MS | 800 ms | Minimum time between direction commands, except initial partial stroke |
| SENSOR_RELEASE_TIMEOUT_MS | 800 ms | Maximum time to release the endpoint after energizing a direction |
| MACHINE_MAX_STROKE_MS | 120,000 ms (120 s) | Operational timeout for one travel stroke; zero explicitly inhibits starting |

The 120-second default is a provisional operational watchdog, not the dwell
at an endpoint or a physical overtravel protection. Verify and tune it for the
actual device (greater than the endpoint release timeout). Select dead time based
on the real drive's switching characteristics, and verify that the input filter
does not suppress a valid endpoint signal. Use appropriate hardware
inactive levels during power-up and reset, particularly with active-low modules.

Arduino CLI build with Arduino AVR Boards installed:

```sh
arduino-cli compile --fqbn arduino:avr:nano machine_trigger
```

## Verification without hardware

```sh
sh tests/run.sh
```

Requires a native C++11 compiler. The actual firmware is tested against mock
Arduino GPIO and a simulated 32-bit clock. The suite covers 19 scenarios each
for the default 120-second timeout, an accelerated 3-second test timeout, and
an active-low sensor/output configuration with the accelerated timeout. A
separate test confirms explicit zero-timeout startup inhibition. Tests check
mutual exclusion at every GPIO write, dead time, repeating 1000 ms full strokes,
rejection of a premature 500 ms full stroke, the exact 800 ms boundary, button behavior, sensor faults and clock rollover.
No test timeout should be treated as a validated setting for a real mechanism.

## Original application: hydraulic surface grinder

The controller originated in 2020 as an automatic longitudinal table feed for
a DIY miniature surface grinder. Its Arduino Nano, SN04-N2 NPN inductive
sensor, button, two relay modules and 12 V supply are documented in the
[original hand-drawn wiring diagram](docs/original/shema.jpg), retained unchanged.
D5 is relay 2 in that drawing and D11 is relay 1; the firmware uses A/B labels
to avoid numbering ambiguity. The earlier stepper-motor design used a separate
[grinding-machine sketch](https://github.com/volmir/grinding-machine).

Videos:

- [Hydraulic and electronic feed — assembly and testing (December 2020)](https://www.youtube.com/watch?v=E0V9qTKQ1cE)
- [Original miniature surface grinder — build series](https://www.youtube.com/playlist?list=PLGU7YpRq7NqgpB_jtMYdQ_GliKjCo_M_5)
- [Improved surface grinder — version 2 build series](https://www.youtube.com/playlist?list=PLGU7YpRq7NqitiAtJttXj5vuD-kcdwO09)
- [Version 2 — electrical cabinet and control panel](https://www.youtube.com/watch?v=3fqWvVpGGjY)

The original drawing appears to supply the SN04-N2 sensor from 5 V; a published
[SN04-N2 datasheet](https://cms.katranji.com/web/content/1603201) specifies
10–30 V DC for that variant. Verify the actual model and electrical interface;
the archival drawing is not a validated installation plan.

## Safety and scope

This experimental firmware does not provide safety-rated motion control,
independent emergency stop, overtravel protection, contact monitoring or
absolute position feedback. A damaged sensor, welded contact, failed drive,
brownout or hung microcontroller can invalidate software assumptions. A LOW
or HIGH GPIO command does not prove that the actuator is actually stopped.

For real equipment, have a qualified person validate independent emergency stop,
overtravel protection, hardware interlocking, appropriate signal conditioning
and a safe loss-of-power condition. Test first with actuator power isolated.
Starting at an already active endpoint cannot guarantee that direction A
moves away from that endpoint; independent protection is required.

See [audit and verification notes](AUDIT.md) for historical corrections
and remaining checks.

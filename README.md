# Machine Trigger — hydraulic surface grinder table controller

[Русская документация](README.ru.md) · [MIT License](LICENSE)

Arduino Nano firmware for automatic reciprocating motion of the longitudinal
table of a DIY miniature surface grinder. The controller reads one inductive
proximity sensor actuated at two adjustable travel endpoints, and alternates
two relay commands for the hydraulic feed. A push button starts/stops the
cycle; the built-in LED is steady during an active cycle (including reversal
pauses), off when stopped, and blinks on a latched fault.

This project documents the hydraulic version developed in 2020. The earlier
stepper-motor design used a separate [grinding-machine sketch](https://github.com/volmir/grinding-machine).
It is not the same firmware.

## Demonstration

[![Hydraulic and electronic table feed demonstration](https://img.youtube.com/vi/E0V9qTKQ1cE/hqdefault.jpg)](https://www.youtube.com/watch?v=E0V9qTKQ1cE)

- [Hydraulic and electronic feed — assembly and testing (December 2020)](https://www.youtube.com/watch?v=E0V9qTKQ1cE)
- [Original miniature surface grinder — build series](https://www.youtube.com/playlist?list=PLGU7YpRq7NqgpB_jtMYdQ_GliKjCo_M_5)
- [Improved surface grinder — version 2 build series](https://www.youtube.com/playlist?list=PLGU7YpRq7NqitiAtJttXj5vuD-kcdwO09)
- [Version 2 — electrical cabinet and control panel](https://www.youtube.com/watch?v=3fqWvVpGGjY)

## Hardware and connections

![Revised controller connection diagram](docs/wiring.svg)

The [revised functional diagram](docs/wiring.svg) describes the verified GPIO assignments and the interfaces that require hardware verification. The historical [hand-drawn wiring diagram](docs/original/shema.jpg) is retained unmodified as a project
record, not a fully validated wiring plan. It shows an Arduino Nano, an
SN04-N2 NPN inductive sensor, a button, two relay modules and a 12 V supply.

| Arduino Nano pin | Function | Firmware assumption |
| --- | --- | --- |
| D2 | Endpoint sensor | INPUT_PULLUP, HIGH = active |
| D3 | Momentary start/stop button | INPUT_PULLUP, LOW = pressed |
| D5 | Direction A (relay 2 in the drawing) | HIGH = command ON |
| D11 | Direction B (relay 1 in the drawing) | HIGH = command ON |
| D13 | Built-in LED | Steady = active; blinking = fault; off = stopped |

The drawing's relay numbering is opposite to the old sketch's variable names.
The physical GPIO assignments are unchanged; the code now uses direction A/B
rather than ambiguous relay numbers. Verify the actual installation.

**Hardware review required:** The historical drawing appears to supply the
sensor from 5 V; a published [SN04-N2 datasheet](https://cms.katranji.com/web/content/1603201)
specifies 10–30 V DC for that variant. Verify the exact sensor's rating and
signal interface. Do not connect a higher-voltage signal directly to the Arduino.
Confirm the relay input polarity, contact logic, valve neutral position, release
time, noise suppression and the actual effect of both commands being LOW.

## Controller behavior

- No motion after reset, even with the button held.
- Start is permitted from any table position, with either stable sensor level.
  The first commanded direction is always D5 (A). The table may be repositioned
  manually while stopped; no homing is required. A shared sensor cannot identify
  which physical endpoint is present or confirm that D5 moves away from it.
- A debounced press requests direction A; both outputs remain LOW for at
  least 100 ms before D5 becomes HIGH.
- A stable LOW, followed by a stable HIGH, signals the next endpoint.
  Both relay commands turn OFF before the opposite direction is enabled.
  The first partial stroke (starting with LOW) may reach an endpoint sooner
  than 800 ms; the minimum reversal interval applies to subsequent full strokes.
- A held HIGH does not repeatedly reverse the table. Failure to clear the
  endpoint, an implausibly early next endpoint, or exceeding the configured
  travel time latches a fault and commands both outputs LOW.
- Once the start button has been released, the next press stops immediately
  in software, even during a reversal pause. Faults require a controller reset
  after the cause has been investigated. A fresh button press can restart
  from any position, including mid-stroke; it always requests direction A.

## Configuration and build

Open [machine_trigger/machine_trigger.ino](machine_trigger/machine_trigger.ino)
in the Arduino IDE, choose Arduino Nano and the processor matching the board.
No third-party Arduino libraries are required.

| Setting | Default | Meaning |
| --- | ---: | --- |
| BUTTON_DEBOUNCE_MS | 30 ms | Stable press/release for start and rearming |
| SENSOR_DEBOUNCE_MS | 10 ms | Stable endpoint input |
| RELAY_DEAD_TIME_MS | 100 ms | Both direction outputs LOW before energizing one |
| MIN_REVERSAL_INTERVAL_MS | 800 ms | Minimum time between direction requests after the initial partial stroke |
| SENSOR_RELEASE_TIMEOUT_MS | 800 ms | Maximum time to clear the sensor after energizing a direction |
| MACHINE_MAX_STROKE_MS | 60,000 ms (60 s) | Operational timeout for one stroke; zero explicitly inhibits starting |

The sketch starts without changing configuration. MACHINE_MAX_STROKE_MS defaults
to 60 seconds as a provisional operational watchdog (not an overtravel protection).
For the actual machine, verify and tune it to the maximum expected stroke duration
(milliseconds, greater than the sensor-release timeout), considering both adjustable
stroke length and hydraulic speed. Setting it to zero explicitly inhibits starting.
The old 100/800 ms timing values are retained as initial assumptions, not as
validated machine limits. Verify all timing parameters and sensor pulse width;
the 10 ms filter must not suppress a valid endpoint signal.

Optional Arduino CLI syntax (after installing Arduino AVR Boards):

```sh
arduino-cli compile --fqbn arduino:avr:nano machine_trigger
```

## Verification without hardware

Run the native C++11 tests from the repository root:

```sh
sh tests/run.sh
```

The tests compile the actual sketch against fake Arduino GPIO and a simulated
32-bit clock, checking 16 scenarios with both the default 60,000 ms limit and
a simulated 3,000 ms limit, plus startup inhibition when the limit is explicitly
set to zero. The test-specific 3,000 ms override is not a recommended machine setting. The tests assert relay-command exclusivity at
every GPIO write, not just at the end of loop iterations. They do not measure
real contacts, valves, hydraulic response or actual stopping distance.

## Safety and scope

This is experimental motion-control firmware, not a safety-rated controller.
Neither the shared endpoint sensor nor the software stop button is an independent
emergency-stop or overtravel protection. A wiring break may look like an active
endpoint; a stuck LOW may only be detected via the stroke timeout. A relay or
valve could remain energized despite a LOW GPIO command. Reset, brownout, or a
hung microcontroller can also invalidate software assumptions.

Before operating the machine, have the electrical and hydraulic system reviewed
by a qualified person, including independent emergency stop and overtravel
protection, a hardware interlock, and a verified safe loss-of-power condition.
Test revised firmware first with the actuator power isolated. In particular, at startup with the
sensor already HIGH, the controller cannot tell whether its initial direction
moves away from the physical end. Independent overtravel protection is required.
The original 2020 firmware and wiring remain available in the repository history.

See [audit and verification notes](AUDIT.md) for the reasoning and remaining checks.

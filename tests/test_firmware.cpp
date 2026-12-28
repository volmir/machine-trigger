#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include "Arduino.h"

static uint32_t clockMs;
static uint8_t input[20], output[20];
static uint32_t offAt;
static bool everActive;

void pinMode(uint8_t, uint8_t) {}
int digitalRead(uint8_t pin) { return input[pin]; }
unsigned long millis() { return clockMs; }

void digitalWrite(uint8_t pin, uint8_t value) {
  const bool wasOn = output[5] || output[11];
  const bool rising = value == HIGH && output[pin] == LOW && (pin == 5 || pin == 11);
  output[pin] = value;
  assert(!(output[5] && output[11])); // At every GPIO write, not just loop boundaries.
  if (wasOn && !output[5] && !output[11]) offAt = clockMs;
  if (rising) {
    if (everActive) assert(uint32_t(clockMs - offAt) >= 100);
    everActive = true;
  }
}

#include "../machine_trigger/machine_trigger.ino"

void advance(uint32_t ms) {
  for (uint32_t i = 0; i < ms; ++i) { ++clockMs; loop(); }
}
void reset(uint32_t now = 0, bool atEndpoint = true, bool held = false) {
  clockMs = now;
  std::memset(input, HIGH, sizeof input);
  std::memset(output, LOW, sizeof output);
  input[2] = atEndpoint ? HIGH : LOW;
  input[3] = held ? LOW : HIGH;
  everActive = false;
  offAt = now;
  setup();
  advance(40);
  assert(motion == Motion::Stopped && !output[5] && !output[11]);
}
void press() { input[3] = LOW; advance(31); }
void release() { input[3] = HIGH; advance(31); }
void start() {
  press();
  assert(motion == Motion::DeadTime);
  assert(!output[5] && !output[11]);
  advance(100);
  assert(output[5] && !output[11] && motion == Motion::Moving);
  release();
}
void leaveEndpoint() { input[2] = LOW; advance(11); }
void reachEndpoint() { input[2] = HIGH; advance(11); }
void off() {
  assert(!output[5] && !output[11]);
  if (motion == Motion::Stopped) assert(!output[13]);
}

int main() {
  if (MAX_STROKE_MS == 0) {
    reset(); press(); advance(5000); off(); release(); press(); off();
    std::puts("Explicit zero travel watchdog: start inhibited (passed)");
    return 0;
  }
  // 1. Boot with a held button: never start until a release/new press.
  reset(0, true, true); advance(1000); off(); release(); start();
  // 2. Button bounce and sustained press do not start repeatedly.
  reset(); input[3] = LOW; advance(5); input[3] = HIGH; advance(5); off();
  press(); advance(100); leaveEndpoint(); advance(1000); assert(output[5]); release();
  // 3. Start between endpoints; the first endpoint can arrive before 800 ms.
  reset(0, false); start(); reachEndpoint();
  assert(motion == Motion::DeadTime && !output[5] && !output[11]);
  advance(100); assert(output[11]);
  // The early-endpoint exception applies only to the initial partial stroke.
  leaveEndpoint(); reachEndpoint(); assert(motion == Motion::Fault); off();
  // 4. Both reversal directions; off gap and exact lower bound checked on GPIO writes.
  reset(); start(); leaveEndpoint(); advance(800); reachEndpoint();
  assert(motion == Motion::DeadTime && !output[5] && !output[11]);
  advance(98); assert(!output[5] && !output[11]); advance(2); assert(output[11]);
  leaveEndpoint(); advance(800); reachEndpoint(); advance(100); assert(output[5]);
  // 5. Short sensor spike is ignored.
  leaveEndpoint(); input[2] = HIGH; advance(5); input[2] = LOW; advance(15);
  assert(output[5]);
  // 6. Stop while moving, and hold the button.
  input[3] = LOW; advance(1); off(); advance(1000); off();
  // 7. Stop during reversal: pending output must never energize.
  reset(); start(); leaveEndpoint(); advance(800); reachEndpoint();
  input[3] = LOW; advance(1); off(); advance(200); off();
  // 8. Stuck HIGH trips a latched fault instead of repeated reversing.
  reset(); start(); advance(800); assert(motion == Motion::Fault); off();
  press(); release(); reachEndpoint(); off(); assert(motion == Motion::Fault);
  // 9. Unexpected early second endpoint stops, rather than reversing.
  reset(); start(); leaveEndpoint(); reachEndpoint(); assert(motion == Motion::Fault); off();
  // 10. Reset during motion: outputs off, no automatic restart.
  reset(); start(); leaveEndpoint(); setup(); advance(1000); off();
  // 11. All timers across millis() wrap.
  reset(UINT32_MAX - 100); start(); leaveEndpoint(); advance(800); reachEndpoint();
  advance(100); assert(output[11]); input[3] = LOW; advance(1); off();
  // 12. Stroke watchdog.
  reset(); start(); leaveEndpoint(); advance(MAX_STROKE_MS);
  assert(motion == Motion::Fault); off();

  // 13. Deterministic noisy inputs over 100,000 loop iterations.
  reset(UINT32_MAX - 500); std::mt19937 rng(2026);
  for (int i = 0; i < 100000; ++i) {
    if (rng() % 101 == 0) input[2] ^= 1;
    if (rng() % 137 == 0) input[3] ^= 1;
    advance(1);
    if (motion == Motion::Stopped || motion == Motion::Fault) off();
    if (motion == Motion::DeadTime) assert(!output[5] && !output[11]);
    if (motion == Motion::Moving) assert(output[5] != output[11]);
  }
  // 14. Restart between endpoints after stopping in direction B.
  reset(0, false); start(); advance(800); reachEndpoint(); advance(100);
  assert(output[11]); leaveEndpoint(); input[3] = LOW; advance(1); off();
  release(); start(); reachEndpoint(); advance(100); assert(output[11]);

  // 15. Unsettled sensor at start: refuse the press, never start later on its own.
  reset(0, false); input[3] = LOW; advance(25);
  input[2] = HIGH; advance(6); advance(1000); off();
  release(); start();

  // 16. Fault status is visible without energizing either relay.
  reset(); start(); advance(SENSOR_RELEASE_TIMEOUT_MS);
  assert(motion == Motion::Fault); off(); assert(!output[13]);
  advance(FAULT_LED_HALF_PERIOD_MS - uint32_t(clockMs - faultAt));
  assert(output[13]); off(); advance(FAULT_LED_HALF_PERIOD_MS);
  assert(!output[13]); off();

  std::printf("16 scenarios passed (stroke watchdog = %lu ms)\n",
              static_cast<unsigned long>(MAX_STROKE_MS));
}

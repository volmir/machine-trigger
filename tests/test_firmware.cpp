#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include "Arduino.h"
#include "../machine_trigger/config.h"

static uint32_t clockMs;
static uint8_t input[20], output[20];
static uint32_t offAt;
static bool everActive;
static bool active(uint8_t pin) { return output[pin] == OUTPUT_ACTIVE_LEVEL; }
static bool aOn() { return active(DIRECTION_A_PIN); }
static bool bOn() { return active(DIRECTION_B_PIN); }
constexpr uint8_t SENSOR_INACTIVE_LEVEL = SENSOR_ACTIVE_LEVEL == HIGH ? LOW : HIGH;

void pinMode(uint8_t, uint8_t) {}
int digitalRead(uint8_t pin) { return input[pin]; }
unsigned long millis() { return clockMs; }

void digitalWrite(uint8_t pin, uint8_t value) {
  const bool wasOn = aOn() || bOn();
  const bool rising = value == OUTPUT_ACTIVE_LEVEL && !active(pin) &&
      (pin == DIRECTION_A_PIN || pin == DIRECTION_B_PIN);
  output[pin] = value;
  assert(!(aOn() && bOn())); // At every GPIO write, not just loop boundaries.
  if (wasOn && !aOn() && !bOn()) offAt = clockMs;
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
  output[DIRECTION_A_PIN] = output[DIRECTION_B_PIN] = OUTPUT_INACTIVE_LEVEL;
  input[SENSOR_PIN] = atEndpoint ? SENSOR_ACTIVE_LEVEL : SENSOR_INACTIVE_LEVEL;
  input[BUTTON_PIN] = held ? LOW : HIGH;
  everActive = false;
  offAt = now;
  setup();
  advance(40);
  assert(motion == Motion::Stopped && !aOn() && !bOn());
}
void press() { input[BUTTON_PIN] = LOW; advance(31); }
void release() { input[BUTTON_PIN] = HIGH; advance(31); }
void start() {
  press();
  assert(motion == Motion::DeadTime);
  assert(!aOn() && !bOn());
  advance(100);
  assert(aOn() && !bOn() && motion == Motion::Moving);
  release();
}
void leaveEndpoint() { input[SENSOR_PIN] = SENSOR_INACTIVE_LEVEL; advance(11); }
void reachEndpoint() { input[SENSOR_PIN] = SENSOR_ACTIVE_LEVEL; advance(11); }
void off() {
  assert(!aOn() && !bOn());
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
  reset(); input[BUTTON_PIN] = LOW; advance(5); input[BUTTON_PIN] = HIGH; advance(5); off();
  press(); advance(100); leaveEndpoint(); advance(1000); assert(aOn()); release();
  // 3. Start between endpoints; the first endpoint can arrive before the normal 800 ms interval.
  reset(0, false); start(); reachEndpoint();
  assert(motion == Motion::DeadTime && !aOn() && !bOn());
  advance(100); assert(bOn());
  // The early-endpoint exception applies only to the initial partial stroke.
  leaveEndpoint(); reachEndpoint(); assert(motion == Motion::Fault); off();
  // 4. Both reversal directions; off gap and exact lower bound checked on GPIO writes.
  reset(); start(); leaveEndpoint(); advance(800); reachEndpoint();
  assert(motion == Motion::DeadTime && !aOn() && !bOn());
  advance(98); assert(!aOn() && !bOn()); advance(2); assert(bOn());
  leaveEndpoint(); advance(800); reachEndpoint(); advance(100); assert(aOn());
  // 5. Short sensor spike is ignored.
  leaveEndpoint(); input[SENSOR_PIN] = SENSOR_ACTIVE_LEVEL; advance(5); input[SENSOR_PIN] = SENSOR_INACTIVE_LEVEL; advance(15);
  assert(aOn());
  // 6. Stop while moving, and hold the button.
  input[BUTTON_PIN] = LOW; advance(1); off(); advance(1000); off();
  // 7. Stop during reversal: pending output must never energize.
  reset(); start(); leaveEndpoint(); advance(800); reachEndpoint();
  input[BUTTON_PIN] = LOW; advance(1); off(); advance(200); off();
  // 8. Stuck HIGH trips a latched fault instead of repeated reversing.
  reset(); start(); advance(800); assert(motion == Motion::Fault); off();
  press(); release(); reachEndpoint(); off(); assert(motion == Motion::Fault);
  // 9. Unexpected early second endpoint stops, rather than reversing.
  reset(); start(); leaveEndpoint(); reachEndpoint(); assert(motion == Motion::Fault); off();
  // 10. Reset during motion: outputs off, no automatic restart.
  reset(); start(); leaveEndpoint(); setup(); advance(1000); off();
  // 11. All timers across millis() wrap.
  reset(UINT32_MAX - 100); start(); leaveEndpoint(); advance(800); reachEndpoint();
  advance(100); assert(bOn()); input[BUTTON_PIN] = LOW; advance(1); off();
  // 12. Stroke watchdog.
  reset(); start(); leaveEndpoint(); advance(MAX_STROKE_MS);
  assert(motion == Motion::Fault); off();

  // 13. Deterministic noisy inputs over 100,000 loop iterations.
  reset(UINT32_MAX - 500); std::mt19937 rng(2026);
  for (int i = 0; i < 100000; ++i) {
    if (rng() % 101 == 0) input[SENSOR_PIN] ^= 1;
    if (rng() % 137 == 0) input[BUTTON_PIN] ^= 1;
    advance(1);
    if (motion == Motion::Stopped || motion == Motion::Fault) off();
    if (motion == Motion::DeadTime) assert(!aOn() && !bOn());
    if (motion == Motion::Moving) assert(aOn() != bOn());
  }
  // 14. Restart between endpoints after stopping in direction B.
  reset(0, false); start(); advance(800); reachEndpoint(); advance(100);
  assert(bOn()); leaveEndpoint(); input[BUTTON_PIN] = LOW; advance(1); off();
  release(); start(); reachEndpoint(); advance(100); assert(bOn());

  // 15. Unsettled sensor at start: refuse the press, never start later on its own.
  reset(0, false); input[BUTTON_PIN] = LOW; advance(25);
  input[SENSOR_PIN] = SENSOR_ACTIVE_LEVEL; advance(6); advance(1000); off();
  release(); start();

  // 16. Fault status is visible without energizing either relay.
  reset(); start(); advance(SENSOR_RELEASE_TIMEOUT_MS);
  assert(motion == Motion::Fault); off(); assert(!output[13]);
  advance(FAULT_LED_HALF_PERIOD_MS - uint32_t(clockMs - faultAt));
  assert(output[13]); off(); advance(FAULT_LED_HALF_PERIOD_MS);
  assert(!output[13]); off();

  // 17. Repeated full strokes (1000 ms of motion) are valid.
  reset(0, false); start(); reachEndpoint();
  for (int i = 0; i < 10; ++i) {
    advance(RELAY_DEAD_TIME_MS);
    assert(motion == Motion::Moving);
    assert(aOn() == (i % 2 != 0));
    assert(bOn() == (i % 2 == 0));
    leaveEndpoint(); advance(1000 - SENSOR_DEBOUNCE_MS - 12);
    reachEndpoint();
    assert(motion == Motion::DeadTime && !aOn() && !bOn());
  }

  // 18. Full stroke exactly at the minimum reversal interval is accepted.
  reset(0, false); start(); reachEndpoint(); advance(RELAY_DEAD_TIME_MS);
  leaveEndpoint();
  advance(MIN_REVERSAL_INTERVAL_MS - uint32_t(clockMs - reversalAt) - 11);
  reachEndpoint();
  assert(motion == Motion::DeadTime && uint32_t(clockMs - reversalAt) == 0);
  advance(RELAY_DEAD_TIME_MS); assert(aOn() && !bOn());

  // 19. A subsequent 500 ms full stroke faults instead of reversing too early.
  reset(0, false); start(); reachEndpoint(); advance(RELAY_DEAD_TIME_MS);
  leaveEndpoint(); advance(500 - SENSOR_DEBOUNCE_MS - 12); reachEndpoint();
  assert(motion == Motion::Fault); off();

  std::printf("19 scenarios passed (stroke watchdog = %lu ms, sensor = %u, outputs = %u)\n",
              static_cast<unsigned long>(MAX_STROKE_MS),
              unsigned(SENSOR_ACTIVE_LEVEL), unsigned(OUTPUT_ACTIVE_LEVEL));
}

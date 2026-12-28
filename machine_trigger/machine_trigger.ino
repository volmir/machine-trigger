#include <Arduino.h>
#include <stdint.h>

#include "config.h"

bool elapsed(uint32_t now, uint32_t since, uint32_t interval) {
  return uint32_t(now - since) >= interval;
}

struct FilteredInput {
  bool raw;
  bool stable;
  uint32_t changedAt;

  void begin(bool value, uint32_t now) {
    raw = stable = value;
    changedAt = now;
  }

  void update(bool value, uint32_t now, uint32_t debounceMs) {
    if (value != raw) {
      raw = value;
      changedAt = now;
    }
    if (elapsed(now, changedAt, debounceMs)) {
      stable = raw;
    }
  }

  bool settled(uint32_t now, uint32_t debounceMs) const {
    return raw == stable && elapsed(now, changedAt, debounceMs);
  }
};

enum class Motion { Stopped, DeadTime, Moving, Fault };
enum class Direction { A, B };

FilteredInput button;
FilteredInput sensor;
Motion motion = Motion::Stopped;
Direction direction = Direction::A;
bool buttonArmed = false;
bool sensorCleared = false;
bool firstPartialStroke = false;
uint32_t reversalAt = 0;
uint32_t movingAt = 0;
uint32_t faultAt = 0;

void allDirectionsOff() {
  digitalWrite(DIRECTION_A_PIN, OUTPUT_INACTIVE_LEVEL);
  digitalWrite(DIRECTION_B_PIN, OUTPUT_INACTIVE_LEVEL);
}

void stopMotion(bool fault) {
  allDirectionsOff();
  motion = fault ? Motion::Fault : Motion::Stopped;
  if (fault) faultAt = millis();
  digitalWrite(LED_BUILTIN, LOW);
}

void requestDirection(Direction next, uint32_t now) {
  // Break before make, in BOTH directions, including at the first start.
  allDirectionsOff();
  direction = next;
  reversalAt = now;
  sensorCleared = false;
  motion = Motion::DeadTime;
  digitalWrite(LED_BUILTIN, HIGH);
}

void setup() {
  // Set output latches inactive before switching pin modes.
  digitalWrite(DIRECTION_A_PIN, OUTPUT_INACTIVE_LEVEL);
  digitalWrite(DIRECTION_B_PIN, OUTPUT_INACTIVE_LEVEL);
  pinMode(DIRECTION_A_PIN, OUTPUT);
  pinMode(DIRECTION_B_PIN, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(SENSOR_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  const uint32_t now = millis();
  button.begin(digitalRead(BUTTON_PIN) == LOW, now);
  sensor.begin(digitalRead(SENSOR_PIN) == SENSOR_ACTIVE_LEVEL, now);
  buttonArmed = false;  // A held button at power-up cannot start motion.
  stopMotion(false);
}

void loop() {
  const uint32_t now = millis();
  button.update(digitalRead(BUTTON_PIN) == LOW, now, BUTTON_DEBOUNCE_MS);
  sensor.update(digitalRead(SENSOR_PIN) == SENSOR_ACTIVE_LEVEL, now, SENSOR_DEBOUNCE_MS);

  if (!button.stable && button.settled(now, BUTTON_DEBOUNCE_MS)) {
    buttonArmed = true;
  }
  if (buttonArmed && button.raw && motion != Motion::Stopped &&
      motion != Motion::Fault) {
    // Once the start button has been released, stop on the next raw press.
    // Bounce cannot restart the controller without another stable release.
    buttonArmed = false;
    stopMotion(false);
    return;
  }
  if (buttonArmed && button.stable && button.settled(now, BUTTON_DEBOUNCE_MS)) {
    buttonArmed = false;
    if (motion == Motion::Stopped && MAX_STROKE_MS != 0 &&
        sensor.settled(now, SENSOR_DEBOUNCE_MS)) {
      // Start in direction A from any position. A start between endpoints
      // may reach the first endpoint before the normal reversal interval.
      firstPartialStroke = !sensor.stable;
      requestDirection(Direction::A, now);
    }
  }

  if (motion == Motion::Fault) {
    // A blinking LED distinguishes a latched fault from an ordinary stop.
    digitalWrite(LED_BUILTIN,
                 (uint32_t(now - faultAt) / FAULT_LED_HALF_PERIOD_MS) % 2 ? HIGH : LOW);
    return;
  }
  if (motion == Motion::Stopped) {
    return;
  }

  if (motion == Motion::Moving && elapsed(now, movingAt, MAX_STROKE_MS)) {
    stopMotion(true);  // A late endpoint cannot override the travel watchdog.
    return;
  }

  // A new endpoint requires stable release followed by stable activation.
  if (!sensor.stable) {
    sensorCleared = true;
  } else if (sensorCleared) {
    if (motion != Motion::Moving ||
        (!firstPartialStroke && !elapsed(now, reversalAt, MIN_REVERSAL_INTERVAL_MS))) {
      stopMotion(true);  // Unexpectedly early second endpoint / interference.
      return;
    }
    firstPartialStroke = false;
    requestDirection(direction == Direction::A ? Direction::B : Direction::A, now);
    return;
  }

  if (motion == Motion::DeadTime) {
    if (elapsed(now, reversalAt, RELAY_DEAD_TIME_MS)) {
      // Opposite output has already been inactive for the full pause.
      digitalWrite(direction == Direction::A ? DIRECTION_A_PIN : DIRECTION_B_PIN, OUTPUT_ACTIVE_LEVEL);
      movingAt = now;
      motion = Motion::Moving;
    }
    return;
  }

  if (!sensorCleared && elapsed(now, movingAt, SENSOR_RELEASE_TIMEOUT_MS)) {
    stopMotion(true);
  }
}

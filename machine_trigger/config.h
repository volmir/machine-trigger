#pragma once
#include <Arduino.h>
#include <stdint.h>

// Default pinout matches the original Arduino Nano application.
constexpr uint8_t SENSOR_PIN = 2;
constexpr uint8_t BUTTON_PIN = 3;
constexpr uint8_t DIRECTION_A_PIN = 5;  // Initial direction on every start.
constexpr uint8_t DIRECTION_B_PIN = 11;

// Adapt logical levels to the signal interface / relay modules.
#ifndef MACHINE_SENSOR_ACTIVE_LEVEL
#define MACHINE_SENSOR_ACTIVE_LEVEL HIGH
#endif
#ifndef MACHINE_OUTPUT_ACTIVE_LEVEL
#define MACHINE_OUTPUT_ACTIVE_LEVEL HIGH
#endif
constexpr uint8_t SENSOR_ACTIVE_LEVEL = MACHINE_SENSOR_ACTIVE_LEVEL;
constexpr uint8_t OUTPUT_ACTIVE_LEVEL = MACHINE_OUTPUT_ACTIVE_LEVEL;
constexpr uint8_t OUTPUT_INACTIVE_LEVEL = OUTPUT_ACTIVE_LEVEL == HIGH ? LOW : HIGH;
static_assert(SENSOR_ACTIVE_LEVEL == LOW || SENSOR_ACTIVE_LEVEL == HIGH,
              "Invalid sensor active level");
static_assert(OUTPUT_ACTIVE_LEVEL == LOW || OUTPUT_ACTIVE_LEVEL == HIGH,
              "Invalid direction output level");
static_assert(SENSOR_PIN != BUTTON_PIN && SENSOR_PIN != DIRECTION_A_PIN &&
              SENSOR_PIN != DIRECTION_B_PIN && BUTTON_PIN != DIRECTION_A_PIN &&
              BUTTON_PIN != DIRECTION_B_PIN && DIRECTION_A_PIN != DIRECTION_B_PIN &&
              SENSOR_PIN != LED_BUILTIN && BUTTON_PIN != LED_BUILTIN &&
              DIRECTION_A_PIN != LED_BUILTIN && DIRECTION_B_PIN != LED_BUILTIN,
              "Controller pins must be distinct");

constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
constexpr uint32_t SENSOR_DEBOUNCE_MS = 10;
constexpr uint32_t RELAY_DEAD_TIME_MS = 100;
constexpr uint32_t MIN_REVERSAL_INTERVAL_MS = 800;
constexpr uint32_t SENSOR_RELEASE_TIMEOUT_MS = 800;
constexpr uint32_t FAULT_LED_HALF_PERIOD_MS = 250;

// Provisional 120 s operational watchdog; tune to the measured travel duration.
// Zero explicitly inhibits starting (useful during commissioning).
#ifndef MACHINE_MAX_STROKE_MS
#define MACHINE_MAX_STROKE_MS 120000UL
#endif
constexpr uint32_t MAX_STROKE_MS = MACHINE_MAX_STROKE_MS;
static_assert(MAX_STROKE_MS == 0 || MAX_STROKE_MS > SENSOR_RELEASE_TIMEOUT_MS,
              "Travel timeout must exceed the sensor release timeout");

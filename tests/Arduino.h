#pragma once
#include <stdint.h>
constexpr uint8_t LOW = 0, HIGH = 1, INPUT_PULLUP = 2, OUTPUT = 1, LED_BUILTIN = 13;
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
unsigned long millis();

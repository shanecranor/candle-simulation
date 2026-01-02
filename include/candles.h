#pragma once

#include <Arduino.h>
#include <stdint.h>

// Set up the candle simulation for the provided LED pins.
void candlesInit(const uint8_t *pins, uint8_t count);

// Advance the candle simulation and drive the LEDs.
void candlesUpdate();

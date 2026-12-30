#pragma once

#include <stdbool.h>
#include <stdint.h>

// Ambient light via the OPT3001 over I2C (true lux). This is the app-facing
// abstraction; any ambient policy (averaging, self-illumination compensation)
// belongs here rather than in the sensor driver.
//
// The analog ALS-PT19 / ADC fallback was dropped on v1b: the OPT3001 covers the
// full range (0.01–83k lux), draws little, and the analog path offered nothing
// it doesn't already do (self-illumination is optical, sensor-agnostic).

void ambient_init(void);

// True if the OPT3001 was detected and configured at init.
bool ambient_has_opt3001(void);

// Illuminance in lux. Returns 0 if the OPT3001 is absent.
uint32_t ambient_read_lux(void);

// Arm the sensor's window comparator so its INT line wakes the MCU when ambient
// light leaves [lo_lux, hi_lux]. Returns false on error/absence.
bool ambient_arm_window(uint32_t lo_lux, uint32_t hi_lux);

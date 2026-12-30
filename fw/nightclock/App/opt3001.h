#pragma once

#include <stdbool.h>
#include <stdint.h>

// OPT3001 ambient light sensor (I2C, 7-bit address in App/board.h). Registers
// are 16-bit big-endian. We run it in continuous auto-range mode and decode the
// result register to lux.

// Probe (Device ID == 0x3001) and configure continuous conversion.
// Returns true if the device is present and was configured.
bool opt3001_init(void);

// True if opt3001_init() detected the device.
bool opt3001_present(void);

// Arm the window comparator: INT (PA15, active-low) asserts when the measured
// lux leaves [lo_lux, hi_lux]. Used to wake the MCU from STOP the instant the
// ambient light changes enough to matter. Returns false on I2C error/absence.
bool opt3001_set_window_lux(uint32_t lo_lux, uint32_t hi_lux);

// Illuminance in lux from the result register:
//   lux = 0.01 * 2^exponent * mantissa
// Returns 0 if the device is absent or the read fails.
uint32_t opt3001_read_lux(void);

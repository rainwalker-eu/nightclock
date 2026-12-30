#pragma once

#include <stdint.h>
#include "power.h"

// Automatic brightness: maps ambient lux to a display brightness level and
// drives the rail (via brightness_set_mv). Levels and the lux thresholds come
// from the measured curve (see the measurements in README.md). Brightens immediately
// when ambient rises; dims with hysteresis. On battery the level is clamped to
// a coin-cell-safe ceiling. No self-illumination compensation is needed — it is
// negligible at these levels.

void autobright_init(void);

// Call periodically with the latest ambient reading and power source.
void autobright_update(uint32_t lux, power_source_t src);

// User brightness multiplier (gain), applied as output = auto_level*(4+gain)/4.
// Night (auto_level 0) stays dark at any gain. Persisted across resets.
void autobright_adjust_gain(int delta);   // +1 brighter, -1 dimmer (clamped)
int  autobright_gain(void);               // current gain, [-2..+2]

uint8_t  autobright_level(void);   // current OUTPUT level index (debug)
uint16_t autobright_mv(void);      // current rail target, mV (debug)

// Lux window the current auto level occupies (brighten above hi, dim below lo).
// Feed to the ambient sensor's window comparator so its INT wakes us only when a
// level change — or a lights-off drop — actually happens.
void autobright_band(uint32_t *lo, uint32_t *hi);

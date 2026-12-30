#pragma once

#include <stdbool.h>
#include <stdint.h>

// Illuminator ("torch") mode: light all segments at full brightness, hold, then
// fade out — so a sudden dark room (lights switched off) gives you enough light
// to reach the bed. Triggered automatically on a sharp ambient drop, or manually
// (BTN2). While active it overrides the normal time display and auto-brightness.

void illum_init(void);
void illum_request(void);            // manual trigger (no-op if level == 0)
void illum_feed_lux(uint32_t lux);   // feed ambient samples; auto-triggers on a sharp drop
bool illum_active(void);
void illum_tick(void);               // advance ramp/hold/fade; drives display + brightness

// User setting: 0 = disabled, 1..3 = brightness levels (peak rail voltage).
// Higher levels draw more current — on a coin cell pick a level it can source.
// Persisted across resets.
void illum_adjust_level(int delta);
int  illum_level(void);

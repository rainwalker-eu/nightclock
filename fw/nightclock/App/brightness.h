#pragma once

#include <stdbool.h>
#include <stdint.h>

// LED/display brightness, expressed as the TPS631013 rail voltage (VOUT) in
// millivolts. Higher rail -> brighter LEDs.
//
// The rail also feeds the MCU's VCC, so the settable range is clamped to a
// board-safe window. The floor is intentionally CONSERVATIVE for bring-up: it
// keeps VCC well above the MCU minimum even if the TPS2116 battery hand-off
// doesn't cover a deep rail droop. Once hardware confirms the mux keeps the MCU
// alive at low VOUT, the floor can be lowered toward the LED forward voltage
// (~2.0 V) for a wider dimming range.
//
// (The old DAC/TPS631000 brightness path is gone on v1b — TPS631013 over I2C
//  replaced it; the pre-v1b implementation lives in git history if ever needed.)

// Floor near the LED forward voltage (amber ~1.9 V): below this the segments
// barely conduct, so this gives a genuinely dim low end. The MCU runs down to
// ~1.71 V and the TPS2116 mux backs VCC from the battery as VOUT droops, so this
// is safe; a too-low rail at worst resets the MCU, which reboots straight back
// to BRIGHTNESS_MV_DEFAULT. Tune the exact floor on hardware.
#define BRIGHTNESS_MV_MIN   1900u
#define BRIGHTNESS_MV_MAX   3300u   // nominal 3.3 V rail (full brightness)

void brightness_init(void);             // probe TPS631013, set a safe default
void brightness_set_mv(uint16_t mv);    // clamp to [MIN, MAX], drive the rail
uint16_t brightness_get_mv(void);
bool brightness_available(void);        // TPS631013 answered on the bus

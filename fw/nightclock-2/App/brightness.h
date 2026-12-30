#pragma once

#include <stdbool.h>
#include <stdint.h>

// LED/display brightness, expressed as the TPS631000 rail voltage (VOUT) in
// millivolts. Higher rail -> brighter LEDs. The rail also feeds the MCU's VCC.
//
// v1d sets the rail with a 7-bit resistor ladder in the converter's feedback
// divider: each ladder resistor hangs off an MCU pin (FB_B0..FB_B6); driving
// the pin low switches the resistor in and raises the rail, leaving it analog
// (Hi-Z) switches it out. Step is ~11.7 mV. With every pin Hi-Z — reset, a
// crash, the bootloader — the rail sits at its hardware floor, so the MCU keeps
// running and the display is dark. There is no way to switch the converter off.

// Hardware floor: all ladder pins Hi-Z (R610 280k over R611 97.6k, VFB 0.5 V).
#define BRIGHTNESS_MV_MIN   1934u

// Firmware ceiling. The ladder itself reaches 3419 mV, but the segments sink
// straight into MCU pins (16 mA per pin, 90 mA total): on v1b "8888" drew 26 mA
// at 2600 mV and 170 mA at 2900 mV. 2700 mV keeps a full display inside the
// 90 mA limit by estimate only — raise it once the VLED_SENSE current
// measurement exists and the real current has been measured on v1d.
#define BRIGHTNESS_MV_MAX   2700u

void brightness_init(void);             // ladder pins ready, safe default rail
void brightness_set_mv(uint16_t mv);    // clamp to [MIN, MAX], drive the rail
uint16_t brightness_get_mv(void);       // rail actually selected (ladder step)
bool brightness_available(void);        // always true on v1d (no bus device)

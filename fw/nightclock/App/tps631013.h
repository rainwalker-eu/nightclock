#pragma once

#include <stdbool.h>
#include <stdint.h>

// TPS631013 I2C buck-boost (7-bit address in App/board.h). Drives the +3V3/LED
// rail; output voltage sets LED brightness.
//
//   Vout = 1.000 V + code * 0.025 V,  code 0x00..0xB4 (1.0 V .. 5.5 V)
//
// SAFETY: on this board the converter comes up already enabled and powers the
// MCU's own VCC (VOUT -> VCC via R701). This driver MUST NEVER disable it:
// writing CONVERTER_EN = 0 would collapse our supply, and the dead MCU could
// not re-enable it over I2C (a power-cycle would be required). There is
// deliberately no "disable" entry point, and CONTROL1 is left untouched.

// Probe presence (bus ACK). Does NOT touch the enable bit. Returns true if the
// device answers.
bool tps631013_init(void);
bool tps631013_present(void);

// Set the output. set_code writes the raw VOUT register (clamped to the valid
// 0..0xB4 range); set_vout_mv converts millivolts to the nearest code.
void tps631013_set_code(uint8_t code);
void tps631013_set_vout_mv(uint16_t mv);
uint8_t tps631013_get_code(void);

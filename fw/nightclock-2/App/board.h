#pragma once

// Board revision nightclock-d (v1d), STM32L052R8T6.
//
// Pin names come from CubeMX (Core/Inc/main.h, generated from nightclock-2.ioc):
//   SEG_<A..G><1..4>  28 segment cathodes straight on MCU pins (low = lit)
//   FB_B0..FB_B6      TPS631000 feedback ladder (B0 = MSB, B6 = LSB)
//   BTN0..BTN3        active-high buttons, external pulldowns
//   POWER_STATE       TPS2116 status, external pullup to +3V3USB
//   OPT_INT           OPT3001 interrupt, internal pullup
//   VLED_SENSE        VLed through 5.1k, ADC_IN10 (analog only, never an output)
#include "main.h"

// OPT3001 ambient sensor on I2C1 (PB6 SCL / PB7 SDA), ADDR pin tied to GND.
#define BOARD_OPT3001_ADDR_7B      0x44u

// Absolute-maximum sink current of the MCU, all pins together (DS10182). The
// segments have no driver in between, so the rail voltage is the only thing
// keeping the display under this.
#define BOARD_MCU_SINK_LIMIT_MA    90u

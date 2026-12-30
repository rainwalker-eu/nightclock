#pragma once

#include <stdbool.h>
#include <stdint.h>

// Thin, blocking register-access wrappers over the HAL I2C1 master, shared by
// the OPT3001 and TPS631013 drivers. Addresses are 7-bit; these helpers shift
// to the 8-bit form HAL_I2C_* expects.
//
// I2C1 itself is brought up by MX_I2C1_Init() (HAL). TIMINGR is generated
// correctly for the 16 MHz PCLK1 (0x00303D5B = 100 kHz), so no override is
// needed here — see App/board.h and Core/Src/i2c.c.

// Returns true if a device ACKs at the given 7-bit address.
bool i2cbus_probe(uint8_t addr7);

// 8-bit register / 8-bit data (TPS631013).
bool i2cbus_write_u8(uint8_t addr7, uint8_t reg, uint8_t val);
bool i2cbus_read_u8(uint8_t addr7, uint8_t reg, uint8_t *out);

// 8-bit register / 16-bit big-endian data (OPT3001).
bool i2cbus_write_u16(uint8_t addr7, uint8_t reg, uint16_t val);
bool i2cbus_read_u16(uint8_t addr7, uint8_t reg, uint16_t *out);

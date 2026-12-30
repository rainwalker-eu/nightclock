#pragma once

#include <stdbool.h>
#include <stdint.h>

// Thin, blocking register-access wrappers over the I2C1 master (LL, polled),
// used by the OPT3001 driver — the only device on the bus on v1d. Addresses
// are 7-bit.
//
// I2C1 itself is brought up by MX_I2C1_Init(): PB6 SCL / PB7 SDA with the
// internal pullups (the board has none), 100 kHz from the 16 MHz PCLK1.
//
// Every call is bounded: a NACK, a missing device or a stuck bus returns false
// after at most a few tens of milliseconds and leaves the peripheral usable.

// Returns true if a device ACKs at the given 7-bit address.
bool i2cbus_probe(uint8_t addr7);

// 8-bit register / 16-bit big-endian data (OPT3001).
bool i2cbus_write_u16(uint8_t addr7, uint8_t reg, uint16_t val);
bool i2cbus_read_u16(uint8_t addr7, uint8_t reg, uint16_t *out);

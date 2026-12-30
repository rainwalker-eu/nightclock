#include "i2cbus.h"

#include "i2c.h"   // hi2c1, HAL I2C API

// Short timeout: the bus is 100 kHz with two nearby devices; any healthy
// transaction completes in well under a millisecond. A stuck bus should fail
// fast rather than stall the display loop.
#define I2CBUS_TIMEOUT_MS  10u

static inline uint16_t dev8(uint8_t addr7)
{
    return (uint16_t)((uint16_t)addr7 << 1);
}

bool i2cbus_probe(uint8_t addr7)
{
    return HAL_I2C_IsDeviceReady(&hi2c1, dev8(addr7), 2, I2CBUS_TIMEOUT_MS) == HAL_OK;
}

bool i2cbus_write_u8(uint8_t addr7, uint8_t reg, uint8_t val)
{
    return HAL_I2C_Mem_Write(&hi2c1, dev8(addr7), reg, I2C_MEMADD_SIZE_8BIT,
                             &val, 1, I2CBUS_TIMEOUT_MS) == HAL_OK;
}

bool i2cbus_read_u8(uint8_t addr7, uint8_t reg, uint8_t *out)
{
    return HAL_I2C_Mem_Read(&hi2c1, dev8(addr7), reg, I2C_MEMADD_SIZE_8BIT,
                            out, 1, I2CBUS_TIMEOUT_MS) == HAL_OK;
}

bool i2cbus_write_u16(uint8_t addr7, uint8_t reg, uint16_t val)
{
    // OPT3001 registers are big-endian (MSB first on the wire).
    uint8_t buf[2] = { (uint8_t)(val >> 8), (uint8_t)(val & 0xFFu) };
    return HAL_I2C_Mem_Write(&hi2c1, dev8(addr7), reg, I2C_MEMADD_SIZE_8BIT,
                             buf, 2, I2CBUS_TIMEOUT_MS) == HAL_OK;
}

bool i2cbus_read_u16(uint8_t addr7, uint8_t reg, uint16_t *out)
{
    uint8_t buf[2];
    if (HAL_I2C_Mem_Read(&hi2c1, dev8(addr7), reg, I2C_MEMADD_SIZE_8BIT,
                         buf, 2, I2CBUS_TIMEOUT_MS) != HAL_OK) {
        return false;
    }
    *out = (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    return true;
}

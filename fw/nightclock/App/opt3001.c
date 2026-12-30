#include "opt3001.h"

#include "i2cbus.h"
#include "board.h"

// Register map.
#define OPT3001_REG_RESULT      0x00u
#define OPT3001_REG_CONFIG      0x01u
#define OPT3001_REG_LOW_LIMIT   0x02u
#define OPT3001_REG_HIGH_LIMIT  0x03u
#define OPT3001_REG_MFG_ID      0x7Eu
#define OPT3001_REG_DEV_ID      0x7Fu

#define OPT3001_DEV_ID       0x3001u

// Configuration word (register 0x01):
//   RN[15:12] = 1100  -> automatic full-scale range
//   CT[11]    = 0     -> 100 ms conversion time (fast INT response so the
//                        illuminator fires ~instantly when the lights go off)
//   M[10:9]   = 11    -> continuous conversions
//   L[4]      = 0     -> transparent (comparator) window mode: the INT pin tracks
//                        the limit comparison and self-clears when the result
//                        returns inside the window — no config-read needed, and
//                        re-arming the window around the new level deasserts it
//   POL[3]    = 0     -> INT active-low (matches open-drain pull-up on PA15)
// => 0b1100_0110_0000_0000 = 0xC600
#define OPT3001_CFG_CONTINUOUS  0xC600u

// Encode a lux value into the 16-bit limit-register format (E[15:12], M[11:0]),
// same scale as the result: value = 0.01 * 2^E * M. Exponent capped at 11 to
// stay clear of the special low-limit codes (E>=12 select end-of-conversion mode).
static uint16_t lux_to_limit(uint32_t lux)
{
    uint32_t raw = lux * 100u;            // 0.01-lux units
    uint32_t e = 0;
    while (raw > 0x0FFFu && e < 11u) {
        raw >>= 1;
        e++;
    }
    if (raw > 0x0FFFu) {
        raw = 0x0FFFu;
    }
    return (uint16_t)((e << 12) | (raw & 0x0FFFu));
}

static bool s_present;

bool opt3001_init(void)
{
    s_present = false;

    uint16_t dev_id = 0;
    if (!i2cbus_read_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_DEV_ID, &dev_id)) {
        return false;
    }
    if (dev_id != OPT3001_DEV_ID) {
        return false;
    }
    if (!i2cbus_write_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_CONFIG,
                          OPT3001_CFG_CONTINUOUS)) {
        return false;
    }

    // Wide-open window so the INT stays inert until the app arms a real one (the
    // sensor keeps its registers across an MCU reset, so don't inherit a stale
    // window from a previous battery session).
    i2cbus_write_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_LOW_LIMIT, 0x0000u);
    i2cbus_write_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_HIGH_LIMIT, 0xBFFFu);

    s_present = true;
    return true;
}

bool opt3001_present(void)
{
    return s_present;
}

bool opt3001_set_window_lux(uint32_t lo_lux, uint32_t hi_lux)
{
    if (!s_present) {
        return false;
    }
    // INT (PA15) asserts low whenever the result leaves [lo, hi]; the caller
    // re-arms the window around the new level after each wake.
    if (!i2cbus_write_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_LOW_LIMIT,
                          lux_to_limit(lo_lux))) {
        return false;
    }
    return i2cbus_write_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_HIGH_LIMIT,
                            lux_to_limit(hi_lux));
}

uint32_t opt3001_read_lux(void)
{
    if (!s_present) {
        return 0;
    }

    uint16_t raw = 0;
    if (!i2cbus_read_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_RESULT, &raw)) {
        return 0;
    }

    uint32_t exponent = (uint32_t)((raw >> 12) & 0x0Fu);
    uint32_t mantissa = (uint32_t)(raw & 0x0FFFu);

    // lux = 0.01 * 2^exponent * mantissa. Max raw 0x0FFF<<11 ~ 8.4M, /100 fits
    // comfortably in uint32_t (full-scale ~83 klx).
    return ((uint32_t)mantissa << exponent) / 100u;
}

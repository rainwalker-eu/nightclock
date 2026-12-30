#include "tps631013.h"

#include "i2cbus.h"
#include "board.h"

// Register map.
#define TPS631013_REG_CONTROL1  0x02u   // bit0 CONVERTER_EN — NEVER clear
#define TPS631013_REG_VOUT      0x03u
#define TPS631013_REG_CONTROL2  0x05u

// code 0xB4 -> 5.5 V; the part clamps to 5.5 V for any higher code.
#define TPS631013_CODE_MAX      0xB4u
#define TPS631013_VOUT_BASE_MV  1000u
#define TPS631013_VOUT_STEP_MV  25u     // 0.025 V per code
#define TPS631013_POR_CODE      0x5Cu   // 0x5C = 3.3 V (datasheet default)

static bool s_present;
static uint8_t s_code = TPS631013_POR_CODE;

bool tps631013_init(void)
{
    // Presence check only: a bus ACK at the address. There is no device-ID
    // register, and we must not poke CONVERTER_EN, so probing is the safe test.
    // The converter is already running (it powers us), so nothing else to do —
    // brightness sets VOUT afterwards.
    s_present = i2cbus_probe(BOARD_TPS631013_ADDR_7B);
    return s_present;
}

bool tps631013_present(void)
{
    return s_present;
}

void tps631013_set_code(uint8_t code)
{
    if (code > TPS631013_CODE_MAX) {
        code = TPS631013_CODE_MAX;
    }
    s_code = code;
    if (s_present) {
        i2cbus_write_u8(BOARD_TPS631013_ADDR_7B, TPS631013_REG_VOUT, code);
    }
}

void tps631013_set_vout_mv(uint16_t mv)
{
    uint32_t code;
    if (mv <= TPS631013_VOUT_BASE_MV) {
        code = 0;
    } else {
        code = ((uint32_t)mv - TPS631013_VOUT_BASE_MV + TPS631013_VOUT_STEP_MV / 2u)
               / TPS631013_VOUT_STEP_MV;   // round to nearest
    }
    if (code > TPS631013_CODE_MAX) {
        code = TPS631013_CODE_MAX;
    }
    tps631013_set_code((uint8_t)code);
}

uint8_t tps631013_get_code(void)
{
    return s_code;
}

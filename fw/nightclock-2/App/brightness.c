#include "brightness.h"
#include "board.h"

// Default applied at boot (before any auto-brightness policy). Carried over
// from v1b, where 2500 mV read as comfortably visible in room light.
#define BRIGHTNESS_MV_DEFAULT  2500u

// Ladder span: all seven resistors switched in add 1485 mV to the floor
// (0.5 V * 280k * sum of conductances; 187k, 374k, 750k, 1.5M, 3.01M, 6.04M,
// 11.5M), i.e. 127 steps of ~11.7 mV, top of scale 3419 mV.
#define LADDER_SPAN_MV   1485u
#define LADDER_CODE_MAX  127u

// The pins are not in weight order on port C, so a code is permuted, not
// shifted. Index = code bit (0 = LSB).
static const uint8_t ladder_pin_pos[7] = {
    12,  // bit 0: FB_B6, 11.5M (R323 + R612)
    11,  // bit 1: FB_B5, 6.04M
    10,  // bit 2: FB_B4, 3.01M
    9,   // bit 3: FB_B3, 1.5M
    6,   // bit 4: FB_B2, 750k
    7,   // bit 5: FB_B1, 374k
    8,   // bit 6: FB_B0, 187k
};

#define LADDER_PINS  (FB_B0_Pin | FB_B1_Pin | FB_B2_Pin | FB_B3_Pin | \
                      FB_B4_Pin | FB_B5_Pin | FB_B6_Pin)

static uint16_t s_mv = BRIGHTNESS_MV_MIN;

// One MODER write for all seven pins, so the rail never passes through an
// unrelated intermediate code. Switched-in pins become outputs (driving the
// low level preset in ODR); switched-out pins go back to analog, not digital
// input — they sit at the 0.5 V feedback level, mid-rail for a Schmitt input.
static void ladder_apply(uint8_t code)
{
    uint32_t mask = 0, mode = 0;
    for (uint8_t bit = 0; bit < 7; bit++) {
        uint32_t shift = 2u * ladder_pin_pos[bit];
        mask |= 3u << shift;
        mode |= ((code & (1u << bit)) ? 1u : 3u) << shift;   // 01 output, 11 analog
    }
    MODIFY_REG(GPIOC->MODER, mask, mode);
}

void brightness_init(void)
{
    // Output latches low and push-pull; the pins stay analog until a code
    // switches them in.
    LL_GPIO_ResetOutputPin(GPIOC, LADDER_PINS);
    LL_GPIO_SetPinOutputType(GPIOC, LADDER_PINS, LL_GPIO_OUTPUT_PUSHPULL);
    brightness_set_mv(BRIGHTNESS_MV_DEFAULT);
}

void brightness_set_mv(uint16_t mv)
{
    if (mv < BRIGHTNESS_MV_MIN) {
        mv = BRIGHTNESS_MV_MIN;
    }
    if (mv > BRIGHTNESS_MV_MAX) {
        mv = BRIGHTNESS_MV_MAX;
    }
    // Round down: never land above what was asked for (or above the ceiling).
    uint32_t code = ((uint32_t)(mv - BRIGHTNESS_MV_MIN) * LADDER_CODE_MAX) / LADDER_SPAN_MV;
    ladder_apply((uint8_t)code);
    s_mv = (uint16_t)(BRIGHTNESS_MV_MIN + (code * LADDER_SPAN_MV) / LADDER_CODE_MAX);
}

uint16_t brightness_get_mv(void)
{
    return s_mv;
}

bool brightness_available(void)
{
    return true;
}

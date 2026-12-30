#include "display.h"
#include "board.h"

#include "stm32u0xx_hal.h"   // TAMP backup register for the rotation setting

// Segment bit map (bit_i = 0 means segment i ON; common-anode topology with 596
// outputs sinking individual cathode chains):
//   7
// 2   6
//   1
// 3   5
//   4
// (bit 0 = segment 1, bit 7 = segment 7; bit assignments preserved from
// original bring-up firmware after empirical glyph verification.)
static const uint8_t glyph_segments[GLYPH_COUNT] = {
    [GLYPH_0]     = 0b00000010,
    [GLYPH_1]     = 0b10011110,
    [GLYPH_2]     = 0b00100100,
    [GLYPH_3]     = 0b00001100,
    [GLYPH_4]     = 0b10011000,
    [GLYPH_5]     = 0b01001000,
    [GLYPH_6]     = 0b01000000,
    [GLYPH_7]     = 0b00011110,
    [GLYPH_8]     = 0b00000000,
    [GLYPH_9]     = 0b00001000,
    [GLYPH_BLANK] = 0b11111111,
    [GLYPH_DASH]  = 0b11111100,
    [GLYPH_H]     = 0b10010000,
    [GLYPH_L]     = 0b11100010,
    [GLYPH_P]     = 0b00110000,
    [GLYPH_A]     = 0b00010000,
    [GLYPH_F]     = 0b01110000,
    [GLYPH_E]     = 0b01100000,
    [GLYPH_t]     = 0b11100000,
    [GLYPH_b]     = 0b11000000,
    [GLYPH_r]     = 0b11110100,
    [GLYPH_l]     = 0b11100110,
};

// 180-degree rotation. Rotating a 7-segment cell swaps the segment pairs
// a<->d (bit7<->bit4), b<->e (bit6<->bit3) and c<->f (bit5<->bit2); the middle
// bar (bit1) and the colon (bit0) map onto themselves. Digit order reverses too.
// Persisted in a TAMP backup register, next to the brightness gain (BKP0R) and
// the illuminator level (BKP1R).
#define FLIP_BKP_MAGIC   0x4900u
#define FLIP_BKP_REG     (TAMP->BKP2R)

static bool s_flipped;

static uint8_t flip_byte(uint8_t b)
{
    return (uint8_t)((b & 0b00000011u) |          // g + colon: unchanged
                     ((b & 0b11100000u) >> 3) |   // a,b,c -> d,e,f
                     ((b & 0b00011100u) << 3));   // d,e,f -> a,b,c
}

static void flip_load(void)
{
    uint32_t v = FLIP_BKP_REG;
    s_flipped = ((v & 0xFF00u) == FLIP_BKP_MAGIC) && ((v & 0xFFu) != 0u);
}

static inline void clk_pulse(void)
{
    LL_GPIO_SetOutputPin(BOARD_SR_CLK_PORT, BOARD_SR_CLK_PIN);
    LL_GPIO_ResetOutputPin(BOARD_SR_CLK_PORT, BOARD_SR_CLK_PIN);
}

static inline void lock_pulse(void)
{
    LL_GPIO_SetOutputPin(BOARD_SR_LOCK_PORT, BOARD_SR_LOCK_PIN);
    LL_GPIO_ResetOutputPin(BOARD_SR_LOCK_PORT, BOARD_SR_LOCK_PIN);
}

static void shift_byte(uint8_t b)
{
    for (uint8_t i = 0; i < 8; i++) {
        if (b & (1u << i)) {
            LL_GPIO_SetOutputPin(BOARD_SR_DATA_PORT, BOARD_SR_DATA_PIN);
        } else {
            LL_GPIO_ResetOutputPin(BOARD_SR_DATA_PORT, BOARD_SR_DATA_PIN);
        }
        clk_pulse();
    }
}

void display_init(void)
{
    flip_load();
    // CLR active low: keep high in normal use.
    LL_GPIO_SetOutputPin(BOARD_SR_CLR_PORT, BOARD_SR_CLR_PIN);
    // Start blanked; ensure CLK/DATA/LOCK low.
    LL_GPIO_SetOutputPin(BOARD_SR_OE_PORT, BOARD_SR_OE_PIN);
    LL_GPIO_ResetOutputPin(BOARD_SR_CLK_PORT, BOARD_SR_CLK_PIN);
    LL_GPIO_ResetOutputPin(BOARD_SR_DATA_PORT, BOARD_SR_DATA_PIN);
    LL_GPIO_ResetOutputPin(BOARD_SR_LOCK_PORT, BOARD_SR_LOCK_PIN);

    // Push known-blank state into the shift register and latch it,
    // so the first display_write doesn't ghost whatever was in the
    // storage register at power-on.
    for (uint8_t d = 0; d < 4; d++) {
        shift_byte(glyph_segments[GLYPH_BLANK]);
    }
    lock_pulse();
}

void display_write(const display_glyph_t digits[4])
{
    // Shift digits[3] first so it ends up at the far end of the chain;
    // this matches the original firmware's left-to-right digit ordering.
    // Flipped: walk the other way and mirror each cell, so digits[0] lands on
    // the physically rightmost position and reads correctly upside down.
    for (int8_t i = 3; i >= 0; i--) {
        int8_t d = s_flipped ? (int8_t)(3 - i) : i;
        display_glyph_t g = digits[d];
        uint8_t segs = (g < GLYPH_COUNT) ? glyph_segments[g] : 0xFF;
        shift_byte(s_flipped ? flip_byte(segs) : segs);
    }
    lock_pulse();
    LL_GPIO_ResetOutputPin(BOARD_SR_OE_PORT, BOARD_SR_OE_PIN);
}

void display_blank(void)
{
    LL_GPIO_SetOutputPin(BOARD_SR_OE_PORT, BOARD_SR_OE_PIN);
}

void display_set_flipped(bool on)
{
    if (on != s_flipped) {
        s_flipped = on;
        FLIP_BKP_REG = FLIP_BKP_MAGIC | (uint32_t)(on ? 1u : 0u);
    }
}

bool display_flipped(void)
{
    return s_flipped;
}

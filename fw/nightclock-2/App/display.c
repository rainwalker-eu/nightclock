#include "display.h"
#include "board.h"

// Glyph bitmaps, carried over unchanged from v1b. A 0 bit means the segment is
// lit (the cathode is pulled low):
//   7              a
// 2   6          f   b
//   1              g
// 3   5          e   c
//   4              d
// Bit 0 was the 74AC596's spare output and is unused on v1d.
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

// v1d has no shift registers: every segment cathode (3 LEDs, each with its own
// ballast resistor) sits on its own MCU pin, spread over four ports. Pin low =
// segment lit, pin high = dark.
enum { PORT_A, PORT_B, PORT_C, PORT_H, PORT_COUNT };

static GPIO_TypeDef *const port_regs[PORT_COUNT] = { GPIOA, GPIOB, GPIOC, GPIOH };

typedef struct {
    uint8_t  port;
    uint16_t pin;
} seg_pin_t;

#define SEG(letter, digit, port_id)  { port_id, (uint16_t)SEG_##letter##digit##_Pin }

// [digit 1..4][glyph bit 7..1 -> a..g]. Digit 1 is taken to be the leftmost.
static const seg_pin_t seg_pins[4][7] = {
    { SEG(A,1,PORT_A), SEG(B,1,PORT_A), SEG(C,1,PORT_A), SEG(D,1,PORT_A),
      SEG(E,1,PORT_A), SEG(F,1,PORT_A), SEG(G,1,PORT_A) },
    { SEG(A,2,PORT_A), SEG(B,2,PORT_A), SEG(C,2,PORT_A), SEG(D,2,PORT_A),
      SEG(E,2,PORT_B), SEG(F,2,PORT_B), SEG(G,2,PORT_B) },
    { SEG(A,3,PORT_B), SEG(B,3,PORT_B), SEG(C,3,PORT_B), SEG(D,3,PORT_B),
      SEG(E,3,PORT_B), SEG(F,3,PORT_B), SEG(G,3,PORT_B) },
    { SEG(A,4,PORT_B), SEG(B,4,PORT_B), SEG(C,4,PORT_B), SEG(D,4,PORT_B),
      SEG(E,4,PORT_H), SEG(F,4,PORT_C), SEG(G,4,PORT_C) },
};

// 180-degree rotation. Rotating a 7-segment cell swaps the segment pairs
// a<->d (bit7<->bit4), b<->e (bit6<->bit3) and c<->f (bit5<->bit2); the middle
// bar (bit1) maps onto itself. Digit order reverses too. Persisted in an RTC
// backup register, next to the brightness gain (BKP0R) and the illuminator
// level (BKP1R).
#define FLIP_BKP_MAGIC   0x4900u
#define FLIP_BKP_REG     (RTC->BKP2R)

static bool s_flipped;
static uint16_t s_all_pins[PORT_COUNT];   // every segment pin, per port

static uint8_t flip_byte(uint8_t b)
{
    return (uint8_t)((b & 0b00000011u) |          // g: unchanged
                     ((b & 0b11100000u) >> 3) |   // a,b,c -> d,e,f
                     ((b & 0b00011100u) << 3));   // d,e,f -> a,b,c
}

static void flip_load(void)
{
    uint32_t v = FLIP_BKP_REG;
    s_flipped = ((v & 0xFF00u) == FLIP_BKP_MAGIC) && ((v & 0xFFu) != 0u);
}

void display_init(void)
{
    flip_load();
    for (uint8_t d = 0; d < 4; d++) {
        for (uint8_t s = 0; s < 7; s++) {
            s_all_pins[seg_pins[d][s].port] |= seg_pins[d][s].pin;
        }
    }
    display_blank();
}

void display_write(const display_glyph_t digits[4])
{
    // Flipped: digits[0] lands on the physically rightmost cell and every cell
    // is mirrored, so the frame reads correctly upside down.
    uint16_t lit[PORT_COUNT] = { 0 };
    for (uint8_t pos = 0; pos < 4; pos++) {
        display_glyph_t g = digits[s_flipped ? (3 - pos) : pos];
        uint8_t segs = (g < GLYPH_COUNT) ? glyph_segments[g] : 0xFF;
        if (s_flipped) {
            segs = flip_byte(segs);
        }
        for (uint8_t s = 0; s < 7; s++) {
            if ((segs & (0x80u >> s)) == 0u) {
                lit[seg_pins[pos][s].port] |= seg_pins[pos][s].pin;
            }
        }
    }
    // One BSRR write per port: dark pins set, lit pins reset, in the same write.
    for (uint8_t p = 0; p < PORT_COUNT; p++) {
        uint32_t dark = (uint32_t)(s_all_pins[p] & (uint16_t)~lit[p]);
        port_regs[p]->BSRR = dark | ((uint32_t)lit[p] << 16);
    }
}

void display_blank(void)
{
    for (uint8_t p = 0; p < PORT_COUNT; p++) {
        port_regs[p]->BSRR = s_all_pins[p];
    }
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

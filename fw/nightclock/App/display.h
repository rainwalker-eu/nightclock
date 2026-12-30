#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    GLYPH_0 = 0,
    GLYPH_1,
    GLYPH_2,
    GLYPH_3,
    GLYPH_4,
    GLYPH_5,
    GLYPH_6,
    GLYPH_7,
    GLYPH_8,
    GLYPH_9,
    GLYPH_BLANK,
    GLYPH_DASH,
    GLYPH_H,
    GLYPH_L,
    GLYPH_P,
    GLYPH_A,
    GLYPH_F,
    GLYPH_E,
    GLYPH_t,
    GLYPH_b,
    GLYPH_r,
    GLYPH_l,
    GLYPH_COUNT
} display_glyph_t;

void display_init(void);
void display_write(const display_glyph_t digits[4]);
void display_blank(void);

// 180-degree rotation, for a clock standing the other way up. Applied inside
// display_write (digit order reversed, segments mirrored), so every caller gets
// it without knowing about it. Persisted in a TAMP backup register: survives our
// USB<->battery resets and STOP, lost when the cell is removed.
void display_set_flipped(bool on);
bool display_flipped(void);

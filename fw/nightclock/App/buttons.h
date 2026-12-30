#pragma once

#include <stdbool.h>
#include <stdint.h>

// Four momentary buttons, active-high (wiring/pins in App/board.h). The enum is
// by physical position; UI semantics (which button does what) live in the app
// layer so they can change without touching this driver.
//
// Physical layout — one button per board corner:
//     BUTTON_0 (top-left)     BUTTON_1 (top-right)
//     BUTTON_2 (bottom-left)  BUTTON_3 (bottom-right)
typedef enum {
    BUTTON_0 = 0,   // PB4 (shared BOOT0 net) — top-left
    BUTTON_1,       // PB5 — top-right
    BUTTON_2,       // PB8 — bottom-left
    BUTTON_3,       // PB9 — bottom-right
    BUTTON_COUNT
} button_id_t;

void buttons_init(void);
bool buttons_is_pressed(button_id_t b);
uint32_t buttons_state_mask(void);   // bit b set => BUTTON_b is pressed

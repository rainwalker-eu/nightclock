#include "ui.h"

#include "autobright.h"
#include "buttons.h"
#include "clock.h"
#include "display.h"
#include "illum.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    UI_NORMAL = 0,
    UI_SET_HOUR,
    UI_SET_MINUTE,
    UI_SET_BRIGHT,
    UI_SET_ILLUM,
    UI_SET_FLIP,
    UI_STATE_COUNT
} ui_state_t;

#define IDLE_TIMEOUT   200u   // ~10 s at 50 ms/iter: auto-return to Show
#define BUSY_RECENT     40u   // ~2 s: "recently active" for battery wake hold
#define HOLD_START      10u   // hold-repeat after ~0.5 s
#define HOLD_PERIOD      3u

static ui_state_t s_state;
static bool s_prev[BUTTON_COUNT];
static uint32_t s_hold[BUTTON_COUNT];
static uint32_t s_blink;
static uint32_t s_idle;
static bool s_illum_req;

void ui_init(void)
{
    s_state = UI_NORMAL;
    for (uint32_t i = 0; i < BUTTON_COUNT; i++) {
        s_prev[i] = false;
        s_hold[i] = 0;
    }
    s_blink = 0;
    s_idle = 0;
    s_illum_req = false;
}

void ui_tick(void)
{
    bool raw[BUTTON_COUNT];
    for (uint32_t i = 0; i < BUTTON_COUNT; i++)
        raw[i] = buttons_is_pressed((button_id_t)i);

    // When the display is flipped 180°, the physical corners swap in pairs
    // (0↔3, 1↔2) so that button roles stay in the same visual position.
    bool p[BUTTON_COUNT];
    if (display_flipped()) {
        p[BUTTON_0] = raw[BUTTON_3];
        p[BUTTON_1] = raw[BUTTON_2];
        p[BUTTON_2] = raw[BUTTON_1];
        p[BUTTON_3] = raw[BUTTON_0];
    } else {
        for (uint32_t i = 0; i < BUTTON_COUNT; i++)
            p[i] = raw[i];
    }
    for (uint32_t i = 0; i < BUTTON_COUNT; i++)
        s_hold[i] = p[i] ? (s_hold[i] + 1u) : 0u;

    bool e_mode = p[BUTTON_0] && !s_prev[BUTTON_0];   // edge only
    bool e_alt  = p[BUTTON_2] && !s_prev[BUTTON_2];   // edge only
    bool inc = (p[BUTTON_1] && !s_prev[BUTTON_1]) ||
               (p[BUTTON_1] && s_hold[BUTTON_1] > HOLD_START && (s_hold[BUTTON_1] % HOLD_PERIOD) == 0u);
    bool dec = (p[BUTTON_3] && !s_prev[BUTTON_3]) ||
               (p[BUTTON_3] && s_hold[BUTTON_3] > HOLD_START && (s_hold[BUTTON_3] % HOLD_PERIOD) == 0u);

    bool activity = e_mode || e_alt ||
                    (p[BUTTON_1] && !s_prev[BUTTON_1]) || (p[BUTTON_3] && !s_prev[BUTTON_3]);

    for (uint32_t i = 0; i < BUTTON_COUNT; i++) {
        s_prev[i] = p[i];
    }

    if (e_mode) {
        s_state = (ui_state_t)((s_state + 1u) % UI_STATE_COUNT);
        s_blink = 0;
    }
    if (e_alt) {
        if (s_state == UI_NORMAL) {
            s_illum_req = true;          // torch on request
        } else {
            s_state = UI_NORMAL;         // exit setting
        }
    }
    if (inc || dec) {
        clock_time_t t = clock_get();
        switch (s_state) {
        case UI_SET_HOUR:
            clock_set_hour((uint8_t)((t.h + (inc ? 1u : 23u)) % 24u));
            break;
        case UI_SET_MINUTE:
            clock_set_minute((uint8_t)((t.m + (inc ? 1u : 59u)) % 60u));
            break;
        case UI_SET_BRIGHT:
            autobright_adjust_gain(inc ? +1 : -1);
            break;
        case UI_SET_ILLUM:
            illum_adjust_level(inc ? +1 : -1);
            break;
        case UI_SET_FLIP: {
            // Two states, so either button just toggles.
            display_set_flipped(!display_flipped());
            // The button remap swaps 0↔3 and 1↔2 — realign the edge/hold
            // trackers so the next tick doesn't see phantom edges.
            bool tp;  uint32_t th;
            tp = s_prev[BUTTON_0]; s_prev[BUTTON_0] = s_prev[BUTTON_3]; s_prev[BUTTON_3] = tp;
            tp = s_prev[BUTTON_1]; s_prev[BUTTON_1] = s_prev[BUTTON_2]; s_prev[BUTTON_2] = tp;
            th = s_hold[BUTTON_0]; s_hold[BUTTON_0] = s_hold[BUTTON_3]; s_hold[BUTTON_3] = th;
            th = s_hold[BUTTON_1]; s_hold[BUTTON_1] = s_hold[BUTTON_2]; s_hold[BUTTON_2] = th;
            break;
        }
        default:
            break;
        }
    }

    s_idle = activity ? 0u : (s_idle + 1u);
    if (s_state != UI_NORMAL && s_idle > IDLE_TIMEOUT) {
        s_state = UI_NORMAL;
    }

    // Render
    display_glyph_t d[4];
    if (s_state == UI_SET_BRIGHT) {
        // "br" + level 1..5 (gain -2..+2)
        d[0] = GLYPH_b;
        d[1] = GLYPH_r;
        d[2] = GLYPH_BLANK;
        d[3] = (display_glyph_t)(GLYPH_0 + (autobright_gain() + 3));
    } else if (s_state == UI_SET_ILLUM) {
        // "FL" + level 0..3 (0 = illuminator off)
        d[0] = GLYPH_F;
        d[1] = GLYPH_L;
        d[2] = GLYPH_BLANK;
        d[3] = (display_glyph_t)(GLYPH_0 + illum_level());
    } else if (s_state == UI_SET_FLIP) {
        // "FLIP" — the rotation itself shows the current state
        d[0] = GLYPH_F;
        d[1] = GLYPH_L;
        d[2] = GLYPH_1;   // I
        d[3] = GLYPH_P;
    } else {
        clock_time_t t = clock_get();
        d[0] = (display_glyph_t)(t.h / 10);
        d[1] = (display_glyph_t)(t.h % 10);
        d[2] = (display_glyph_t)(t.m / 10);
        d[3] = (display_glyph_t)(t.m % 10);
        s_blink++;
        if ((s_blink & 0x08u) != 0u) {
            if (s_state == UI_SET_HOUR) {
                d[0] = GLYPH_BLANK;
                d[1] = GLYPH_BLANK;
            } else if (s_state == UI_SET_MINUTE) {
                d[2] = GLYPH_BLANK;
                d[3] = GLYPH_BLANK;
            }
        }
    }
    display_write(d);
}

bool ui_take_illuminator_request(void)
{
    bool r = s_illum_req;
    s_illum_req = false;
    return r;
}

bool ui_illuminator_pending(void)
{
    return s_illum_req;
}

bool ui_is_busy(void)
{
    return (s_state != UI_NORMAL) || (s_idle < BUSY_RECENT);
}

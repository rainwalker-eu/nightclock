#include "illum.h"

#include "brightness.h"
#include "buttons.h"
#include "clock.h"
#include "display.h"

#include "main.h"            // RTC backup register for the level setting

// Peak rail voltage per level. Level 0 = disabled. The high end of the curve is
// very steep (measured: 2600 mV ~26 mA, 2900 mV ~170 mA, 3300 mV ~400 mA — the
// last two are USB-only), so all three levels sit in the coin-cell-friendly band.
static const uint16_t peak_mv[] = { 0u, 2500u, 2600u, 2700u };
#define ILLUM_LEVEL_MAX  3
#define ILLUM_END_MV     2300u   // fade lands on night brightness, then auto takes over

// Auto-trigger: was at least this bright, then dropped below this -> "lights off".
#define TRIG_HIGH_LUX     30u
#define TRIG_LOW_LUX       5u

// Durations in ticks (~50 ms each while active).
#define RAMP_TICKS        16u    // ~0.8 s smooth rise
#define HOLD_TICKS       100u    // ~5 s at peak
#define FADE_STEP_TICKS   20u    // hold each 25 mV fade step ~1 s (even, fine steps)
#define MV_STEP           25u    // fade step (ladder resolution is ~12 mV)

// Persisted level (RTC backup reg; survives our resets/STOP, lost on cell removal).
#define LEVEL_BKP_MAGIC   0x4800u
#define LEVEL_BKP_REG     (RTC->BKP1R)
#define LEVEL_DEFAULT     1

static bool s_active;
static uint32_t s_tick;
static uint16_t s_start_mv;
static uint16_t s_peak;
static uint32_t s_prev_lux;
static bool s_have_prev;
static int s_level;
static bool s_armed;       // true once exit buttons have been released since start

static void level_save(void)
{
    LEVEL_BKP_REG = LEVEL_BKP_MAGIC | (uint32_t)s_level;
}

static void level_load(void)
{
    uint32_t v = LEVEL_BKP_REG;
    if ((v & 0xFF00u) == LEVEL_BKP_MAGIC) {
        int l = (int)(v & 0xFFu);
        s_level = (l < 0) ? 0 : (l > ILLUM_LEVEL_MAX ? ILLUM_LEVEL_MAX : l);
    } else {
        s_level = LEVEL_DEFAULT;
    }
}

static void start(void)
{
    if (s_level == 0) {
        return;                       // disabled
    }
    s_active = true;
    s_tick = 0;
    s_start_mv = brightness_get_mv();
    s_peak = peak_mv[s_level];
    if (s_start_mv > s_peak) {
        s_peak = s_start_mv;          // never ramp downward
    }
    // If a button is held right now (manual trigger), don't let it count as an
    // exit until it's released first; auto-trigger arms immediately (no button).
    s_armed = !(buttons_is_pressed(BUTTON_0) || buttons_is_pressed(BUTTON_2));
}

void illum_init(void)
{
    s_active = false;
    s_tick = 0;
    s_have_prev = false;
    s_prev_lux = 0;
    level_load();
}

void illum_request(void)
{
    start();
}

void illum_feed_lux(uint32_t lux)
{
    if (!s_active && s_level != 0 && s_have_prev &&
        s_prev_lux > TRIG_HIGH_LUX && lux < TRIG_LOW_LUX) {
        start();
    }
    s_prev_lux = lux;
    s_have_prev = true;
}

bool illum_active(void)
{
    return s_active;
}

static void show_time(void)
{
    clock_time_t t = clock_get();
    display_glyph_t d[4] = {
        (display_glyph_t)(t.h / 10),
        (display_glyph_t)(t.h % 10),
        (display_glyph_t)(t.m / 10),
        (display_glyph_t)(t.m % 10),
    };
    display_write(d);
}

void illum_tick(void)
{
    // Exit on a BTN0/BTN2 press, but only once the buttons have been released at
    // least once since start — so the held trigger press runs the torch instead
    // of instantly cancelling it. Once armed, a press exits immediately.
    bool pressed = buttons_is_pressed(BUTTON_0) || buttons_is_pressed(BUTTON_2);
    if (!pressed) {
        s_armed = true;
    } else if (s_armed) {
        s_active = false;
        return;
    }

    uint16_t mv;
    uint32_t t = s_tick;

    if (t < RAMP_TICKS) {
        mv = (uint16_t)(s_start_mv + ((uint32_t)(s_peak - s_start_mv) * t) / RAMP_TICKS);
    } else if (t < RAMP_TICKS + HOLD_TICKS) {
        mv = s_peak;
    } else {
        // Fade: drop one 25 mV step every FADE_STEP_TICKS, down to night level.
        uint32_t step = (t - (RAMP_TICKS + HOLD_TICKS)) / FADE_STEP_TICKS;
        int32_t m = (int32_t)s_peak - (int32_t)(MV_STEP * step);
        if (m <= (int32_t)ILLUM_END_MV) {
            s_active = false;   // ends on night brightness; auto-brightness resumes
            return;
        }
        mv = (uint16_t)m;
    }

    brightness_set_mv(mv);
    show_time();
    s_tick++;
}

void illum_adjust_level(int delta)
{
    int l = s_level + delta;
    if (l < 0) l = 0;
    if (l > ILLUM_LEVEL_MAX) l = ILLUM_LEVEL_MAX;
    if (l != s_level) {
        s_level = l;
        level_save();
    }
}

int illum_level(void)
{
    return s_level;
}

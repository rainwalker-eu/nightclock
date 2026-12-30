#include "autobright.h"
#include "brightness.h"

#include "stm32u0xx_hal.h"   // TAMP backup register for the gain setting

// Rail voltage per level and the ambient ceiling (lux) up to which each level is
// the target. Levels 0..7 (2300..2475 mV, fine 25 mV steps) are the night/dim
// range; 8..11 (2525..2750 mV, larger steps as the VOUT->brightness curve steepens)
// add daytime headroom and are USB-only (battery clamps at level 4). The brighter
// rail levels (>2475) and the upper lux thresholds are starting points — tune on
// hardware against the CDC lux/level log.
static const uint16_t level_mv[]  = { 2300u, 2325u, 2350u, 2375u, 2400u, 2425u, 2450u, 2475u,
                                      2525u, 2575u, 2650u, 2750u };
static const uint16_t ceil_lux[]  = {    3u,    6u,   10u,   25u,   55u,  185u,  400u,  700u,
                                     1200u, 2500u, 5000u, 9999u };
#define LEVEL_N  (sizeof(level_mv) / sizeof(level_mv[0]))

// Coin-cell clamp on battery (USB gets the full range). Level 4 (2400 mV,
// ~427 uA) — fine on CR2450 (~2 months), heavier on CR2032.
#define BATTERY_MAX_LEVEL  4u

// Dim only once ambient falls to this fraction of the lower level's ceiling, to
// avoid chattering at a boundary.
#define HYST_NUM  7u
#define HYST_DEN  10u

// User brightness as a MULTIPLIER on the auto level, not an offset:
//   output = round(auto_level * (4 + gain) / 4),  gain in [-2, +2]
// So night (auto_level 0) stays 0 at any gain (0 * x = 0) — turning it up for
// daytime never makes the night display bright. Persisted in a TAMP backup
// register (survives our USB<->battery resets and STOP; lost on battery removal).
#define GAIN_MIN          (-2)
#define GAIN_MAX          (2)
#define GAIN_BKP_MAGIC    0x4700u           // marker in the high byte
#define GAIN_BKP_REG      (TAMP->BKP0R)

static uint8_t cur;          // smoothed AUTO level (from lux), before gain
static int8_t  s_gain;       // user multiplier setting
static uint8_t s_out_level;  // actual output level after gain + power clamp
static uint16_t s_out_mv;

static int8_t clamp_gain(int v)
{
    if (v < GAIN_MIN) return GAIN_MIN;
    if (v > GAIN_MAX) return GAIN_MAX;
    return (int8_t)v;
}

static void gain_load(void)
{
    uint32_t v = GAIN_BKP_REG;
    if ((v & 0xFF00u) == GAIN_BKP_MAGIC) {
        s_gain = clamp_gain((int)(v & 0xFFu) - 2);   // stored as gain+2 (0..4)
    } else {
        s_gain = 0;
    }
}

static void gain_save(void)
{
    GAIN_BKP_REG = GAIN_BKP_MAGIC | (uint32_t)(s_gain + 2);
}

static uint8_t level_for_lux(uint32_t lux)
{
    for (uint8_t l = 0; l < LEVEL_N; l++) {
        if (lux <= ceil_lux[l]) {
            return l;
        }
    }
    return (uint8_t)(LEVEL_N - 1u);
}

void autobright_init(void)
{
    cur = 0;
    gain_load();
    s_out_level = 0;
    s_out_mv = level_mv[0];
    brightness_set_mv(s_out_mv);
}

void autobright_update(uint32_t lux, power_source_t src)
{
    // 1. Smoothed AUTO level from lux (brighten now, dim with hysteresis).
    uint8_t target = level_for_lux(lux);
    if (target > cur) {
        cur = target;
    } else if (target < cur) {
        uint32_t down = (ceil_lux[cur - 1u] * HYST_NUM) / HYST_DEN;
        if (lux < down) {
            cur = target;
        }
    }

    // 2. Apply the user multiplier, then clamp by power source.
    uint8_t max_level = (src == POWER_USB) ? (uint8_t)(LEVEL_N - 1u) : BATTERY_MAX_LEVEL;
    uint32_t scaled = ((uint32_t)cur * (uint32_t)(4 + s_gain) + 2u) / 4u;   // round
    uint8_t out = (scaled > max_level) ? max_level : (uint8_t)scaled;

    s_out_level = out;
    s_out_mv = level_mv[out];
    brightness_set_mv(s_out_mv);
}

void autobright_band(uint32_t *lo, uint32_t *hi)
{
    // Lux window the current smoothed level stays in: above ceil_lux[cur] we'd
    // brighten, below the (hysteresis) dim threshold we'd darken. Feeding this to
    // the OPT3001 window comparator makes its INT fire exactly when a level change
    // is due — and a lights-off drop blows straight through the low edge.
    *hi = ceil_lux[cur];
    *lo = (cur == 0u) ? 0u : ((uint32_t)ceil_lux[cur - 1u] * HYST_NUM) / HYST_DEN;
}

void autobright_adjust_gain(int delta)
{
    int8_t g = clamp_gain((int)s_gain + delta);
    if (g != s_gain) {
        s_gain = g;
        gain_save();
    }
}

int autobright_gain(void)
{
    return s_gain;
}

uint8_t autobright_level(void)
{
    return s_out_level;
}

uint16_t autobright_mv(void)
{
    return s_out_mv;
}

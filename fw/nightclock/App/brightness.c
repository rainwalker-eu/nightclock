#include "brightness.h"
#include "tps631013.h"

// Default applied at boot (before any auto-brightness policy). 2500 mV reads as
// comfortably visible in room light per hardware measurement; full POR is 3.3 V
// (harsh). Empirical map: ~2300 mV = night-dim, ~2200 mV = effectively off.
#define BRIGHTNESS_MV_DEFAULT  2500u

static uint16_t s_mv = BRIGHTNESS_MV_DEFAULT;
static bool s_ok;

void brightness_init(void)
{
    s_ok = tps631013_init();
    s_mv = BRIGHTNESS_MV_DEFAULT;
    if (s_ok) {
        tps631013_set_vout_mv(s_mv);
    }
}

void brightness_set_mv(uint16_t mv)
{
    if (mv < BRIGHTNESS_MV_MIN) {
        mv = BRIGHTNESS_MV_MIN;
    }
    if (mv > BRIGHTNESS_MV_MAX) {
        mv = BRIGHTNESS_MV_MAX;
    }
    s_mv = mv;
    if (s_ok) {
        tps631013_set_vout_mv(mv);
    }
}

uint16_t brightness_get_mv(void)
{
    return s_mv;
}

bool brightness_available(void)
{
    return s_ok;
}

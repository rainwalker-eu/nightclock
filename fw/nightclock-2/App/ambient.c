#include "ambient.h"
#include "opt3001.h"

// Thin wrapper over the OPT3001 driver. Kept as a separate layer so ambient
// policy (smoothing, self-illumination compensation for auto-brightness) can be
// added here without touching the sensor driver or the app.

void ambient_init(void)
{
    opt3001_init();
}

bool ambient_has_opt3001(void)
{
    return opt3001_present();
}

uint32_t ambient_read_lux(void)
{
    return opt3001_read_lux();
}

bool ambient_arm_window(uint32_t lo_lux, uint32_t hi_lux)
{
    return opt3001_set_window_lux(lo_lux, hi_lux);
}

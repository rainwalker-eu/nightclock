#include "app.h"

#include "ambient.h"
#include "autobright.h"
#include "brightness.h"
#include "buttons.h"
#include "cdc.h"
#include "clock.h"
#include "display.h"
#include "illum.h"
#include "lowpower.h"
#include "power.h"
#include "ui.h"

#include "main.h"

#include <stdio.h>

#ifdef SLEEP_BASELINE
extern void sleep_baseline_run_forever(void);
#endif

static uint32_t s_last_print_ms;

// Incremented in USB_IRQHandler, cleared every awake-loop iteration. If the USB
// IRQ storms (VddUSB lost on unplug) and traps the CPU, the loop stops clearing
// it and the ISR resets out once it crosses its threshold.
volatile uint32_t g_usb_isr_count;

// One iteration of the USB-powered (awake) loop: auto-brightness tracks ambient
// at full range, UI (time display + setting) on the display, state to the CDC log.
static void awake_tick(void)
{
    g_usb_isr_count = 0;   // proof the loop is alive (feeds the ISR storm-breaker)

    uint32_t lux = ambient_read_lux();
    if (ui_take_illuminator_request()) {
        illum_request();
    }
    illum_feed_lux(lux);

    if (illum_active()) {
        illum_tick();            // torch overrides normal display + auto-brightness
    } else {
        autobright_update(lux, POWER_USB);
        ui_tick();
    }

    uint32_t now = HAL_GetTick();
    if (now - s_last_print_ms >= 1000) {
        s_last_print_ms = now;
        if (cdc_is_connected()) {
            clock_time_t t = clock_get();
            char line[64];
            int n = snprintf(line, sizeof(line),
                             "T=%02u:%02u lux=%5lu L=%u rail=%4umV opt=%u\r\n",
                             t.h, t.m,
                             (unsigned long)lux,
                             (unsigned)autobright_level(),
                             (unsigned)brightness_get_mv(),
                             (unsigned)ambient_has_opt3001());
            if (n > 0) {
                cdc_write(line, (uint32_t)n);
            }
        }
    }

    LL_mDelay(50);
}

void app_main(void)
{
    display_init();      // all segments dark
    brightness_init();   // FB ladder to a safe default
    power_init();
    buttons_init();
    clock_init();
    ambient_init();      // OPT3001
    cdc_init();
    autobright_init();
    ui_init();
    illum_init();

#ifdef SLEEP_BASELINE
    sleep_baseline_run_forever();   // never returns
#endif

    // First-boot convenience: seed a known time if the RTC is at 00:00:00.
    clock_time_t t0 = clock_get();
    if (t0.h == 0 && t0.m == 0 && t0.s == 0) {
        clock_set_hour(12);
        clock_set_minute(34);
    }

    // Set the rail to the right brightness for the current ambient/source and
    // let it settle, so when the first frame lights the display (in the loop
    // below) it comes up clean and at the correct brightness — no flash.
    autobright_update(ambient_read_lux(), power_source());
    LL_mDelay(20);

    // Both power transitions go through a reset so each regime always starts
    // from a clean state: USB-unplug resets into the battery path, USB-plug
    // resets out of it. (RTC time survives in the backup domain.)
    if (power_source() == POWER_USB) {
        power_enable_unplug_exti();
        for (;;) {
            awake_tick();
            if (power_on_battery_raw()) {
                NVIC_SystemReset();   // USB unplugged -> reboot into battery path
            }
        }
    } else {
        lowpower_battery_run();        // battery; resets back here when USB is plugged
    }
}

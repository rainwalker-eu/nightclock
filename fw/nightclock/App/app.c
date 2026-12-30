#include "app.h"

#include "ambient.h"
#include "autobright.h"
#include "brightness.h"
#include "buttons.h"
#include "clock.h"
#include "display.h"
#include "illum.h"
#include "lowpower.h"
#include "power.h"
#include "ui.h"
#include "cdc.h"

#include "stm32u0xx_hal.h"
#include "stm32u0xx_ll_utils.h"

#include "ux_api.h"
#include "ux_device_stack.h"

#include <stdio.h>

#ifdef SLEEP_BASELINE
extern void sleep_baseline_run_forever(void);
#endif

static uint32_t s_last_print_ms;

// Incremented in USB_DRD_FS_IRQHandler, cleared every awake-loop iteration. If
// the USB IRQ storms (VddUSB lost on unplug) and traps the CPU, the loop stops
// clearing it and the ISR resets out once it crosses its threshold.
volatile uint32_t g_usb_isr_count;

// One iteration of the USB-powered (awake) loop: USBX serviced, auto-brightness
// tracks ambient at full range, UI (time display + setting) on the display,
// state to the CDC log.
static void awake_tick(void)
{
    g_usb_isr_count = 0;   // proof the loop is alive (feeds the ISR storm-breaker)

    ux_device_stack_tasks_run();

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
                             "T=%02u:%02u lux=%5lu L=%u rail=%4umV src=USB\r\n",
                             t.h, t.m,
                             (unsigned long)lux,
                             (unsigned)autobright_level(),
                             (unsigned)autobright_mv());
            if (n > 0) {
                cdc_write(line, (uint32_t)n);
            }
        }
    }

    LL_mDelay(50);
}

void app_main(void)
{
    // Blank + clear the display first, so nothing garbage-y shows during the
    // rest of init (OE was already blanked in main() USER CODE 2; display_init
    // also clears the shift-register latches and leaves the display dark).
    display_init();
    brightness_init();   // probe TPS631013 over I2C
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
    // resets out of it. (RTC time survives in the backup domain.) This avoids
    // leftover USB-active state — e.g. HSI48 — keeping current high after a
    // plug/unplug, and avoids re-initialising USB by hand.
    if (power_source() == POWER_USB) {
        // Keep PA5 statically pulled up so unplug is detectable, and arm a
        // high-priority EXTI on its falling edge: on unplug the USB ISR hangs
        // (dead transceiver) before the loop can poll PA5, so the EXTI is what
        // actually preempts the hang and resets us into the battery path.
        power_awake_pullup_enable();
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

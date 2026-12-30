#include "lowpower.h"

#include "ambient.h"
#include "autobright.h"
#include "buttons.h"
#include "clock.h"
#include "display.h"
#include "illum.h"
#include "power.h"
#include "ui.h"

#include "stm32u0xx_hal.h"
#include "stm32u0xx_ll_bus.h"
#include "stm32u0xx_ll_crs.h"
#include "stm32u0xx_ll_exti.h"
#include "stm32u0xx_ll_rcc.h"
#include "stm32u0xx_ll_rtc.h"
#include "stm32u0xx_ll_system.h"

#include <stdint.h>

// PCD handle owned by Core/Src/usb.c.
extern PCD_HandleTypeDef hpcd_USB_DRD_FS;

#define WAKE_PERIOD_S      1u

static void shutdown_usb(void)
{
    HAL_PCD_Stop(&hpcd_USB_DRD_FS);
    HAL_NVIC_DisableIRQ(USB_DRD_FS_IRQn);
    NVIC_ClearPendingIRQ(USB_DRD_FS_IRQn);
    __HAL_RCC_USB_CLK_DISABLE();
    LL_RCC_HSI48_Disable();
    LL_CRS_DisableFreqErrorCounter();
    LL_CRS_DisableAutoTrimming();
    LL_APB1_GRP1_DisableClock(LL_APB1_GRP1_PERIPH_CRS);
}

static void setup_rtc_wakeup(uint32_t period_seconds)
{
    LL_RTC_DisableWriteProtection(RTC);
    LL_RTC_WAKEUP_Disable(RTC);
    while (LL_RTC_IsActiveFlag_WUTW(RTC) == 0) {
    }
    LL_RTC_ClearFlag_WUT(RTC);
    LL_RTC_WAKEUP_SetAutoReload(RTC, period_seconds - 1u);   // 1 Hz ck_spre
    LL_RTC_WAKEUP_SetClock(RTC, LL_RTC_WAKEUPCLOCK_CKSPRE);
    LL_RTC_EnableIT_WUT(RTC);
    LL_RTC_WAKEUP_Enable(RTC);
    LL_RTC_EnableWriteProtection(RTC);

    LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_19);          // RTC wakeup -> EXTI19
    LL_EXTI_EnableRisingTrig_0_31(LL_EXTI_LINE_19);
    NVIC_SetPriority(RTC_TAMP_IRQn, 3);
    NVIC_EnableIRQ(RTC_TAMP_IRQn);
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

static void arm_button_exti(void)
{
    // Wake from STOP on any of the four buttons (PB4/PB5/PB8/PB9 -> EXTI lines
    // 4/5/8/9, rising). Line 5 shares the input with PA5/POWER_STATE, but that
    // EXTI is only armed (PORTA, falling) in the USB-awake path, never alongside
    // this — here PB5 owns line 5 (PORTB, rising). The handler clears the flags
    // unconditionally (see the exact-match note in EXTI4_15_IRQHandler).
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTB, LL_EXTI_CONFIG_LINE4);
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTB, LL_EXTI_CONFIG_LINE5);
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTB, LL_EXTI_CONFIG_LINE8);
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTB, LL_EXTI_CONFIG_LINE9);

    LL_EXTI_InitTypeDef e = {0};
    e.Line_0_31   = LL_EXTI_LINE_4 | LL_EXTI_LINE_5 | LL_EXTI_LINE_8 | LL_EXTI_LINE_9;
    e.LineCommand = ENABLE;
    e.Mode        = LL_EXTI_MODE_IT;
    e.Trigger     = LL_EXTI_TRIGGER_RISING;
    LL_EXTI_Init(&e);

    NVIC_EnableIRQ(EXTI4_15_IRQn);
}

// Point the OPT3001 window comparator at the lux band of the current brightness
// level, so the sensor's INT trips the instant ambient light leaves it.
static void arm_ambient_window(void)
{
    uint32_t lo, hi;
    autobright_band(&lo, &hi);
    ambient_arm_window(lo, hi);
}

static void arm_opt_int_exti(void)
{
    // OPT3001 INT on PA15 (EXTI line 15), active-low (open-drain + PA15 pull-up),
    // so wake on the FALLING edge. main()'s USER CODE 2 masked this line (CubeMX
    // had armed it rising on a then-floating pin); re-point it falling and
    // re-enable it here, now that the sensor actively drives INT. NVIC EXTI4_15
    // is already enabled by arm_button_exti(); the handler just clears the flag.
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTA, LL_EXTI_CONFIG_LINE15);
    LL_EXTI_DisableRisingTrig_0_31(LL_EXTI_LINE_15);
    LL_EXTI_EnableFallingTrig_0_31(LL_EXTI_LINE_15);
    LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_15);
}

// Run the UI awake (display + buttons + brightness tracking) until the user
// stops interacting, then return so the caller can go back to STOP.
static void ui_session(void)
{
    for (;;) {
        autobright_update(ambient_read_lux(), POWER_BATTERY);
        ui_tick();
        // Yield the instant the torch is requested — don't wait for the button
        // to be released (the caller starts the illuminator, which handles the
        // still-held button via its own grace period). Otherwise a held BTN2
        // would keep this loop spinning and the torch would never start.
        if (ui_illuminator_pending()) {
            return;
        }
        if (!ui_is_busy() && buttons_state_mask() == 0u) {
            break;
        }
        HAL_Delay(50);
    }
}

void lowpower_battery_run(void)
{
    shutdown_usb();
    autobright_update(ambient_read_lux(), POWER_BATTERY);
    show_time();

    // Leave only the RTC wakeup armed.
    NVIC->ICER[0] = 0xFFFFFFFFU;
    NVIC->ICPR[0] = 0xFFFFFFFFU;
    SCB->ICSR     = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
    setup_rtc_wakeup(WAKE_PERIOD_S);
    arm_button_exti();
    arm_ambient_window();   // bracket the current level
    arm_opt_int_exti();     // sensor INT now wakes us on the next light change

    uint8_t last_min = 0xFFu;

    for (;;) {
        // USB plugged? Reboot into the USB-awake path (RTC time is retained).
        if (power_source() == POWER_USB) {
            NVIC_SystemReset();
        }

        uint32_t lux = ambient_read_lux();   // every wake: feeds the illuminator drop-detector
        illum_feed_lux(lux);

        // Woken by (or holding) a button -> run the UI awake until idle; it may
        // request the illuminator.
        if (buttons_state_mask() != 0u && !illum_active()) {
            ui_session();
            if (ui_take_illuminator_request()) {
                illum_request();
            }
            last_min = 0xFFu;
        }

        if (illum_active()) {
            while (illum_active()) {
                illum_tick();
                HAL_Delay(50);
            }
            last_min = 0xFFu;          // force a clean time redraw after the torch
            lux = ambient_read_lux();  // refresh: the room state may have changed
        }

        // Track brightness and re-arm the sensor window on every wake, so the
        // next ambient change (or a lights-off drop) trips the INT immediately.
        autobright_update(lux, POWER_BATTERY);
        arm_ambient_window();

        clock_time_t t = clock_get();
        if (t.m != last_min) {
            show_time();
            last_min = t.m;
        }

        LL_RTC_ClearFlag_WUT(RTC);
        LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_19);
        LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_4 | LL_EXTI_LINE_5 |
                                     LL_EXTI_LINE_8 | LL_EXTI_LINE_9);
        LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_15);   // OPT3001 INT wake
        NVIC_ClearPendingIRQ(RTC_TAMP_IRQn);
        NVIC_ClearPendingIRQ(EXTI4_15_IRQn);

        // STOP2 — rail held by TPS631013, display held by the SR latches.
        HAL_SuspendTick();
        HAL_PWREx_EnterSTOP2Mode(PWR_STOPENTRY_WFI);
        HAL_ResumeTick();
    }
}

// RTC + TAMP wake handler. Guarded so it doesn't clash with the copy in the
// SLEEP_BASELINE harness (that build never reaches lowpower_battery_run).
#ifndef SLEEP_BASELINE
void RTC_TAMP_IRQHandler(void)
{
    if (LL_RTC_IsActiveFlag_WUT(RTC)) {
        LL_RTC_ClearFlag_WUT(RTC);
    }
    LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_19);
}
#endif

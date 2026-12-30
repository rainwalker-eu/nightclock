#include "lowpower.h"

#include "ambient.h"
#include "autobright.h"
#include "board.h"
#include "buttons.h"
#include "clock.h"
#include "display.h"
#include "illum.h"
#include "power.h"
#include "ui.h"

#include <stdint.h>

// PCD handle owned by USB_DEVICE/Target/usbd_conf.c.
extern PCD_HandleTypeDef hpcd_USB_FS;

static void shutdown_usb(void)
{
    HAL_PCD_Stop(&hpcd_USB_FS);
    HAL_NVIC_DisableIRQ(USB_IRQn);
    NVIC_ClearPendingIRQ(USB_IRQn);
    // Transceiver powered down and held in reset, D+ pullup off.
    USB->BCDR = 0;
    USB->CNTR = USB_CNTR_FRES | USB_CNTR_PDWN;
    __HAL_RCC_USB_CLK_DISABLE();

    LL_CRS_DisableFreqErrorCounter();
    LL_CRS_DisableAutoTrimming();
    LL_APB1_GRP1_DisableClock(LL_APB1_GRP1_PERIPH_CRS);
    LL_RCC_HSI48_Disable();
    LL_SYSCFG_VREFINT_DisableHSI48();   // the HSI48 reference buffer draws on its own
}

static void configure_stop(void)
{
    // Stop with the regulator in low-power mode and VREFINT switched off
    // (ultra-low-power); fast wakeup = don't wait for VREFINT on the way out.
    LL_PWR_EnableUltraLowPower();
    LL_PWR_EnableFastWakeUp();
    LL_PWR_SetRegulModeLP(LL_PWR_REGU_LPMODES_LOW_POWER);
    LL_PWR_SetPowerMode(LL_PWR_MODE_STOP);
    // Wake straight onto HSI16 (the run clock) instead of the default MSI, so
    // I2C timing and delays stay valid without re-running the clock setup.
    LL_RCC_SetClkAfterWakeFromStop(LL_RCC_STOP_WAKEUPCLOCK_HSI);

    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_ADC1);

    // A debug session leaves "keep clocks in Stop" set until power is cycled.
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_DBGMCU);
    DBGMCU->CR = 0;
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_DBGMCU);
}

static void setup_rtc_wakeup(void)
{
    LL_RTC_DisableWriteProtection(RTC);
    LL_RTC_WAKEUP_Disable(RTC);
    while (LL_RTC_IsActiveFlag_WUTW(RTC) == 0) {
    }
    LL_RTC_ClearFlag_WUT(RTC);
    LL_RTC_WAKEUP_SetAutoReload(RTC, 0);                     // every ck_spre tick
    LL_RTC_WAKEUP_SetClock(RTC, LL_RTC_WAKEUPCLOCK_CKSPRE);  // 1 Hz
    LL_RTC_EnableIT_WUT(RTC);
    LL_RTC_WAKEUP_Enable(RTC);
    LL_RTC_EnableWriteProtection(RTC);

    LL_EXTI_ClearFlag_0_31(LL_EXTI_LINE_20);        // RTC wakeup -> EXTI20
    LL_EXTI_EnableRisingTrig_0_31(LL_EXTI_LINE_20);
    LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_20);
    NVIC_SetPriority(RTC_IRQn, 3);
    NVIC_EnableIRQ(RTC_IRQn);
}

static void arm_button_exti(void)
{
    // Wake from Stop on any of the four buttons, rising edge (active high):
    // BTN0 PD2 and BTN1 PC3 are lines 2/3 (EXTI2_3), BTN2 PC4 and BTN3 PC5 are
    // lines 4/5 (EXTI4_15). The handlers only clear the flags — the wake itself
    // is the effect.
    LL_SYSCFG_SetEXTISource(LL_SYSCFG_EXTI_PORTD, LL_SYSCFG_EXTI_LINE2);
    LL_SYSCFG_SetEXTISource(LL_SYSCFG_EXTI_PORTC, LL_SYSCFG_EXTI_LINE3);
    LL_SYSCFG_SetEXTISource(LL_SYSCFG_EXTI_PORTC, LL_SYSCFG_EXTI_LINE4);
    LL_SYSCFG_SetEXTISource(LL_SYSCFG_EXTI_PORTC, LL_SYSCFG_EXTI_LINE5);

    LL_EXTI_InitTypeDef e = {0};
    e.Line_0_31   = LL_EXTI_LINE_2 | LL_EXTI_LINE_3 | LL_EXTI_LINE_4 | LL_EXTI_LINE_5;
    e.LineCommand = ENABLE;
    e.Mode        = LL_EXTI_MODE_IT;
    e.Trigger     = LL_EXTI_TRIGGER_RISING;
    LL_EXTI_Init(&e);

    NVIC_SetPriority(EXTI2_3_IRQn, 3);
    NVIC_EnableIRQ(EXTI2_3_IRQn);
    // EXTI4_15 also carries the OPT3001 INT (PA15, line 15, falling), which
    // MX_GPIO_Init already configured.
    NVIC_SetPriority(EXTI4_15_IRQn, 3);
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

// USB plugged while on battery: reboot into the USB path (RTC time is retained).
// Checked inside every loop that can keep the MCU awake, not just between
// sleeps — a held button must not hide the cable. In particular, holding BTN0
// while plugging in has to reach the bootloader, which looks at the button
// right after this reset.
static void reset_if_usb(void)
{
    if (power_source() == POWER_USB) {
        NVIC_SystemReset();
    }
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

// Run the UI awake (display + buttons + brightness tracking) until the user
// stops interacting, then return so the caller can go back to Stop.
static void ui_session(void)
{
    for (;;) {
        reset_if_usb();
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
        LL_mDelay(50);
    }
}

// Stop until the next interrupt. The segment pins and the FB ladder pins hold
// their state, so the display stays lit at the selected brightness.
static void enter_stop(void)
{
    HAL_SuspendTick();
    LL_PWR_ClearFlag_WU();
    LL_LPM_EnableDeepSleep();
    __WFI();
    LL_LPM_EnableSleep();
    HAL_ResumeTick();
}

void lowpower_battery_run(void)
{
    shutdown_usb();
    autobright_update(ambient_read_lux(), POWER_BATTERY);
    show_time();

    // Leave only the wake sources armed.
    NVIC->ICER[0] = 0xFFFFFFFFU;
    NVIC->ICPR[0] = 0xFFFFFFFFU;
    configure_stop();
    setup_rtc_wakeup();
    arm_button_exti();
    arm_ambient_window();   // bracket the current level

    uint8_t last_min = 0xFFu;

    for (;;) {
        reset_if_usb();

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
                reset_if_usb();
                illum_tick();
                LL_mDelay(50);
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

        enter_stop();
    }
}

// Wake handlers the CubeMX project does not generate (it only knows EXTI4_15,
// see stm32l0xx_it.c). Guarded so they don't clash with the copies in the
// SLEEP_BASELINE harness (that build never reaches lowpower_battery_run).
#ifndef SLEEP_BASELINE
void RTC_IRQHandler(void)
{
    if (LL_RTC_IsActiveFlag_WUT(RTC)) {
        LL_RTC_ClearFlag_WUT(RTC);
    }
    LL_EXTI_ClearFlag_0_31(LL_EXTI_LINE_20);
}

void EXTI2_3_IRQHandler(void)
{
    LL_EXTI_ClearFlag_0_31(LL_EXTI_LINE_2 | LL_EXTI_LINE_3);
}
#endif

// Sleep-baseline / brightness-exploration harness (v1b).
//
// Build with -DSLEEP_BASELINE=ON (see CMakeLists.txt). Replaces the normal app
// loop with an interactive low-power tool:
//
//   * Display shows  [level][lux lux lux]  — first digit = brightness level
//     index (0..N-1), last three = current OPT3001 illuminance (clamped 999).
//   * BTN0 (top-left) cycles the brightness level; each level is a VOUT value
//     25 mV apart. Brightness is set on the TPS631013 (I2C).
//   * Between 1 s refreshes the MCU is in STOP2, so the measured current is
//     dominated by the LED draw at that VOUT (+ converter/sensor floor), not by
//     MCU run current. STOP2 is safe on v1b: the TPS631013 holds the rail and
//     the 74AC596 latches hold the display while the core is stopped.
//   * USB + HSI48 + CRS shut down (battery scenario).
//
// Use: read average current per level on the STLINK-V3PWR (disconnect SWD
// first — DBGMCU keeps clocks alive in STOP), and/or carry the board around to
// judge which level is legible where. Button latency is up to ~1 s (polled on
// each RTC wake); hold briefly until the level digit changes.

#ifdef SLEEP_BASELINE

#include "ambient.h"
#include "board.h"
#include "brightness.h"
#include "buttons.h"
#include "display.h"

#include "stm32u0xx_hal.h"
#include "stm32u0xx_ll_bus.h"
#include "stm32u0xx_ll_crs.h"
#include "stm32u0xx_ll_exti.h"
#include "stm32u0xx_ll_gpio.h"
#include "stm32u0xx_ll_rcc.h"
#include "stm32u0xx_ll_rtc.h"
#include "stm32u0xx_ll_system.h"

#include <stdint.h>

// PCD handle owned by Core/Src/usb.c.
extern PCD_HandleTypeDef hpcd_USB_DRD_FS;

// Read via SWD after a run to confirm wake cadence.
volatile uint32_t sleep_baseline_wake_count;

// Brightness levels to explore: 25 mV apart across the night/room band.
static const uint16_t level_mv[] = {
    2300u, 2325u, 2350u, 2375u, 2400u, 2425u, 2450u, 2475u
};
#define LEVEL_N        (sizeof(level_mv) / sizeof(level_mv[0]))
#define WAKE_PERIOD_S  1u

static void setup_rtc_wakeup(uint32_t period_seconds)
{
    LL_RTC_DisableWriteProtection(RTC);
    LL_RTC_WAKEUP_Disable(RTC);
    while (LL_RTC_IsActiveFlag_WUTW(RTC) == 0) {
    }
    LL_RTC_ClearFlag_WUT(RTC);
    // ck_spre = 1 Hz on a 32.768 kHz LSE with the 127/255 prescalers.
    LL_RTC_WAKEUP_SetAutoReload(RTC, period_seconds - 1u);
    LL_RTC_WAKEUP_SetClock(RTC, LL_RTC_WAKEUPCLOCK_CKSPRE);
    LL_RTC_EnableIT_WUT(RTC);
    LL_RTC_WAKEUP_Enable(RTC);
    LL_RTC_EnableWriteProtection(RTC);

    // EXTI line 19 = RTC wakeup. STOP exit needs the EXTI gate open.
    LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_19);
    LL_EXTI_EnableRisingTrig_0_31(LL_EXTI_LINE_19);

    NVIC_SetPriority(RTC_TAMP_IRQn, 3);
    NVIC_EnableIRQ(RTC_TAMP_IRQn);
}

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

static void render(uint32_t level, uint32_t lux)
{
    if (lux > 999u) lux = 999u;
    display_glyph_t d[4] = {
        (display_glyph_t)(GLYPH_0 + level),
        (display_glyph_t)(GLYPH_0 + (lux / 100u) % 10u),
        (display_glyph_t)(GLYPH_0 + (lux / 10u)  % 10u),
        (display_glyph_t)(GLYPH_0 + (lux)        % 10u),
    };
    display_write(d);
}

void sleep_baseline_run_forever(void)
{
    uint32_t level = 0;
    bool prev_pressed = false;

    brightness_set_mv(level_mv[level]);
    render(level, ambient_read_lux());

    shutdown_usb();

    // Leave only the RTC wakeup armed.
    NVIC->ICER[0] = 0xFFFFFFFFU;
    NVIC->ICPR[0] = 0xFFFFFFFFU;
    SCB->ICSR     = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
    setup_rtc_wakeup(WAKE_PERIOD_S);

    for (;;) {
        // BTN0 rising edge cycles the level (hold briefly; polled ~1 Hz).
        bool pressed = buttons_is_pressed(BUTTON_0);
        if (pressed && !prev_pressed) {
            level = (level + 1u) % LEVEL_N;
            brightness_set_mv(level_mv[level]);
        }
        prev_pressed = pressed;

        render(level, ambient_read_lux());
        sleep_baseline_wake_count++;

        LL_RTC_ClearFlag_WUT(RTC);
        LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_19);
        NVIC_ClearPendingIRQ(RTC_TAMP_IRQn);

        // STOP2 between refreshes — safe on v1b (TPS631013 holds the rail,
        // SR latches hold the display). I2C config is retained across STOP2,
        // so the post-wake brightness/ambient reads keep working.
        HAL_SuspendTick();
        HAL_PWREx_EnterSTOP2Mode(PWR_STOPENTRY_WFI);
        HAL_ResumeTick();
    }
}

// Weak override of the combined RTC + TAMP handler. Present only when the
// baseline harness is compiled in.
void RTC_TAMP_IRQHandler(void)
{
    if (LL_RTC_IsActiveFlag_WUT(RTC)) {
        LL_RTC_ClearFlag_WUT(RTC);
    }
    LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_19);
}

#endif /* SLEEP_BASELINE */

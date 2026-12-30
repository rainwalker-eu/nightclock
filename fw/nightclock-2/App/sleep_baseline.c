// Sleep-floor measurement harness (v1d).
//
// Build with -DSLEEP_BASELINE=ON (see CMakeLists.txt). Replaces the normal app
// loop: the display stays dark and the MCU sits in Stop, so the current on the
// supply is the board's floor. BTN0 steps through the scenarios below; on each
// step the scenario number is shown for about a second, then the display goes
// dark again and the measurement window starts.
//
//   1  Stop, nothing wakes it. OPT3001 shut down. Rail at the hardware minimum
//      (all ladder pins Hi-Z, ~1.93 V).               -> absolute floor
//   2  as 1, OPT3001 converting continuously.         -> cost of the sensor
//   3  as 2, RTC wakes the MCU once a second.         -> cost of the 1 Hz tick
//   4  as 3, rail at 2300 mV (v1b night level 0), display still dark.
//                                                     -> cost of the rail level
//
// Measure with the debug probe unplugged: an attached SWD probe can feed or
// load the pins and keeps the debug domain alive. The harness clears the
// DBGMCU "debug in Stop" bit itself, but only a power cycle after the last
// debug session guarantees the debug domain is really off.

#ifdef SLEEP_BASELINE

#include "board.h"
#include "brightness.h"
#include "buttons.h"
#include "display.h"
#include "i2cbus.h"

#include <stdbool.h>
#include <stdint.h>

// PCD handle owned by USB_DEVICE/Target/usbd_conf.c.
extern PCD_HandleTypeDef hpcd_USB_FS;

// Read via SWD after a run to confirm the wake cadence.
volatile uint32_t sleep_baseline_wake_count;

#define OPT3001_REG_CONFIG      0x01u
#define OPT3001_CFG_SHUTDOWN    0xC000u   // M = 00
#define OPT3001_CFG_CONTINUOUS  0xC600u   // M = 11, 100 ms, auto-range

#define INDICATE_MV   2450u   // rail while the scenario number is shown
#define SCENARIO_N    4u

static volatile bool s_button_event;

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

static void rtc_wakeup(bool on)
{
    LL_RTC_DisableWriteProtection(RTC);
    LL_RTC_WAKEUP_Disable(RTC);
    LL_RTC_DisableIT_WUT(RTC);
    while (LL_RTC_IsActiveFlag_WUTW(RTC) == 0) {
    }
    LL_RTC_ClearFlag_WUT(RTC);
    if (on) {
        // ck_spre = 1 Hz on the 32.768 kHz LSE with the 127/255 prescalers.
        LL_RTC_WAKEUP_SetAutoReload(RTC, 0);
        LL_RTC_WAKEUP_SetClock(RTC, LL_RTC_WAKEUPCLOCK_CKSPRE);
        LL_RTC_EnableIT_WUT(RTC);
        LL_RTC_WAKEUP_Enable(RTC);
    }
    LL_RTC_EnableWriteProtection(RTC);
    LL_EXTI_ClearFlag_0_31(LL_EXTI_LINE_20);
}

static void arm_wake_sources(void)
{
    // RTC wakeup timer -> EXTI line 20, rising.
    LL_EXTI_EnableRisingTrig_0_31(LL_EXTI_LINE_20);
    LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_20);
    NVIC_SetPriority(RTC_IRQn, 3);
    NVIC_EnableIRQ(RTC_IRQn);

    // BTN0 (PD2, active high) -> EXTI line 2, rising.
    LL_SYSCFG_SetEXTISource(LL_SYSCFG_EXTI_PORTD, LL_SYSCFG_EXTI_LINE2);
    LL_EXTI_EnableRisingTrig_0_31(LL_EXTI_LINE_2);
    LL_EXTI_EnableIT_0_31(LL_EXTI_LINE_2);
    NVIC_SetPriority(EXTI2_3_IRQn, 3);
    NVIC_EnableIRQ(EXTI2_3_IRQn);
}

static void configure_stop(void)
{
    // Stop with the regulator in low-power mode and VREFINT switched off
    // (ultra-low-power); fast wakeup = don't wait for VREFINT on the way out.
    LL_PWR_EnableUltraLowPower();
    LL_PWR_EnableFastWakeUp();
    LL_PWR_SetRegulModeLP(LL_PWR_REGU_LPMODES_LOW_POWER);
    LL_PWR_SetPowerMode(LL_PWR_MODE_STOP);
    // Wake straight onto HSI16 (the run clock) instead of the default MSI.
    LL_RCC_SetClkAfterWakeFromStop(LL_RCC_STOP_WAKEUPCLOCK_HSI);

    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_ADC1);

    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_DBGMCU);
    DBGMCU->CR = 0;
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_DBGMCU);
}

// Stop until an interrupt. Interrupts are masked across the check-and-sleep so
// a button edge landing just before WFI still wakes it (a pending interrupt
// ends WFI even with PRIMASK set) instead of being slept through.
static void stop_until_event(void)
{
    HAL_SuspendTick();
    __disable_irq();
    if (!s_button_event) {
        LL_PWR_ClearFlag_WU();
        LL_LPM_EnableDeepSleep();
        __WFI();
        LL_LPM_EnableSleep();
    }
    __enable_irq();
    HAL_ResumeTick();
}

static void apply_scenario(uint32_t n)
{
    // Show the number, then go dark with the scenario's rail.
    brightness_set_mv(INDICATE_MV);
    LL_mDelay(20);
    const display_glyph_t d[4] = {
        GLYPH_BLANK, GLYPH_BLANK, GLYPH_BLANK, (display_glyph_t)(GLYPH_0 + n)
    };
    display_write(d);
    LL_mDelay(1000);
    display_blank();

    i2cbus_write_u16(BOARD_OPT3001_ADDR_7B, OPT3001_REG_CONFIG,
                     (n >= 2u) ? OPT3001_CFG_CONTINUOUS : OPT3001_CFG_SHUTDOWN);
    rtc_wakeup(n >= 3u);
    brightness_set_mv((n >= 4u) ? 2300u : BRIGHTNESS_MV_MIN);
}

void sleep_baseline_run_forever(void)
{
    shutdown_usb();

    // Only the two wake sources stay armed.
    NVIC->ICER[0] = 0xFFFFFFFFU;
    NVIC->ICPR[0] = 0xFFFFFFFFU;
    configure_stop();
    arm_wake_sources();

    uint32_t scenario = 1;
    for (;;) {
        apply_scenario(scenario);

        // Wait for the button to be released, then discard its edges.
        while (buttons_is_pressed(BUTTON_0)) {
            LL_mDelay(20);
        }
        LL_mDelay(50);
        s_button_event = false;

        while (!s_button_event) {
            stop_until_event();
            sleep_baseline_wake_count++;
        }
        scenario = (scenario % SCENARIO_N) + 1u;
    }
}

// The startup file's weak handlers are overridden only when the harness is
// compiled in.
void RTC_IRQHandler(void)
{
    if (LL_RTC_IsActiveFlag_WUT(RTC)) {
        LL_RTC_ClearFlag_WUT(RTC);
    }
    LL_EXTI_ClearFlag_0_31(LL_EXTI_LINE_20);
}

void EXTI2_3_IRQHandler(void)
{
    LL_EXTI_ClearFlag_0_31(LL_EXTI_LINE_2);
    s_button_event = true;
}

#endif /* SLEEP_BASELINE */

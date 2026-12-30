#include "power.h"
#include "board.h"

#include "stm32u0xx_hal.h"
#include "stm32u0xx_ll_exti.h"
#include "stm32u0xx_ll_gpio.h"

#include <stdbool.h>

// TPS2116 ST (POWER_STATE/PA5) is an OPEN-DRAIN status pin: pulled LOW when
// VIN1 (USB) is NOT in use — i.e. LOW = running from the battery (VIN2),
// high-impedance = running from USB. The board has no pull-up on this net, so:
//   - on battery, ST actively drives LOW -> reads LOW reliably;
//   - on USB, ST floats -> we need a pull-up to read it as HIGH.
//
// A *static* internal pull-up (~40 kOhm) would leak ~80 uA through ST while it
// holds low on battery — more than the whole ~36 uA night floor. So we enable
// the pull-up only momentarily to sample, then turn it back off.
//
// Next-rev option: a weak external pull-up (1-10 MOhm) on POWER_STATE would let
// firmware read it statically.

void power_init(void)
{
    // PA5 is a no-pull input from MX_GPIO_Init; the pull-up is toggled per read.
}

power_source_t power_source(void)
{
    LL_GPIO_SetPinPull(BOARD_POWER_STATE_PORT, BOARD_POWER_STATE_PIN, LL_GPIO_PULL_UP);
    for (volatile uint32_t i = 0; i < 64u; i++) {   // let the pin settle (~us)
        __NOP();
    }
    bool usb = LL_GPIO_IsInputPinSet(BOARD_POWER_STATE_PORT, BOARD_POWER_STATE_PIN) != 0;
    LL_GPIO_SetPinPull(BOARD_POWER_STATE_PORT, BOARD_POWER_STATE_PIN, LL_GPIO_PULL_NO);

    return usb ? POWER_USB : POWER_BATTERY;   // HIGH = USB (Z+pull-up), LOW = battery
}

// True only while running the USB-awake loop. Gates the USB-ISR unplug reset so
// it can't fire during battery boot (where PA5 is legitimately low and a stray
// USB interrupt would otherwise trigger a reset loop).
static volatile bool s_awake_mode;

void power_awake_pullup_enable(void)
{
    LL_GPIO_SetPinPull(BOARD_POWER_STATE_PORT, BOARD_POWER_STATE_PIN, LL_GPIO_PULL_UP);
    s_awake_mode = true;
}

bool power_on_battery_raw(void)
{
    // PA5 low (ST drives low) = battery / USB unplugged. Valid only with the
    // pull-up already enabled (awake mode).
    return LL_GPIO_IsInputPinSet(BOARD_POWER_STATE_PORT, BOARD_POWER_STATE_PIN) == 0;
}

bool power_usb_unplugged(void)
{
    // For the USB ISR: only true once we've actually entered USB-awake mode
    // (pull-up enabled) AND PA5 now reads battery. False during battery boot.
    return s_awake_mode && power_on_battery_raw();
}

void power_enable_unplug_exti(void)
{
    // PA5 falls (TPS2116 -> battery) a few ms after USB unplug, once the small
    // VddUSB cap discharges below VBAT. Catch that edge with an interrupt set
    // ABOVE the USB IRQ priority: on unplug the dead USB transceiver storms /
    // hangs the USB ISR before the main loop can poll PA5, so a same-or-lower
    // priority can't help — only a higher-priority EXTI can preempt the hang
    // and reset us into the clean battery path. Awake mode only (static pull-up
    // keeps PA5 high here, so the falling edge is clean).
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTA, LL_EXTI_CONFIG_LINE5);

    LL_EXTI_InitTypeDef e = {0};
    e.Line_0_31   = LL_EXTI_LINE_5;
    e.LineCommand = ENABLE;
    e.Mode        = LL_EXTI_MODE_IT;
    e.Trigger     = LL_EXTI_TRIGGER_FALLING;
    LL_EXTI_Init(&e);

    NVIC_SetPriority(USB_DRD_FS_IRQn, 1);   // below EXTI4_15 so it can be preempted
    NVIC_SetPriority(EXTI4_15_IRQn, 0);     // PA5 unplug edge preempts the USB hang
    NVIC_EnableIRQ(EXTI4_15_IRQn);
}

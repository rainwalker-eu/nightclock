#include "power.h"
#include "board.h"

void power_init(void)
{
    // PC13 is a no-pull input from MX_GPIO_Init; R322 does the pulling.
}

bool power_on_battery_raw(void)
{
    return LL_GPIO_IsInputPinSet(POWER_STATE_GPIO_Port, POWER_STATE_Pin) == 0;
}

power_source_t power_source(void)
{
    return power_on_battery_raw() ? POWER_BATTERY : POWER_USB;
}

// True only while running the USB-awake loop. Gates the USB-ISR unplug reset so
// it can't fire during battery boot (where POWER_STATE is legitimately low and
// a stray USB interrupt would otherwise trigger a reset loop).
static volatile bool s_awake_mode;

bool power_usb_unplugged(void)
{
    return s_awake_mode && power_on_battery_raw();
}

void power_enable_unplug_exti(void)
{
    // POWER_STATE falls when the TPS2116 switches to the battery. Catch that
    // edge with an interrupt set ABOVE the USB IRQ priority: on v1b the dead USB
    // transceiver stormed / hung the USB ISR on unplug before the main loop
    // could poll the pin, and only a higher-priority EXTI could preempt that
    // and reset into the clean battery path. Not yet known whether the L052
    // behaves the same; the guard is cheap either way.
    s_awake_mode = true;

    LL_SYSCFG_SetEXTISource(LL_SYSCFG_EXTI_PORTC, LL_SYSCFG_EXTI_LINE13);

    LL_EXTI_InitTypeDef e = {0};
    e.Line_0_31   = LL_EXTI_LINE_13;
    e.LineCommand = ENABLE;
    e.Mode        = LL_EXTI_MODE_IT;
    e.Trigger     = LL_EXTI_TRIGGER_FALLING;
    LL_EXTI_Init(&e);

    NVIC_SetPriority(USB_IRQn, 1);        // below EXTI4_15 so it can be preempted
    NVIC_SetPriority(EXTI4_15_IRQn, 0);   // unplug edge preempts a USB hang
    NVIC_EnableIRQ(EXTI4_15_IRQn);
}

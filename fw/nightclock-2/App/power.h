#pragma once

#include <stdbool.h>

// Power source as reported by the TPS2116 mux status pin (POWER_STATE/PC13).
// The mux selects autonomously between USB (VIN1) and the coin cell (VIN2);
// firmware only reads which is active to clamp brightness and pick a sleep
// policy.
//
// ST is open-drain and pulled up to +3V3USB by R322 on v1d: high = running from
// USB, low = running from the battery (ST drives low, and the pullup's supply is
// gone anyway). The pin reads correctly at any time with no internal pull.

typedef enum {
    POWER_BATTERY = 0,
    POWER_USB     = 1,
} power_source_t;

void power_init(void);

power_source_t power_source(void);

// Raw read: true when POWER_STATE is low = running from battery = USB unplugged.
// Safe from an ISR.
bool power_on_battery_raw(void);

// For the USB ISR: true only if we entered USB-awake mode and POWER_STATE now
// reads battery (i.e. a genuine unplug). Never true on battery boot, so it
// can't cause a reset loop there.
bool power_usb_unplugged(void);

// Awake mode: arm a high-priority EXTI on POWER_STATE's falling edge so a USB
// unplug (TPS2116 -> battery) resets us out even if the USB ISR is hung.
// Handled in EXTI4_15_IRQHandler.
void power_enable_unplug_exti(void);

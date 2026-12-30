#pragma once

#include <stdbool.h>

// Power source as reported by the TPS2116 mux status pin (POWER_STATE/PA5).
// The mux selects autonomously between USB (VIN1) and the coin cell (VIN2);
// firmware only reads which is active to clamp brightness and pick a sleep
// policy.

typedef enum {
    POWER_BATTERY = 0,
    POWER_USB     = 1,
} power_source_t;

void power_init(void);

// Battery mode read: momentarily enables PA5's pull-up to sample (ST is
// open-drain, floats on USB), then disables it so it doesn't leak ~80 uA while
// ST holds low on battery.
power_source_t power_source(void);

// USB (awake) mode: keep PA5 statically pulled up so it reads reliably (the
// ~80 uA leak is irrelevant on USB). Lets the USB ISR and the awake loop detect
// unplug instantly via power_on_battery_raw().
void power_awake_pullup_enable(void);

// Raw read of PA5 (assumes the pull-up is already set, i.e. awake mode):
// true when ST drives low = running from battery = USB unplugged.
bool power_on_battery_raw(void);

// For the USB ISR: true only if we entered USB-awake mode and PA5 now reads
// battery (i.e. a genuine unplug). Never true on battery boot, so it can't
// cause a reset loop there.
bool power_usb_unplugged(void);

// Awake mode: arm a high-priority EXTI on PA5's falling edge so a USB unplug
// (TPS2116 -> battery) resets us out even if the USB ISR is hung. Handled in
// EXTI4_15_IRQHandler.
void power_enable_unplug_exti(void);

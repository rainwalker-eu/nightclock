#pragma once

// Battery low-power regime. Shuts down USB/HSI48/CRS, shows HH:MM (the segment
// pins hold their levels in Stop) and sleeps in Stop between events: the 1 s RTC
// wakeup, any of the four buttons, or the OPT3001 INT when ambient light leaves
// the current brightness band. Each wake refreshes the minute and the
// auto-brightness and checks the power source. When USB is plugged it resets
// the MCU back into the USB-awake path (RTC time survives). Does not return.
void lowpower_battery_run(void);

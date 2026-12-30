#pragma once

// Battery low-power regime. Shuts down USB/HSI48/CRS, shows HH:MM (held by the
// 74AC596 latches), and sleeps in STOP2 between 1 s RTC wakes — each wake
// refreshes the minute and (throttled) the auto-brightness, and checks the
// power source. When USB is plugged it resets the MCU back into the USB-awake
// path (RTC time survives in the backup domain). Does not return.
void lowpower_battery_run(void);

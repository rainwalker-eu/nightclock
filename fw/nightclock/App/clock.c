#include "clock.h"

#include "stm32u0xx_ll_rtc.h"

static void enter_init_mode(void)
{
    LL_RTC_DisableWriteProtection(RTC);
    LL_RTC_EnableInitMode(RTC);
    while (LL_RTC_IsActiveFlag_INIT(RTC) == 0) {
        // Wait for INITF: RTC has stopped its calendar and is ready for writes.
    }
}

static void exit_init_mode(void)
{
    LL_RTC_DisableInitMode(RTC);
    LL_RTC_EnableWriteProtection(RTC);
}

void clock_init(void)
{
    // MX_RTC_Init has already configured the RTC with LSE, 24h mode,
    // and the standard prescalers. Nothing else to do at HAL level.
}

clock_time_t clock_get(void)
{
    uint32_t tr = LL_RTC_TIME_Get(RTC);
    clock_time_t t;
    t.h = (uint8_t)__LL_RTC_CONVERT_BCD2BIN(__LL_RTC_GET_HOUR(tr));
    t.m = (uint8_t)__LL_RTC_CONVERT_BCD2BIN(__LL_RTC_GET_MINUTE(tr));
    t.s = (uint8_t)__LL_RTC_CONVERT_BCD2BIN(__LL_RTC_GET_SECOND(tr));
    return t;
}

bool clock_set_hour(uint8_t h)
{
    if (h > 23) return false;
    enter_init_mode();
    LL_RTC_TIME_SetHour(RTC, __LL_RTC_CONVERT_BIN2BCD(h));
    exit_init_mode();
    return true;
}

bool clock_set_minute(uint8_t m)
{
    if (m > 59) return false;
    enter_init_mode();
    LL_RTC_TIME_SetMinute(RTC, __LL_RTC_CONVERT_BIN2BCD(m));
    exit_init_mode();
    return true;
}

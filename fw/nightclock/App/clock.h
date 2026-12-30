#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t h;   // 0..23
    uint8_t m;   // 0..59
    uint8_t s;   // 0..59
} clock_time_t;

void clock_init(void);

clock_time_t clock_get(void);

// Both return false if the value is out of range; on success the change is
// committed to RTC immediately (with the WP / init-mode dance).
bool clock_set_hour(uint8_t h);
bool clock_set_minute(uint8_t m);

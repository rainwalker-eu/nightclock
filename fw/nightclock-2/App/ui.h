#pragma once

#include <stdbool.h>

// Clock UI on the 4 corner buttons:
//   BTN0 (top-left)     : cycle field  Show -> hour -> minute -> brightness -> illuminator -> rotation -> Show
//   BTN1 (top-right)    : increment active field (tap or hold-repeat)
//   BTN3 (bottom-right) : decrement active field
//   BTN2 (bottom-left)  : in Show -> request illuminator; in a set field -> exit to Show
// The edited field blinks; time commits to the RTC immediately; brightness is a
// gain multiplier (see autobright). Returns to Show after an idle timeout.

void ui_init(void);
void ui_tick(void);                       // call once per loop iteration

bool ui_take_illuminator_request(void);   // true once if the user asked for the torch
bool ui_illuminator_pending(void);        // peek: is a torch request waiting (don't clear)?
bool ui_is_busy(void);                    // in a set field or recently active (keep awake)

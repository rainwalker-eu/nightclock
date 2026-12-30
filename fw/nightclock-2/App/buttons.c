#include "buttons.h"
#include "board.h"

void buttons_init(void)
{
    // MX_GPIO_Init leaves the pins as no-pull digital inputs; every button has
    // its own external pulldown on v1d, so nothing to add here.
}

bool buttons_is_pressed(button_id_t b)
{
    switch (b) {
    case BUTTON_0:
        return LL_GPIO_IsInputPinSet(BTN0_GPIO_Port, BTN0_Pin) != 0;
    case BUTTON_1:
        return LL_GPIO_IsInputPinSet(BTN1_GPIO_Port, BTN1_Pin) != 0;
    case BUTTON_2:
        return LL_GPIO_IsInputPinSet(BTN2_GPIO_Port, BTN2_Pin) != 0;
    case BUTTON_3:
        return LL_GPIO_IsInputPinSet(BTN3_GPIO_Port, BTN3_Pin) != 0;
    default:
        return false;
    }
}

uint32_t buttons_state_mask(void)
{
    uint32_t m = 0;
    for (button_id_t b = (button_id_t)0; b < BUTTON_COUNT; b++) {
        if (buttons_is_pressed(b)) {
            m |= (1u << (uint32_t)b);
        }
    }
    return m;
}

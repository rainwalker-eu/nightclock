#include "buttons.h"
#include "board.h"

void buttons_init(void)
{
    // MX_GPIO_Init sets the pins as digital inputs but with no pull (relying on
    // external pulldowns). BTN0/PB4 is solidly pulled down by the BOOT0 network,
    // but the others can float — and a floating pin armed as a STOP-wake EXTI
    // storms with spurious edges, trapping the MCU awake. Force an internal
    // pulldown: the buttons are active-high (press -> VCC), so this is the right
    // polarity and draws current only while a button is held (idle pin = low).
    LL_GPIO_SetPinPull(BOARD_BTN0_PORT, BOARD_BTN0_PIN, LL_GPIO_PULL_DOWN);
    LL_GPIO_SetPinPull(BOARD_BTN1_PORT, BOARD_BTN1_PIN, LL_GPIO_PULL_DOWN);
    LL_GPIO_SetPinPull(BOARD_BTN2_PORT, BOARD_BTN2_PIN, LL_GPIO_PULL_DOWN);
    LL_GPIO_SetPinPull(BOARD_BTN3_PORT, BOARD_BTN3_PIN, LL_GPIO_PULL_DOWN);
}

bool buttons_is_pressed(button_id_t b)
{
    switch (b) {
    case BUTTON_0:
        return LL_GPIO_IsInputPinSet(BOARD_BTN0_PORT, BOARD_BTN0_PIN) != 0;
    case BUTTON_1:
        return LL_GPIO_IsInputPinSet(BOARD_BTN1_PORT, BOARD_BTN1_PIN) != 0;
    case BUTTON_2:
        return LL_GPIO_IsInputPinSet(BOARD_BTN2_PORT, BOARD_BTN2_PIN) != 0;
    case BUTTON_3:
        return LL_GPIO_IsInputPinSet(BOARD_BTN3_PORT, BOARD_BTN3_PIN) != 0;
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

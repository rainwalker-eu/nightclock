#pragma once

#include "stm32u0xx_ll_gpio.h"

// 74AC596 shift register chain (4 chips daisy-chained, one per digit).
// CLR is held high in normal use; OE is active-low (low = outputs enabled).
#define BOARD_SR_CLK_PORT          GPIOB
#define BOARD_SR_CLK_PIN           LL_GPIO_PIN_0
#define BOARD_SR_DATA_PORT         GPIOB
#define BOARD_SR_DATA_PIN          LL_GPIO_PIN_1
#define BOARD_SR_LOCK_PORT         GPIOB
#define BOARD_SR_LOCK_PIN          LL_GPIO_PIN_6
#define BOARD_SR_OE_PORT           GPIOB
#define BOARD_SR_OE_PIN            LL_GPIO_PIN_15
#define BOARD_SR_CLR_PORT          GPIOB
#define BOARD_SR_CLR_PIN           LL_GPIO_PIN_7

// Buttons (v1b has 4, one per board corner: BTN0 top-left, BTN1 top-right,
// BTN2 bottom-left, BTN3 bottom-right). Active-high: each switch ties its pin
// to VCC when pressed; an external pulldown to GND (R101/R102/R104/R105, 5.1k)
// holds it low when released. No internal pull is configured. BTN0 sits on the
// BOOT0 net (PB4 + PF3) — reading PB4 is sufficient.
#define BOARD_BTN0_PORT            GPIOB
#define BOARD_BTN0_PIN             LL_GPIO_PIN_4
#define BOARD_BTN1_PORT            GPIOB
#define BOARD_BTN1_PIN             LL_GPIO_PIN_5
#define BOARD_BTN2_PORT            GPIOB
#define BOARD_BTN2_PIN             LL_GPIO_PIN_8
#define BOARD_BTN3_PORT            GPIOB
#define BOARD_BTN3_PIN             LL_GPIO_PIN_9

// Ambient light is the OPT3001 over I2C (see below). The analog ALS-PT19 /
// ADC1 fallback (Q901 on PA1, PU on PA2) was dropped on v1b.

// Brightness is driven entirely by the TPS631013 over I2C (see below). The old
// DAC -> TLV9041 buffer -> TPS631000 FB path is removed on v1b (DAC1 and that
// analog supply stage are no longer populated).

// ---- I2C1 bus (PA9 SCL / PA10 SDA, 100 kHz) --------------------------------
// Shared by the OPT3001 ambient sensor and the TPS631013 buck-boost. These are
// 7-bit addresses; the i2cbus helpers shift to the 8-bit form HAL expects.
#define BOARD_OPT3001_ADDR_7B      0x44u   // OPT3001 ADDR pin tied to GND
#define BOARD_TPS631013_ADDR_7B    0x2Au   // fixed address of the '013 variant

// OPT3001 INT (open-drain) on PA15 -> EXTI15. Polled in phase 1; the EXTI/NVIC
// path is wired for a future interrupt-driven mode.
#define BOARD_OPT_INT_PORT         GPIOA
#define BOARD_OPT_INT_PIN          LL_GPIO_PIN_15

// TPS2116 power-mux status (battery vs USB source). Read-only input — the mux
// switches autonomously, firmware does not drive it.
#define BOARD_POWER_STATE_PORT     GPIOA
#define BOARD_POWER_STATE_PIN      LL_GPIO_PIN_5

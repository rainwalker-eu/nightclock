#include "config.h"

// UF2 bootloader for NightClock v1d (STM32L052R8).
//
// On every reset it starts the application at once, unless one of these holds:
//   - the application asked for the bootloader (BOOT_MAGIC in a backup register),
//   - BTN0 is held and the board is on USB power,
//   - there is no valid application.
// In bootloader mode the board shows up as a small USB drive; dropping a .uf2
// file built for this board onto it programs the application and restarts.
//
// Everything is polled and interrupts stay masked. A reset leaves the
// brightness ladder Hi-Z (rail at its ~1.93 V floor) and every segment pin
// analog, so the application path draws nothing extra before the jump.

#define SYSCLK_HZ        16000000u
#define RESET_HZ         2097000u       // MSI range 5 after reset

static void delay_ms(uint32_t ms, uint32_t clock_hz)
{
    SysTick->LOAD = clock_hz / 1000u - 1u;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    while (ms-- != 0u) {
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0u) {
        }
    }
    SysTick->CTRL = 0;
}

static bool button_held(void)
{
    return (BTN0_PORT->IDR & (1u << BTN0_PIN)) != 0u;
}

static bool usb_power(void)
{
    return (PSTATE_PORT->IDR & (1u << PSTATE_PIN)) != 0u;
}

static bool app_valid(void)
{
    const uint32_t *vt = (const uint32_t *)APP_BASE;
    uint32_t sp = vt[0], pc = vt[1];
    return sp > RAM_START && sp <= RAM_END && (sp & 3u) == 0u &&
           (pc & 1u) != 0u && pc >= APP_BASE && pc < APP_END;
}

// Put back everything touched before the decision, then start the application
// as if it had come straight out of reset.
static void start_app(void)
{
    BTN0_PORT->MODER   |= 3u << (2u * BTN0_PIN);     // back to analog
    PSTATE_PORT->MODER |= 3u << (2u * PSTATE_PIN);
    PWR->CR &= ~PWR_CR_DBP;
    RCC->APB1ENR &= ~RCC_APB1ENR_PWREN;
    RCC->IOPENR = 0;

    const uint32_t *vt = (const uint32_t *)APP_BASE;
    uint32_t sp = vt[0], pc = vt[1];
    SCB->VTOR = APP_BASE;
    __enable_irq();   // nothing is enabled in the NVIC; the app expects PRIMASK clear
    __asm volatile("msr msp, %0\n bx %1" : : "r"(sp), "r"(pc));
    __builtin_unreachable();
}

// No application and no USB power (running from the cell): nothing useful can
// happen until a cable arrives. Stop at the floor current; the rising edge of
// POWER_STATE ends the wait and the bootloader starts over.
static void sleep_until_usb(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3] & ~(0xFu << 4)) | (2u << 4);   // EXTI13 <- PC13
    EXTI->RTSR |= 1u << PSTATE_PIN;
    EXTI->IMR  |= 1u << PSTATE_PIN;
    EXTI->PR    = 1u << PSTATE_PIN;
    // Enabled in the NVIC but masked by PRIMASK: the pending interrupt ends WFI
    // and no handler runs.
    NVIC_EnableIRQ(EXTI4_15_IRQn);

    PWR->CR = (PWR->CR & ~PWR_CR_PDDS) | PWR_CR_ULP | PWR_CR_FWU | PWR_CR_LPSDSR | PWR_CR_CWUF;
    SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
    if (!usb_power()) {   // re-checked after arming: the edge may already have passed
        __WFI();
    }
    NVIC_SystemReset();
}

static void clock_init(void)
{
    // Voltage range 1, then HSI16 as the system clock (zero wait states).
    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS_0;
    while ((PWR->CSR & PWR_CSR_VOSF) != 0u) {
    }
    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0u) {
    }
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) {
    }

    // HSI48 for USB. It does not start without its reference buffer.
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    SYSCFG->CFGR3 |= SYSCFG_CFGR3_ENREF_HSI48;
    RCC->CRRCR |= RCC_CRRCR_HSI48ON;
    while ((RCC->CRRCR & RCC_CRRCR_HSI48RDY) == 0u) {
    }
    RCC->CCIPR |= RCC_CCIPR_HSI48SEL;

    // Trim HSI48 against the host's start-of-frame (the CRS reset defaults
    // already select USB SOF and the 48 MHz / 1 kHz reload value).
    RCC->APB1ENR |= RCC_APB1ENR_CRSEN | RCC_APB1ENR_USBEN;
    CRS->CR |= CRS_CR_AUTOTRIMEN | CRS_CR_CEN;
}

// Raise the rail to a visible level and light "boot": only the lit segments
// become outputs (driving low), everything else stays analog.
static void show_boot(void)
{
    // Ladder code 44 (~2.45 V): PC7, PC9, PC10 switched in.
    GPIOC->BSRR = ((1u << 7) | (1u << 9) | (1u << 10)) << 16;
    GPIOC->MODER &= ~((2u << 14) | (2u << 18) | (2u << 20));

    // b: c d e f g   o: c d e g   o: c d e g   t: d e f g
    static const uint16_t lit_a = (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6) |
                                  (1u << 9) | (1u << 10);
    static const uint16_t lit_b = (1u << 0) | (1u << 2) | (1u << 5) | (1u << 8) | (1u << 9) |
                                  (1u << 11) | (1u << 15);
    static const uint16_t lit_c = (1u << 1) | (1u << 2);

    static GPIO_TypeDef *const port[] = { GPIOA, GPIOB, GPIOC, GPIOH };
    const uint16_t lit[] = { lit_a, lit_b, lit_c, 1u << 0 };
    for (uint32_t p = 0; p < 4u; p++) {
        port[p]->BSRR = (uint32_t)lit[p] << 16;
        for (uint32_t pin = 0; pin < 16u; pin++) {
            if ((lit[p] & (1u << pin)) != 0u) {
                port[p]->MODER &= ~(2u << (2u * pin));   // 11 analog -> 01 output
            }
        }
    }
}

int main(void)
{
    __disable_irq();

    RCC->IOPENR = RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN | RCC_IOPENR_GPIOCEN |
                  RCC_IOPENR_GPIODEN | RCC_IOPENR_GPIOHEN;
    BTN0_PORT->MODER   &= ~(3u << (2u * BTN0_PIN));      // inputs
    PSTATE_PORT->MODER &= ~(3u << (2u * PSTATE_PIN));

    // Request left by the application? (Backup registers survive the reset.)
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    PWR->CR |= PWR_CR_DBP;
    bool enter = (BOOT_MAGIC_REG == BOOT_MAGIC);
    if (enter) {
        BOOT_MAGIC_REG = 0;
    }

    // Button: must still be held 50 ms later, and only counts on USB power —
    // by then the 3.3 V rail behind POWER_STATE's pullup has had time to rise.
    if (!enter && button_held()) {
        delay_ms(50, RESET_HZ);
        enter = button_held() && usb_power();
    }

    if (!enter && app_valid()) {
        start_app();
    }
    if (!usb_power()) {
        if (app_valid()) {
            start_app();
        }
        sleep_until_usb();
    }

    clock_init();
    show_boot();
    usb_init();

    // ~1 ms time base for the exit delay; coarse (ticks are missed while a
    // block is being programmed), which is fine for its purpose.
    SysTick->LOAD = SYSCLK_HZ / 1000u - 1u;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    uint32_t exit_ms = 0;

    for (;;) {
        usb_poll();

        if (!usb_power()) {
            NVIC_SystemReset();   // cable gone: start over (app, or sleep)
        }

        // After a complete update — or an eject with a valid application —
        // give the host half a second to finish its transfers, then restart.
        if (fat_flash_complete() || (msc_ejected() && app_valid())) {
            if ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) != 0u && ++exit_ms >= 500u) {
                NVIC_SystemReset();
            }
        }
    }
}

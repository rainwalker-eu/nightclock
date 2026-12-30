#include "config.h"

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;

int main(void);

void Reset_Handler(void)
{
    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; ) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0;
    }
    main();
    for (;;) {
    }
}

// The bootloader runs with interrupts masked and polls everything, so no
// handler is ever expected to run. A fault restarts the bootloader.
static void Fault_Handler(void)
{
    NVIC_SystemReset();
}

#define VECTOR_COUNT  (16 + 32)

__attribute__((section(".isr_vector"), used))
static void (*const vectors[VECTOR_COUNT])(void) = {
    [0] = (void (*)(void))&_estack,
    [1] = Reset_Handler,
    [2 ... VECTOR_COUNT - 1] = Fault_Handler,
};

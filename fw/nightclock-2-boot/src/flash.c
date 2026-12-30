#include "config.h"

// STM32L0 program memory: 128-byte pages, erased state is all zeros. A page is
// programmed as two 64-byte half-pages; each half-page (16 words written back to
// back) takes one ~3.2 ms programming cycle, the same as a single word would.
// The half-page write sequence must execute from RAM.

#define PEKEY1   0x89ABCDEFu
#define PEKEY2   0x02030405u
#define PRGKEY1  0x8C9DAEBFu
#define PRGKEY2  0x13141516u

#define SR_ERRORS  (FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_SIZERR | \
                    FLASH_SR_OPTVERR | FLASH_SR_RDERR | FLASH_SR_NOTZEROERR | \
                    FLASH_SR_FWWERR)

void flash_unlock(void)
{
    if ((FLASH->PECR & FLASH_PECR_PELOCK) != 0u) {
        FLASH->PEKEYR = PEKEY1;
        FLASH->PEKEYR = PEKEY2;
    }
    if ((FLASH->PECR & FLASH_PECR_PRGLOCK) != 0u) {
        FLASH->PRGKEYR = PRGKEY1;
        FLASH->PRGKEYR = PRGKEY2;
    }
}

void flash_erase_page(uint32_t addr)
{
    FLASH->SR = SR_ERRORS;
    FLASH->PECR |= FLASH_PECR_ERASE | FLASH_PECR_PROG;
    *(volatile uint32_t *)addr = 0u;   // any word of the page starts the erase
    while ((FLASH->SR & FLASH_SR_BSY) != 0u) {
    }
    FLASH->PECR &= ~(FLASH_PECR_ERASE | FLASH_PECR_PROG);
}

// Runs from RAM (.data) and touches nothing in flash until the write is over.
__attribute__((section(".ramfunc"), noinline, long_call))
static void write_half_page(volatile uint32_t *dst, const uint32_t *src)
{
    FLASH->PECR |= FLASH_PECR_FPRG | FLASH_PECR_PROG;
    for (uint32_t i = 0; i < 16u; i++) {
        dst[i] = src[i];
    }
    while ((FLASH->SR & FLASH_SR_BSY) != 0u) {
    }
    FLASH->PECR &= ~(FLASH_PECR_FPRG | FLASH_PECR_PROG);
}

void flash_write_page(uint32_t addr, const uint8_t *data)
{
    if (memcmp((const void *)addr, data, FLASH_PAGE) == 0) {
        return;   // already there: spare the erase cycle
    }
    flash_erase_page(addr);
    const uint32_t *src = (const uint32_t *)(const void *)data;
    write_half_page((volatile uint32_t *)addr, src);
    write_half_page((volatile uint32_t *)(addr + 64u), src + 16);
}

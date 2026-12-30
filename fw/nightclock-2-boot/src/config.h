#pragma once

#include "stm32l052xx.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ---- Flash layout -----------------------------------------------------------
#define BOOT_SIZE        0x2000u                      // must match boot.ld
#define APP_BASE         (0x08000000u + BOOT_SIZE)
#define APP_END          0x08010000u                  // 64 KB part
#define RAM_START        0x20000000u
#define RAM_END          0x20002000u                  // 8 KB
#define FLASH_PAGE       128u

// ---- UF2 ---------------------------------------------------------------------
// Product-specific family ID, so a UF2 built for some other STM32L0 board is
// ignored instead of flashed. The application's make-uf2 step uses the same value.
#define UF2_FAMILY_ID    0x6E63D052u

// ---- Entry request from the application ---------------------------------------
// The application writes this to RTC->BKP4R and resets to enter the bootloader
// (BKP0R..BKP2R hold the application's own settings).
#define BOOT_MAGIC       0xB007F2F2u
#define BOOT_MAGIC_REG   (RTC->BKP4R)

// ---- Board (nightclock-d) ------------------------------------------------------
// BTN0: PD2, active high, external pulldown. Held at reset with USB power = enter.
// POWER_STATE: PC13, high = running from USB (pullup to +3V3USB), low = battery.
#define BTN0_PORT        GPIOD
#define BTN0_PIN         2u
#define PSTATE_PORT      GPIOC
#define PSTATE_PIN       13u

// ---- USB identity ---------------------------------------------------------------
// ST's VID with its mass-storage demo PID: a development placeholder, to be
// replaced by the product's own VID/PID before anything ships.
#define USB_VID          0x0483u
#define USB_PID          0x5720u

// ---- util.c ----------------------------------------------------------------------
void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int   memcmp(const void *a, const void *b, size_t n);

// ---- flash.c ---------------------------------------------------------------------
void flash_unlock(void);
// Erase one 128-byte page (it then reads as zeros).
void flash_erase_page(uint32_t addr);
// Erase + program one page from a word-aligned buffer. Skips the write when the
// page already holds exactly this data.
void flash_write_page(uint32_t addr, const uint8_t *data);

// ---- usb.c -----------------------------------------------------------------------
void usb_init(void);
void usb_poll(void);
// Bulk endpoint 1, used by msc.c.
void usb_ep1_tx(const uint8_t *data, uint32_t len);
void usb_ep1_rx_enable(void);

// ---- msc.c -----------------------------------------------------------------------
void msc_reset(void);
void msc_on_rx(const uint8_t *data, uint32_t len);   // OUT packet arrived
void msc_on_tx_done(void);                           // IN packet went out
bool msc_ejected(void);                              // host sent "eject"

// ---- ghostfat.c --------------------------------------------------------------------
#define FAT_NUM_BLOCKS   8000u                       // 512-byte sectors (~4 MB volume)
void fat_read_block(uint32_t lba, uint8_t *buf);          // fills 512 bytes
void fat_write_block(uint32_t lba, const uint8_t *buf);   // UF2 blocks get flashed
bool fat_flash_complete(void);                            // whole UF2 file written

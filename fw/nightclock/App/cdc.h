#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Thin wrapper over the CubeMX-generated USBX CDC ACM device (virtual COM).
// USBX itself is initialised by MX_USBX_Device_Init() in main();
// cdc_init() here is currently a no-op but reserved for future hookup.
//
// Named "cdc" rather than "usb" because Core/Inc/usb.h is owned by CubeMX
// (PCD init); having two "usb.h" leads to include shadowing.
//
// All I/O is non-blocking: writes drop bytes silently if the host is not
// connected or the endpoint is busy; reads return 0 if no data pending.

void cdc_init(void);
bool cdc_is_connected(void);

uint32_t cdc_write(const void *buf, uint32_t len);
uint32_t cdc_read(void *buf, uint32_t len);

// Hooks called from CubeMX-generated USER CODE blocks of
// USBX/App/ux_device_cdc_acm.c — keeps that file regen-safe.
void cdc_on_activate(void *cdc_instance);
void cdc_on_deactivate(void *cdc_instance);

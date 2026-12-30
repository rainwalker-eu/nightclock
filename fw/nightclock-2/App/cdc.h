#pragma once

#include <stdbool.h>
#include <stdint.h>

// Thin wrapper over the CubeMX-generated USB CDC device (virtual COM, ST USB
// Device Library). The stack is initialised by MX_USB_DEVICE_Init() in main()
// and runs entirely from the USB interrupt.
//
// Output only, non-blocking: a write is dropped if the host has not configured
// the device or the previous packet has not gone out yet (which is also what
// happens when no terminal is reading the port).

void cdc_init(void);
bool cdc_is_connected(void);

// Queues up to one 64-byte packet; returns the number of bytes accepted.
uint32_t cdc_write(const void *buf, uint32_t len);

#include "cdc.h"

#include "usb_device.h"
#include "usbd_cdc_if.h"

#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;
extern uint8_t UserTxBufferFS[APP_TX_DATA_SIZE];

void cdc_init(void)
{
    // MX_USB_DEVICE_Init (called from main) does the heavy lifting.
}

bool cdc_is_connected(void)
{
    return hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED;
}

uint32_t cdc_write(const void *buf, uint32_t len)
{
    if (!cdc_is_connected() || len == 0) {
        return 0;
    }
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData;
    if (hcdc == NULL || hcdc->TxState != 0) {
        return 0;   // previous packet still in flight: drop, never block
    }
    // The stack transmits straight from the buffer it is given, after this call
    // returns — so hand it the stack's own static buffer, not the caller's.
    if (len > APP_TX_DATA_SIZE) {
        len = APP_TX_DATA_SIZE;
    }
    memcpy(UserTxBufferFS, buf, len);
    return (CDC_Transmit_FS(UserTxBufferFS, (uint16_t)len) == USBD_OK) ? len : 0;
}

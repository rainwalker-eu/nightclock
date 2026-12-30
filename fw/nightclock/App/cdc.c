#include "cdc.h"

#include "ux_api.h"
#include "ux_device_class_cdc_acm.h"

static UX_SLAVE_CLASS_CDC_ACM *cdc_instance;

void cdc_init(void)
{
    // MX_USBX_Device_Init (called from main) does the heavy lifting.
}

bool cdc_is_connected(void)
{
    return cdc_instance != UX_NULL;
}

uint32_t cdc_write(const void *buf, uint32_t len)
{
    if (cdc_instance == UX_NULL || len == 0) return 0;

    ULONG actual = 0;
    UINT status = ux_device_class_cdc_acm_write_run(cdc_instance,
                                                    (UCHAR *)buf,
                                                    (ULONG)len,
                                                    &actual);
    if (status == UX_SUCCESS || status == UX_STATE_NEXT) {
        return (uint32_t)actual;
    }
    return 0;
}

uint32_t cdc_read(void *buf, uint32_t len)
{
    if (cdc_instance == UX_NULL || len == 0) return 0;

    ULONG actual = 0;
    UINT status = ux_device_class_cdc_acm_read_run(cdc_instance,
                                                   (UCHAR *)buf,
                                                   (ULONG)len,
                                                   &actual);
    if (status == UX_SUCCESS || status == UX_STATE_NEXT) {
        return (uint32_t)actual;
    }
    return 0;
}

void cdc_on_activate(void *instance)
{
    cdc_instance = (UX_SLAVE_CLASS_CDC_ACM *)instance;
}

void cdc_on_deactivate(void *instance)
{
    (void)instance;
    cdc_instance = UX_NULL;
}

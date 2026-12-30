#include "config.h"

// Minimal polled USB full-speed device for the STM32L0 USB peripheral:
// EP0 control plus one bulk IN / bulk OUT pair on endpoint 1 for mass storage.
// No interrupts — usb_poll() is called from the main loop.
//
// Every control IN reply is shorter than one 64-byte packet, so EP0 needs no
// multi-packet state; no control request with an OUT data stage is supported.

#define EP_SIZE   64u

// Packet memory: buffer table at 0, then four 64-byte buffers.
#define PMA_EP0_TX  0x20u
#define PMA_EP0_RX  0x60u
#define PMA_EP1_TX  0xA0u
#define PMA_EP1_RX  0xE0u
#define RX_COUNT_64 0x8400u   // BL_SIZE = 1 (32-byte blocks), NUM_BLOCK = 1 -> 64 bytes

#define PMA(off)  ((volatile uint16_t *)(USB_PMAADDR + (off)))
#define EPR(n)    (*(volatile uint16_t *)(USB_BASE + 4u * (n)))

// Buffer table entry, 8 bytes per endpoint.
enum { BT_ADDR_TX, BT_COUNT_TX, BT_ADDR_RX, BT_COUNT_RX };
#define BT(n, field)  (PMA(8u * (n))[field])

// EPnR mixes plain read/write bits, toggle-on-write-1 bits (STAT, DTOG) and
// clear-on-write-0 bits (CTR). EP_KEEP are the plain bits to write back as read;
// writing 1 to both CTR bits leaves them alone.
#define EP_KEEP  (USB_EP_T_FIELD | USB_EP_KIND | USB_EPADDR_FIELD)
#define EP_CTR   (USB_EP_CTR_RX | USB_EP_CTR_TX)

static void ep_set_rx(uint32_t n, uint16_t stat)
{
    uint16_t v = EPR(n);
    EPR(n) = (uint16_t)((v & EP_KEEP) | EP_CTR | ((v ^ stat) & USB_EPRX_STAT));
}

static void ep_set_tx(uint32_t n, uint16_t stat)
{
    uint16_t v = EPR(n);
    EPR(n) = (uint16_t)((v & EP_KEEP) | EP_CTR | ((v ^ stat) & USB_EPTX_STAT));
}

// (Re)configure an endpoint from any state: data toggles cleared, both
// directions set to the given status.
static void ep_config(uint32_t n, uint16_t type, uint16_t rx, uint16_t tx)
{
    uint16_t v = EPR(n);
    // Toggle every set toggle-bit back to 0 (also clears type, address, CTR).
    EPR(n) = (uint16_t)(v & (USB_EP_DTOG_RX | USB_EPRX_STAT | USB_EP_DTOG_TX | USB_EPTX_STAT));
    EPR(n) = (uint16_t)(type | n | rx | tx);
}

static void pma_write(uint32_t off, const uint8_t *src, uint32_t len)
{
    volatile uint16_t *p = PMA(off);
    for (uint32_t i = 0; i < len; i += 2u) {
        uint16_t w = src[i];
        if (i + 1u < len) {
            w |= (uint16_t)(src[i + 1u] << 8);
        }
        *p++ = w;
    }
}

static void pma_read(uint32_t off, uint8_t *dst, uint32_t len)
{
    volatile uint16_t *p = PMA(off);
    for (uint32_t i = 0; i < len; i += 2u) {
        uint16_t w = *p++;
        dst[i] = (uint8_t)w;
        if (i + 1u < len) {
            dst[i + 1u] = (uint8_t)(w >> 8);
        }
    }
}

// ---- Descriptors ---------------------------------------------------------------

static const uint8_t desc_device[18] = {
    18, 1,                       // bLength, DEVICE
    0x00, 0x02,                  // USB 2.0
    0, 0, 0,                     // class / subclass / protocol: per interface
    EP_SIZE,
    USB_VID & 0xFFu, USB_VID >> 8,
    USB_PID & 0xFFu, USB_PID >> 8,
    0x00, 0x01,                  // bcdDevice 1.00
    1, 2, 3,                     // manufacturer, product, serial strings
    1,                           // configurations
};

static const uint8_t desc_config[32] = {
    9, 2, 32, 0,                 // CONFIGURATION, total length
    1, 1, 0,                     // interfaces, config value, string
    0x80, 50,                    // bus powered, 100 mA
    9, 4, 0, 0, 2,               // INTERFACE 0, 2 endpoints
    0x08, 0x06, 0x50, 0,         // mass storage, SCSI transparent, bulk-only
    7, 5, 0x81, 2, EP_SIZE, 0, 0,   // bulk IN  EP1
    7, 5, 0x01, 2, EP_SIZE, 0, 0,   // bulk OUT EP1
};

static const char str_manufacturer[] = "RW";
static const char str_product[]      = "NightClock v1d bootloader";

static uint8_t s_ep0_buf[EP_SIZE];

static uint32_t string_ascii(const char *s)
{
    uint32_t n = 2;
    while (*s != 0 && n + 1u < EP_SIZE) {
        s_ep0_buf[n++] = (uint8_t)*s++;
        s_ep0_buf[n++] = 0;
    }
    return n;
}

// Mass storage needs a serial number of at least 12 hex digits; derive it from
// the 96-bit unique ID.
static uint32_t string_serial(void)
{
    const uint32_t *uid = (const uint32_t *)UID_BASE;
    uint32_t w[2] = { uid[0] ^ uid[5], uid[1] };   // UID words at +0x00, +0x04, +0x14
    uint32_t n = 2;
    for (uint32_t i = 0; i < 12u; i++) {
        uint32_t nibble = (w[i / 8u] >> (28u - 4u * (i % 8u))) & 0xFu;
        s_ep0_buf[n++] = (uint8_t)(nibble < 10u ? '0' + nibble : 'A' + nibble - 10u);
        s_ep0_buf[n++] = 0;
    }
    return n;
}

// ---- EP0 -------------------------------------------------------------------------

static uint8_t s_pending_addr;   // applied once the SET_ADDRESS status stage is out
static uint8_t s_config;

static void ep1_configure(void)
{
    BT(1, BT_ADDR_TX)  = PMA_EP1_TX;
    BT(1, BT_COUNT_TX) = 0;
    BT(1, BT_ADDR_RX)  = PMA_EP1_RX;
    BT(1, BT_COUNT_RX) = RX_COUNT_64;
    ep_config(1, USB_EP_BULK, USB_EP_RX_NAK, USB_EP_TX_NAK);
    msc_reset();   // arms the OUT endpoint for the first command
}

static void handle_setup(const uint8_t *s)
{
    uint32_t request = ((uint32_t)s[0] << 8) | s[1];   // bmRequestType, bRequest
    uint32_t value   = s[2] | ((uint32_t)s[3] << 8);
    uint32_t length  = s[6] | ((uint32_t)s[7] << 8);

    const uint8_t *reply = s_ep0_buf;
    int32_t reply_len = -1;   // -1: stall

    switch (request) {
    case 0x8006:   // GET_DESCRIPTOR
        switch (value >> 8) {
        case 1:
            reply = desc_device;
            reply_len = sizeof(desc_device);
            break;
        case 2:
            reply = desc_config;
            reply_len = sizeof(desc_config);
            break;
        case 3: {
            uint32_t n;
            switch (value & 0xFFu) {
            case 0:  s_ep0_buf[2] = 0x09; s_ep0_buf[3] = 0x04; n = 4; break;   // en-US
            case 1:  n = string_ascii(str_manufacturer); break;
            case 2:  n = string_ascii(str_product); break;
            case 3:  n = string_serial(); break;
            default: n = 0; break;
            }
            if (n != 0u) {
                s_ep0_buf[0] = (uint8_t)n;
                s_ep0_buf[1] = 3;
                reply_len = (int32_t)n;
            }
            break;
        }
        default:
            break;   // no device qualifier etc.: full speed only
        }
        break;
    case 0x0005:   // SET_ADDRESS
        s_pending_addr = (uint8_t)(value & 0x7Fu);
        reply_len = 0;
        break;
    case 0x0009:   // SET_CONFIGURATION
        s_config = (uint8_t)value;
        if (s_config != 0u) {
            ep1_configure();
        }
        reply_len = 0;
        break;
    case 0x8008:   // GET_CONFIGURATION
        s_ep0_buf[0] = s_config;
        reply_len = 1;
        break;
    case 0x8000:   // GET_STATUS device / interface / endpoint
    case 0x8100:
    case 0x8200:
        s_ep0_buf[0] = 0;
        s_ep0_buf[1] = 0;
        reply_len = 2;
        break;
    case 0x810A:   // GET_INTERFACE
        s_ep0_buf[0] = 0;
        reply_len = 1;
        break;
    case 0x010B:   // SET_INTERFACE
    case 0x0001:   // CLEAR_FEATURE device
    case 0x0003:   // SET_FEATURE device
        reply_len = 0;
        break;
    case 0x0201:   // CLEAR_FEATURE endpoint (halt): host-side error recovery
    case 0x21FF:   // mass storage: bulk-only reset
        if (s_config != 0u) {
            ep1_configure();
        }
        reply_len = 0;
        break;
    case 0xA1FE:   // mass storage: GET_MAX_LUN
        s_ep0_buf[0] = 0;
        reply_len = 1;
        break;
    default:
        break;
    }

    if (reply_len < 0) {
        ep_set_tx(0, USB_EP_TX_STALL);
        ep_set_rx(0, USB_EP_RX_STALL);   // a SETUP is still accepted
        return;
    }
    if ((uint32_t)reply_len > length) {
        reply_len = (int32_t)length;
    }
    pma_write(PMA_EP0_TX, reply, (uint32_t)reply_len);
    BT(0, BT_COUNT_TX) = (uint16_t)reply_len;
    ep_set_tx(0, USB_EP_TX_VALID);
    ep_set_rx(0, USB_EP_RX_VALID);       // status stage of an IN transfer
}

// ---- Bulk endpoint 1 ------------------------------------------------------------

void usb_ep1_tx(const uint8_t *data, uint32_t len)
{
    pma_write(PMA_EP1_TX, data, len);
    BT(1, BT_COUNT_TX) = (uint16_t)len;
    ep_set_tx(1, USB_EP_TX_VALID);
}

void usb_ep1_rx_enable(void)
{
    ep_set_rx(1, USB_EP_RX_VALID);
}

// ---- Core --------------------------------------------------------------------------

static void bus_reset(void)
{
    USB->BTABLE = 0;
    BT(0, BT_ADDR_TX)  = PMA_EP0_TX;
    BT(0, BT_COUNT_TX) = 0;
    BT(0, BT_ADDR_RX)  = PMA_EP0_RX;
    BT(0, BT_COUNT_RX) = RX_COUNT_64;
    ep_config(0, USB_EP_CONTROL, USB_EP_RX_VALID, USB_EP_TX_NAK);
    ep_config(1, USB_EP_BULK, USB_EP_RX_DIS, USB_EP_TX_DIS);
    s_pending_addr = 0;
    s_config = 0;
    USB->DADDR = USB_DADDR_EF;           // enabled, address 0
}

void usb_init(void)
{
    USB->CNTR = USB_CNTR_FRES;           // leave power-down, hold in reset
    for (volatile uint32_t i = 0; i < 200u; i++) {
        // analog startup (1 us needed)
    }
    USB->CNTR = 0;                       // run, all interrupt sources masked
    USB->ISTR = 0;
    bus_reset();
    USB->BCDR = USB_BCDR_DPPU;           // attach: pull D+ up
}

void usb_poll(void)
{
    uint16_t istr = USB->ISTR;

    if ((istr & USB_ISTR_RESET) != 0u) {
        USB->ISTR = (uint16_t)~USB_ISTR_RESET;
        bus_reset();
        return;
    }
    if ((istr & USB_ISTR_CTR) == 0u) {
        return;
    }

    uint32_t n = istr & USB_ISTR_EP_ID;
    uint16_t v = EPR(n);

    if ((v & USB_EP_CTR_RX) != 0u) {
        uint8_t pkt[EP_SIZE];
        uint32_t count = BT(n, BT_COUNT_RX) & 0x3FFu;
        if (count > EP_SIZE) {
            count = EP_SIZE;
        }
        pma_read(n == 0u ? PMA_EP0_RX : PMA_EP1_RX, pkt, count);
        EPR(n) = (uint16_t)((v & EP_KEEP) | USB_EP_CTR_TX);   // clear CTR_RX only

        if (n == 0u) {
            if ((v & USB_EP_SETUP) != 0u) {
                handle_setup(pkt);
            } else {
                ep_set_rx(0, USB_EP_RX_VALID);   // status OUT done; stay ready
            }
        } else {
            msc_on_rx(pkt, count);
        }
    }

    if ((v & USB_EP_CTR_TX) != 0u) {
        uint16_t w = EPR(n);
        EPR(n) = (uint16_t)((w & EP_KEEP) | USB_EP_CTR_RX);   // clear CTR_TX only
        if (n == 0u) {
            if (s_pending_addr != 0u) {
                USB->DADDR = (uint16_t)(USB_DADDR_EF | s_pending_addr);
                s_pending_addr = 0;
            }
        } else {
            msc_on_tx_done();
        }
    }
}

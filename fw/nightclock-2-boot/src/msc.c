#include "config.h"

// USB mass storage, bulk-only transport, with the handful of SCSI commands a
// host needs to mount a small FAT volume.
//
// The bulk endpoints are never stalled. When the host asks for more data than a
// command has, the reply is padded with zeros up to the requested length; data
// sent for a command we don't implement is read and dropped. Both are allowed
// by the bulk-only spec and keep the state machine to three states.

#define CBW_SIGNATURE  0x43425355u   // "USBC"
#define CSW_SIGNATURE  0x53425355u   // "USBS"

#define SENSE_NONE             0x00u
#define SENSE_ILLEGAL_REQUEST  0x05u
#define ASC_INVALID_COMMAND    0x20u

typedef enum { ST_COMMAND, ST_DATA_IN, ST_DATA_OUT, ST_STATUS } state_t;

static state_t  s_state;
static uint32_t s_tag;
static uint32_t s_host_left;    // bytes of the data stage still to move
static uint32_t s_residue;      // reported in the status wrapper
static uint8_t  s_status;       // 0 = passed, 1 = failed
static uint8_t  s_sense_key;
static uint8_t  s_sense_asc;
static bool     s_ejected;

static uint32_t s_lba;
static uint32_t s_blocks_left;  // READ(10) / WRITE(10) blocks not yet moved
static bool     s_is_read;
static bool     s_is_write;

static uint8_t  s_block[512] __attribute__((aligned(4)));
static uint32_t s_pos;          // position inside s_block

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

void msc_reset(void)
{
    s_state = ST_COMMAND;
    usb_ep1_rx_enable();
}

bool msc_ejected(void)
{
    return s_ejected;
}

static void send_status(void)
{
    uint8_t csw[13];
    memcpy(&csw[0], &(uint32_t){ CSW_SIGNATURE }, 4);
    memcpy(&csw[4], &s_tag, 4);
    memcpy(&csw[8], &s_residue, 4);
    csw[12] = s_status;
    s_state = ST_STATUS;
    usb_ep1_tx(csw, sizeof(csw));
}

// Send the next packet of the data-in stage, or the status once it is all out.
static void send_data(void)
{
    if (s_host_left == 0u) {
        send_status();
        return;
    }
    if (s_pos >= sizeof(s_block)) {
        // Next block of a read, or zero padding once the real data is out.
        if (s_is_read && s_blocks_left != 0u) {
            fat_read_block(s_lba++, s_block);
            s_blocks_left--;
        } else {
            memset(s_block, 0, sizeof(s_block));
        }
        s_pos = 0;
    }
    uint32_t n = (s_host_left < 64u) ? s_host_left : 64u;
    usb_ep1_tx(&s_block[s_pos], n);
    s_pos += n;
    s_host_left -= n;
}

static void fail(void)
{
    s_status = 1;
    s_sense_key = SENSE_ILLEGAL_REQUEST;
    s_sense_asc = ASC_INVALID_COMMAND;
}

static void on_command(const uint8_t *cbw, uint32_t len)
{
    uint32_t signature;
    memcpy(&signature, &cbw[0], 4);
    if (len != 31u || signature != CBW_SIGNATURE) {
        usb_ep1_rx_enable();   // not a command wrapper: ignore, wait for the next
        return;
    }
    uint32_t host_len;
    memcpy(&s_tag, &cbw[4], 4);
    memcpy(&host_len, &cbw[8], 4);
    bool dir_in = (cbw[12] & 0x80u) != 0u;
    const uint8_t *cb = &cbw[15];

    s_status = 0;
    s_is_read = false;
    s_is_write = false;
    s_blocks_left = 0;
    uint32_t valid = 0;   // bytes of real data this command has to send
    memset(s_block, 0, sizeof(s_block));
    s_pos = 0;

    switch (cb[0]) {
    case 0x00:   // TEST UNIT READY
    case 0x1E:   // PREVENT ALLOW MEDIUM REMOVAL
    case 0x2F:   // VERIFY(10)
    case 0x35:   // SYNCHRONIZE CACHE(10)
        break;
    case 0x1B:   // START STOP UNIT
        if ((cb[4] & 0x03u) == 0x02u) {   // LoEj = 1, Start = 0: eject
            s_ejected = true;
        }
        break;
    case 0x03:   // REQUEST SENSE
        s_block[0] = 0x70;
        s_block[2] = s_sense_key;
        s_block[7] = 10;
        s_block[12] = s_sense_asc;
        valid = 18;
        s_sense_key = SENSE_NONE;
        s_sense_asc = 0;
        break;
    case 0x12:   // INQUIRY
        s_block[1] = 0x80;   // removable
        s_block[2] = 0x02;
        s_block[3] = 0x02;
        s_block[4] = 31;
        memcpy(&s_block[8],  "RW      ", 8);
        memcpy(&s_block[16], "NightClock UF2  ", 16);
        memcpy(&s_block[32], "1.0 ", 4);
        valid = 36;
        break;
    case 0x1A:   // MODE SENSE(6)
        s_block[0] = 3;
        valid = 4;
        break;
    case 0x5A:   // MODE SENSE(10)
        s_block[1] = 6;
        valid = 8;
        break;
    case 0x23:   // READ FORMAT CAPACITIES
        s_block[3] = 8;
        put_be32(&s_block[4], FAT_NUM_BLOCKS);
        s_block[8] = 0x02;   // formatted media
        s_block[10] = 0x02;  // 512-byte blocks
        valid = 12;
        break;
    case 0x25:   // READ CAPACITY(10)
        put_be32(&s_block[0], FAT_NUM_BLOCKS - 1u);
        put_be32(&s_block[4], 512u);
        valid = 8;
        break;
    case 0x28:   // READ(10)
    case 0x2A:   // WRITE(10)
        s_lba = be32(&cb[2]);
        s_blocks_left = ((uint32_t)cb[7] << 8) | cb[8];
        valid = s_blocks_left * 512u;
        if (cb[0] == 0x28) {
            s_is_read = true;
            s_pos = sizeof(s_block);   // forces the first block to be fetched
        } else {
            s_is_write = true;
        }
        break;
    default:
        fail();
        break;
    }

    s_residue = (host_len > valid) ? (host_len - valid) : 0u;
    s_host_left = host_len;

    if (host_len == 0u) {
        send_status();
    } else if (dir_in) {
        s_state = ST_DATA_IN;
        send_data();
    } else {
        s_state = ST_DATA_OUT;
        usb_ep1_rx_enable();
    }
}

void msc_on_rx(const uint8_t *data, uint32_t len)
{
    if (s_state == ST_COMMAND) {
        on_command(data, len);
        return;
    }
    if (s_state != ST_DATA_OUT) {
        return;   // unexpected: the endpoint stays NAK until the status is out
    }

    if (len > s_host_left) {
        len = s_host_left;
    }
    if (len > sizeof(s_block) - s_pos) {
        len = sizeof(s_block) - s_pos;
    }
    memcpy(&s_block[s_pos], data, len);
    s_pos += len;
    s_host_left -= len;

    if (s_pos == sizeof(s_block)) {
        if (s_is_write && s_blocks_left != 0u) {
            fat_write_block(s_lba++, s_block);
            s_blocks_left--;
        }
        s_pos = 0;
    }

    if (s_host_left == 0u) {
        send_status();
    } else {
        usb_ep1_rx_enable();
    }
}

void msc_on_tx_done(void)
{
    if (s_state == ST_DATA_IN) {
        send_data();
    } else if (s_state == ST_STATUS) {
        s_state = ST_COMMAND;
        usb_ep1_rx_enable();
    }
}

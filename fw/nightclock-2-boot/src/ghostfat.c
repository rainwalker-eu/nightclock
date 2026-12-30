#include "config.h"

// A FAT16 volume that exists only as answers to block reads: boot sector, FAT,
// a root directory with one read-only text file. Whatever the host writes is
// ignored, except 512-byte UF2 blocks, which are programmed into flash — it
// does not matter where on the "disk" the host decides to put the file.

// ---- Volume layout (512-byte sectors, one sector per cluster) ---------------
#define RESERVED_SECTORS   1u
#define FAT_SECTORS        32u     // 8000 clusters * 2 bytes, rounded up
#define ROOT_ENTRIES       64u
#define ROOT_SECTORS       (ROOT_ENTRIES * 32u / 512u)
#define LBA_FAT0           RESERVED_SECTORS
#define LBA_FAT1           (LBA_FAT0 + FAT_SECTORS)
#define LBA_ROOT           (LBA_FAT1 + FAT_SECTORS)
#define LBA_DATA           (LBA_ROOT + ROOT_SECTORS)

#define VOLUME_LABEL       "NIGHTCLOCK "   // 11 characters

static const char info_file[] =
    "UF2 Bootloader v1.0\r\n"
    "Model: NightClock v1d\r\n"
    "Board-ID: STM32L052R8-NightClock-v1d\r\n";
#define INFO_SIZE  (sizeof(info_file) - 1u)

// BIOS parameter block, bytes 0..61 of sector 0.
static const uint8_t boot_sector[62] = {
    0xEB, 0x3C, 0x90,                          // jump
    'U', 'F', '2', ' ', 'U', 'F', '2', ' ',    // OEM name
    0x00, 0x02,                                // bytes per sector: 512
    1,                                         // sectors per cluster
    RESERVED_SECTORS, 0,
    2,                                         // FAT copies
    ROOT_ENTRIES, 0,
    FAT_NUM_BLOCKS & 0xFFu, FAT_NUM_BLOCKS >> 8,   // total sectors (16-bit)
    0xF8,                                      // media: fixed disk
    FAT_SECTORS, 0,
    1, 0,                                      // sectors per track
    1, 0,                                      // heads
    0, 0, 0, 0,                                // hidden sectors
    0, 0, 0, 0,                                // total sectors (32-bit): unused
    0x80,                                      // drive number
    0,
    0x29,                                      // extended boot signature
    0x52, 0xD0, 0x63, 0x6E,                    // volume serial
    'N', 'I', 'G', 'H', 'T', 'C', 'L', 'O', 'C', 'K', ' ',
    'F', 'A', 'T', '1', '6', ' ', ' ', ' ',
};

// Root directory: the volume label and INFO_UF2.TXT in cluster 2.
static const uint8_t root_dir[64] = {
    'N', 'I', 'G', 'H', 'T', 'C', 'L', 'O', 'C', 'K', ' ',
    0x08,                                      // attribute: volume label
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

    'I', 'N', 'F', 'O', '_', 'U', 'F', '2', 'T', 'X', 'T',
    0x01,                                      // attribute: read-only
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    2, 0,                                      // first cluster
    INFO_SIZE & 0xFFu, INFO_SIZE >> 8, 0, 0,   // size
};

void fat_read_block(uint32_t lba, uint8_t *buf)
{
    memset(buf, 0, 512);

    if (lba == 0u) {
        memcpy(buf, boot_sector, sizeof(boot_sector));
        buf[510] = 0x55;
        buf[511] = 0xAA;
    } else if (lba == LBA_FAT0 || lba == LBA_FAT1) {
        // Clusters 0 and 1 are reserved; cluster 2 is the one-cluster info file.
        static const uint8_t fat_head[6] = { 0xF8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        memcpy(buf, fat_head, sizeof(fat_head));
    } else if (lba == LBA_ROOT) {
        memcpy(buf, root_dir, sizeof(root_dir));
    } else if (lba == LBA_DATA) {
        memcpy(buf, info_file, INFO_SIZE);
    }
}

// ---- UF2 -----------------------------------------------------------------------

#define UF2_MAGIC_START0   0x0A324655u
#define UF2_MAGIC_START1   0x9E5D5157u
#define UF2_MAGIC_END      0x0AB16F30u
#define UF2_FLAG_NOFLASH   0x00000001u
#define UF2_FLAG_FAMILY    0x00002000u
#define UF2_PAYLOAD        256u
#define UF2_MAX_BLOCKS     ((APP_END - APP_BASE) / UF2_PAYLOAD)

typedef struct {
    uint32_t magic_start0;
    uint32_t magic_start1;
    uint32_t flags;
    uint32_t target_addr;
    uint32_t payload_size;
    uint32_t block_no;
    uint32_t num_blocks;
    uint32_t family_id;
    uint8_t  data[476];
    uint32_t magic_end;
} uf2_block_t;

// The application's first page holds its vector table, which is what marks it
// as valid at boot. It is erased as soon as an update starts and written back
// only after every other block is in flash — an update interrupted at any point
// leaves an image the bootloader refuses to start.
static uint8_t  s_first_page[FLASH_PAGE] __attribute__((aligned(4)));
static bool     s_have_first_page;
static uint8_t  s_seen[(UF2_MAX_BLOCKS + 7u) / 8u];   // blocks already programmed
static uint32_t s_seen_count;
static uint32_t s_num_blocks;
static bool     s_complete;

bool fat_flash_complete(void)
{
    return s_complete;
}

void fat_write_block(uint32_t lba, const uint8_t *buf)
{
    (void)lba;
    const uf2_block_t *b = (const uf2_block_t *)(const void *)buf;   // buf is word-aligned

    if (b->magic_start0 != UF2_MAGIC_START0 || b->magic_start1 != UF2_MAGIC_START1 ||
        b->magic_end != UF2_MAGIC_END) {
        return;   // directory or FAT update: nothing to keep
    }
    if ((b->flags & UF2_FLAG_NOFLASH) != 0u ||
        (b->flags & UF2_FLAG_FAMILY) == 0u || b->family_id != UF2_FAMILY_ID) {
        return;   // not for this board
    }
    if (b->payload_size != UF2_PAYLOAD || (b->target_addr % UF2_PAYLOAD) != 0u ||
        b->target_addr < APP_BASE || b->target_addr > APP_END - UF2_PAYLOAD ||
        b->num_blocks == 0u || b->num_blocks > UF2_MAX_BLOCKS ||
        b->block_no >= b->num_blocks) {
        return;
    }
    if (s_complete) {
        return;
    }

    if (s_num_blocks != b->num_blocks) {   // first block, or a different file
        s_num_blocks = b->num_blocks;
        s_seen_count = 0;
        s_have_first_page = false;
        memset(s_seen, 0, sizeof(s_seen));
    }

    flash_unlock();
    if (b->target_addr == APP_BASE) {
        memcpy(s_first_page, b->data, FLASH_PAGE);
        s_have_first_page = true;
        flash_erase_page(APP_BASE);   // the old image is invalid from here on
    } else {
        flash_write_page(b->target_addr, b->data);
    }
    flash_write_page(b->target_addr + FLASH_PAGE, b->data + FLASH_PAGE);

    uint8_t bit = (uint8_t)(1u << (b->block_no & 7u));
    if ((s_seen[b->block_no >> 3] & bit) == 0u) {
        s_seen[b->block_no >> 3] |= bit;
        s_seen_count++;
    }

    if (s_seen_count == s_num_blocks && s_have_first_page) {
        flash_write_page(APP_BASE, s_first_page);
        s_complete = true;
    }
}

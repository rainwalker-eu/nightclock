/* Layout of the combined "factory" image: the UF2 bootloader followed by the
   application, each wrapped as a raw binary blob by make-factory.cmake. */

ENTRY(_factory_entry)

MEMORY
{
    BOOT (rx) : ORIGIN = 0x08000000, LENGTH = 8K
    APP  (rx) : ORIGIN = 0x08002000, LENGTH = 56K
}

SECTIONS
{
    .boot : { KEEP(*(.boot)) } > BOOT
    .app  : { KEEP(*(.app))  } > APP
}

/* Reset vector of the bootloader, for tools that look at the entry point. */
_factory_entry = ORIGIN(BOOT);

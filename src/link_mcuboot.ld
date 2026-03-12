/* MCUboot-compatible linker script for PineTime
 * MCUboot sits at 0x00000000-0x00007FFF (32KB)
 * Primary slot: 0x00008000-0x0007BFFF (464KB)
 * Image header: 32 bytes at slot start (added by imgtool)
 * Image trailer: 432 bytes at slot end (used by MCUboot)
 * Scratch: 0x0007C000-0x0007CFFF (4KB)
 */

ENTRY(Reset_Handler)

MEMORY {
    FLASH (rx)  : ORIGIN = 0x00008020, LENGTH = 0x73E10   /* 464KB - 32B header - 432B trailer - 48B TLV */
    SRAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

_stack_top = ORIGIN(SRAM) + LENGTH(SRAM);

SECTIONS {
    .vectors : {
        KEEP(*(.vectors))
    } > FLASH

    .text : {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .data : {
        _data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        _data_end = .;
    } > SRAM AT > FLASH

    _data_load = LOADADDR(.data);

    .bss : {
        _bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > SRAM

    _heap_start = .;
    _heap_end = _stack_top - 4096;  /* 4K guard */

    /DISCARD/ : {
        *(.ARM.attributes)
        *(.ARM.exidx*)
        *(.eh_frame*)
        *(.comment)
    }
}

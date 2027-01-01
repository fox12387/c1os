/*
 * kernel.ld - C1 OS linker script (Milestone M0)
 * The firmware loads kernel8.img at physical 0x80000 on Raspberry Pi 3B+.
 */

ENTRY(_start)

SECTIONS
{
    . = 0x80000;

    .text : {
        KEEP(*(.text.boot))
        *(.text*)
    }

    /* Exception vector table: VBAR_EL1 requires 2048-byte alignment */
    .vectors : ALIGN(2048) {
        KEEP(*(.vectors))
    }

    .rodata : ALIGN(8) {
        *(.rodata*)
    }

    .data : ALIGN(8) {
        *(.data*)
    }

    .bss : ALIGN(16) {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        __bss_end = .;
    }

    /DISCARD/ : {
        *(.comment)
        *(.note*)
    }
}

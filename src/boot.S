/*
 * boot.S - C1 OS entry point (Milestone M0)
 *
 * The firmware loads kernel8.img at 0x80000 and starts core 0 in AArch64
 * at EL3 (verified by community experiments; we stay at EL3 for now and
 * will drop to EL1 in M2 together with the exception vector table).
 * All four cores enter here, so secondary cores must park themselves.
 */

.section .text.boot, "ax"
.global _start
.extern main

_start:
    /* Park all cores except core 0 (MPIDR_EL1 Aff0 = core id) */
    mrs     x0, mpidr_el1
    and     x0, x0, #0x3
    cbnz    x0, park

    /* Use SP_ELx (not SP_EL0) for the boot stack */
    msr     spsel, #1
    ldr     x5, =__stack_top
    mov     sp, x5

    /* Jump to the C entry point; never return */
    bl      main

park:
    wfe
    b       park

/* 16 KiB boot stack, 16-byte aligned, placed in .bss (no image cost) */
.section .bss.stack, "aw", %nobits
.align  16
.global __stack_bottom
__stack_bottom:
    .space  16384
.global __stack_top
__stack_top:

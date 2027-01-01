/*
 * boot.S - C1 OS entry point (Milestone M2)
 *
 * The firmware loads kernel8.img at 0x80000. All four cores enter here.
 * Core 0 detects its current exception level and drops to EL1 (AArch64)
 * before calling main(); secondary cores park themselves.
 *
 * Entry level note: verified by community experiments - both real
 * firmware (armstub8) and QEMU raspi3b start core 0 at EL3 - but the
 * code below handles EL3, EL2 and EL1 entry generically.
 */

.section .text.boot, "ax"
.global _start
.extern main

_start:
    /* Park all cores except core 0 (MPIDR_EL1 Aff0 = core id) */
    mrs     x0, mpidr_el1
    and     x0, x0, #0x3
    cbnz    x0, park

    /* Detect current exception level (CurrentEL.EL, bits 3:2) */
    mrs     x0, CurrentEL
    cmp     x0, #0xC                 /* EL3 = 0b1100 */
    b.eq    drop_from_el3
    cmp     x0, #0x8                 /* EL2 = 0b1000 */
    b.eq    drop_from_el2
    b       el1_entry                /* already at EL1 */

drop_from_el3:
    /* SCR_EL3: NS(bit0)=1, ST(bit11)=1 (timer counter access for M3),
     * RW(bit10)=1 (lower EL is AArch64) */
    ldr     x1, =0x0C01
    msr     scr_el3, x1
    /* SPSR_EL3: M[3:0]=0b0101 (EL1h), DAIF[9:6]=0b1111 (all masked) */
    ldr     x1, =0x03C5
    msr     spsr_el3, x1
    adr     x1, el1_entry
    msr     elr_el3, x1
    eret

drop_from_el2:
    /*
     * Tell the hardware that EL1 below us is AArch64. Both the
     * architecture (AArch64 eret to EL1 must match the target EL's
     * width) and QEMU's illegal-return checks consult HCR_EL2.RW;
     * it must be set before eret. TGE (bit 27) must stay clear -
     * returning to EL1 with TGE=1 is itself an illegal return
     * (QEMU's boot stub enters us here with TGE=0).
     */
    ldr     x1, =0x80000000          /* HCR_EL2.RW = 1 */
    msr     hcr_el2, x1
    /* SPSR_EL2: M[3:0]=0b0101 (EL1h), DAIF[9:6]=0b1111 (all masked) */
    ldr     x1, =0x03C5
    msr     spsr_el2, x1
    adr     x1, el1_entry
    msr     elr_el2, x1
    eret

/*
 * Common EL1 entry point (reached via ERET from EL3/EL2, or directly
 * when the firmware already started us at EL1).
 *
 * SPSel is banked per exception level, so a stack pointer set up at
 * EL3 (SP_EL3) is NOT visible at EL1 - re-select SP_ELx and load the
 * stack into SP_EL1 explicitly.
 */
el1_entry:
    msr     spsel, #1
    ldr     x5, =__stack_top
    mov     sp, x5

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

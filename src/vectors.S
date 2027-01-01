/*
 * vectors.S - AArch64 exception vector table (Milestone M2/M3)
 *
 * Layout mandated by ARMv8-A: 16 groups of 4 entries, each entry is
 * 128 bytes, and the whole table must be 2048-byte aligned (the
 * hardware ignores VBAR_EL1 bits [10:0]).
 *
 * Since M3 the C handler CAN return (value != 0 means "resume"):
 * the stub therefore saves and restores ALL registers, including
 * x26 which the entry vector used to clobber as the kind code.
 *
 * Kind codes passed to the C handler in x0:
 *   0-3   current EL with SP_EL0:  sync / IRQ / FIQ / SError
 *   4-7   current EL with SP_ELx:  sync / IRQ / FIQ / SError
 *   8-11  lower EL, AArch64:       sync / IRQ / FIQ / SError
 *   12-15 lower EL, AArch32:       sync / IRQ / FIQ / SError
 */

.section .vectors, "ax"
.balign 2048
.global exception_vectors
exception_vectors:

/*
 * Each entry: save the ORIGINAL x26/x27 pair (the kind register must
 * not corrupt interrupted state any more), park the kind code in x26,
 * branch to the common stub. 3 instructions = 12 bytes, pad to 128.
 */
.macro VECTOR kind, target
    stp     x26, x27, [sp, #-16]!
    mov     x26, #\kind
    b       \target
    .space  116                  /* pad entry to 128 bytes */
.endm

    /* Current EL, SP_EL0 */
    VECTOR 0, exc_stub
    VECTOR 1, exc_stub
    VECTOR 2, exc_stub
    VECTOR 3, exc_stub
    /* Current EL, SP_ELx (the group the kernel actually runs in) */
    VECTOR 4, exc_stub
    VECTOR 5, exc_stub
    VECTOR 6, exc_stub
    VECTOR 7, exc_stub
    /* Lower EL, AArch64 */
    VECTOR 8,  exc_stub
    VECTOR 9,  exc_stub
    VECTOR 10, exc_stub
    VECTOR 11, exc_stub
    /* Lower EL, AArch32 */
    VECTOR 12, exc_stub
    VECTOR 13, exc_stub
    VECTOR 14, exc_stub
    VECTOR 15, exc_stub

.global exception_vectors_end
exception_vectors_end:

/*
 * Common stub.
 *
 * Stack layout while the C handler runs (total 272 bytes below the
 * interrupted sp):
 *   [sp+0   .. sp+247] register frame: x[N] at frame[N*8], x30 at 240
 *   [sp+248]          parked kind code (frame slot unused by x-regs)
 *   [sp+256]          original x26 (pushed by the VECTOR entry)
 *   [sp+264]          original x27 (pushed by the VECTOR entry)
 *
 * The C handler returns 0 = "halt forever", nonzero = "resume the
 * interrupted context with eret" (ELR adjustments, e.g. skipping a
 * faulting instruction, are made inside the C handler).
 */
.align 8
.global exc_stub
exc_stub:
    sub     sp, sp, #272
    stp     x0,  x1,  [sp, #0]
    stp     x2,  x3,  [sp, #16]
    stp     x4,  x5,  [sp, #32]
    stp     x6,  x7,  [sp, #48]
    stp     x8,  x9,  [sp, #64]
    stp     x10, x11, [sp, #80]
    stp     x12, x13, [sp, #96]
    stp     x14, x15, [sp, #112]
    stp     x16, x17, [sp, #128]
    stp     x18, x19, [sp, #144]
    stp     x20, x21, [sp, #160]
    stp     x22, x23, [sp, #176]
    stp     x24, x25, [sp, #192]
    /* x26/x27 frame slots [208..223] filled below from the entry push */
    stp     x28, x29, [sp, #224]
    str     x30,      [sp, #240]
    str     x26,      [sp, #248]  /* park the kind code            */
    ldp     x26, x27, [sp, #272]  /* recover ORIGINAL x26/x27      */
    stp     x26, x27, [sp, #208]  /* frame slots for resume        */

    ldr     x0,  [sp, #248]       /* x0 = kind                     */
    mov     x1, sp                /* x1 = register frame           */
    bl      exception_handler

    cbz     x0, 1f                /* zero -> halt; nonzero -> resume */

    /* Resume path: restore the complete interrupted context. */
    ldp     x0,  x1,  [sp, #0]
    ldp     x2,  x3,  [sp, #16]
    ldp     x4,  x5,  [sp, #32]
    ldp     x6,  x7,  [sp, #48]
    ldp     x8,  x9,  [sp, #64]
    ldp     x10, x11, [sp, #80]
    ldp     x12, x13, [sp, #96]
    ldp     x14, x15, [sp, #112]
    ldp     x16, x17, [sp, #128]
    ldp     x18, x19, [sp, #144]
    ldp     x20, x21, [sp, #160]
    ldp     x22, x23, [sp, #176]
    ldp     x24, x25, [sp, #192]
    ldp     x28, x29, [sp, #224]
    ldr     x30,      [sp, #240]
    ldp     x26, x27, [sp, #272]  /* last: original x26/x27 from entry */
    add     sp, sp, #288          /* 272 frame + 16 byte VECTOR push */
    eret

1:  wfe                          /* handler asked to halt          */
    b       1b

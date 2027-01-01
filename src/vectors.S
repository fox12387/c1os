/*
 * vectors.S - AArch64 exception vector table (Milestone M2)
 *
 * Layout mandated by ARMv8-A: 16 groups of 4 entries, each entry is
 * 128 bytes, and the whole table must be 2048-byte aligned (the
 * hardware ignores VBAR_EL1 bits [10:0]).
 *
 * Kind codes passed to the C handler in x26 (the handler prints and
 * halts and never returns, so clobbering one callee-saved register at
 * exception entry is acceptable):
 *   0-3   current EL with SP_EL0:  sync / IRQ / FIQ / SError
 *   4-7   current EL with SP_ELx:  sync / IRQ / FIQ / SError
 *   8-11  lower EL, AArch64:       sync / IRQ / FIQ / SError
 *   12-15 lower EL, AArch32:       sync / IRQ / FIQ / SError
 */

.section .vectors, "ax"
.balign 2048
.global exception_vectors
exception_vectors:

.macro VECTOR kind, target
    mov     x26, #\kind
    b       \target
    .space  120                  /* pad entry to 128 bytes */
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
 * Common stub: save x0-x30 onto the (still valid) interrupted stack,
 * call the C handler with (kind, frame pointer), then halt forever.
 * Frame layout: x[N] stored at frame[N*8], x30 at frame[240].
 */
.align 8
.global exc_stub
exc_stub:
    sub     sp, sp, #256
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
    stp     x26, x27, [sp, #208]
    stp     x28, x29, [sp, #224]
    str     x30,      [sp, #240]

    mov     x0, x26              /* kind code                */
    mov     x1, sp               /* register frame           */
    bl      exception_handler

1:  wfe                          /* handler never returns    */
    b       1b

/*
 * exceptions.c - Exception installation and fault reporting (M2/M3).
 *
 * On a synchronous exception at EL1 we print the three architecturally
 * defined fault registers (ARMv8-A architecture reference manual):
 *   ESR_EL1 - exception syndrome; EC field (bits 31:26) classifies cause
 *   ELR_EL1 - address of the faulting instruction
 *   FAR_EL1 - faulting virtual address (valid for aborts; 0 otherwise)
 *
 * Since M3:
 *   - IRQ exceptions (kind & 3 == 1) are dispatched to the timer
 *     driver and the interrupted context is resumed.
 *   - An undefined instruction (EC = 0x02 on real silicon, EC = 0x00
 *     with IL=1 on QEMU's synthesized syndrome) is reported and then
 *     EXECUTION RESUMES: the handler advances ELR_EL1 by 4 (skip the
 *     faulting instruction) and returns nonzero so the stub erets.
 */

#include "exceptions.h"
#include "printf.h"
#include "timer.h"

#include <stdint.h>

/* The table lives in src/vectors.S (section .vectors, 2048-byte aligned) */
extern char exception_vectors[];

static inline uint64_t read_esr_el1(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, esr_el1" : "=r"(v));
    return v;
}

static inline uint64_t read_elr_el1(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, elr_el1" : "=r"(v));
    return v;
}

static inline uint64_t read_far_el1(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, far_el1" : "=r"(v));
    return v;
}

/* EC field of ESR_EL1 (bits 31:26) - ARMv8-A architecture reference manual */
#define EC_UNKNOWN          0x00
#define EC_UNDEFINED        0x02
#define EC_SVC_A64          0x15
#define EC_HVC_A64          0x16
#define EC_ILL_STATE        0x22
#define EC_IABORT_LOWER     0x20
#define EC_IABORT_SAME      0x21
#define EC_DABORT_LOWER     0x24
#define EC_DABORT_SAME      0x25
#define EC_BRK              0x3C

static const char *ec_name(uint64_t esr)
{
    switch ((esr >> 26) & 0x3FUL) {
    case EC_UNKNOWN:    return "unknown reason";
    case EC_UNDEFINED:  return "undefined instruction";
    case EC_SVC_A64:    return "SVC (AArch64)";
    case EC_HVC_A64:    return "HVC (AArch64)";
    case EC_ILL_STATE:  return "illegal execution state";
    case EC_IABORT_LOWER: return "instruction abort (lower EL)";
    case EC_IABORT_SAME:  return "instruction abort (same EL)";
    case EC_DABORT_LOWER: return "data abort (lower EL)";
    case EC_DABORT_SAME:  return "data abort (same EL)";
    case EC_BRK:        return "BRK (software breakpoint)";
    default:            return "other / async (ESR not valid)";
    }
}

/* Human-readable name for each of the 16 vector groups */
static const char *kind_names[16] = {
    "sync   (current EL, SP_EL0)",
    "IRQ    (current EL, SP_EL0)",
    "FIQ    (current EL, SP_EL0)",
    "SError (current EL, SP_EL0)",
    "sync   (current EL, SP_ELx)",
    "IRQ    (current EL, SP_ELx)",
    "FIQ    (current EL, SP_ELx)",
    "SError (current EL, SP_ELx)",
    "sync   (lower EL, AArch64)",
    "IRQ    (lower EL, AArch64)",
    "FIQ    (lower EL, AArch64)",
    "SError (lower EL, AArch64)",
    "sync   (lower EL, AArch32)",
    "IRQ    (lower EL, AArch32)",
    "FIQ    (lower EL, AArch32)",
    "SError (lower EL, AArch32)",
};

void exceptions_init(void)
{
    uint64_t vbar = (uint64_t)(uintptr_t)exception_vectors;

    __asm__ volatile("msr vbar_el1, %0" : : "r"(vbar) : "memory");
    __asm__ volatile("isb");
}

uint64_t exception_handler(uint64_t kind, const uint64_t *frame)
{
    (void)frame;                 /* register dump reserved for later */

    /* IRQ: dispatch to the timer driver and resume the interrupted
     * context (ELR already points at the instruction to continue). */
    if ((kind & 3UL) == 1UL) {
        timer_irq_handler();
        return 1;
    }

    /* Synchronous exception: print the fault report */
    uint64_t esr = read_esr_el1();
    uint64_t elr = read_elr_el1();
    uint64_t far = read_far_el1();

    printf("\n*** EXCEPTION: %s\n", kind_names[kind & 15]);
    printf("ESR_EL1 = 0x%x (%s)\n", (uint32_t)esr, ec_name(esr));
    printf("ELR_EL1 = 0x");
    printf_x64(elr);
    printf("\nFAR_EL1 = 0x");
    printf_x64(far);
    printf("\n");

    /* Undefined instruction: report, skip the 4-byte faulting
     * instruction, and resume execution (the M2 test relies on this).
     * EC 0x02 is UDF on real silicon; EC 0x00 with IL=1 is how QEMU
     * synthesizes its undefined-instruction syndrome. */
    uint64_t ec = (esr >> 26) & 0x3FUL;
    if (ec == EC_UNDEFINED || ec == EC_UNKNOWN) {
        __asm__ volatile("msr elr_el1, %0" : : "r"(elr + 4) : "memory");
        printf("M2: exception returned to execution (ELR advanced by 4)\n");
        return 1;
    }

    printf("System halted by exception handler.\n");
    return 0;
}

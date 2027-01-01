/*
 * exceptions.c - Exception installation and fault reporting (Milestone M2).
 *
 * On any exception taken at EL1 we print the three architecturally
 * defined fault registers (ARMv8-A architecture reference manual):
 *   ESR_EL1 - exception syndrome; EC field (bits 31:26) classifies cause
 *   ELR_EL1 - address of the faulting instruction
 *   FAR_EL1 - faulting virtual address (valid for aborts; 0 otherwise)
 */

#include "exceptions.h"
#include "printf.h"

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

/* Decode the EC field of ESR_EL1 (bits 31:26) into a short cause name.
 * Values from the ARMv8-A architecture reference manual. */
static const char *ec_name(uint64_t esr)
{
    switch ((esr >> 26) & 0x3FUL) {
    case 0x00: return "unknown reason";
    case 0x02: return "undefined instruction";
    case 0x15: return "SVC (AArch64)";
    case 0x16: return "HVC (AArch64)";
    case 0x22: return "illegal execution state";
    case 0x20: return "instruction abort (lower EL)";
    case 0x21: return "instruction abort (same EL)";
    case 0x24: return "data abort (lower EL)";
    case 0x25: return "data abort (same EL)";
    case 0x3C: return "BRK (software breakpoint)";
    default:   return "other / async (ESR not valid)";
    }
}

void exceptions_init(void)
{
    uint64_t vbar = (uint64_t)(uintptr_t)exception_vectors;

    __asm__ volatile("msr vbar_el1, %0" : : "r"(vbar) : "memory");
    __asm__ volatile("isb");
}

void exception_handler(uint64_t kind, const uint64_t *frame)
{
    uint64_t esr = read_esr_el1();
    uint64_t elr = read_elr_el1();
    uint64_t far = read_far_el1();

    (void)frame;                 /* register dump reserved for later */

    printf("\n*** EXCEPTION: %s\n", kind_names[kind & 15]);
    printf("ESR_EL1 = 0x%x (%s)\n", (uint32_t)esr, ec_name(esr));
    printf("ELR_EL1 = 0x");
    printf_x64(elr);
    printf("\nFAR_EL1 = 0x");
    printf_x64(far);
    printf("\nSystem halted by exception handler.\n");
}

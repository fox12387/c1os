/*
 * exceptions.h - Exception vector installation and reporting (M2).
 */

#ifndef C1OS_EXCEPTIONS_H
#define C1OS_EXCEPTIONS_H

#include <stdint.h>

/* Point VBAR_EL1 at the vector table (2048-byte aligned). */
void exceptions_init(void);

/* Called from the assembly stub in vectors.S with all registers saved.
 * Prints ESR_EL1 / ELR_EL1 / FAR_EL1 and halts (does not return in M2). */
void exception_handler(uint64_t kind, const uint64_t *frame);

#endif /* C1OS_EXCEPTIONS_H */

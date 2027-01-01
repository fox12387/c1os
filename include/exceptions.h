/*
 * exceptions.h - Exception vector installation and dispatch (M2/M3).
 */

#ifndef C1OS_EXCEPTIONS_H
#define C1OS_EXCEPTIONS_H

#include <stdint.h>

/* Point VBAR_EL1 at the vector table (2048-byte aligned). */
void exceptions_init(void);

/* Called from the assembly stub in vectors.S with all registers saved.
 * Return value: 0 = halt the system; nonzero = resume the interrupted
 * context with eret (the handler may have adjusted ELR_EL1 first).
 * IRQs (kind & 3 == 1) are dispatched to the timer driver and resume. */
uint64_t exception_handler(uint64_t kind, const uint64_t *frame);

#endif /* C1OS_EXCEPTIONS_H */

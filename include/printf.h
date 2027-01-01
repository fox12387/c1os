/*
 * printf.h - Minimal freestanding printf for C1 OS (Milestone M1).
 *
 * Supported conversions: %s %d %x %c %%
 * Newlines ('\n') are automatically translated to "\r\n" on output,
 * so callers can use plain '\n'.
 */

#ifndef C1OS_PRINTF_H
#define C1OS_PRINTF_H

#include <stdint.h>

void printf(const char *fmt, ...);

/* Print a 64-bit value as 16 lowercase hex digits (zero-padded). */
void printf_x64(uint64_t value);

#endif /* C1OS_PRINTF_H */

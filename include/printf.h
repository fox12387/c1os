/*
 * printf.h - Minimal freestanding printf for C1 OS (Milestone M1).
 *
 * Supported conversions: %s %d %x %c %%
 * Newlines ('\n') are automatically translated to "\r\n" on output,
 * so callers can use plain '\n'.
 */

#ifndef C1OS_PRINTF_H
#define C1OS_PRINTF_H

void printf(const char *fmt, ...);

#endif /* C1OS_PRINTF_H */

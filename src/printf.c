/*
 * printf.c - Minimal freestanding printf for C1 OS (Milestone M1).
 *
 * Supported conversions: %s %d %x %c %%
 * Newlines ('\n') are translated to "\r\n" so serial terminals stay clean.
 * No libc, no floats, no width/precision fields - by design for now.
 */

#include "printf.h"
#include "uart.h"

#include <stdarg.h>
#include <stdint.h>

/* Emit one byte, translating '\n' into "\r\n" for the serial terminal */
static void emit(char c)
{
    if (c == '\n') {
        uart_putc('\r');
    }
    uart_putc(c);
}

static void print_str(const char *s)
{
    while (*s) {
        emit(*s++);
    }
}

/* Unsigned decimal, printed digit by digit (32-bit range) */
static void print_dec(uint32_t val)
{
    char buf[11];                /* max: 4294967295 -> 10 digits + NUL */
    int  i = 0;

    if (val == 0) {
        emit('0');
        return;
    }
    while (val > 0) {
        buf[i++] = (char)('0' + (val % 10));
        val /= 10;
    }
    while (i > 0) {
        emit(buf[--i]);
    }
}

/* Lowercase hexadecimal, no leading zeros */
static void print_hex(uint32_t val)
{
    static const char digits[] = "0123456789abcdef";
    char buf[9];                 /* max 8 hex digits + NUL */
    int  i = 0;

    if (val == 0) {
        emit('0');
        return;
    }
    while (val > 0) {
        buf[i++] = digits[val & 0xF];
        val >>= 4;
    }
    while (i > 0) {
        emit(buf[--i]);
    }
}

/* Exactly 8 lowercase hex digits, zero-padded */
static void print_hex_pad(uint32_t val)
{
    static const char digits[] = "0123456789abcdef";
    char buf[8];

    for (int i = 7; i >= 0; i--) {
        buf[i] = digits[val & 0xF];
        val >>= 4;
    }
    for (int i = 0; i < 8; i++) {
        emit(buf[i]);
    }
}

/* 64-bit value as 16 hex digits, zero-padded */
void printf_x64(uint64_t value)
{
    print_hex_pad((uint32_t)(value >> 32));
    print_hex_pad((uint32_t)value);
}

void printf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            emit(*fmt);
            continue;
        }

        fmt++;                   /* move past '%' */
        switch (*fmt) {
        case 's': {
            const char *s = va_arg(ap, const char *);
            print_str(s ? s : "(null)");
            break;
        }
        case 'd': {
            int32_t v = va_arg(ap, int32_t);
            uint32_t u;

            /* Handle negative values, including INT32_MIN */
            if (v < 0) {
                emit('-');
                u = (uint32_t)(-(int64_t)v);
            } else {
                u = (uint32_t)v;
            }
            print_dec(u);
            break;
        }
        case 'x': {
            print_hex(va_arg(ap, uint32_t));
            break;
        }
        case 'c': {
            emit((char)va_arg(ap, int));
            break;
        }
        case '%': {
            emit('%');
            break;
        }
        case '\0':
            va_end(ap);
            return;              /* trailing '%' at end of format */
        default:
            emit('%');           /* unknown conversion: print verbatim */
            emit(*fmt);
            break;
        }
    }
    va_end(ap);
}

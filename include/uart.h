/*
 * uart.h - Minimal PL011 UART0 driver for C1 OS (Milestone M0).
 * Full driver + printf will extend this in M1.
 */

#ifndef C1OS_UART_H
#define C1OS_UART_H

#include <stdint.h>

void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);

#endif /* C1OS_UART_H */

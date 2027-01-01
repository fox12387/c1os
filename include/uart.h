/*
 * uart.h - PL011 UART0 driver for C1 OS.
 *
 * Hardware facts verified against the BCM2837 ARM Peripherals manual:
 *   - Peripheral base on Pi 3B+ is 0x3F000000, UART0 (PL011) at 0x3F201000.
 *   - UART0 clock is 48 MHz (config.txt init_uart_clock default).
 */

#ifndef C1OS_UART_H
#define C1OS_UART_H

#include <stdint.h>

void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);   /* raw output: caller supplies \r\n */
char uart_getc(void);            /* blocking receive (RX FIFO)       */
int  uart_has_rx(void);          /* nonzero if a byte is available   */

#endif /* C1OS_UART_H */

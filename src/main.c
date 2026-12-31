/*
 * main.c - C1 OS C entry point (Milestone M0).
 * Called from boot.S after core parking and stack setup.
 */

#include "uart.h"

void main(void)
{
    uart_init();

    uart_puts("C1 OS boot ok\r\n");

    /* Nothing to do yet; sleep forever */
    for (;;) {
        __asm__ volatile("wfe");
    }
}

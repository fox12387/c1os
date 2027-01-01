/*
 * main.c - C1 OS C entry point (Milestone M1).
 * Called from boot.S after core parking and stack setup.
 *
 * M1 adds the minimal printf self-test: each conversion specifier
 * (%s %d %x %c) prints one line, which CI asserts on every push.
 */

#include "uart.h"
#include "printf.h"

void main(void)
{
    uart_init();

    uart_puts("C1 OS boot ok\r\n");

    printf("M1 printf self-test\n");
    printf("str: %s\n", "hello from C1");
    printf("dec: %d %d\n", 42, -7);
    printf("hex: 0x%x 0x%x\n", 0xdeadbeef, 0x80000);
    printf("chr: %c%c\n", 'C', '1');

    /* Nothing more to do yet; sleep forever */
    for (;;) {
        __asm__ volatile("wfe");
    }
}

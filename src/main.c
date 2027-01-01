/*
 * main.c - C1 OS C entry point (Milestone M2).
 * Called from boot.S (el1_entry) after EL1 drop and stack setup.
 *
 * M2 installs the exception vector table and deliberately triggers a
 * synchronous exception (undefined instruction) to prove the whole
 * path works: vector -> stub -> handler -> ESR/ELR/FAR report -> halt.
 */

#include "uart.h"
#include "printf.h"
#include "exceptions.h"

/* UDF #0: a permanently undefined instruction - guaranteed to raise
 * a synchronous exception routed to EL1 on both QEMU and real silicon */
static void trigger_test_exception(void)
{
    __asm__ volatile(".word 0x00000000");
}

void main(void)
{
    uart_init();
    exceptions_init();

    uart_puts("C1 OS boot ok\r\n");

    printf("M1 printf self-test\n");
    printf("str: %s\n", "hello from C1");
    printf("dec: %d %d\n", 42, -7);
    printf("hex: 0x%x 0x%x\n", 0xdeadbeef, 0x80000);
    printf("chr: %c%c\n", 'C', '1');

    printf("M2: exception vector table installed\n");
    printf("M2: triggering test exception (undefined instruction)\n");
    trigger_test_exception();

    /* Execution must never reach here; if it does, the vector table is broken */
    printf("M2: ERROR - exception did not fire\n");
    for (;;) {
        __asm__ volatile("wfe");
    }
}

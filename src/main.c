/*
 * main.c - C1 OS C entry point (Milestone M3).
 * Called from boot.S (el1_entry) after EL1 drop and stack setup.
 *
 * M3 adds the BCM2837 System Timer + interrupts: after the M1/M2
 * self-tests the kernel unmasks IRQ line 1 (timer match), enables
 * interrupts on the CPU, and prints a heartbeat once per second.
 */

#include "uart.h"
#include "printf.h"
#include "exceptions.h"
#include "timer.h"

/* UDF #0: a permanently undefined instruction - guaranteed to raise
 * a synchronous exception routed to EL1 on both QEMU and real silicon.
 * Since M3 the handler reports it and RESUMES past it (ELR += 4). */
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

    printf("M3: arming system timer (1 Hz heartbeat on IRQ line 1)\n");
    timer_init();
    irq_enable();                /* unmask PSTATE.I - heartbeats start */

    /* Sleep until the next timer IRQ; the handler prints heartbeats.
     * WFI wakes on an unmasked interrupt - the standard idle idiom. */
    for (;;) {
        __asm__ volatile("wfi");
    }
}

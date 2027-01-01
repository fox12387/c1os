/*
 * main.c - C1 OS C entry point (Milestone M4).
 * Called from boot.S (el1_entry) after EL1 drop and stack setup.
 *
 * M4 lights up the screen: the framebuffer is requested from the
 * VideoCore through the mailbox property channel, a white test
 * pattern (color blocks + centered "C1") is drawn, and then the M3
 * one-second heartbeat continues on the serial console.
 */

#include "uart.h"
#include "printf.h"
#include "exceptions.h"
#include "timer.h"
#include "fb.h"
#include "boot_anim.h"
#include "mmu.h"
#include "shell.h"

/* UDF #0: a permanently undefined instruction - guaranteed to raise
 * a synchronous exception routed to EL1 on both QEMU and real silicon.
 * The handler reports it and RESUMES past it (ELR += 4). */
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

    printf("M4: requesting framebuffer from VideoCore (mailbox)\n");
    if (fb_init() != 0) {
        printf("M4: ERROR - framebuffer request failed\n");
    } else {
        printf("M4: framebuffer ready %dx%dx32 (ptr 0x", fb_width(), fb_height());
        printf_x64(fb_base());
        printf(", pitch %d)\n", fb_pitch());

        boot_anim_play();
        printf("M4: boot animation played\n");

        fb_draw_test_pattern();
        printf("M4: test pattern drawn (color blocks + C1)\n");
    }

    printf("M5: bringing up MMU (identity map) and caches\n");
    mmu_init();

    printf("M3: arming system timer (1 Hz heartbeat on IRQ line 1)\n");
    timer_init();
    irq_enable();                /* unmask PSTATE.I - heartbeats start */

    /* M6: interactive shell over UART0 - the serial console is the
     * keyboard. Let the FIRST heartbeat fire (it proves the IRQ path
     * works end-to-end), then silence the heartbeat so it cannot
     * overwrite the prompt while you are typing. */
    while (timer_uptime_seconds() == 0) {
        /* wait for the first timer IRQ to print heartbeat 1 */
    }
    timer_set_quiet(1);
    shell_run();
}

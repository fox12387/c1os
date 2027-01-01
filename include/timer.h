/*
 * timer.h - BCM2837 System Timer + interrupt enable (Milestone M3).
 *
 * The BCM2837 ARM Peripherals manual defines the System Timer at
 * 0x7E003000 (ARM-visible 0x3F00B000): a free-running 64-bit counter
 * clocked at 1 MHz, with four compare channels (C0-C3). Channel 1 is
 * routed to peripheral IRQ line 1 on the BCM2837 interrupt controller
 * (0x3F00B200). We use channel 1 (channel 0/2 are used by the
 * firmware, channel 3 by Linux convention - reserved anyway).
 */

#ifndef C1OS_TIMER_H
#define C1OS_TIMER_H

#include <stdint.h>

/* Arm compare channel 1 (now + 1 s), unmask IRQ line 1, but leave
 * PSTATE.DAIF untouched (interrupts stay masked until irq_enable()). */
void timer_init(void);

/* Unmask interrupts on the current core (clear DAIF.I). */
void irq_enable(void);

/* Called from the exception handler on any IRQ: acknowledges and
 * rearms the timer match if the pending IRQ is ours, prints one
 * heartbeat line per tick. Safe to call on spurious IRQs. */
void timer_irq_handler(void);

/* Set to 1 to silence the per-second heartbeat print (shell mode). */
void timer_set_quiet(int quiet);

/* Number of elapsed 1-second ticks since timer_init(). */
uint32_t timer_uptime_seconds(void);

#endif /* C1OS_TIMER_H */

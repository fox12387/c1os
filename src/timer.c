/*
 * timer.c - BCM2837 System Timer driver + 1 Hz heartbeat (Milestone M3).
 *
 * Hardware facts verified against the BCM2837 ARM Peripherals manual:
 *   - System Timer base:        0x3F00B000 (legacy 0x7E003000)
 *       CS   (+0x00): write (M << n) with M=1 clears the match flag
 *       CLO  (+0x04): low 32 bits of the free-running 1 MHz counter
 *       CHI  (+0x08): high 32 bits
 *       C1   (+0x0C): compare register for channel 1
 *   - Interrupt controller base: 0x3F00B200 (legacy 0x7E00B200)
 *       IRQ_pending_1  (+0x04): pending status for IRQ lines 0-31
 *       Enable_IRQs_1  (+0x10): unmask IRQ lines 0-31
 *   - System Timer channel 1 match = IRQ line 1 (bit 1 of the above).
 *
 * The counter frequency is 1 MHz on BCM2837 (documented in the
 * manual's System Timer chapter), so 1 second = 1,000,000 ticks.
 */

#include "timer.h"
#include "printf.h"

#include <stdint.h>

/* Memory-mapped IO base for BCM2837 on Raspberry Pi 3B+ */
#define MMIO_BASE           0x3F000000UL

/* System Timer registers (BCM2837 ARM Peripherals manual):
 * legacy address 0x7E003000 -> ARM-visible 0x3F003000
 *   CS   0x00 | CLO 0x04 | CHI 0x08 | C0 0x0C | C1 0x10 | C2 0x14 | C3 0x18 */
#define SYS_TIMER_BASE      (MMIO_BASE + 0x3000UL)
#define ST_CS               (SYS_TIMER_BASE + 0x00) /* control/status  */
#define ST_CLO              (SYS_TIMER_BASE + 0x04) /* counter low     */
#define ST_CHI              (SYS_TIMER_BASE + 0x08) /* counter high    */
#define ST_C1               (SYS_TIMER_BASE + 0x10) /* compare ch. 1   */

/* BCM2837 interrupt controller registers (manual, chapter "ARM side") */
#define IRQ_CTRL_BASE       (MMIO_BASE + 0xB200UL)
#define IRQ_PENDING_1       (IRQ_CTRL_BASE + 0x04)  /* lines 0-31   */
#define IRQ_ENABLE_IRQS_1   (IRQ_CTRL_BASE + 0x10)  /* unmask 0-31  */

#define IRQ_LINE_TIMER_1    (1U << 1)   /* System Timer match 1 = IRQ 1 */

#define TICKS_PER_SECOND    1000000UL   /* System Timer runs at 1 MHz  */

static inline void mmio_write32(uintptr_t addr, uint32_t val)
{
    *(volatile uint32_t *)addr = val;
}

static inline uint32_t mmio_read32(uintptr_t addr)
{
    return *(volatile uint32_t *)addr;
}

static volatile uint32_t uptime_ticks;
static volatile int heartbeat_quiet;

/* Read the 64-bit counter safely: CLO can wrap between the two 32-bit
 * reads, so sample low-high-low and retry until stable. */
static uint32_t read_clo(void)
{
    uint32_t lo1, hi, lo2;

    do {
        lo1 = mmio_read32(ST_CLO);
        hi  = mmio_read32(ST_CHI);
        lo2 = mmio_read32(ST_CLO);
    } while (hi != 0 && lo2 < lo1);

    return lo2;
}

void timer_set_quiet(int quiet)
{
    heartbeat_quiet = quiet;
}

void timer_init(void)
{
    /* Unmask IRQ line 1 on the BCM2837 interrupt controller */
    mmio_write32(IRQ_ENABLE_IRQS_1, IRQ_LINE_TIMER_1);

    /* Arm the first match one second from now */
    mmio_write32(ST_C1, read_clo() + TICKS_PER_SECOND);
}

void irq_enable(void)
{
    /* Clear PSTATE.I (bit 1 of DAIF): unmask IRQs on the current core */
    __asm__ volatile("msr daifclr, #2" ::: "memory");
}

uint32_t timer_uptime_seconds(void)
{
    return uptime_ticks;
}

void timer_irq_handler(void)
{
    /* Only react if the pending IRQ is really our timer line */
    if (!(mmio_read32(IRQ_PENDING_1) & IRQ_LINE_TIMER_1)) {
        return;                          /* spurious or someone else's */
    }

    /* Acknowledge: write 1 to the M1 bit of CS (self-clearing semantics
     * are not automatic on BCM2837 - the manual requires an explicit
     * write of the match bit to clear it) */
    mmio_write32(ST_CS, IRQ_LINE_TIMER_1);

    /* Rearm the next match before doing any slow work (printing) */
    mmio_write32(ST_C1, read_clo() + TICKS_PER_SECOND);

    uptime_ticks++;
    if (!heartbeat_quiet) {
        printf("M3: heartbeat %d (system timer IRQ, uptime 0x%x s)\n",
               (int)uptime_ticks, uptime_ticks);
    }
}

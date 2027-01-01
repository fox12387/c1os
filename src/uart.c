/*
 * uart.c - Minimal PL011 UART0 driver for C1 OS (Milestone M0).
 *
 * Hardware facts verified against the BCM2837 ARM Peripherals manual:
 *   - Peripheral base on Pi 3B+:          0x3F000000
 *   - UART0 (PL011) base:                 0x3F201000
 *   - UART0 clock: 48 MHz (init_uart_clock default, config.txt pins it)
 *     48000000 / (16 * 115200) = 26.041666 -> IBRD = 26, FBRD = 3
 *   - GPIO base:                          0x3F200000
 *     GPFSEL1: 0x3F200004 (GPIO14/15 -> ALT0 = 0b100, bits 14:12 / 17:15)
 *     BCM2837 has NO PUP_PDN_CNTRL (that is BCM2711); the legacy
 *     GPPUD (0x3F200094) / GPPUDCLK0 (0x3F200098) mechanism must be used.
 */

#include "uart.h"

/* Memory-mapped IO base for BCM2837 on Raspberry Pi 3B+ */
#define MMIO_BASE           0x3F000000UL

/* UART0 (PL011) register offsets, from BCM2837 ARM Peripherals manual */
#define UART0_BASE          (MMIO_BASE + 0x201000UL)
#define UART0_DR            (UART0_BASE + 0x00) /* Data register          */
#define UART0_FR            (UART0_BASE + 0x18) /* Flag register          */
#define UART0_IBRD          (UART0_BASE + 0x24) /* Integer baud divisor   */
#define UART0_FBRD          (UART0_BASE + 0x28) /* Fractional baud div.   */
#define UART0_LCRH          (UART0_BASE + 0x2C) /* Line control           */
#define UART0_CR            (UART0_BASE + 0x30) /* Control register       */
#define UART0_IMSC          (UART0_BASE + 0x38) /* Interrupt mask         */
#define UART0_ICR           (UART0_BASE + 0x44) /* Interrupt clear        */

/* FR bits */
#define FR_TXFF             (1U << 5)           /* TX FIFO full           */
#define FR_RXFE             (1U << 4)           /* RX FIFO empty          */

/* LCR_H bits: 8-bit word length (WLEN=0b11), FIFO enable */
#define LCRH_WLEN_8         (3U << 5)
#define LCRH_FEN            (1U << 4)

/* CR bits */
#define CR_UARTEN           (1U << 0)
#define CR_TXE              (1U << 8)
#define CR_RXE              (1U << 9)

/* GPIO register offsets, from BCM2837 ARM Peripherals manual */
#define GPIO_BASE           (MMIO_BASE + 0x200000UL)
#define GPIO_GPFSEL1        (GPIO_BASE + 0x04)
#define GPIO_GPPUD          (GPIO_BASE + 0x94)
#define GPIO_GPPUDCLK0      (GPIO_BASE + 0x98)

/* Baud rate divisor for 115200 @ 48 MHz UART clock */
#define UART_IBRD_115200    26
#define UART_FBRD_115200    3

static inline void mmio_write32(uintptr_t addr, uint32_t val)
{
    *(volatile uint32_t *)addr = val;
}

static inline uint32_t mmio_read32(uintptr_t addr)
{
    return *(volatile uint32_t *)addr;
}

/* Datasheet timing sequences require ~150 peripheral clock cycles */
static void short_delay(int cycles)
{
    while (cycles-- > 0) {
        __asm__ volatile("nop");
    }
}

void uart_init(void)
{
    uint32_t sel;

    /* 1. Route GPIO14 (TXD) and GPIO15 (RXD) to ALT0 = PL011 UART */
    sel  = mmio_read32(GPIO_GPFSEL1);
    sel &= ~(7U << 12);              /* clear GPIO14 function    */
    sel &= ~(7U << 15);              /* clear GPIO15 function    */
    sel |=  (4U << 12);              /* GPIO14 = ALT0 (TXD0)     */
    sel |=  (4U << 15);              /* GPIO15 = ALT0 (RXD0)     */
    mmio_write32(GPIO_GPFSEL1, sel);

    /* 2. Disable pull-up/down on both pins (GPPUD clocked sequence) */
    mmio_write32(GPIO_GPPUD, 0);
    short_delay(150);
    mmio_write32(GPIO_GPPUDCLK0, (1U << 14) | (1U << 15));
    short_delay(150);
    mmio_write32(GPIO_GPPUDCLK0, 0);

    /* 3. Configure and enable PL011: 115200 8N1, FIFO on */
    mmio_write32(UART0_CR, 0);                       /* disable UART    */
    mmio_write32(UART0_ICR, 0x7FF);                  /* clear all IRQs  */
    mmio_write32(UART0_IBRD, UART_IBRD_115200);
    mmio_write32(UART0_FBRD, UART_FBRD_115200);
    mmio_write32(UART0_LCRH, LCRH_WLEN_8 | LCRH_FEN);
    mmio_write32(UART0_IMSC, 0);                     /* mask interrupts */
    mmio_write32(UART0_CR, CR_UARTEN | CR_TXE | CR_RXE);
}

void uart_putc(char c)
{
    /* Wait until TX FIFO has room (FR.TXFF == 0) */
    while (mmio_read32(UART0_FR) & FR_TXFF) {
    }
    mmio_write32(UART0_DR, (uint32_t)(uint8_t)c);
}

void uart_puts(const char *s)
{
    while (*s) {
        uart_putc(*s++);
    }
}

/* Nonzero while the RX FIFO holds at least one unread byte (FR.RXFE == 0) */
int uart_has_rx(void)
{
    return (mmio_read32(UART0_FR) & FR_RXFE) == 0;
}

/* Blocking read: wait until the RX FIFO is non-empty, then take one byte */
char uart_getc(void)
{
    while (!uart_has_rx()) {
    }
    return (char)(mmio_read32(UART0_DR) & 0xFF);
}

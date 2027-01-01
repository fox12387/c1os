/*
 * mmu.c - M5: identity-mapped MMU bring-up with caches enabled.
 *
 * Layout (VMSAv8-64, stage 1, EL1&0, 4 KiB granule, T0SZ = 16
 * -> 48-bit VA window, walk starts at level 0):
 *
 *   L0[0] -> L1[0] -> L2 table (512 x 2 MiB blocks)
 *
 *   0x00000000 - 0x3BFFFFFF   Normal, write-back cacheable  (kernel/stack)
 *   0x3C000000 - 0x3EFFFFFF   Normal, non-cacheable         (framebuffer)
 *   0x3F000000 - 0x3FFFFFFF   Device-nGnRE                  (peripherals)
 *
 * The kernel runs at physical addresses (0x80000) and everything it
 * touches lives in the first gigabyte, so virtual == physical
 * everywhere: an identity map.
 *
 * Caches are still OFF when the tables are written, so the stores go
 * straight to RAM and the page-table walker observes clean data - no
 * cache maintenance is needed before switching on.
 */

#include "mmu.h"
#include "printf.h"
#include <stdint.h>

/* Three tables: 512 entries x 8 bytes = 4 KiB each, naturally aligned
 * so TTBR0 satisfies the hardware alignment requirement. */
static uint64_t l0_table[512] __attribute__((aligned(4096)));
static uint64_t l1_table[512] __attribute__((aligned(4096)));
static uint64_t l2_table[512] __attribute__((aligned(4096)));

/* Stage-1 descriptor fields (ARMv8-A, DDI 0487).
 * AP[2:1] = 00 (bits[7:6] = 0): privileged RW, EL0 no access.  Do NOT
 * set bit 6 ("RW at EL0 too"): a page writable by EL0 is treated as
 * execute-never for privileged instruction fetch (ARMv8 XN rule),
 * which makes every instruction fetch fault once the MMU is on. */
#define DESC_TABLE      (3ULL << 0)   /* valid + next-level table      */
#define DESC_BLOCK      (1ULL << 0)   /* valid + 2 MiB block (L2)      */
#define DESC_AF         (1ULL << 10)  /* access flag - no access fault */
#define DESC_SH_INNER   (3ULL << 8)   /* shareability: inner shareable */
#define DESC_AP_PRIV    (0ULL)        /* AP[2:1]=00: EL1 RW only       */
#define ATTRIDX(n)      (((uint64_t)(n)) << 2)  /* AttrIndx -> MAIR    */

/* L2 block indices (2 MiB each) for the special regions */
#define IDX_FB_START  (0x3C000000ULL >> 21)   /* framebuffer  */
#define IDX_DEV_START (0x3F000000ULL >> 21)   /* peripherals  */

/* MAIR_EL1 attribute encodings */
#define MAIR_NORMAL_WB 0xFFULL  /* write-back, write-allocate, RWA */
#define MAIR_NORMAL_NC 0x44ULL  /* non-cacheable                   */
#define MAIR_DEVICE    0x04ULL  /* Device-nGnRE                    */

void mmu_init(void)
{
    uint64_t sctlr;

    /* Wipe all three tables.  Caches are off, so these stores land in
     * RAM immediately and the walker reads exactly what we wrote. */
    for (int i = 0; i < 512; i++) {
        l0_table[i] = 0;
        l1_table[i] = 0;
        l2_table[i] = 0;
    }

    /* L0[0] covers 0x00000000_00000000 .. 0x0000007F_FFFFFFFF:
     * everything the kernel, the framebuffer and the peripherals
     * ever touch on the Pi 3B+.  Entries 1..511 stay invalid. */
    l0_table[0] = (uint64_t)(uintptr_t)l1_table | DESC_TABLE;

    /* L1[0] covers 0x00000000_00000000 .. 0x00000000_3FFFFFFF:
     * the first gigabyte, split into 2 MiB blocks below. */
    l1_table[0] = (uint64_t)(uintptr_t)l2_table | DESC_TABLE;

    for (uint64_t i = 0; i < 512; i++) {
        uint64_t base = i << 21;   /* 2 MiB block base address */
        uint64_t attr;

        if (i < IDX_FB_START) {
            attr = ATTRIDX(0);     /* Normal write-back: kernel/stack */
        } else if (i < IDX_DEV_START) {
            attr = ATTRIDX(1);     /* Normal non-cacheable: VideoCore fb */
        } else {
            attr = ATTRIDX(2);     /* Device-nGnRE: UART/timer/mailbox */
        }

        l2_table[i] = base | DESC_BLOCK | attr
                    | DESC_AF | DESC_AP_PRIV | DESC_SH_INNER;
    }

    /* MAIR_EL1: attr0 Normal WB, attr1 Normal NC, attr2 Device */
    uint64_t mair = (MAIR_NORMAL_WB << 0)
                  | (MAIR_NORMAL_NC << 8)
                  | (MAIR_DEVICE   << 16);

    /* TCR_EL1: T0SZ = 16 -> 48-bit VA, walk starts at level 0,
     * 4 KiB granule, write-back cacheable walk, inner shareable. */
    uint64_t tcr = 16            /* T0SZ[5:0]   */
                 | (1ULL << 8)   /* IRGN0 = WB  */
                 | (1ULL << 10)  /* ORGN0 = WB  */
                 | (3ULL << 12)  /* SH0   = inner shareable */
                 | (0ULL << 14); /* TG0   = 4 KiB granule   */

    /* CRITICAL: every msr below carries a "memory" clobber.  Without it
     * GCC (-O2) is free to sink the plain table stores past the asm, so
     * the MMU could switch on while the tables in RAM are still zero.
     * The clobber makes the stores complete before any register write. */
    __asm__ volatile("msr mair_el1, %0"  :: "r"(mair) : "memory");
    __asm__ volatile("msr tcr_el1, %0"   :: "r"(tcr) : "memory");
    __asm__ volatile("msr ttbr0_el1, %0" :: "r"((uint64_t)(uintptr_t)l0_table) : "memory");
    __asm__ volatile("dsb sy; isb" ::: "memory");

    /* Switch on MMU + D-cache + I-cache in one go.  Every address the
     * kernel can reach is identity-mapped, so the very next fetch
     * translates correctly and execution continues seamlessly. */
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    sctlr |= (1ULL << 0)    /* M - MMU enable     */
           | (1ULL << 2)    /* C - data cache     */
           | (1ULL << 12);  /* I - instruction cache */
    __asm__ volatile("msr sctlr_el1, %0" :: "r"(sctlr) : "memory");
    __asm__ volatile("isb" ::: "memory");

    printf("M5: MMU on (identity map), D-cache + I-cache enabled\n");

    /* Read back and confirm the three bits really stuck. */
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    printf("M5: sctlr M=%d C=%d I=%d\n",
           (int)(sctlr & 1), (int)((sctlr >> 2) & 1),
           (int)((sctlr >> 12) & 1));

    /* Translation self-test: walk a kernel address (expect Normal) and
     * the UART register (expect Device).  PAR_EL1 bit 0 == 0 means the
     * walk completed without a fault. */
    uint64_t par;
    __asm__ volatile("at s1e1r, %0" :: "r"(0x80000UL));
    __asm__ volatile("isb; mrs %0, par_el1" : "=r"(par) : : "memory");
    printf("M5: AT kernel 0x80000 -> PAR 0x");
    printf_x64(par);
    printf(" (%s)\n", (par & 1) ? "FAULT" : "ok");

    __asm__ volatile("at s1e1r, %0" :: "r"(0x3F201000UL));
    __asm__ volatile("isb; mrs %0, par_el1" : "=r"(par) : : "memory");
    printf("M5: AT uart 0x3F201000 -> PAR 0x");
    printf_x64(par);
    printf(" (%s)\n", (par & 1) ? "FAULT" : "ok");

    /* Post-MMU memory sanity check - data now flows through the
     * freshly enabled D-cache, so this also exercises cacheable RAM. */
    static uint32_t cache_test_buf[64];
    uint32_t sum = 0;
    for (int i = 0; i < 64; i++) {
        cache_test_buf[i] = (uint32_t)(i * 3);
    }
    for (int i = 0; i < 64; i++) {
        sum += cache_test_buf[i];
    }
    printf("M5: cache memory test %s (sum %d)\n",
           (sum == 3 * 2016) ? "ok" : "FAILED", (int)sum);
}

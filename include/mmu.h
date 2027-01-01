/*
 * mmu.h - M5: identity-mapped MMU bring-up with caches enabled.
 *
 * mmu_init() builds a two-level page table (4 KiB granule, 2 MiB
 * blocks), programs MAIR/TCR/TTBR0_EL1, switches the MMU on together
 * with the D-cache and I-cache, and runs translation self-tests that
 * report results over the serial console.
 */

#ifndef MMU_H
#define MMU_H

void mmu_init(void);

#endif /* MMU_H */

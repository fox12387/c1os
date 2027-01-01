#ifndef C1OS_BOOT_ANIM_H
#define C1OS_BOOT_ANIM_H

/* Boot animation (M4.5): ripple rings, "C1" pop-in, gradient bar fill.
 * Runs after fb_init() and before the test pattern; ends on a clean
 * logo frame. Uses the BCM2837 system timer free-running counter for
 * microsecond pacing (no interrupts needed). */

void boot_anim_play(void);

#endif /* C1OS_BOOT_ANIM_H */

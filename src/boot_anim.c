/*
 * boot_anim.c - C1 OS boot animation (Milestone M4.5).
 *
 * Minimal intro, paced by the BCM2837 system timer's free-running
 * 1 MHz counter (CLO at 0x3F003004, no interrupt needed):
 *
 *   0.0 - 1.2 s  "C1" logo revealed top-to-bottom, scanline by scanline
 *   1.2 - 2.2 s  black progress bar under the logo fills left-to-right
 *   2.2 - 2.6 s  hold the finished frame
 *
 * When the animation returns, main() draws the M4 test pattern as the
 * "main page".  Pixel cost is deliberately tiny (CI TCG runs the guest
 * virtual clock far slower than wall time when the guest is compute-
 * bound): the reveal draws 8-row bands, the bar steps 8 px at a time.
 */

#include "boot_anim.h"
#include "fb.h"

#include <stdint.h>

/* System Timer free-running counter (BCM2837 manual, CLO = base+0x04). */
#define ST_BASE     0x3F003000UL
#define ST_CLO      (ST_BASE + 0x04)

static uint32_t now_us(void)
{
    return *(volatile uint32_t *)ST_CLO;
}

static void wait_us(uint32_t us)
{
    uint32_t start = now_us();
    while ((uint32_t)(now_us() - start) < us) {
        /* spin; wrap-safe comparison */
    }
}

/* --- palette ---------------------------------------------------------- */

#define NAVY        FB_RGB(31, 42, 68)
#define BLACK       FB_RGB(0, 0, 0)
#define WHITE       FB_RGB(255, 255, 255)

/* --- layout ------------------------------------------------------------ */

#define CX  (800 / 2)
#define CY  (480 / 2)

#define GLYPH_W     64          /* 8 px glyph at scale 8  */
#define GLYPH_H     128         /* 16 px glyph at scale 8 */
#define GAP         16
#define LOGO_TOTAL  (GLYPH_W * 2 + GAP)

static int logo_x0, logo_y0;
static int bar_x0, bar_y;
static int BAR_W, BAR_H;

/* --- stages ------------------------------------------------------------ */

/* Reveal the logo top-to-bottom in 8-row bands (16 bands, ~1.1 s). */
static void stage_logo_reveal(void)
{
    int row;

    for (row = 0; row < 16; row++) {
        fb_draw_char_rows(logo_x0, logo_y0, 'C', 8, NAVY, row, row + 1);
        fb_draw_char_rows(logo_x0 + GLYPH_W + GAP, logo_y0, '1', 8, NAVY,
                          row, row + 1);
        wait_us(70000);                 /* 16 * 70 ms = ~1.1 s */
    }
    wait_us(100000);
}

/* Black progress bar with a black outline, inner fill sweeps left to
 * right in 8 px steps (~1.0 s). */
static void stage_progress_bar(void)
{
    int filled = 0;

    fb_fill_rect(bar_x0, bar_y, BAR_W, BAR_H, BLACK);           /* outline */
    fb_fill_rect(bar_x0 + 2, bar_y + 2, BAR_W - 4, BAR_H - 4, WHITE);

    while (filled < BAR_W - 4) {
        int step = 8;
        if (filled + step > BAR_W - 4) {
            step = BAR_W - 4 - filled;
        }
        fb_fill_rect(bar_x0 + 2 + filled, bar_y + 2, step, BAR_H - 4, BLACK);
        filled += step;
        wait_us(16000);                 /* ~49 steps * 16 ms = ~0.8 s */
    }
    wait_us(300000);
}

void boot_anim_play(void)
{
    logo_x0 = CX - LOGO_TOTAL / 2;
    logo_y0 = CY - GLYPH_H / 2 - 20;

    BAR_W = 396;
    BAR_H = 14;
    bar_x0 = CX - BAR_W / 2;
    bar_y  = logo_y0 + GLYPH_H + 44;

    fb_fill_screen(WHITE);
    stage_logo_reveal();
    stage_progress_bar();

    /* Hold the finished frame briefly; main() then draws the main page. */
    wait_us(400000);
}

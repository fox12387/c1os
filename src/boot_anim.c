/*
 * boot_anim.c - C1 OS boot animation (Milestone M4.5).
 *
 * A ~3 second intro on top of the framebuffer, paced by the BCM2837
 * system timer's free-running 1 MHz counter (CLO at 0x3F003004, no
 * interrupt needed):
 *
 *   0.0 - 0.8 s  soft blue ripple rings expanding from center
 *   0.8 - 1.8 s  dark navy "C1" logo popping in with an ease-out
 *   1.8 - 3.0 s  six-color gradient bar sweeping left to right
 *   final frame  clean logo card, ready for the M4 test pattern
 *
 * Perf note: CI emulators run TCG far slower than a desktop, and the
 * guest virtual clock lags wall time when the guest cannot keep up.
 * So this animation deliberately avoids full-screen redraws and huge
 * per-pixel scans - clearing is limited to the logo box, rings are
 * few, and the bar sweeps in multi-pixel steps.
 */

#include "boot_anim.h"
#include "fb.h"

#include <stdint.h>

/* System Timer free-running counter (BCM2837 manual, CLO = base+0x04).
 * 1 MHz tick, wraps every ~71 minutes - plenty for a boot animation. */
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

/* --- drawing helpers ------------------------------------------------- */

static void put_pixel(int x, int y, uint32_t color)
{
    if (x < 0 || y < 0 || x >= (int)fb_width() || y >= (int)fb_height()) {
        return;
    }
    *(uint32_t *)(fb_base() + (uint32_t)y * fb_pitch()
                  + (uint32_t)x * 4) = color;
}

/* Ring arc: pixels within [r-t, r], blended toward white. Only the
 * bounding square of the ring is scanned. */
static void draw_ring(int cx, int cy, int r, int t, uint32_t rgb)
{
    int x, y;
    int outer2 = r * r;
    int inner2 = (r - t) * (r - t);
    int a = 255 - (r * 180 / 320);
    uint32_t cr = ((rgb >> 16) & 0xFF), cg = ((rgb >> 8) & 0xFF),
             cb = (rgb & 0xFF);

    if (a < 0) {
        a = 0;
    }
    cr = (cr * a + 255 * (255 - a)) / 255;
    cg = (cg * a + 255 * (255 - a)) / 255;
    cb = (cb * a + 255 * (255 - a)) / 255;
    rgb = FB_RGB(cr, cg, cb);

    for (y = cy - r; y <= cy + r; y++) {
        for (x = cx - r; x <= cx + r; x++) {
            int dx = x - cx, dy = y - cy;
            int d2 = dx * dx + dy * dy;
            if (d2 <= outer2 && d2 >= inner2) {
                put_pixel(x, y, rgb);
            }
        }
    }
}

/* --- palette ---------------------------------------------------------- */

#define NAVY        FB_RGB(31, 42, 68)
#define SOFT_BLUE   FB_RGB(66, 133, 244)
#define WHITE       FB_RGB(255, 255, 255)

static const uint32_t bar_colors[6] = {
    FB_RGB(229, 57, 53),
    FB_RGB(255, 152, 0),
    FB_RGB(253, 216, 53),
    FB_RGB(67, 160, 71),
    FB_RGB(30, 136, 229),
    FB_RGB(142, 36, 170),
};

/* --- animation stages -------------------------------------------------- */

#define CX  (800 / 2)
#define CY  (480 / 2)

/* Bounding box of the final-scale logo, with margin. */
#define LOGO_X0  (CX - 120)
#define LOGO_Y0  (CY - 100)
#define LOGO_W   240
#define LOGO_H   200

static void stage_ripple(void)
{
    /* Five rings, one every 160 ms: 0.8 s total. Thin rings on a
     * small bounding box keep the pixel cost low. */
    static const int radii[5] = { 24, 64, 104, 144, 184 };
    int step;
    for (step = 0; step < 5; step++) {
        draw_ring(CX, CY, radii[step], 5, SOFT_BLUE);
        wait_us(160000);
    }
    wait_us(100000);
}

static void stage_logo_pop(void)
{
    /* Ease-out pop: scale grows 1 -> 8 with decaying steps.
     * Each frame clears ONLY the logo box (not the whole screen). */
    static const int scales[] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    int i;
    int glyph_w = 64, gap = 16;

    for (i = 0; i < 8; i++) {
        int s = scales[i];
        int total = glyph_w * 2 + gap;
        int x0 = CX - total / 2;
        int y0 = CY - (16 * s) / 2;

        fb_fill_rect(LOGO_X0, LOGO_Y0, LOGO_W, LOGO_H, WHITE);
        fb_draw_char(x0, y0, 'C', s, NAVY);
        fb_draw_char(x0 + glyph_w + gap, y0, '1', s, NAVY);

        /* ease-out: fast first, slower at the end */
        wait_us(50000 + i * 40000);
    }
    wait_us(120000);
}

static void stage_bar_fill(void)
{
    /* Gradient bar under the logo sweeps left to right in 6 px steps
     * (66 steps instead of 396 single-pixel draws) over ~1.3 s. */
    int i, col;
    int bar_y = CY + 96;
    int bar_h = 10;

    for (i = 0; i < 6; i++) {
        int x0 = 200 + i * 66;           /* 6 blocks x 66 px = 396 px wide */
        for (col = 0; col < 66; col += 6) {
            fb_fill_rect(x0 + col, bar_y, 6, bar_h, bar_colors[i]);
            wait_us(10000);              /* 11*6*10ms = ~660 ms per pass */
        }
    }
    wait_us(300000);
}

void boot_anim_play(void)
{
    fb_fill_screen(WHITE);
    stage_ripple();
    stage_logo_pop();
    stage_bar_fill();

    /* Hold the finished frame briefly before the test pattern lands. */
    wait_us(400000);
}

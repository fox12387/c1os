/*
 * boot_anim.c - C1 OS boot animation (Milestone M4.5).
 *
 * A ~3 second intro on top of the framebuffer, paced by the BCM2837
 * system timer's free-running 1 MHz counter (CLO at 0x3F003004, no
 * interrupt needed):
 *
 *   0.0 - 0.8 s  soft blue ripple rings expanding from center
 *   0.8 - 1.8 s  dark navy "C1" logo popping in with an ease-out
 *   1.8 - 3.0 s  six-color gradient bar filling left to right
 *   final frame  clean logo card, ready for the M4 test pattern
 *
 * All colors follow the studio palette: white background, soft blues,
 * dark navy marks, thin accent bars.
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

/* Ring: pixels within [r-t, r]. Blue, alpha-blended toward white so
 * the ripple fades as it expands. */
static void draw_ring(int cx, int cy, int r, int t, uint32_t rgb)
{
    int x, y;
    int outer2 = r * r;
    int inner2 = (r - t) * (r - t);

    for (y = cy - r; y <= cy + r; y++) {
        for (x = cx - r; x <= cx + r; x++) {
            int dx = x - cx, dy = y - cy;
            int d2 = dx * dx + dy * dy;
            if (d2 <= outer2 && d2 >= inner2) {
                /* alpha = outermost fades out; simple linear blend */
                int a = 255 - (r * 180 / 320);
                if (a < 0) {
                    a = 0;
                }
                uint32_t cr = (rgb >> 16) & 0xFF, cg = (rgb >> 8) & 0xFF,
                         cb = rgb & 0xFF;
                cr = (cr * a + 255 * (255 - a)) / 255;
                cg = (cg * a + 255 * (255 - a)) / 255;
                cb = (cb * a + 255 * (255 - a)) / 255;
                put_pixel(x, y, FB_RGB(cr, cg, cb));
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

static void stage_ripple(void)
{
    /* One ring every 160 ms, six rings: 0.96 s total, then a short beat */
    int step;
    for (step = 0; step < 6; step++) {
        int r = 24 + step * 44;
        draw_ring(CX, CY, r, 6, SOFT_BLUE);
        wait_us(160000);
    }
    wait_us(100000);
}

static void stage_logo_pop(void)
{
    /* Ease-out pop: scale grows 1 -> 8 with decaying steps.
     * Each frame clears to white and redraws, ~7 frames in 1.0 s. */
    static const int scales[] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    int i;
    int glyph_w = 64, gap = 16;

    for (i = 0; i < 8; i++) {
        int s = scales[i];
        int total = glyph_w * 2 + gap;
        int x0 = CX - total / 2;
        int y0 = CY - (16 * s) / 2;

        fb_fill_screen(WHITE);
        fb_draw_char(x0, y0, 'C', s, NAVY);
        fb_draw_char(x0 + glyph_w + gap, y0, '1', s, NAVY);

        /* ease-out: fast first, slower at the end */
        wait_us(60000 + i * 40000);
    }
    wait_us(120000);
}

static void stage_bar_fill(void)
{
    /* Gradient bar under the logo fills left to right in ~1.2 s:
     * each color block sweeps in over 200 ms in thin columns. */
    int i, col;
    int bar_y = CY + 96;
    int bar_h = 10;

    for (i = 0; i < 6; i++) {
        int x0 = 200 + i * 66;           /* 6 blocks x 66 px = 396 px wide */
        for (col = 0; col < 66; col++) {
            fb_fill_rect(x0 + col, bar_y, 1, bar_h, bar_colors[i]);
            wait_us(3000);               /* 66*6*3ms = ~1.2 s */
        }
    }
    wait_us(250000);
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

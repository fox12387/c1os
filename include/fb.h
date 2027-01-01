/*
 * fb.h - VideoCore framebuffer via mailbox (Milestone M4).
 *
 * 800x480 32bpp framebuffer requested from the VideoCore GPU through
 * the mailbox property channel, plus simple drawing primitives
 * (pixels, rects, scaled 8x16 glyphs).
 */

#ifndef C1OS_FB_H
#define C1OS_FB_H

#include <stdint.h>

/* Query the GPU for a framebuffer. Returns 0 on success, -1 on
 * mailbox/property failure (pointer/pitch stay 0). */
int fb_init(void);

uint32_t fb_width(void);
uint32_t fb_height(void);
uint32_t fb_pitch(void);        /* bytes per scanline */
uintptr_t fb_base(void);        /* linear framebuffer address */

/* 32-bit color helpers. Memory layout follows the RGB pixel order
 * requested from the GPU: byte0=R, byte1=G, byte2=B, byte3=0xFF,
 * i.e. as a little-endian u32: 0xAABBGGRR. */
#define FB_RGB(r, g, b)  (0xFF000000u | ((uint32_t)(b) << 16) | \
                          ((uint32_t)(g) << 8) | (uint32_t)(r))

void fb_fill_screen(uint32_t color);
void fb_fill_rect(int x, int y, int w, int h, uint32_t color);

/* Draw one ASCII character (from the built-in 8x16 glyph set),
 * magnified by 'scale' in both axes. */
void fb_draw_char(int x, int y, char c, int scale, uint32_t color);

/* Draw only glyph scanlines [row0, row1) of the 8x16 glyph - lets the
 * boot animation reveal the logo progressively. */
void fb_draw_char_rows(int x, int y, char c, int scale, uint32_t color,
                       int row0, int row1);

/* M4 acceptance pattern: white background, a row of color blocks
 * near the top, and a large centered "C1" in dark navy. */
void fb_draw_test_pattern(void);

#endif /* C1OS_FB_H */

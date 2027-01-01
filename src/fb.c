/*
 * fb.c - VideoCore framebuffer via mailbox property channel (Milestone M4).
 *
 * Hardware facts verified against the BCM2837 ARM Peripherals manual:
 *   - Mailbox base (legacy 0x7E00B880):   0x3F00B880
 *       MAIL0_READ   +0x00
 *       MAIL0_STATUS +0x18   bit30 = empty (0x40000000)
 *                            bit31 = full  (0x80000000)
 *       MAIL0_WRITE  +0x20
 *   - Property mailbox = channel 8 (low 4 bits of the written word).
 *   - The GPU sees RAM through the bus address window: bus = phys |
 *     0x40000000 (uncached alias). Message buffers must be 16-byte
 *     aligned; property tags below follow the VideoCore firmware spec.
 *
 * NOTE (QEMU): hw/timer/bcm2835_systmr taught us to double-check every
 * offset - the mailbox + property framebuffer emulation in QEMU
 * (hw/misc/bcm2835_property.c) matches the firmware spec.
 */

#include "fb.h"
#include "printf.h"

#include <stdint.h>

/* Mailbox registers (BCM2837 ARM Peripherals manual) */
#define MAILBOX_BASE        0x3F00B880UL
#define MAIL0_READ          (MAILBOX_BASE + 0x00)
#define MAIL0_STATUS        (MAILBOX_BASE + 0x18)
#define MAIL0_WRITE         (MAILBOX_BASE + 0x20)

#define MAIL_STATUS_FULL    (1UL << 31)
#define MAIL_STATUS_EMPTY   (1UL << 30)

#define MAIL_CHANNEL_PROP   8u          /* property tags (VC firmware) */

/* Property tag IDs (VideoCore firmware property interface) */
#define TAG_SET_PHYS_SIZE   0x48003
#define TAG_SET_VIRT_SIZE   0x48004
#define TAG_SET_DEPTH       0x48005
#define TAG_SET_PIXEL_ORDER 0x48006
#define TAG_ALLOCATE_BUFFER 0x40001     /* -> [pointer, pitch] */
#define TAG_END             0x00000000

#define FB_W                800
#define FB_H                480
#define FB_DEPTH            32

/* Response bit set by the GPU in the request/response status field */
#define PROP_SUCCESS        0x80000000UL

static inline void mmio_write32(uintptr_t addr, uint32_t val)
{
    *(volatile uint32_t *)addr = val;
}

static inline uint32_t mmio_read32(uintptr_t addr)
{
    return *(volatile uint32_t *)addr;
}

static uint32_t fb_w, fb_h, fb_pitch_val;
static uintptr_t fb_ptr;

/* The property message lives in .bss (16-byte aligned for the GPU) */
static volatile uint32_t mbox_msg[40] __attribute__((aligned(16)));

/* Send a property message and wait for the GPU's reply.
 * Returns 0 on success, -1 on timeout/protocol failure. */
static int mailbox_property_call(void)
{
    uint32_t bus_addr = (uint32_t)(uintptr_t)mbox_msg;
    uint32_t value = bus_addr | MAIL_CHANNEL_PROP;
    long guard;

    /* flush the buffer out of any write-combining shadows (no MMU yet,
     * but the volatile qualifier plus this barrier keep order strict) */
    __asm__ volatile("dsb sy" ::: "memory");

    mmio_write32(MAIL0_WRITE, value);

    /* Wait for the reply on the same channel. Guarded so a broken
     * mailbox can never hang the kernel forever. */
    for (guard = 0; guard < 2000000; guard++) {
        uint32_t status = mmio_read32(MAIL0_STATUS);
        if (status & MAIL_STATUS_EMPTY) {
            continue;
        }
        uint32_t resp = mmio_read32(MAIL0_READ);
        if ((resp & 0xFu) == MAIL_CHANNEL_PROP) {
            break;
        }
    }
    if (guard >= 2000000) {
        return -1;                       /* no reply */
    }

    __asm__ volatile("dsb sy" ::: "memory");

    if ((mbox_msg[1] & PROP_SUCCESS) == 0) {
        return -1;                       /* GPU rejected the request */
    }
    return 0;
}

int fb_init(void)
{
    int i;

    for (i = 0; i < 40; i++) {
        mbox_msg[i] = 0;
    }

    /* Message header: size in bytes (through the end tag), request=0 */
    mbox_msg[0] = 26 * 4;
    mbox_msg[1] = 0;

    /* Tag: set physical size */
    mbox_msg[2] = TAG_SET_PHYS_SIZE;
    mbox_msg[3] = 8;                     /* value buffer size   */
    mbox_msg[4] = 8;                     /* request/resp length */
    mbox_msg[5] = FB_W;
    mbox_msg[6] = FB_H;

    /* Tag: set virtual size (same as physical, no pan/scroll) */
    mbox_msg[7] = TAG_SET_VIRT_SIZE;
    mbox_msg[8] = 8;
    mbox_msg[9] = 8;
    mbox_msg[10] = FB_W;
    mbox_msg[11] = FB_H;

    /* Tag: set color depth */
    mbox_msg[12] = TAG_SET_DEPTH;
    mbox_msg[13] = 4;
    mbox_msg[14] = 4;
    mbox_msg[15] = FB_DEPTH;

    /* Tag: pixel order 1 = RGB (byte0=R, byte1=G, byte2=B) */
    mbox_msg[16] = TAG_SET_PIXEL_ORDER;
    mbox_msg[17] = 4;
    mbox_msg[18] = 4;
    mbox_msg[19] = 1;

    /* Tag: allocate framebuffer (request: 16-byte alignment) */
    mbox_msg[20] = TAG_ALLOCATE_BUFFER;
    mbox_msg[21] = 8;
    mbox_msg[22] = 8;
    mbox_msg[23] = 16;                   /* alignment in bytes  */

    /* Responses: mbox_msg[23] -> bus pointer, mbox_msg[24] -> pitch */
    mbox_msg[25] = TAG_END;

    if (mailbox_property_call() != 0) {
        fb_ptr = 0;
        fb_pitch_val = 0;
        return -1;
    }

    /* The returned pointer is a bus address: strip the 0x40000000
     * uncached-alias bit to get the ARM physical address. */
    fb_ptr = (uintptr_t)(mbox_msg[23] & 0x3FFFFFFFu);
    fb_w = FB_W;
    fb_h = FB_H;

    /* The second response word holds the BUFFER SIZE, not the pitch
     * (verified against QEMU's bcm2835_property.c: response is
     * [pointer, size]). For a linear 32bpp framebuffer the scanline
     * stride is always width * 4 bytes, so we compute it ourselves. */
    if (fb_ptr == 0 || mbox_msg[24] < fb_w * fb_h * 4) {
        return -1;
    }
    fb_pitch_val = fb_w * 4;
    return 0;
}

uint32_t fb_width(void)  { return fb_w; }
uint32_t fb_height(void) { return fb_h; }
uint32_t fb_pitch(void)  { return fb_pitch_val; }
uintptr_t fb_base(void)  { return fb_ptr; }

void fb_fill_screen(uint32_t color)
{
    uint32_t *p = (uint32_t *)fb_ptr;
    uint32_t n = fb_w * fb_h;
    uint32_t i;

    for (i = 0; i < n; i++) {
        p[i] = color;
    }
}

void fb_fill_rect(int x, int y, int w, int h, uint32_t color)
{
    int row, col;

    for (row = y; row < y + h; row++) {
        uint32_t *line = (uint32_t *)(fb_ptr + (uint32_t)row * fb_pitch_val);
        for (col = x; col < x + w; col++) {
            line[col] = color;
        }
    }
}

/*
 * Built-in 8x16 glyph set (M4 only needs "C1"; the set grows in M7).
 * Each byte is one scanline, MSB = leftmost pixel.
 */
static const uint8_t glyph_C[16] = {
    0x00, 0x00, 0x3C, 0x66, 0xC3, 0xC3, 0xC0, 0xC0,
    0xC0, 0xC0, 0xC3, 0xC3, 0x66, 0x3C, 0x00, 0x00,
};

static const uint8_t glyph_1[16] = {
    0x00, 0x00, 0x18, 0x38, 0x78, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x7E, 0x00, 0x00, 0x00,
};

static const uint8_t glyph_space[16] = { 0 };

static const uint8_t *glyph_lookup(char c)
{
    switch (c) {
    case 'C': return glyph_C;
    case '1': return glyph_1;
    default:  return glyph_space;
    }
}

void fb_draw_char(int x, int y, char c, int scale, uint32_t color)
{
    fb_draw_char_rows(x, y, c, scale, color, 0, 16);
}

/* Draw only glyph scanlines [row0, row1) - used by the boot animation
 * to reveal the logo progressively from the top. */
void fb_draw_char_rows(int x, int y, char c, int scale, uint32_t color,
                       int row0, int row1)
{
    const uint8_t *g = glyph_lookup(c);
    int row, col, sx, sy;

    if (row0 < 0) row0 = 0;
    if (row1 > 16) row1 = 16;

    for (row = row0; row < row1; row++) {
        uint8_t bits = g[row];
        for (col = 0; col < 8; col++) {
            if (bits & (0x80u >> col)) {
                for (sy = 0; sy < scale; sy++) {
                    uint32_t *line =
                        (uint32_t *)(fb_ptr + (uint32_t)(y + row * scale + sy)
                                     * fb_pitch_val);
                    for (sx = 0; sx < scale; sx++) {
                        line[x + col * scale + sx] = color;
                    }
                }
            }
        }
    }
}

void fb_draw_test_pattern(void)
{
    /* White background, per the studio's clean-look preference */
    fb_fill_screen(FB_RGB(255, 255, 255));

    /* Row of color blocks near the top: red orange yellow green blue purple */
    static const uint32_t blocks[6] = {
        FB_RGB(229, 57, 53),
        FB_RGB(255, 152, 0),
        FB_RGB(253, 216, 53),
        FB_RGB(67, 160, 71),
        FB_RGB(30, 136, 229),
        FB_RGB(142, 36, 170),
    };
    int i;
    for (i = 0; i < 6; i++) {
        int x = 40 + i * 120;
        fb_fill_rect(x, 40, 60, 60, blocks[i]);
    }

    /* Thin bottom accent bar */
    fb_fill_rect(0, FB_H - 8, FB_W, 8, FB_RGB(30, 136, 229));

    /* Centered "C1": two glyphs, 8px gap, scaled x8 (64x128 each) */
    {
        int glyph_w = 64, gap = 16;
        int total = glyph_w * 2 + gap;
        int x0 = (FB_W - total) / 2;
        int y0 = (FB_H - 128) / 2;
        uint32_t navy = FB_RGB(31, 42, 68);
        fb_draw_char(x0, y0, 'C', 8, navy);
        fb_draw_char(x0 + glyph_w + gap, y0, '1', 8, navy);
    }
}

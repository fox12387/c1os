/*
 * shell.c - C1 OS mini shell (Milestone M6).
 *
 * A line-based command interpreter over UART0. The loop:
 *   1. print the prompt "c1> "
 *   2. read characters, echo them, handle backspace (0x7f/0x08)
 *   3. on newline, split and dispatch
 *
 * Commands: help, clear, fill <rrggbb>, reboot.
 * - fill paints the whole screen with the given 24-bit color.
 * - reboot triggers the BCM2837 watchdog (PM base 0x3F100000,
 *   PM_PASSWORD 0x5af9, watchdog reset register at +0x1c).
 */

#include "shell.h"
#include "uart.h"
#include "printf.h"
#include "fb.h"

#include <stdint.h>

#define LINE_MAX 64

/* freestanding build: tiny local strcmp */
static int str_eq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* BCM2837 watchdog reset (PM block, BCM2837 ARM Peripherals manual). */
#define PM_BASE         0x3F100000UL
#define PM_PASSWORD     0x5AF9UL
#define PM_WDOG         (PM_BASE + 0x1C)

static void reboot_now(void)
{
    /* full timeout ticks = 16 s granularity field; use 1 tick */
    *(volatile uint32_t *)PM_WDOG = (PM_PASSWORD << 16) | 1u;
    for (;;) {
        __asm__ volatile("wfi");
    }
}

static void cmd_help(void)
{
    printf("commands:\n");
    printf("  help            - this text\n");
    printf("  clear           - clear screen to white\n");
    printf("  fill <rrggbb>   - fill screen with color (hex, e.g. fill ff0000)\n");
    printf("  reboot          - watchdog reset\n");
}

/* hex nibble; -1 on bad char */
static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void cmd_fill(const char *arg)
{
    uint32_t rgb = 0;
    int n = 0, i;

    while (arg[n] != '\0') {
        n++;
    }
    if (n != 6) {
        printf("usage: fill <rrggbb>  (6 hex digits)\n");
        return;
    }
    for (i = 0; i < 6; i++) {
        int v = hex_val(arg[i]);
        if (v < 0) {
            printf("usage: fill <rrggbb>  (6 hex digits)\n");
            return;
        }
        rgb = (rgb << 4) | (uint32_t)v;
    }
    fb_fill_screen(FB_RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));
    printf("screen filled with #%x\n", rgb);
}

/* Dispatch one tokenized command line. tokens[0] = cmd, tokens[1] = arg. */
static void dispatch(char *line)
{
    char *cmd = line;
    char *arg = "";

    /* split at first space */
    int i;
    for (i = 0; line[i] != '\0'; i++) {
        if (line[i] == ' ') {
            line[i] = '\0';
            arg = &line[i + 1];
            break;
        }
    }
    /* trim leading spaces of arg */
    while (*arg == ' ') {
        arg++;
    }

    if (cmd[0] == '\0') {
        return;                          /* empty line: new prompt */
    }
    if (str_eq(cmd, "help")) {
        cmd_help();
    } else if (str_eq(cmd, "clear")) {
        fb_fill_screen(FB_RGB(255, 255, 255));
        printf("screen cleared\n");
    } else if (str_eq(cmd, "fill")) {
        cmd_fill(arg);
    } else if (str_eq(cmd, "reboot")) {
        printf("rebooting...\n");
        reboot_now();
    } else {
        printf("unknown command: %s (try help)\n", cmd);
    }
}

void shell_run(void)
{
    char line[LINE_MAX];
    int len;

    printf("\nM6: shell ready - type help\n");
    printf("\n");

    for (;;) {
        uart_puts("c1> ");
        len = 0;

        for (;;) {
            char c = uart_getc();

            if (c == '\r' || c == '\n') {
                uart_puts("\r\n");
                break;
            }
            if (c == 0x7f || c == '\b') {          /* backspace */
                if (len > 0) {
                    len--;
                    uart_puts("\b \b");
                }
                continue;
            }
            if (c >= 0x20 && c < 0x7f && len < LINE_MAX - 1) {
                line[len++] = c;
                uart_putc(c);                       /* echo */
            }
            /* other control bytes are ignored */
        }
        line[len] = '\0';
        dispatch(line);
    }
}

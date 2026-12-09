/* gate pixel (DECISIONS V740): Pixel Editor's test build (apps/pixel
   built with PX_TEST and tests/cpaint_player.s). px_test_start plays the
   script (tests/pixel_script.h, which tests/pixel_script.py writes) from
   overlay 6; px_clock times the whole screen's drawing (show_all):
   "TIME SCREEN <cycles, hex>", from the emulator's cycle counter. */
#include <veranda.h>

extern void __fastcall__ cp_play(const void *script, unsigned char bank);

#ifndef PX_STOP
#define PX_STOP 0xFFFE
#endif
#define AT(f, x, y) ((f) > PX_STOP ? 0xFFFF : (f)), ((f) > PX_STOP ? PX_STOP : (x)), (y)
#define P(f, x, y, b) AT(f, x, ((y) & 255) | (((y) >> 8) << 14) | ((b) << 8))
#define K(f, c) AT(f, c, 0x8000)
#define M(f, m) AT(f, m, 0x0800)
#define END(f) 0xFFFF, ((f) > PX_STOP ? PX_STOP : (f)), 0

#pragma rodata-name ("OVL6RO")
static const unsigned int script[] = {
#include "pixel_script.h"
};
#pragma rodata-name ("RODATA")

void px_test_start(void)
{
    LoadOverlay(6, 0);
    cp_play(script, r1L);
}

/* the emulator's cycle counter ($9FB8: a write resets it, a read latches
   it, then $9FB9-$9FBB): px_clock(0) resets it */
void px_clock(const char *what)
{
    static const char hex[] = "0123456789ABCDEF";
    static char t[24] = "TIME ";
    unsigned char c[4], i, n = 5;
    if (!what) {
        *(volatile unsigned char *)0x9FB8 = 0;
        return;
    }
    c[0] = *(volatile unsigned char *)0x9FB8;
    c[1] = *(volatile unsigned char *)0x9FB9;
    c[2] = *(volatile unsigned char *)0x9FBA;
    c[3] = *(volatile unsigned char *)0x9FBB;
    while (*what)
        t[n++] = *what++;
    t[n++] = ' ';
    for (i = 4; i-- > 0;) {
        t[n++] = hex[c[i] >> 4];
        t[n++] = hex[c[i] & 15];
    }
    t[n] = 0;
    LogText(t);
}

/* gate maps (DECISIONS V449): Veranda Maps' test build (apps/maps built
   with MAPS_TEST). A script from MAPS.TST (the gate writes it), a command
   a line:

     k <keys>     typed (^R Return, ^E Esc, ^U ^D ^L ^G the arrows up,
                  down, left, right, ^S Shift+the next arrow, ^T Tab,
                  ^X Delete)
     a <text>     the next input box's text (typed by the interrupt, then
                  Return)
     w            wait until nothing is loading, then a shot
     p            a shot now
     d <dx> <dy>  the map dragged by the pointer (from the middle)
     z <n>        the wheel (1 in, -1 out)
     c <x> <y>    a click
     r            the read and draw speed: the view drawn again from the cache
     q            the end

   A shot: SHOTnn.RAW (the canvas, 76,800 bytes; palette entries 0-255,
   512 bytes as VERA keeps them; the 1 bpp screen, 9,600 bytes) and its
   lines: "MAPS SHOT n z cx cy vx vy srv panel sel pn" and "MAPS LIVE i st
   lut tx ty" for each live tile, "MAPS TEXT <status>|<place>"; times:
   "MAPS TIME <what> <cycles, hex>" (the emulator's cycle counter: the
   first whole view, each step). The emulator ends at q with its dump.

   The main RAM part: the calls from the program (each maps overlay 7),
   the log's line, the typing by the interrupt. MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/maps/maps.h"

extern unsigned char nidle, mtmouse, mtb, panel, psel, pn;
extern unsigned int mtx, mty;
static unsigned char ov7bank;
static char mtline[72];
static char atext[32];
static unsigned char apos, alen;

void __fastcall__ mt_log(const char *s)
{
    strncpy(mtline, s, sizeof mtline - 1);
    mtline[sizeof mtline - 1] = 0;
    LogText(mtline);
}


#pragma code-name (push, "OVERLAY7")
#pragma rodata-name (push, "OVL7RO")
#pragma bss-name (push, "OVL7BSS")
#pragma data-name (push, "OVL7DATA")

#define VERA ((volatile unsigned char *)0x9F20)
static char scr[2048];
static unsigned int sp, slen;
static unsigned char nshot, waiting, quiet, cmd, started, idle_n;
static unsigned int when;
static unsigned char buf[256];
static char ln7[80];
static const char hexd[] = "0123456789ABCDEF";

static unsigned long clk(void)
{
    unsigned long v;
    ((unsigned char *)&v)[0] = *(volatile unsigned char *)0x9FB8;
    ((unsigned char *)&v)[1] = *(volatile unsigned char *)0x9FB9;
    ((unsigned char *)&v)[2] = *(volatile unsigned char *)0x9FBA;
    ((unsigned char *)&v)[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}

static void clock0(void)
{
    *(volatile unsigned char *)0x9FB8 = 0;
}

static void ctime(const char *what)
{
    unsigned long c = clk();
    unsigned char i;
    char *p;
    strcpy(ln7, "MAPS TIME ");
    strcat(ln7, what);
    p = ln7 + strlen(ln7);
    *p++ = ' ';
    for (i = 8; i-- > 0;)
        *p++ = hexd[(unsigned char)(c >> (i * 4)) & 15];
    *p = 0;
    mt_log(ln7);
}

static void vget(unsigned char h, unsigned long a, unsigned long n)
{
    unsigned int k, i;
    VERA[5] = 0;
    VERA[0] = (unsigned char)a;
    VERA[1] = (unsigned char)(a >> 8);
    VERA[2] = 0x10 | (unsigned char)(a >> 16);
    while (n) {
        k = n > 256 ? 256 : (unsigned int)n;
        for (i = 0; i < k; ++i)
            buf[i] = VERA[3];
        FWrite(h, buf, k);
        n -= k;
    }
}

static char *num(char *p, unsigned long v)
{
    *p++ = ' ';
    return dec(p, v);
}

unsigned char mt_step7(void)
{
    static char name[] = "SHOT00.RAW";
    unsigned char h, i;
    char *p;
    name[4] = '0' + nshot / 10;
    name[5] = '0' + nshot % 10;
    strcpy(kbuf, "/");
    ChDir(kbuf);
    strcpy(kbuf, name);
    h = FOpen(kbuf, 'w');
    vget(h, 0x02800UL, 76800UL);
    vget(h, 0x1FA00UL, 512);
    vget(h, 0, 9600);
    FClose(h);
    strcpy(kbuf, "/VERANDA/.SYSTEM/MAPS");
    ChDir(kbuf);
    strcpy(ln7, "MAPS SHOT");
    p = num(ln7 + 9, nshot);
    p = num(p, z);
    p = num(p, cx);
    p = num(p, cy);
    p = num(p, vx);
    p = num(p, vy);
    p = num(p, srv);
    p = num(p, panel);
    p = num(p, psel);
    p = num(p, pn);
    mt_log(ln7);
    for (i = 0; i < NLIVE; ++i) {
        if (lv[i].st == T_EMPTY)
            continue;
        strcpy(ln7, "MAPS LIVE");
        p = num(ln7 + 9, i);
        p = num(p, lv[i].st);
        p = num(p, lv[i].lut);
        p = num(p, lv[i].tx);
        p = num(p, lv[i].ty);
        mt_log(ln7);
    }
    strcpy(ln7, "MAPS TEXT ");
    strcat(ln7, status);
    strcat(ln7, "|");
    strcat(ln7, place);
    mt_log(ln7);
    ++nshot;
    return 0;
}

static unsigned char isidle(void)
{
    unsigned char i;
    if (netst || panel)                 /* (no modem: nothing comes; a panel: the network waits) */
        return !dirty && !srch;
    if (!nidle || srch || dirty)
        return 0;
    for (i = 0; i < NLIVE; ++i)
        if (lv[i].st == T_NEED || lv[i].st == T_STALE || lv[i].st == T_WAIT)
            return 0;
    return 1;
}

static unsigned char kk;
static void key(unsigned char k)
{
    kk = k;
    __asm__("lda %v", kk);
    __asm__("jsr $FEC3");
}

static int inum(void)
{
    int v = 0;
    unsigned char neg = 0;
    while (scr[sp] == ' ')
        ++sp;
    if (scr[sp] == '-')
        neg = 1, ++sp;
    while (scr[sp] >= '0' && scr[sp] <= '9')
        v = v * 10 + (scr[sp++] - '0');
    return neg ? -v : v;
}

unsigned char mt_start7(void)
{
    unsigned char h;
    strcpy(kbuf, "/MAPS.TST");
    h = FOpen(kbuf, 'r');
    if (h) {
        slen = FRead(h, scr, sizeof scr - 1);
        FClose(h);
    }
    scr[slen] = 0;
    clock0();
    return 0;
}

/* a click at x, y (the pointer's place the test's) */
static void click(unsigned int x, unsigned int y)
{
    mtmouse = 1;
    mtx = x;
    mty = y;
    mtb = 1;
    ((void (*)(void))otherPressVec)();
    mtb = 0;
    ((void (*)(void))otherPressVec)();
    mtmouse = 0;
}

static int ddx, ddy;
static unsigned char dragging;

unsigned char mt_poll7(void)
{
    static unsigned char c, k;
    static int a, b;
    if (!started) {                     /* (the first whole view) */
        if (!isidle())
            return 0;
        started = 1;
        ctime("first");
        mt_step7();
        when = frames + 20;
        return 0;
    }
    if (dragging) {                     /* (8 pixels a pass, then let go) */
        if (ddx || ddy) {
            a = ddx > 8 ? 8 : ddx < -8 ? -8 : ddx;
            b = ddy > 8 ? 8 : ddy < -8 ? -8 : ddy;
            mtx -= a;
            mty -= b;
            ddx -= a;
            ddy -= b;
            return 0;
        }
        dragging = 0;
        mtb = 0;                        /* (ui_poll lets go: its button up) */
        when = frames + 20;
        return 0;
        when = frames + 20;
        return 0;
    }
    if (waiting) {
        if (!isidle()) {
            idle_n = 0;
            return 0;
        }
        if (++idle_n < 10)
            return 0;
        waiting = 0;
        ctime("step");
        mt_step7();
        when = frames + 20;
        return 0;
    }
    if ((int)(frames - when) < 0 || apos < alen)
        return 0;
    while (scr[sp] == '\n' || scr[sp] == '\r' || scr[sp] == ' ')
        ++sp;
    c = scr[sp];
    if (!c)
        return 0;
    ++sp;
    when = frames + 20;
    switch (c) {
    case 'k':
        clock0();
        while (scr[sp] == ' ')
            ++sp;
        while ((k = scr[sp]) && k != '\n') {
            ++sp;
            if (k == '^') {
                k = scr[sp++];
                k = k == 'R' ? 13 : k == 'E' ? 27 : k == 'U' ? 0x91 : k == 'D' ? 0x11 : k == 'L' ? 0x9D
                    : k == 'G' ? 0x1D : k == 'T' ? 9 : k == 'X' ? 0x14 : k;
            }
            key(k);
        }
        break;
    case 'a':
        while (scr[sp] == ' ')
            ++sp;
        alen = 0;
        while ((k = scr[sp]) && k != '\n' && alen < sizeof atext - 2) {
            ++sp;
            if (k == '^') {
                k = scr[sp++];
                k = k == 'X' ? 0x14 : k;
            }
            atext[alen++] = k;
        }
        atext[alen++] = 13;
        apos = alen;                    /* (typed when the box opens: mt_ask) */
        break;
    case 'w':
        waiting = 1;
        idle_n = 0;
        break;
    case 'p':
        mt_step7();
        break;
    case 'd':
        clock0();
        ddx = inum();
        ddy = inum();
        mtmouse = 1;
        mtx = 160;
        mty = 116;
        mtb = 1;
        ((void (*)(void))otherPressVec)();
        dragging = 1;
        break;
    case 'z':
        clock0();
        mouseWheel = (unsigned char)inum();
        break;
    case 'c':
        clock0();
        a = inum();
        b = inum();
        click(a, b);
        break;
    case 'r':
        clock0();
        view_draw(0, 0, MAP_W, MAP_H);
        ctime("redraw");
        break;
    case 'q':
        mt_quit();
    }
    while (scr[sp] && scr[sp] != '\n')
        ++sp;
    return 0;
}

#pragma code-name (pop)
#pragma rodata-name (pop)
#pragma bss-name (pop)
#pragma data-name (pop)

unsigned char __fastcall__ mt_start(unsigned char opts)
{
    LoadOverlay(7, 0);
    ov7bank = r1L;
    callb(ov7bank, mt_start7);
    return opts;
}

void mt_poll(void)
{
    callb(ov7bank, mt_poll7);
}

void mt_step(void)
{
    callb(ov7bank, mt_step7);
}

/* (main.c's kask, before its box) the box emptied, the text set by "a"
   typed into it, then Return: by tests/term_play.s from the interrupt
   (no main loop while a box is open), a key each 3 frames from the 20th */
void __fastcall__ term_play(const unsigned int *script);
static unsigned int tps[3 * 33 + 3];
void __fastcall__ mt_ask(char *buf)
{
    unsigned char i, n = 0;
    if (!alen)
        return;
    buf[0] = 0;
    for (i = 0; i < alen; ++i) {
        tps[n++] = 20 + 3 * i;
        tps[n++] = (unsigned char)atext[i];
        tps[n++] = 0x8000;
    }
    tps[n++] = 0xFFFF;
    tps[n++] = 0xFFFF;
    tps[n] = 0;
    alen = 0;
    apos = 0;
    term_play(tps);
}

/* the emulator's cycle counter: from 0, and "MAPS TIME <what> <hex>" */
void mt_clock0(void)
{
    *(volatile unsigned char *)0x9FB8 = 0;
}

void __fastcall__ mt_clock(const char *what)
{
    static const char hx[] = "0123456789ABCDEF";
    unsigned long c;
    unsigned char i;
    char *p;
    ((unsigned char *)&c)[0] = *(volatile unsigned char *)0x9FB8;
    ((unsigned char *)&c)[1] = *(volatile unsigned char *)0x9FB9;
    ((unsigned char *)&c)[2] = *(volatile unsigned char *)0x9FBA;
    ((unsigned char *)&c)[3] = *(volatile unsigned char *)0x9FBB;
    strcpy(mtline, "MAPS TIME ");
    strcat(mtline, what);
    p = mtline + strlen(mtline);
    *p++ = ' ';
    for (i = 8; i-- > 0;)
        *p++ = hx[(unsigned char)(c >> (i * 4)) & 15];
    *p = 0;
    LogText(mtline);
}

void mt_quit(void)
{
    LogText("MAPS QUIT");
    *(volatile unsigned char *)0x9FB4 = 1;
    __asm__("jmp $FFFF");
}

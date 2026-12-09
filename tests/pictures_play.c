/* gate pictures (DECISIONS V310): Veranda Pictures' test build (apps/pictures
   built with PICS_TEST). pt_start opens the script's first picture as the
   desktop would (ST_LD_DATA); pt_step writes each step's screen to
   SHOTnn.RAW (the canvas, 76,800 bytes; palette entries 0-255, 512 bytes
   as VERA keeps them; the 1 bpp screen, 9,600 bytes) and logs
   "PICS STEP n pw ph ow oh boxes collide"; pt_poll types the script's next
   key 20 frames after (tests/pictures_script.h); pt_quit (Esc) ends the
   emulator with its dump; the clock: "TIME <what> <cycles, hex>";
   pt_readspeed (key r): the picture's file read whole twice, 256 bytes a
   call into main RAM and 8,192 into a bank (hbank): "PICS READ bytes cycles
   cycles". MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/pictures/pictures.h"
#include "pixsink.h"
#include "pictures_script.h"
#include <vr.h>

static char *pdec(char *p, unsigned int v);
static char line[64];

extern volatile unsigned int frames;
extern unsigned char ln[256];

#define VERA ((volatile unsigned char *)0x9F20)

static unsigned char pos, ready, waiting, nshot, kk;
static unsigned int when;
static unsigned char buf[256];
static const char hex[] = "0123456789ABCDEF";

/* (started by the desktop with a document: that one, its screen, the end) */
static unsigned char once;
void pt_quit(void);

/* (V450) in overlay 10, beside ui.c, which calls them: main RAM is full */
#pragma code-name (push, "OVERLAY10")
#pragma rodata-name (push, "OVL10RO")
unsigned char __fastcall__ pt_start(unsigned char opts)
{
    static unsigned char sum[TASK_SUM];
    char *q;
    TaskCtl(TASK_INFO, 0xFF, sum);
    strcpy(line, "PICS ROOM");
    q = pdec(line + 9, vr_room());
    q = pdec(q, sum[TS_FREE]);
    pdec(q, sum[TS_BANKS]);
    LogText(line);
    if (opts & ST_LD_DATA) {
        once = 1;
        /* (V457) a picture named "Wall ...": W (Use as wallpaper), then
           back to the desktop (the shell's next part) */
        if (!memcmp((char *)dataLongName, "Wall ", 5))
            once = 2;
        return opts;
    }
    strcpy((char *)dataLongName, PT_DOC);
    return ST_LD_DATA;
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

static char *pdec(char *p, unsigned int v)
{
    char t[6];
    unsigned char n = 0;
    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    *p++ = ' ';
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

void pt_step(void)
{
    static char name[] = "SHOT00.RAW";
    unsigned char h;
    char *p;
    name[4] = '0' + nshot / 10;
    name[5] = '0' + nshot % 10;
    h = FOpen(name, 'w');
    vget(h, 0x02800UL, 76800UL);
    vget(h, 0x1FA00UL, 512);
    vget(h, 0, 9600);
    FClose(h);
    strcpy(line, "PICS STEP");
    p = pdec(line + 9, nshot);
    p = pdec(p, pw);
    p = pdec(p, ph);
    p = pdec(p, pow_);
    p = pdec(p, poh);
    p = pdec(p, qn);
    pdec(p, collide);
    LogText(line);
    ++nshot;
    if (once == 2) {                    /* (V457) W typed; its step: the desktop */
        once = 3;
        __asm__("lda #$57");
        __asm__("jsr $FEC3");
        return;
    }
    if (once == 3) {
        LogText("PICS DESKTOP");
        quit();
    }
    if (once)
        pt_quit();
    ready = 1;
    when = frames + 20;
}

#pragma code-name (pop)
#pragma rodata-name (pop)

/* (V456) the Save dialog's key: Return, 30 of its passes after it opens
   ((V645) the second save, onto the first's file: the test build answers
   its question Yes itself, files.c) */
#include <vrchoose.h>
static unsigned char tpass;
static void tkey(void)
{
    if (++tpass != 30)
        return;
    __asm__("lda #$0D");
    __asm__("jsr $FEC3");
}

void pt_poll(void)
{
    if (!ready || (int)(frames - when) < 0)
        return;
    kk = script[pos];
    if (kk == PT_WAIT) {
        if (!waiting) {
            waiting = 1;
            when = frames + 200;
            return;
        }
        waiting = 0;
        ++pos;
        pt_step();
        return;
    }
    ++pos;
    ready = 0;
    if (kk == 's') {
        tpass = 0;
        vr_file_hook = tkey;
    }
    __asm__("lda %v", kk);
    __asm__("jsr $FEC3");
}

void pt_quit(void)
{
    if (once == 3)                      /* (V457: to the desktop, the emulator going on) */
        return;
    LogText("PICS QUIT");
    *(volatile unsigned char *)0x9FB4 = 1;
    __asm__("jmp $FFFF");
}

static unsigned long clk(void)
{
    unsigned long v;
    ((unsigned char *)&v)[0] = *(volatile unsigned char *)0x9FB8;
    ((unsigned char *)&v)[1] = *(volatile unsigned char *)0x9FB9;
    ((unsigned char *)&v)[2] = *(volatile unsigned char *)0x9FBA;
    ((unsigned char *)&v)[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}

void pt_clock0(void)
{
    *(volatile unsigned char *)0x9FB8 = 0;
}

static char *hex8(char *p, unsigned long v)
{
    unsigned char i;
    *p++ = ' ';
    for (i = 8; i-- > 0;)
        *p++ = hex[(unsigned char)(v >> (i * 4)) & 15];
    *p = 0;
    return p;
}

void __fastcall__ pt_clock(const char *what)
{
    unsigned long c = clk();
    strcpy(line, "TIME ");
    strcat(line, what);
    hex8(line + strlen(line), c);
    LogText(line);
}

void __fastcall__ pt_readspeed(const char *name)
{
    unsigned char h, b = RAMBANK;
    unsigned int k;
    unsigned long n = 0, t1, t2;
    char *p;
    h = FOpen((char *)name, 'r');
    pt_clock0();
    while ((k = FRead(h, ln, 256)) != 0)
        n += k;
    t1 = clk();
    FClose(h);
    h = FOpen((char *)name, 'r');
    RAMBANK = hbank;                    /* (the histogram's: not needed now) */
    pt_clock0();
    while (FRead(h, (void *)0xA000, 8192) != 0)
        ;
    t2 = clk();
    RAMBANK = b;
    FClose(h);
    strcpy(line, "PICS READ");
    p = hex8(line + 9, n);
    p = hex8(p, t1);
    hex8(p, t2);
    LogText(line);
}

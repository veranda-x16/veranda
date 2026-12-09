/* gate radio (DECISIONS V430-V439): Veranda Radio's test build
   (apps/radio, make test: RD_TEST). RADIO.TST in the top folder names the
   session; /VERANDA/STATIONS.TXT is the gate's (tools/gate_radio.sh):
     [Gate chip]   ym4m.vgz, sn.vgm, pack.zip (3 tracks), song.zsm (the stand-in's server)
     [Gate MIDI]   tune.mid (fetched whole)
     [Gate card]   /MUSIC/SONG.ZSM, /MUSIC/FMT0.MID
     [Gate ZSM]    song.zsm (fetched: no firmware asked for it when there is none)
   main   (the modem with the firmware's stand-in) the firmware found;
          ym4m.vgz 65 s with the window drawn again every 40 frames
          (PLAY.RAW), the underruns and the ticks' gaps logged; Next:
          sn.vgm (SN.RAW); the pack's tracks 1-3 by Next; song.zsm; paused
          2 s and resumed; dark mode (DARK.RAW); stopped; the MIDI station
          (MIDI.RAW); the card's ZSM and MIDI; quit
   nofw   (stock Zimodem's stand-in) no firmware: the chip station gives
          the box (BOX.RAW; Return closes it), the others MIDI and the ZSM
          fetched; quit
   nocard (no UART) the card's station plays (NOCARD.RAW), the web's fails
   A marker in the chip log: PSG register $34 (voice 13's frequency, a
   voice nothing plays) written with the step's number ("RD T MARK n").
   The session ends with "RD END" and dump.bin.
   The driver is overlay 4 (main.c's far2 calls it); t_say and the line
   buffers are in main RAM. MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vr.h>
#include "../apps/radio/radio.h"
#include "../apps/radio/net.h"
#include "../apps/sysui/sysui.h"

/*---------------------------------------------------------------- main RAM */
extern char ui_tl[140];            /* (sysui.c's: the test's log line) */
#define tl ui_tl
/* (main.c's: cc65 puts a file's static data in the segment named last,
   overlay 4's here, where the kernel could not reach a buffer) */
extern unsigned char t_row[80];
extern char t_session[16];
#define row t_row

void __fastcall__ t_say(const char *s)
{
    strncpy(tl, s, sizeof tl - 1);
    LogText(tl);
}

void __fastcall__ t_say2(const char *a, const char *b)
{
    strncpy(tl, a, sizeof tl - 1);
    strncat(tl, b, sizeof tl - 1 - strlen(tl));
    LogText(tl);
}

void __fastcall__ t_saynum(const char *a, unsigned long v)
{
    char n[12];
    ui_num(n, v);
    t_say2(a, n);
}

/* (the kernel's ReadRow and GetCardColor leave the application's bank
   mapped, not the caller's: called from main RAM, the caller's put back) */
static void rrow(unsigned int r)
{
    unsigned char b = BANK;
    ReadRow(row, 0, 80, r);
    MAPBANK(b);
}

static unsigned char ccol(unsigned char x, unsigned char y)
{
    unsigned char b = BANK, c = GetCardColor(x, y);
    MAPBANK(b);
    return c;
}

/*---------------------------------------------------------------- overlay 4 */
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVERLAY4")
#pragma bss-name ("OVL4BSS")
#pragma data-name ("OVL4DATA")

extern unsigned long t_gap_max;
extern unsigned char ui_bank;
void t_tune_g(void), t_redraw(void), t_quit(void), t_dark_g(void);
extern unsigned char t_arg;

static unsigned char step, waits, boxn;
static unsigned int t0, lastf;

static void snap(const char *name)
{
    unsigned char h, keep = dispBufferOn, x, y, i;
    unsigned int r;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, name);
    h = FOpen(tl, 'w');
    if (h < 2 || h > 4) {
        t_say2("SNAP FAILED ", name);
        return;
    }
    dispBufferOn = ST_WR_FORE;
    for (r = 0; r < 480; ++r) {
        rrow(r);
        FWrite(h, row, 80);
    }
    for (y = 0; y < 60; ++y) {
        for (x = 0; x < 80; ++x)
            row[x] = ccol(x, y);
        FWrite(h, row, 80);
    }
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0x00;
    *(volatile unsigned char *)0x9F21 = 0xFA;
    *(volatile unsigned char *)0x9F22 = 0x11;
    for (i = 0; i < 32; ++i)
        row[i] = *(volatile unsigned char *)0x9F23;
    asm("cli");
    FWrite(h, row, 32);
    FClose(h);
    dispBufferOn = keep;
    t_say2("SNAP ", name);
}

static void t_end(void)
{
    t_say("RD END");
    *(volatile unsigned char *)0x9FB4 = 1;     /* EMU_SAVE_ON_EXIT */
    asm("jmp $FFFF");
}

static void mark(unsigned char n)
{
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0xF4;   /* $1F9F4: PSG voice 13's frequency */
    *(volatile unsigned char *)0x9F21 = 0xF9;
    *(volatile unsigned char *)0x9F22 = 0x01;
    *(volatile unsigned char *)0x9F23 = n;
    asm("cli");
    t_saynum("RD T MARK ", n);
}

static void next(void)
{
    ++step;
    waits = 0;
    t0 = eng_ticks;
}

static unsigned int since(void) { return eng_ticks - t0; }

static void tune_ui(unsigned char s)
{
    t_arg = s;
    far2(ui_bank, t_tune_g);
}

static void state(void)
{
    t_saynum("RD T UNDER ", st_under);
    t_saynum("RD T TICKS ", st_ticks);
    t_saynum("RD T GAP ", t_gap_max);
    t_saynum("RD T SECS ", play_secs());
    t_saynum("RD T TRACK ", now.track);
    t_saynum("RD T TRACKS ", now.tracks);
    t_say2("RD T TITLE ", now.tag[T_TITLE]);
    t_say2("RD T GAME ", now.tag[T_GAME]);
    t_say2("RD T COMPOSER ", now.tag[T_COMPOSER]);
}

static void quit(void)
{
    state();
    far2(ui_bank, t_quit);
}

/* playing for n frames since it started (a timeout of 3000 frames otherwise) */
static unsigned char played(unsigned int n)
{
    if (rstate == R_PLAY && eng_run) {
        if (!waits) {
            waits = 1;
            t0 = eng_ticks;
            t_say("RD T PLAYING");
        }
        return since() >= n;
    }
    if (!waits && since() > 3000) {
        t_saynum("RD T TIMEOUT ", step);
        quit();
    }
    return 0;
}

void rd_test_start(void)
{
    unsigned char h, n;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, "RADIO.TST");
    h = FOpen(tl, 'r');
    t_session[0] = 0;
    if (h >= 2 && h <= 4) {
        n = FRead(h, tl, 15);
        FClose(h);
        tl[n] = 0;
        for (h = 0; h < n && tl[h] > ' '; ++h)
            t_session[h] = tl[h];
        t_session[h] = 0;
    }
    t_say2("RD T SESSION ", t_session);
    t0 = eng_ticks;
}

void rd_test_quit(void)
{
    t_end();
}

/* inside the firmware's box: its picture, then Return closes it */
void rd_test_inbox(void)
{
    ++boxn;
    if (boxn == 40)
        snap("BOX.RAW");
    if (boxn == 41) {
        t_say("RD T BOX RETURN");
        asm("lda #13");
        asm("jsr $FEC3");               /* (the ROM's kbdbuf_put) */
    }
}

static void s_main(void)
{
    switch (step) {
    case 0:
        if (fw != FW_UNKNOWN) {
            t_say2("RD T FW ", fw == FW_VCHIP ? fw_line : "none");
            snap("START.RAW");
            mark(1);
            tune_ui(0);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* ym4m.vgz: 65 s, the window drawn again meanwhile */
        if (played(3870)) {
            state();
            mark(2);
            radio_next(1);
            next();
        } else if (waits && !(since() % 40) && since() != lastf) {
            unsigned int r0t = eng_ticks;
            lastf = since();
            far2(ui_bank, t_redraw);
            if (lastf == 40)
                t_saynum("RD T REDRAW FRAMES ", eng_ticks - r0t);
            if (lastf == 2000)
                snap("PLAY.RAW");
        }
        break;
    case 2:                             /* sn.vgm */
        if (played(600)) {
            state();
            snap("SN.RAW");
            mark(3);
            radio_next(1);
            next();
        }
        break;
    case 3: case 4: case 5:             /* the pack's tracks 1, 2, 3 */
        if (played(300)) {
            state();
            mark(step + 1);
            radio_next(1);
            next();
        }
        break;
    case 6:                             /* song.zsm by the firmware */
        if (played(300)) {
            state();
            radio_pause(1);
            mark(7);
            next();
        }
        break;
    case 7:
        if (since() >= 120) {
            mark(8);
            radio_pause(0);
            next();
        }
        break;
    case 8:
        if (since() >= 300) {
            t_arg = 1;
            far2(ui_bank, t_dark_g);
            snap("DARK.RAW");
            t_arg = 0;
            far2(ui_bank, t_dark_g);
            radio_stop();
            mark(9);
            next();
        }
        break;
    case 9:
        if (since() >= 120) {
            mark(10);
            tune_ui(1);
            next();
        }
        break;
    case 10:                            /* MIDI from the web */
        if (played(300)) {
            state();
            snap("MIDI.RAW");
            mark(11);
            tune_ui(2);
            next();
        }
        break;
    case 11:                            /* the card's ZSM */
        if (played(200)) {
            state();
            mark(12);
            radio_next(1);
            next();
        }
        break;
    case 12:                            /* the card's MIDI */
        if (played(200)) {
            mark(13);
            quit();
        }
        break;
    }
}

static void s_nofw(void)
{
    switch (step) {
    case 0:
        if (fw != FW_UNKNOWN) {
            t_say2("RD T FW ", fw == FW_VCHIP ? fw_line : "none");
            mark(1);
            tune_ui(0);
            next();
        } else if (since() > 1800)
            quit();
        break;
    case 1:                             /* the box, then the station given up */
        if (since() > 900) {            /* (the box closed; the chip songs passed over, the ZSM fetched by the X16 plays) */
            t_say2("RD T MSG ", msg);
            mark(2);
            tune_ui(1);
            next();
        }
        break;
    case 2:                             /* MIDI */
        if (played(300)) {
            state();
            mark(3);
            tune_ui(3);
            next();
        }
        break;
    case 3:                             /* the ZSM fetched by the X16 */
        if (played(300)) {
            mark(4);
            quit();
        }
        break;
    }
}

static void s_nocard(void)
{
    switch (step) {
    case 0:
        mark(1);
        tune_ui(2);
        next();
        break;
    case 1:
        if (played(200)) {
            state();
            snap("NOCARD.RAW");
            mark(2);
            tune_ui(1);
            next();
        }
        break;
    case 2:
        if (since() >= 60) {
            t_say2("RD T MSG ", msg);
            quit();
        }
        break;
    }
}

void rd_test_tick(void)
{
    if (!strcmp(t_session, "main"))
        s_main();
    else if (!strcmp(t_session, "nofw"))
        s_nofw();
    else if (!strcmp(t_session, "nocard"))
        s_nocard();
    else
        quit();
}

/* gate asm (DECISIONS V758): Veranda Assembler's test build, overlay 12.

   The session is the file ASM.TST in the card's top folder, a command a
   line, each run when the assembler is idle:
     asm <path> cvt|prg   the source assembled and written (the window's
                          Assemble, as File > Open source would choose it)
     run                  the window's Run: assembled again, then the
                          program started through START.REQ (the
                          assembler set aside; the session goes on in
                          the program)
     wait                 nothing more (the session goes on elsewhere)
     req                  /VERANDA/.SYSTEM/ASM.REQ read (Veranda Edit's
                          request) and done
     snap <NAME.RAW>      the screen (tests/ftp_shot.py makes it a PNG)
     end                  VRAM dumped, the emulator stopped
   After each build: "ASM DONE <source> res=.. errors=.. warnings=..
   lines=.. passes=.. bytes=.. load=.. bss=.. syms=.. cycles=.. out=..
   pkerr=..", then "ASM MSG <file>:<line>: <text>" for each message
   (tests/check_asm.py reads them).

   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include "../apps/asm/as.h"
#include "../apps/asm/x16.h"

extern unsigned char t_cmd, t_kind, ui_busy, ui_res;
extern char t_path[64];
extern unsigned long as_cycles;
extern char t_log[140];                 /* (x16.c's, in main RAM: LogText reads it) */
#define trow ((unsigned char *)t_log)

#pragma code-name ("OVERLAY12")
#pragma rodata-name ("OVL12RO")
#pragma bss-name ("OVL12BSS")

static char script[1024];
static unsigned int sp, slen;
static unsigned char state, loaded;
static unsigned char rec[ERR_SIZE];
static char cur[64];

static void __fastcall__ say(const char *s)
{
    strncpy(t_log, s, sizeof t_log - 1);
    LogText(t_log);
}

static char *__fastcall__ num(char *p, unsigned long v)
{
    char t[11];
    unsigned char n = 0;
    do {
        t[n++] = '0' + (unsigned char)(v % 10);
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

static void __fastcall__ kv(const char *k, unsigned long v)
{
    strcat(t_log, k);
    num(t_log + strlen(t_log), v);
}

static void load(void)
{
    unsigned char h;
    strcpy(t_log, VR_ROOTPATH "ASM.TST");
    h = FOpen(t_log, 'r');
    slen = 0;
    if (h >= 2 && h <= 9) {
        while (slen < sizeof script - 1) {
            unsigned int n = FRead(h, trow, 64);
            if (!n)
                break;
            if (n > sizeof script - 1 - slen)
                n = sizeof script - 1 - slen;
            memcpy(script + slen, trow, n);
            slen += n;
        }
        FClose(h);
    }
    script[slen] = 0;
    loaded = 1;
}

/* the next line into cur; 0 at the end */
static unsigned char next(void)
{
    unsigned char k = 0;
    while (sp < slen && (script[sp] == 10 || script[sp] == 13))
        ++sp;
    if (sp >= slen)
        return 0;
    while (sp < slen && script[sp] != 10 && script[sp] != 13) {
        if (k < sizeof cur - 1)
            cur[k++] = script[sp];
        ++sp;
    }
    cur[k] = 0;
    return 1;
}

static void __fastcall__ snap(const char *name)
{
    unsigned char h, keep = dispBufferOn, x, y, i;
    unsigned int r;
    strcpy(t_log, VR_ROOTPATH);
    strcat(t_log, name);
    h = FOpen(t_log, 'w');
    if (h < 2 || h > 9) {
        say("ASM SNAP FAILED");
        return;
    }
    dispBufferOn = ST_WR_FORE;
    for (r = 0; r < 480; ++r) {
        ReadRow(iobuf, 0, 80, r);
        FWrite(h, iobuf, 80);
    }
    for (y = 0; y < 60; ++y) {
        for (x = 0; x < 80; ++x)
            iobuf[x] = GetCardColor(x, y);
        FWrite(h, iobuf, 80);
    }
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0x00;
    *(volatile unsigned char *)0x9F21 = 0xFA;
    *(volatile unsigned char *)0x9F22 = 0x11;
    for (i = 0; i < 32; ++i)
        iobuf[i] = *(volatile unsigned char *)0x9F23;
    asm("cli");
    FWrite(h, iobuf, 32);
    FClose(h);
    dispBufferOn = keep;
    strcpy(t_log, "ASM SNAP ");
    strcat(t_log, name);
    LogText(t_log);
}

static void finish(void)
{
    say("ASM END");
    *(volatile unsigned char *)0x9FB4 = 1;      /* EMU_SAVE_ON_EXIT */
    asm("jmp $FFFF");
}

#define S_NEXT 0
#define S_WAIT 1

void t_tick(void)
{
    if (!loaded)
        load();
    if (state == S_WAIT || ui_busy)
        return;
    if (!next()) {
        finish();
        return;
    }
    if (!strncmp(cur, "asm ", 4)) {
        char *k = strrchr(cur, ' ');
        *k = 0;
        strcpy(t_path, cur + 4);
        t_kind = !strcmp(k + 1, "prg");
        t_cmd = 4;
        state = S_WAIT;
    } else if (!strcmp(cur, "wait"))
        state = S_WAIT;                 /* (for good: a request's run puts the assembler aside) */
    else if (!strcmp(cur, "run")) {
        LogText("ASM RUN");
        t_cmd = 2;
        state = S_WAIT;
    } else if (!strcmp(cur, "req")) {
        t_cmd = 3;
        state = S_WAIT;
    } else if (!strncmp(cur, "snap ", 5))
        snap(cur + 5);
    else if (!strcmp(cur, "end"))
        finish();
}

/* (ui.c's build, after it) */
void t_built(void)
{
    unsigned int i, ln;
    state = S_NEXT;
    strcpy(t_log, "ASM DONE ");
    strcat(t_log, src_base);
    kv(" res=", ui_res);
    kv(" errors=", nerr);
    kv(" warnings=", nwarn);
    kv(" lines=", lines_done);
    kv(" passes=", pass);
    kv(" bytes=", out_len);
    kv(" load=", load_addr);
    kv(" bss=", bss_len);
    kv(" syms=", nsyms);
    kv(" cycles=", as_cycles);
    strcat(t_log, " out=");
    strcat(t_log, pk_name);
    if (pk_err) {
        strcat(t_log, " pkerr=");
        strncat(t_log, pk_err, 50);
    }
    LogText(t_log);
    for (i = 0; i < n_msgs; ++i) {
        BankCopy((void *)(0xA000 + i * ERR_SIZE), rec, ERR_SIZE, bank_errs, bank_test);
        strcpy(t_log, "ASM MSG ");
        strcat(t_log, rec[0] < nfiles ? fname[rec[0]] : "?");
        ln = rec[1] | rec[2] << 8;
        kv(":", ln);
        strcat(t_log, rec[3] ? ": warning: " : ": ");
        strcat(t_log, (char *)rec + 4);
        LogText(t_log);
    }
}

/* Veranda Assembler on the X16: the start, the overlays' banks, the
   core's files (the text pool from the card), the work banks
   (DECISIONS V750, V753).

   Main RAM holds the core (core.c, expr.c, lex.c, sym.c, mem.c: they map
   the work banks), this file and every variable the kernel reads; the
   overlays run at $A000 in banks of their own:
     1  dir.c      the directives (core.c's dir_call maps it)
     2  ui.c       the window, menus, keys, and sysui's code: appBank
     3  vrchoose   the SDK's Open dialog (file_dlg maps it)
     4  vrwin      the SDK's window chrome (w_win, w_status map it), and
        hand.c     the hand-offs to Veranda Edit and the desktop (call_hand)
     5  pack.c     the .cvt or .prg written, the header read
     6  icons.c    the colour icon and the small one from their text files
     7  expr.c     the expressions (core.c's expr and const_expr map it)
     8-10          the built-in symbols (veranda.inc, x16hw.inc: mkbuiltin.py)
     11            macros.inc's text (the SDK's)
     12            (the test build) tests/asm_play.c
   The work banks (the source, the symbols, the output image) are taken
   when assembling starts and given back when the program is written, so
   the assembler put aside (Alt+Tab, Run) holds only its overlays and the
   error list's bank.

   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include <vr.h>
#include <vrwin.h>
#include <vrchoose.h>
#include "as.h"
#include "x16.h"

unsigned char bank_dir, bank_expr, bank_ui, bank_dlg, bank_win, bank_pack, bank_icons, bank_mac;
static unsigned char bank_img[3];
unsigned char bank_errs;
#ifdef ASM_TEST
unsigned char bank_test;
unsigned long as_cycles;                /* (the emulator's cycle counter) */
#endif
unsigned char builtin_banks = 3;
unsigned char work_n;
static unsigned char work_first;
unsigned char iobuf[IOBUF];
unsigned int n_msgs;
unsigned long as_secs;
void (*as_progress_ui)(void);
static unsigned char ib_h, ib_n, ib_i;

/* the overlays' variables in main RAM (the kernel reads them, or another
   overlay does): here, as cc65 puts a file's uninitialised variables in
   the bss-name of its end */
unsigned char out_kind;                 /* pack.c's */
char src_base[40];
const char *pk_err;
char pk_name[44];
char pk_hdr[44];
char pk_msg[80];
char ic_name3[44], ic_name16[44];       /* icons.c's */
unsigned char ic_ok;
const char *ic_err;
char src_name[64];                      /* hand.c's */
char back_name[20];
char h_path[64];
unsigned char t_cmd;                    /* ui.c's: a command from the test build */
unsigned char ui_busy, last_ok;
unsigned char ui_res;                   /* as_run's */
unsigned char ui_erec[ERR_SIZE];
char ui_line[96];
#ifdef ASM_TEST
char t_path[64];                        /* (C_SRC: the source, its output's kind) */
unsigned char t_kind;
char t_log[140];                        /* tests/asm_play.c's */
#endif

/* ---------------------------------------------------------------- overlays */
void __fastcall__ call_pack(void (*f)(void))
{
    unsigned char b = RAMB;
    RAMB = bank_pack;
    f();
    RAMB = b;
}

void __fastcall__ call_icons(void (*f)(void))
{
    unsigned char b = RAMB;
    RAMB = bank_icons;
    f();
    RAMB = b;
}

unsigned char __fastcall__ call_hand(unsigned char (*f)(void))
{
    unsigned char b = RAMB, r;
    RAMB = bank_win;
    r = f();
    RAMB = b;
    return r;
}

#ifdef ASM_TEST
void __fastcall__ call_test(void (*f)(void))
{
    unsigned char b = RAMB;
    RAMB = bank_test;
    f();
    RAMB = b;
}
#endif

/* the window: its texts copied below $A000 first (the caller's may be in
   its overlay, which mapping vrwin's bank hides) */
static const struct vrwin win = { 0, 2, 80, 58, 2, 2, 0 };
static char wt1[64], wt2[64];

static const char *__fastcall__ cpy(char *d, const char *s)
{
    if (!s)
        return 0;
    strncpy(d, s, 63);
    d[63] = 0;
    return d;
}

void __fastcall__ w_win(const char *title)
{
    unsigned char b = RAMB;
    cpy(wt1, title);
    RAMB = bank_win;
    vr_win(&win, wt1);
    RAMB = b;
}

void __fastcall__ w_status(const char *left, const char *right)
{
    unsigned char b = RAMB;
    left = cpy(wt1, left);
    right = cpy(wt2, right);
    RAMB = bank_win;
    vr_win_status(&win, left, right);
    RAMB = b;
}

/* sysui.c is compiled with vr_win, vr_win_status renamed to these */
void __fastcall__ w_vr_win(const struct vrwin *w, const char *title)
{
    (void)w;
    w_win(title);
}

void __fastcall__ w_vr_win_status(const struct vrwin *w, const char *left, const char *right)
{
    (void)w;
    w_status(left, right);
}

static const char types[] = "Assembly:S ASM INC";

unsigned char __fastcall__ file_dlg(unsigned char mode, const char *title, char *name)
{
    unsigned char r, b = RAMB;
    cpy(wt1, title);
    vr_file_types = types;
    RAMB = bank_dlg;
    r = vr_file(mode, wt1, name);
    RAMB = b;
    return r;
}

/* ---------------------------------------------------------------- the core's files */
/* a name with folders ("src/hello.s", "/lib/x.inc") in CMDR-DOS's form
   ("/src/:hello.s", "//lib/:x.inc") */
static char dosname[NAMELEN + 8];
const char *__fastcall__ dos_path(const char *name)
{
    const char *s = strrchr(name, '/');
    unsigned char n;
    if (!s) {
        strncpy(dosname, name, NAMELEN);
        dosname[NAMELEN] = 0;
        return dosname;
    }
    dosname[0] = '/';
    n = (unsigned char)(s - name);
    if (n > NAMELEN)
        n = NAMELEN;
    memcpy(dosname + 1, name, n);
    dosname[n + 1] = '/';
    dosname[n + 2] = ':';
    strncpy(dosname + n + 3, s + 1, NAMELEN - n);
    dosname[NAMELEN + 7] = 0;
    return dosname;
}

/* 2-9 a stream, else 0 */
static unsigned char __fastcall__ open_r(const char *name)
{
    unsigned char h = FOpen((char *)dos_path(name), 'r');
    if (h < 2 || h > 9)
        return 0;
    /* (CMDR-DOS opens a file that is not there too: its status says) */
    if (dosStatus != 0 && dosStatus != 64) {
        FClose(h);
        return 0;
    }
    return h;
}

static const char nomem[] = "Out of memory for the source";

unsigned char FASTCALL file_load(const char *name)
{
    unsigned char h, i;
    unsigned int n;
    h = open_r(name);
    if (!h) {
        io_msg = "File not found";
        return 255;
    }
    i = file_new(name);
    if (i == 255) {
        FClose(h);
        return 255;
    }
    while ((n = FRead(h, iobuf, IOBUF)) != 0) {
        if (!tp_block(iobuf, n)) {
            FClose(h);
            io_msg = nomem;
            return 255;
        }
    }
    FClose(h);
    if (!tp_put(0)) {
        io_msg = nomem;
        return 255;
    }
    return i;
}

/* macros.inc: the SDK's, record 11's text (0-terminated) */
unsigned char FASTCALL builtin_text(const char *name)
{
    unsigned char i;
    unsigned int a = 0xA000, k;
    i = file_new(name);
    if (i == 255)
        return 255;
    for (;;) {
        BankCopy((void *)a, iobuf, IOBUF, bank_mac, 0);
        for (k = 0; k < IOBUF && iobuf[k]; ++k)
            ;
        if (!tp_block(iobuf, k)) {
            io_msg = nomem;
            return 255;
        }
        if (k < IOBUF || a >= 0xC000 - IOBUF)
            break;
        a += IOBUF;
    }
    if (!tp_put(0)) {
        io_msg = nomem;
        return 255;
    }
    return i;
}

void FASTCALL builtin_copy(unsigned char idx, unsigned char dst)
{
    BankCopy((void *)0xA000, (void *)0xA000, 0x2000, bank_img[idx], dst);
}

/* .incbin: read through iobuf's second half */
#define IBUF (iobuf + IOBUF / 2)
unsigned char FASTCALL incbin_open(const char *name)
{
    io_msg = "File not found";
    ib_n = ib_i = 0;
    ib_h = open_r(name);
    if (!ib_h)
        return 0;
    ib_n = (unsigned char)FRead(ib_h, IBUF, IOBUF / 2);
    return 1;
}

int incbin_byte(void)
{
    if (ib_i == ib_n) {
        ib_n = (unsigned char)FRead(ib_h, IBUF, IOBUF / 2);
        ib_i = 0;
        if (!ib_n)
            return -1;
    }
    return IBUF[ib_i++];
}

void incbin_close(void)
{
    FClose(ib_h);
}

/* ---------------------------------------------------------------- text files */
char rline[RLINE];
static unsigned char rl_h;
static unsigned int rl_n, rl_i;

unsigned char __fastcall__ rl_open(const char *name)
{
    rl_n = rl_i = 0;
    rl_h = open_r(name);
    return rl_h;
}

int rl_get(void)
{
    unsigned char k = 0, c;
    for (;;) {
        if (rl_i == rl_n) {
            rl_i = 0;
            rl_n = FRead(rl_h, iobuf, IOBUF);
            if (!rl_n) {
                rline[k] = 0;
                return k ? k : -1;
            }
        }
        c = iobuf[rl_i++];
        if (c == 10 || c == 13) {
            /* (CR LF: the LF is an empty line, which every reader skips) */
            rline[k] = 0;
            return k;
        }
        if (c == 9)
            c = ' ';
        if (k < RLINE - 1)
            rline[k++] = c;
    }
}

unsigned int __fastcall__ rl_raw(unsigned char *d, unsigned int n)
{
    unsigned int k = 0;
    while (k < n) {
        if (rl_i == rl_n) {
            rl_i = 0;
            rl_n = FRead(rl_h, iobuf, IOBUF);
            if (!rl_n)
                break;
        }
        d[k++] = iobuf[rl_i++];
    }
    return k;
}

void rl_close(void)
{
    FClose(rl_h);
}

unsigned char __fastcall__ wr_from(unsigned char h, unsigned int addr, unsigned char bank, unsigned int n)
{
    unsigned int k;
    while (n) {
        if (bank && addr >= 0xC000) {
            addr -= 0x2000;
            ++bank;
        }
        k = n > IOBUF ? IOBUF : n;
        if (bank && addr + k > 0xC000)
            k = 0xC000 - addr;
        BankCopy((void *)addr, iobuf, k, bank, 0);
        if (FWrite(h, iobuf, k))
            return 1;
        addr += k;
        n -= k;
    }
    return 0;
}

/* ---------------------------------------------------------------- assembling */
/* the work banks: as many as there are, up to 48 (384 KB: a source of
   about 300 KB), at least 12 */
static unsigned char take_work(void)
{
    unsigned char n;
    for (n = 48; n >= 12; n -= 2) {
        work_first = BankAlloc(n);
        if (work_first) {
            work_n = n;
            return 1;
        }
    }
    work_n = 0;
    return 0;
}

void work_free(void)
{
    if (work_n) {
        BankFree(work_first);
        work_n = 0;
    }
}

static void progress(void)
{
    unsigned char b = RAMB;
    if (as_progress_ui) {
        RAMB = bank_ui;
        as_progress_ui();
    }
    RAMB = b;
}

static unsigned long now(void)
{
    return (unsigned long)hour * 3600 + minutes * 60 + seconds;
}

unsigned char __fastcall__ as_run(const char *name)
{
    unsigned char r, b = RAMB;
    unsigned long t;
    work_free();
    if (!take_work() || !mem_init(work_first, work_n)) {
        work_free();
        return 2;
    }
    b_err = bank_errs;                  /* (kept after the work banks go) */
    as_progress = progress;
    t = now();
#ifdef ASM_TEST
    *(volatile unsigned char *)0x9FB8 = 0;
#endif
    r = assemble(name);
#ifdef ASM_TEST
    ((unsigned char *)&as_cycles)[0] = *(volatile unsigned char *)0x9FB8;
    ((unsigned char *)&as_cycles)[1] = *(volatile unsigned char *)0x9FB9;
    ((unsigned char *)&as_cycles)[2] = *(volatile unsigned char *)0x9FBA;
    ((unsigned char *)&as_cycles)[3] = *(volatile unsigned char *)0x9FBB;
#endif
    t = now() - t;
    if ((long)t < 0)
        t += 86400UL;
    as_secs = t * 10;
    n_msgs = msg_count();
    RAMB = b;
    return r ? 1 : 0;
}

/* ---------------------------------------------------------------- the start */
void __fastcall__ ui_main(unsigned char opts);

int main(void)
{
    unsigned char opts = r0L, i;
    LoadOverlay(1, 0);
    bank_dir = r1L;
    LoadOverlay(2, 0);
    bank_ui = r1L;
    LoadOverlay(3, 0);
    bank_dlg = r1L;
    LoadOverlay(4, 0);
    bank_win = r1L;
    LoadOverlay(5, 0);
    bank_pack = r1L;
    LoadOverlay(6, 0);
    bank_icons = r1L;
    LoadOverlay(7, 0);
    bank_expr = r1L;
    for (i = 0; i < 3; ++i) {
        LoadOverlay(8 + i, 0);
        bank_img[i] = r1L;
    }
    LoadOverlay(11, 0);
    bank_mac = r1L;
#ifdef ASM_TEST
    LoadOverlay(12, 0);
    bank_test = r1L;
#endif
    bank_errs = BankAlloc(1);
    appBank = bank_ui;
    RAMB = bank_ui;
    ui_main(opts);
    return 0;
}

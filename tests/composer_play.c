/* gate composer (DECISIONS V217, V218): Veranda Composer's test build
   (apps/composer, make test: CO_TEST). CO.TST in the top folder names the
   session:
     spike  (Stage 0, real time, the emulator's GIF recorder waiting) the
            presets captured twice (the same bytes), the KC table against
            the ROM's notecon_midi2fm; a note-on's and a patch's cost; a
            4-bar phrase (FM bass, chords, drums) played at 120 BPM from
            the 60 Hz tick, then from VERA's line interrupt 4 times a frame
            (intFirstVector): each one's cycles and gaps; the piano roll
            drawn whole, a row, a card row moved (CopyRect); the playhead's
            sprites over the roll (GIF frame 1), hidden while a menu is
            open (frame 2), back after (frame 3); quit
   Every engine event is logged ("CO EV kind channel note frame": 1 a
   key-on, 2 a key-off; the frame in 4 hexadecimal digits) and the steps;
   the session ends with "CO END" and dump.bin.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/composer/co.h"

#define UI(f) (far_bank = ui_bank, far_call(f))

extern char t_session[];
extern char t_arg[];
void __fastcall__ t_read(const char *name);
void __fastcall__ snap(const char *name);
void __fastcall__ t_end(const char *pfx);
void __fastcall__ term_play(const void *script);

extern unsigned long t_cyc_max, t_cyc_sum, t_ticks, t_gap_max;
extern unsigned char t_log[], t_log_head, t_fresh, t_lines;
extern unsigned char t_logh[], t_loga[];
void eng_line_on(void);
void eng_line_off(void);
void __fastcall__ t_noteon(unsigned char t, unsigned char pitch);
void presets_capture(void);
void t_play_toggle(void);
void t_view(void);
void t_key(void);
void t_quit(void);
void t_dark(void);
extern unsigned int barx[], barl[];

static unsigned char step, tail, ses, eng4;
static unsigned int t0;
static char ln[64];                     /* (t_say's: below $A000 is not needed) */
#define S_SPIKE 1
#define S_MAIN  2
#define S_UI    3
#define S_WAV   4
#define S_DOC   5
#define S_SMP   6
#define S_WAVS  7
#define S_BG    8
#define S_REG   9
#define S_REC   10
#define S_DLG   11
#define S_PERF  12
#define S_QUIT  13
#define S_UNDO  14
#define S_SEL   15
#define S_PSG   16                      /* (V660-) composer_test5.c's */
void smp_test(void), t2_tick(void), t3_tick(void), t5_tick(void);

/* (V244) the overlays' BSS cleared at the start: 64 bytes of this one's
   (never written before this) all 0 (V662: composer_test2.c's before, now
   loaded later) */
static unsigned char zchk[64];
static void bss_check(void)
{
    unsigned char i, n = 0;
    for (i = 0; i < 64; ++i)
        n += zchk[i] != 0;
    t_saynum("CO BSS NONZERO ", n);
}

unsigned long t_cycles(void)
{
    unsigned long v;
    unsigned char *p = (unsigned char *)&v;
    p[0] = *(volatile unsigned char *)0x9FB8;
    p[1] = *(volatile unsigned char *)0x9FB9;
    p[2] = *(volatile unsigned char *)0x9FBA;
    p[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}

static char *hex2(char *p, unsigned char v)
{
    static const char hx[] = "0123456789ABCDEF";
    *p++ = hx[v >> 4];
    *p++ = hx[v & 15];
    *p = 0;
    return p;
}

/* the engine's events since the last call */
static void drain(void)
{
    unsigned char i, *e;
    char *p;
    while (tail != t_log_head) {
        i = tail;
        tail = (unsigned char)((tail + 1) & 31);
        e = t_log + (i << 2);
        strcpy(ln, "CO EV ");
        p = hex2(ln + 6, e[0]);
        *p++ = ' ';
        p = hex2(p, e[1]);
        *p++ = ' ';
        p = hex2(p, e[2]);
        *p++ = ' ';
        p = hex2(p, t_logh[i]);
        p = hex2(p, e[3]);
        if (e[0] == 1) {
            *p++ = ' ';
            hex2(p, t_loga[i]);
        }
        t_say(ln);
    }
}

static unsigned int now(void) { return e_ticks; }

#ifdef CO_SPIKE
static void add(unsigned char t, unsigned int tick, unsigned int dur, unsigned char pitch, unsigned char vel)
{
    nb.tick = tick;
    nb.dur = dur;
    nb.pitch = pitch;
    nb.vel = vel;
    nb.flags = nb.spare = 0;
    mdl_insert(t);
}
#endif

#ifdef CO_SPIKE
/* the spike's phrase: 4 bars of 4/4, a bass in eighths, chords a half
   note each, kick, snare and hats */
static void phrase(void)
{
    static const unsigned char roots[4] = { 45, 41, 36, 43 };   /* A F C G */
    static const unsigned char third[4] = { 4, 3, 4, 4 };
    unsigned char b, i;
    unsigned int t;
    song.bars = 4;
    song.beats = 4;
    song.bpm = 120;
    song_apply();
    for (b = 0; b < 4; ++b) {
        t = b * 384;
        for (i = 0; i < 8; ++i)
            add(1, t + i * 48, 40, roots[b] - (b == 0 ? 0 : 0), 100);
        for (i = 0; i < 2; ++i) {
            add(2, t + i * 192, 180, roots[b] + 24, 90);
            add(2, t + i * 192, 180, roots[b] + 24 + third[b] - (b == 0 || b == 1 ? 1 : 0), 90);
            add(2, t + i * 192, 180, roots[b] + 31, 90);
        }
        for (i = 0; i < 4; ++i)
            add(0, t + i * 96, 24, i & 1 ? 38 : 36, 120);
        for (i = 0; i < 8; ++i)
            add(0, t + i * 48, 24, 42, 80);
    }
}

static unsigned int crc16(unsigned int off, unsigned int n)
{
    unsigned char b[64];
    unsigned int c = 0xFFFF;
    unsigned char k, i;
    while (n) {
        k = n > 64 ? 64 : (unsigned char)n;
        pre_peek(b, off, k);
        for (i = 0; i < k; ++i) {
            unsigned char j;
            c ^= (unsigned int)b[i] << 8;
            for (j = 0; j < 8; ++j)
                c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
        }
        off += k;
        n -= k;
    }
    return c;
}

static unsigned long cyc_zero;

static unsigned long measure_noteon(unsigned char t, unsigned char p)
{
    unsigned long a, b;
    asm("sei");
    a = t_cycles();
    t_noteon(t, p);
    b = t_cycles();
    asm("cli");
    return b - a - cyc_zero;
}

#endif
static void stats(const char *name)
{
    t_saynum(name, 0);
    t_saynum("CO CYC MAX ", t_cyc_max);
    t_saynum("CO CYC SUM ", t_cyc_sum);
    t_saynum("CO CYC TICKS ", t_ticks);
    t_saynum("CO GAP MAX ", t_gap_max);
    t_cyc_max = t_cyc_sum = t_ticks = t_gap_max = 0;
    t_fresh = 1;
}

#ifdef CO_SPIKE
/* the script player's scripts: frame, x, y | flags << 8 */
#pragma bss-name (push, "BSS")
static unsigned int menu_open[9], menu_close[9];       /* (the interrupt's player reads them: main RAM) */
#pragma bss-name (pop)

#endif
void co_test_start(void)
{
    step = 0;
    ses = 0;
    t_read("CO.TST");
    t_say2("CO SESSION ", t_session);
    bss_check();
    tail = t_log_head;
    t0 = now();
    if (!strcmp(t_session, "spike"))
        ses = S_SPIKE;
    else if (!strcmp(t_session, "main"))
        ses = S_MAIN;
    else if (!strcmp(t_session, "ui"))
        ses = S_UI;
    else if (!strcmp(t_session, "wav"))
        ses = S_WAV;
    else if (!strcmp(t_session, "doc"))
        ses = S_DOC;
    else if (!strcmp(t_session, "smp"))
        ses = S_SMP;
    else if (!strcmp(t_session, "wavs"))
        ses = S_WAVS;
    else if (!strcmp(t_session, "bg"))
        ses = S_BG;
    else if (!strcmp(t_session, "reg"))
        ses = S_REG;
    else if (!strcmp(t_session, "rec"))
        ses = S_REC;
    else if (!memcmp(t_session, "dlg", 3))
        ses = S_DLG;
    else if (!strcmp(t_session, "perf"))
        ses = S_PERF;
    else if (!strcmp(t_session, "quit"))
        ses = S_QUIT;
    else if (!memcmp(t_session, "undo", 4))
        ses = S_UNDO;
    else if (!strcmp(t_session, "sel"))
        ses = S_SEL;
    else if (!strcmp(t_session, "psg"))
        ses = S_PSG;
    else if (!strcmp(t_session, "midi"))
        ses = S_PSG + 1;
    else if (!strcmp(t_session, "edit"))
        ses = S_PSG + 2;
    else if (!strcmp(t_session, "rec2"))
        ses = S_PSG + 3;
    t_load(ses == S_MAIN ? 0 : ses == S_PERF || ses >= S_PSG ? 3 : 1);   /* (V662) */
    step = 0;
}

void co_test_quit(void)
{
    t_saynum("CO HOOK QUIT ", *(volatile unsigned int *)0x032E);
    drain();
    t_saynum("CO VOICES ON ", eng_voices_on());
    if (ses == S_WAV || ses == S_WAVS)                   /* (the test desktop records the silence, then stops) */
        return;
    t_end("CO");
}

#ifdef CO_SPIKE
static void gif(void)
{
    *(volatile unsigned char *)0x9FB5 = 1;
    t_say("CO GIF");
}

#endif
static unsigned char waited(unsigned int n) { return (unsigned int)(now() - t0) >= n; }
static void next(void) { ++step; t0 = now(); }

#ifdef CO_SPIKE
static void stats(const char *name);
static void spike(void)
{
    unsigned int a, b;
    unsigned char i, bad;
    unsigned long c0, c1;
    switch (step) {
    case 0:
        if (!waited(30))
            return;
        a = crc16(0, 26 * 128);
        b = crc16(0x1000, 28 * NDRUM);
        t_saynum("CO CAP GM ", a);
        t_saynum("CO CAP DRUM ", b);
        far_bank = snd_bank;
        far_call(presets_capture);
        t_saynum("CO CAP2 GM ", crc16(0, 26 * 128));
        t_saynum("CO CAP2 DRUM ", crc16(0x1000, 28 * NDRUM));
        pre_peek(fbuf, 0, 26);
        strcpy(ln, "CO PATCH0 ");
        for (i = 0; i < 26; ++i)
            hex2(ln + 10 + 2 * i, fbuf[i]);
        t_say(ln);
        for (bad = 0, i = 13; i <= 108; ++i)
            if (eng_kc_rom(i) != kc_tab[i]) {
                ++bad;
                t_saynum("CO KC DIFF ", i);
                t_saynum("CO KC ROM ", eng_kc_rom(i));
            }
        t_saynum("CO KC BAD ", bad);
        /* a note-on's cost: the counter's own first */
        asm("sei");
        c0 = t_cycles();
        c1 = t_cycles();
        asm("cli");
        cyc_zero = c1 - c0;
        eng_patch_gone(2);
        t_saynum("CO COST NOTEON LOAD ", measure_noteon(2, 60));
        eng_stop();
        t_saynum("CO COST NOTEON ", measure_noteon(2, 62));
        eng_stop();
        eng_patch_gone(0);
        t_saynum("CO COST DRUM LOAD ", measure_noteon(0, 36));
        eng_stop();
        phrase();
        t_a = V_ROLL;
        UI(t_view);
        tail = t_log_head;
        stats("CO STATS START ");
        UI(t_play_toggle);
        next();
        break;
    case 1:                             /* 60 Hz: 2 rounds of the loop (16 s at 120 BPM) ... */
        drain();
        if (!waited(120))
            return;
        gif();                          /* (frame 1: the playhead over the roll) */
        next();
        break;
    case 2:
        drain();
        if (!waited(10))
            return;
        menu_open[0] = 0;
        menu_open[1] = barx[3];
        menu_open[2] = 6 | 0x100;
        menu_open[3] = 3;
        menu_open[4] = barx[3];
        menu_open[5] = 6;
        menu_open[6] = menu_open[7] = menu_open[8] = 0xFFFF;
        term_play(menu_open);
        next();
        break;
    case 3:
        drain();
        if (!waited(40))
            return;
        t_saynum("CO MENU ", menuNumber);
        gif();                          /* (frame 2: a menu open: no playhead) */
        menu_close[0] = 0;
        menu_close[1] = 320;
        menu_close[2] = (470 & 0xFF) | 0x4100;
        menu_close[3] = 3;
        menu_close[4] = 320;
        menu_close[5] = (470 & 0xFF) | 0x4000;
        menu_close[6] = menu_close[7] = menu_close[8] = 0xFFFF;
        term_play(menu_close);
        next();
        break;
    case 4:
        drain();
        if (menuNumber) {
            if (waited(30))
                GotoFirstMenu();
            return;
        }
        if (!waited(60))
            return;
        t_saynum("CO MENU ", menuNumber);
        gif();                          /* (frame 3: closed, the playhead back) */
        next();
        break;
    case 5:
        drain();
        if (!waited(840))
            return;
        stats("CO STATS 60HZ ");
        /* the line interrupt, 4 a frame: a quarter of the step */
        asm("sei");
        e_step >>= 2;
        asm("cli");
        eng_line_on();
        next();
        break;
    case 6:
        drain();
        if (!waited(4 * 600))           /* (e_ticks counts the line's ticks now) */
            return;
        eng_line_off();
        stats("CO STATS LINE ");
        eng_tempo(song.bpm);
        UI(t_play_toggle);
        drain();
        /* drawing: the roll whole, a row, a card row moved */
        c0 = t_cycles();
        ROLL(roll_draw);
        c1 = t_cycles();
        t_saynum("CO DRAW ROLL ", c1 - c0);
        c0 = t_cycles();
        CopyRect(6, 72, 64, 312, 6, 56);
        c1 = t_cycles();
        t_saynum("CO DRAW MOVE ", c1 - c0);
        c0 = t_cycles();
        ROLL(roll_draw);
        c1 = t_cycles();
        t_saynum("CO DRAW ROLL2 ", c1 - c0);
#ifdef CO_PROF
        gr_x = 6; gr_w = 72; gr_y = 56;
        asm("sei");
        c0 = t_cycles();
        co_rows(rb);
        c1 = t_cycles();
        asm("cli");
        t_saynum("CO PROF CO_ROWS ", c1 - c0);
        asm("sei");
        c0 = t_cycles();
        memcpy(rb, gt, 576);
        c1 = t_cycles();
        asm("cli");
        t_saynum("CO PROF MEMCPY ", c1 - c0);
        c0 = t_cycles();
        for (i = 0; i < 10; ++i)
            ROLL(roll_draw);
        c1 = t_cycles();
        t_saynum("CO PROF 10 DRAWS ", c1 - c0);
        {
            extern unsigned long prof[8];
            for (i = 1; i < 8; ++i)
                t_saynum("CO PROF ", prof[i] - prof[i - 1]);
        }
#endif
        snap("ROLL.RAW");
        next();
        break;
    case 7:
        if (!waited(10))
            return;
        UI(t_quit);
        break;
    }
}


#endif
#pragma bss-name (push, "BSS")
#ifdef CO_SPIKE
unsigned int script[15];                /* (the spike's build: the other sessions' scripts not run) */
#else
unsigned int script[3 * 64];           /* (composer_test2.c's too) */
#endif
#pragma bss-name (pop)
#ifndef CO_SPIKE                        /* (the spike's build: its session only, V234: the room) */
/*---------------------------------------------------------------
  Stage 1's sessions
 ---------------------------------------------------------------*/
void t_save_as(void);
void t_open(void);
void t_roll_view(void);
void t_roll_tool(void);
void t_drum_toggle(void);
void t_snd_pick(void), t_snd_use(void), t_mix_vol(void);
void t_length(void);
void t_loop(void);
void t_aside(void);
#define FILE6(f) (far_bank = file_bank, far_call(f))

static unsigned int rng = 0xACE1;
static unsigned int rnd(void)
{
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return rng;
}

/* (the kernel reads names below $A000: this overlay's are copied) */
static void to_documents(void)
{
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
}

static void open_doc(const char *n)
{
    strcpy(fname, n);
    FILE6(t_open);
}

static void save_doc(const char *n)
{
    strcpy(fname, n);
    FILE6(t_save_as);
}

/* (V233) song n exported as z */
static void zsm_test(const char *n, const char *z)
{
    open_doc(n);
    strcpy(fname, z);
    far_bank = regd_bank;
    far_call(zsm_write);
    tail = t_log_head;                  /* (the engine's events while it rendered not logged) */
    t_say2("CO ZSM DONE ", z);
}

static void play_from_start(void)
{
    eng_stop();
    eng_silence();
    drain();
    t_say("CO ENGINE START");
    UI(t_play_toggle);
}

static void voices_logged(void)
{
    t_saynum("CO VOICES ON ", eng_voices_on());
}

/* the model: 2000 edits from rnd() on track 1, as tests/check_composer.py
   replays them */
static void model(void)
{
    unsigned int k, i, n, len = e_len;
    unsigned char op, j;
    rng = 0xACE1;
    for (k = 0; k < 2000; ++k) {
        n = mdl_count(1);
        op = (unsigned char)(rnd() & 7);
        if (op < 4) {
            nb.tick = rnd() % len;
            nb.dur = 1 + rnd() % 96;
            if (nb.tick + nb.dur > len)
                nb.dur = len - nb.tick;
            nb.pitch = (unsigned char)(36 + rnd() % 48);
            nb.vel = (unsigned char)(1 + rnd() % 127);
            nb.flags = nb.spare = 0;
            mdl_insert(1);
        } else if (!n)
            continue;
        else if (op == 4)
            mdl_delete(1, rnd() % n);
        else if (op == 5) {
            i = rnd() % n;
            mdl_get(1, i);
            nb.dur = 1 + rnd() % 200;
            if (nb.tick + nb.dur > len)
                nb.dur = len - nb.tick;
            mdl_put(1, i);
        } else if (op == 6) {
            mdl_sel_none(1);
            i = rnd() % n;
            mdl_get(1, i);
            nb.flags |= NF_SEL;
            mdl_put(1, i);
            {
                int dt = (int)(rnd() % 97) - 48;
                signed char dp = (signed char)(rnd() % 13) - 6;
                mdl_sel_move(1, dt, dp);
            }
        } else {
            mdl_sel_none(1);
            for (j = 0; j < 3; ++j) {
                i = rnd() % n;
                mdl_get(1, i);
                nb.flags |= NF_SEL;
                mdl_put(1, i);
            }
            mdl_sel_del(1);
        }
    }
    mdl_sel_none(1);
    t_saynum("CO MODEL NOTES ", mdl_count(1));
}

static void session_main(void)
{
    unsigned int i;
    switch (step) {
    case 0:
        if (!waited(20))
            return;
        to_documents();
        open_doc("ENG1.VCS");
        play_from_start();
        next();
        break;
    case 1:                             /* ENG1: twice round and some */
        drain();
        if (!waited(560))
            return;
        UI(t_play_toggle);
        drain();
        voices_logged();
        t_say("CO ENGINE END");
        open_doc("ENG2.VCS");
        play_from_start();
        next();
        break;
    case 2:                             /* ENG2: it stops by itself */
        drain();
        if (!waited(260))
            return;
        t_saynum("CO RUNNING NOW ", e_run);
        drain();
        voices_logged();
        t_say("CO ENGINE END");
        open_doc("ENG3.VCS");
        play_from_start();
        next();
        break;
    case 3:
        drain();
        if (!waited(200))
            return;
        UI(t_play_toggle);
        drain();
        voices_logged();
        t_say("CO ENGINE END");
        /* (V222, V223) ENG4: the velocities' levels, the kit's rows, the
           swing, Tone's octave and flat velocity, the loop's start */
        open_doc("ENG4.VCS");
        play_from_start();
        eng4 = 1;
        next();
        break;
    case 4:
        drain();
        if (eng4) {
            if (!waited(700))
                return;
            UI(t_play_toggle);
            drain();
            voices_logged();
            t_say("CO ENGINE END");
            if (eng4 == 1) {            /* (V229) ENG5: the drums' repeats, flams, choke */
                open_doc("ENG5.VCS");
                play_from_start();
                eng4 = 2;
                t0 = now() - 300;
                return;
            }
            eng4 = 0;
            /* (V233) File > Export ZSM: three of them, read by the host
               and played by MIDI Player */
            zsm_test("ENG1.VCS", "ENG1.ZSM");
            zsm_test("ENG4.VCS", "ENG4.ZSM");
            zsm_test("ENG5.VCS", "ENG5.ZSM");
            zsm_test("ZSMS.VCS", "ZSMS.ZSM");
            zsm_test("SMP.VCS", "SMP.ZSM");
            /* edits while playing: ENG1 again, track 2 changed every few frames */
            open_doc("ENG1.VCS");
            stats("CO STATS START ");
            play_from_start();
            t0 = now();
            return;
        }
        if (now() - t0 > 400) {
            UI(t_play_toggle);
            drain();
            voices_logged();
            t_say("CO EDITPLAY END");
            stats("CO STATS EDITPLAY ");
            next();
            return;
        }
        if ((now() - t0) % 7 == 0) {
            nb.tick = rnd() % e_len;
            nb.dur = 1 + rnd() % 200;
            if (nb.tick + nb.dur > e_len)
                nb.dur = e_len - nb.tick;
            nb.pitch = (unsigned char)(50 + rnd() % 20);
            nb.vel = 100;
            nb.flags = nb.spare = 0;
            mdl_insert(2);
        } else if ((now() - t0) % 11 == 0 && mdl_count(2))
            mdl_delete(2, rnd() % mdl_count(2));
        break;
    case 5:
        /* the model */
        t_a = 2;
        t_b = 4;
        UI(t_length);
        for (i = 0; i < 1; ++i)
            mdl_clear(1);
        model();
        save_doc("MODEL.VCS");
        /* files: saved, opened, saved again; the .bak */
        open_doc("ENG1.VCS");
        save_doc("A.VCS");
        open_doc("A.VCS");
        save_doc("B.VCS");
        save_doc("A.VCS");
        open_doc("ENG4.VCS");                   /* (1.1: the kit, the swing, Tone, the loop's start) */
        save_doc("C.VCS");
        /* (V640) the longest name the Save box takes (63 characters with
           .vcs): saved, opened, saved again as D.VCS (before V640 its
           rename command was cut and it never saved) */
        open_doc("A.VCS");
        save_doc("A song saved under the longest name that the Save box takes.vcs");
        open_doc("A song saved under the longest name that the Save box takes.vcs");
        save_doc("D.VCS");
        open_doc("CRC.VCS");
        open_doc("V2.VCS");
        open_doc("VEL.VCS");            /* (V254) */
        open_doc("REGB.VCS");
        open_doc("UNK.VCS");
        t_saynum("CO UNK NOTES ", mdl_count(1));
        open_doc("NONE.VCS");
        next();
        break;
    case 6:
        if (!waited(20))
            return;
        /* Alt+Tab while playing */
        open_doc("ENG1.VCS");
        play_from_start();
        next();
        break;
    case 7:
        drain();
        if (!waited(60))
            return;
        t_say("CO ASIDE NOW");
        UI(t_aside);
        next();
        break;
    case 8:                             /* (back: the switcher brought it back) */
        drain();
        if (!waited(30))
            return;
        voices_logged();
        t_saynum("CO RUNNING NOW ", e_run);
        UI(t_quit);
        break;
    }
}

/* the ui session: the pointer and keys through term_play */
static unsigned char sn;
static unsigned int sf;

static void s_at(unsigned int dt, unsigned int x, unsigned int y, unsigned char button)
{
    sf += dt;
    script[3 * sn] = sf;
    script[3 * sn + 1] = x;
    script[3 * sn + 2] = (y & 0xFF) | (y > 255 ? 0x4000 : 0) | (button ? 0x100 : 0);
    ++sn;
}

static void s_click(unsigned int x, unsigned int y)
{
    s_at(40, x, y, 0);
    s_at(4, x, y, 1);
    s_at(6, x, y, 0);
}

static void s_mods(unsigned char m)
{
    sf += 4;
    script[3 * sn] = sf;
    script[3 * sn + 1] = m;
    script[3 * sn + 2] = 0x0800;
    ++sn;
}

static void s_end(void)
{
    script[3 * sn] = script[3 * sn + 1] = script[3 * sn + 2] = 0xFFFF;
    t_saynum("CO SCRIPT FRAMES ", sf);
}

#define GXP(c) (48 + 8 * (c) + 3)
#define GYP(r) (96 + 8 * (r) + 4)

static void roll_script(void)
{
    static const unsigned char cols[8] = { 0, 4, 8, 12, 16, 20, 24, 28 };
    static const unsigned char rows[8] = { 12, 10, 8, 7, 5, 3, 1, 0 };
    unsigned char i;
    sn = 0;
    sf = 0;
    for (i = 0; i < 8; ++i)
        s_click(GXP(cols[i]), GYP(rows[i]));
    /* the first note's right edge dragged to column 3: 4 sixteenths */
    s_at(40, 48 + 6, GYP(12), 0);
    s_at(4, 48 + 6, GYP(12), 1);
    s_at(10, GXP(2), GYP(12), 1);
    s_at(10, GXP(3), GYP(12), 1);
    s_at(10, GXP(3), GYP(12), 0);
    /* the second note moved two sixteenths later and two semitones down */
    s_at(40, GXP(4), GYP(10), 0);
    s_at(4, GXP(4), GYP(10), 1);
    s_at(10, GXP(5), GYP(11), 1);
    s_at(10, GXP(6), GYP(12), 1);
    s_at(10, GXP(6), GYP(12), 0);
    /* Erase, then the third note */
    s_click(286, 56);
    s_click(GXP(8), GYP(8));
    /* (V220) the velocity lane: the note at column 12's stalk dragged to
       the top (127); then Ramp (its button), brushed from column 16 at
       velocity 40 to column 28 at 119 */
    s_at(40, 48 + 12 * 8 + 3, 399, 0);
    s_at(4, 48 + 12 * 8 + 3, 399, 1);
    s_at(8, 48 + 12 * 8 + 3, 392, 1);
    s_at(8, 48 + 12 * 8 + 3, 386, 1);
    s_at(8, 48 + 12 * 8 + 3, 386, 0);
    s_click(350, 56);
    s_at(40, 48 + 16 * 8 + 3, 420, 0);
    s_at(4, 48 + 16 * 8 + 3, 420, 1);
    s_at(8, 48 + 22 * 8 + 3, 405, 1);
    s_at(8, 48 + 28 * 8 + 3, 389, 1);
    s_at(8, 48 + 28 * 8 + 3, 389, 0);
    s_end();
}

static void drum_script(void)
{
    static const unsigned char rr[10] = { 0, 0, 0, 0, 1, 1, 2, 2, 2, 7 };
    static const unsigned char ss[10] = { 0, 4, 8, 12, 4, 12, 0, 2, 6, 0 };
    unsigned char i, s;
    unsigned int x, y;
    sn = 0;
    sf = 0;
    for (i = 0; i < 10; ++i) {
        s = ss[i];
        s_click((22 + 3 * s + s / 4) * 8 + 12, (12 + 3 * rr[i]) * 8 + 12);
    }
    /* (V222) the snare's step 5 dragged up 10 pixels: its velocity 100 + 20 */
    x = (22 + 12 + 1) * 8 + 12;
    y = (12 + 3) * 8 + 12;
    s_at(40, x, y, 0);
    s_at(4, x, y, 1);
    s_at(8, x, y - 5, 1);
    s_at(8, x, y - 10, 1);
    s_at(8, x, y - 10, 0);
    /* the velocity lane (the snare chosen): step 13's bar set to 63 */
    x = (22 + 36 + 3) * 8 + 12;
    s_at(40, x, 331, 0);
    s_at(4, x, 331, 1);
    s_at(8, x, 331, 1);
    s_at(8, x, 331, 0);
    /* (V229) Shift and a click: the kick's step 1 three hits; Alt and a
       click: a flam on the snare's step 5 */
    s_mods(1);
    s_click(188, 108);
    s_click(188, 108);
    s_mods(2);                          /* (the ROM's shflag: 2 Alt) */
    s_click(292, 132);
    s_mods(0);
    s_end();
}

void ft_check(void), tempo_check(void);

#ifndef CO_SPIKE
/* (V226) the regions by the pointer on Tracks (4 bars: a beat a card,
   bar k at x 144 + 32 k; the Bass lane's middle y 112) */
static void s_drag(unsigned int x0, unsigned int x1, unsigned int y)
{
    s_at(40, x0, y, 0);
    s_at(4, x0, y, 1);
    s_at(8, (x0 + x1) / 2, y, 1);
    s_at(8, x1, y, 1);
    s_at(8, x1, y, 0);
}

static void session_reg(void)
{
    switch (step) {
    case 0:
        if (!waited(20))
            return;
        to_documents();
        open_doc("REG.VCS");
        t_a = V_TRACKS;
        UI(t_view);
        sn = sf = 0;
        s_mods(1);                      /* Shift: region A copied to bar 3 (linked) */
        s_drag(150, 214, 112);
        s_mods(0);
        s_drag(150, 182, 112);          /* A moved to bar 2 */
        s_end();
        term_play(script);
        next();
        break;
    case 1:
        if (now() - t0 == 118) {        /* (V290) the main loop busy over the move's press (a long drawing): its place kept */
            unsigned int f = now();
            while (now() - f < 30)      /* (the press, the moves and the release all while busy) */
                ;
        }
        if (!waited(sf + 40))
            return;
        mdl_get(1, 0);                  /* (an edit in A: its first note's velocity; the copy follows) */
        nb.vel = 50;
        mdl_put(1, 0);
        co_edited(1);
        sn = sf = 0;
        s_drag(238, 222, 112);          /* the copy's end 2 beats earlier */
        s_drag(145, 176, 50);           /* the cycle band's start to bar 2 ... */
        s_drag(271, 240, 50);           /* ... its end to bar 4's start */
        s_end();
        term_play(script);
        next();
        break;
    case 2:
        if (!waited(sf + 40))
            return;
        snap("REGARR.RAW");
        save_doc("REG2.VCS");
        UI(t_quit);
        break;
    }
}

#endif
static void session_ui(void)
{
    unsigned char i;
    switch (step) {
    case 0:
        if (!waited(20))
            return;
        far_bank = test2_bank;
        far_call(ft_check);
        UI(ui_redraw);
        far_bank = test2_bank;
        far_call(tempo_check);
        snap("ARR.RAW");
        t_a = V_ROLL;
        UI(t_view);
        t_a = 72;                       /* (C5 at the top, 1/16 a card, from the start, snap 1/16) */
        t_b = 1;
        t_c = 2;
        t_w = 0;
        far_bank = roll_bank;
        far_call(t_roll_view);
        ROLL(roll_draw);
        roll_script();
        term_play(script);
        next();
        break;
    case 1:
        if (!waited(sf + 60))
            return;
        snap("ROLL.RAW");
        t_a = V_DRUMS;
        UI(t_view);
        drum_script();
        term_play(script);
        next();
        break;
    case 2:
        if (!waited(sf + 60))
            return;
        snap("DRUMS.RAW");
        /* (V221) Sounds: the bass track's sound picked and used */
        cur_t = 1;
        t_a = V_SOUNDS;
        UI(t_view);
        t_a = 33;
        far_bank = snd_bank;
        far_call(t_snd_pick);
        far_bank = snd_bank;
        far_call(t_snd_use);
        far_bank = snd_bank;
        far_call(snd_draw);
        snap("SOUNDS.RAW");
        /* (V231) the Mixer: Keys' fader to 9, the master's to 12 */
        t_a = V_MIXER;
        UI(t_view);
        t_a = 2;
        t_b = 9;
        far_bank = mix_bank;
        far_call(t_mix_vol);
        t_a = NT;
        t_b = 12;
        far_bank = mix_bank;
        far_call(t_mix_vol);
        snap("MIXER.RAW");
        t_a = V_TRACKS;
        UI(t_view);
        snap("ARR2.RAW");
        t_a = 1;
        UI(t_dark);
        snap("DARKARR.RAW");
        t_a = V_ROLL;
        UI(t_view);
        snap("DARKROLL.RAW");
        t_a = V_DRUMS;
        UI(t_view);
        snap("DARKDRUM.RAW");
        i = drow_cur;                   /* a hat row chosen: its choke group shown */
        drow_cur = 2;
        t_a = 1;
        UI(t_dark);                     /* (drawn again: the row chosen) */
        snap("DARKHATS.RAW");
        t_a = 0;
        UI(t_dark);
        snap("HATS.RAW");
        drow_cur = i;
        t_a = 1;
        UI(t_dark);
        t_a = V_SOUNDS;
        UI(t_view);
        snap("DARKSND.RAW");
        t_a = V_MIXER;
        UI(t_view);
        snap("DARKMIX.RAW");
        t_a = 0;
        UI(t_dark);
        to_documents();
        save_doc("UI.VCS");
        /* (V232) File > New: the templates; Electronic chosen, saved */
        FILE6(file_new);
        UI(ui_redraw);
        snap("TPL.RAW");
        t_a = 1;
        UI(t_dark);
        snap("DARKTPL.RAW");
        t_a = 0;
        UI(t_dark);
        ev_x = (4 + 2 * 19) * 8 + 40;
        ev_y = 20 * 8;
        ev_mods = 0;
        far_bank = mix_bank;
        far_call(tpl_press);
        save_doc("TPL.VCS");
        /* (V330) a 72-bar song on Tracks: its twin with no notes, then
           the song itself while it plays (its notes and bar lines at x
           512-623 had been drawn 512 pixels left, over the headers) */
        open_doc("LONGE.VCS");
        t_a = V_TRACKS;
        UI(t_view);
        snap("LONGE.RAW");
        open_doc("LONG.VCS");
        t_a = V_TRACKS;
        UI(t_view);
        play_from_start();
        next();
        break;
    case 3:
        drain();
        if (!waited(90))
            return;
        snap("LONG.RAW");
        /* (V331) the display at bar 100, beat 2 (the engine held off while
           it is drawn): three digits of the bar */
        __asm__("sei");
        e_now = 99u * 384 + 96;
        far_bank = pics_bank;
        far_call(disp_force);
        __asm__("cli");
        snap("BAR100.RAW");
        UI(t_play_toggle);
        drain();
        UI(t_quit);
        break;
    }
}

/* real time: sound while playing, silence while stopped and after the quit */
static void session_wav(void)
{
    switch (step) {
    case 0:
        if (!waited(20))
            return;
        to_documents();
        open_doc(ses == S_WAVS ? "SMP.VCS" : "ENG1.VCS");
        *(volatile unsigned char *)0x9FB6 = 1;
        t_saynum("CO WAV START ", now());
        UI(t_play_toggle);
        next();
        break;
    case 1:
        if (!waited(150))
            return;
        UI(t_play_toggle);
        t_saynum("CO WAV STOP ", now());
        next();
        break;
    case 2:
        if (!waited(90))
            return;
        t_saynum("CO WAV QUIT ", now());
        UI(t_quit);
        break;
    }
}

#endif

void co_test_tick(void)
{
#ifdef CO_SPIKE
    if (ses == S_SPIKE)
        spike();
#else
    switch (ses) {
    case S_MAIN: session_main(); break;
    case S_UI: session_ui(); break;
    case S_WAV: session_wav(); break;
    case S_WAVS: session_wav(); break;
#ifndef CO_SPIKE
    case S_REG: session_reg(); break;
    default:                            /* (V234-) the sessions of composer_test2.c */
        tail = t_log_head;              /* (the engine's events not logged) */
        if (ses >= S_REC && waited(20)) {
            t_c = ses;
            far_bank = ses >= S_PSG ? test3_bank : test2_bank;  /* (V660: composer_test3.c's t3_tick in test2's) */
            far_call(ses >= S_PSG ? t5_tick : ses >= S_PERF && ses != S_SEL ? t3_tick : t2_tick);
        }
        break;
#endif
    case S_BG:                          /* (V225) the BLAST GRID songs: each played 600 frames */
        drain();
        if (!step) {
            if (!waited(20))
                return;
            to_documents();
        } else if (!waited(600))
            return;
        if (step) {
            UI(t_play_toggle);
            drain();
            t_say("CO ENGINE END");
        }
        if (step == 14) {
            UI(t_quit);
            return;
        }
        strcpy(sb, "BG");
        ui_num(sb + 2, step);
        strcat(sb, ".VCS");
        open_doc(sb);
        t_saynum("CO BG NOTES ", mdl_total);
        if (step == 1) {                /* (World 1's regions on Tracks, light and dark) */
            snap("BGARR.RAW");
            t_a = 1;
            UI(t_dark);
            snap("BGDARK.RAW");
            t_a = 0;
            UI(t_dark);
        }
        play_from_start();
        next();
        break;
    case S_SMP:
        if (!waited(20))
            return;
        far_bank = test2_bank;
        far_call(smp_test);
        UI(t_quit);
        break;
    case S_DOC:
        if (!step) {
            t_saynum("CO DOC NOTES ", mdl_total);
            t_say2("CO DOC NAME ", docname);
            t_say2("CO DOC DIR ", (const char *)curDirName);
            step = 1;
            t0 = now();
        } else if (waited(20))
            UI(t_quit);
        break;
    }
#endif
}

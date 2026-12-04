/* gate composer (DECISIONS V660-V669): Veranda Composer's test build, its
   fourth driver (its own overlay after composer_test2.c's): the sessions
     psg   PSG.VCS (FM kick and bass, three PSG tracks) played from its
           start for 400 frames: the engine's events (FM and PSG) and the
           PSG's registers every second frame (the voices' volumes as VERA
           has them); stopped: every voice free after the release; saved
           as PSG2.VCS (the same bytes); exported as PSG.ZSM; W1.VCS (an
           older .VCS, 1.2) opened; PSG.VCS played again with 16 voices (as
           with the system sounds off); the Sounds view's PSG sounds, the
           Mixer and Tone on a PSG track (PSGSND, PSGMIX, PSGTONE)
     midi  (V662, V663) MIDI export and import (session_midi)
     edit  (V664, V665) a range of drum steps, a region to another track (session_edit)
     rec2  (V668) takes on two tracks in turn: no solo or mute set (session_rec2)
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/composer/co.h"
#include <vralert.h>

#define UI(f) (far_bank = ui_bank, far_call(f))
void __fastcall__ snap(const char *name);
void t_view(void), t_play_toggle(void), t_quit(void), t_open(void), t_save_as(void);
extern unsigned char t_log[], t_log_head, t_logh[], t_loga[];

static unsigned char step, tail;
static unsigned int t0;
#define ln sb                           /* (a string for the kernel: main RAM) */

static unsigned char waited(unsigned int n) { return (unsigned int)(e_ticks - t0) >= n; }
static void next(void) { ++step; t0 = e_ticks; }

static char *hex2(char *p, unsigned char v)
{
    static const char hx[] = "0123456789ABCDEF";
    *p++ = hx[v >> 4];
    *p++ = hx[v & 15];
    *p = 0;
    return p;
}

/* the engine's events since the last call, as composer_play.c's drain */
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
        if (e[0] == 1 || e[0] == 4) {
            *p++ = ' ';
            hex2(p, t_loga[i]);
        }
        t_say(ln);
    }
}

static void doc(const char *n, unsigned char save)
{
    strcpy(fname, n);
    far_bank = file_bank;
    far_call(save ? t_save_as : t_open);
}

/* the PSG's register 2 (volume, pan) of voices 0-15, with the engine's frame */
static void psg_regs(void)
{
    unsigned char v, r[16];
    unsigned int f;
    char *p;
    asm("sei");
    f = e_frames;
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F22 = 0x01;
    *(volatile unsigned char *)0x9F21 = 0xF9;
    for (v = 0; v < 16; ++v) {
        *(volatile unsigned char *)0x9F20 = 0xC2 + 4 * v;
        r[v] = *(volatile unsigned char *)0x9F23;
    }
    asm("cli");
    strcpy(ln, "CO PSGV ");
    p = hex2(ln + 8, (unsigned char)(f >> 8));
    p = hex2(p, (unsigned char)f);
    for (v = 0; v < 16; ++v) {
        *p++ = ' ';
        p = hex2(p, r[v]);
    }
    t_say(ln);
}

static void to_documents(void)
{
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
}

static void session_psg(void)
{
    switch (step) {
    case 0:
        to_documents();
        doc("PSG.VCS", 0);
        t_saynum("CO PSG N ", psg_n);
        eng_stop();
        eng_silence();
        tail = t_log_head;
        t_say("CO ENGINE START");
        UI(t_play_toggle);
        next();
        break;
    case 1:                             /* 400 frames: the loop's end at 238 */
        drain();
        if (!(e_frames & 1) && e_frames < 300)
            psg_regs();
        if (!waited(400))
            return;
        UI(t_play_toggle);
        drain();
        t_say("CO ENGINE END");
        next();
        break;
    case 2:                             /* the releases' tails */
        if (!waited(90))
            return;
        t_saynum("CO PSG ON ", eng_psg_on());
        t_saynum("CO VOICES ON ", eng_voices_on());
        psg_regs();
        doc("PSG2.VCS", 1);
        strcpy(fname, "PSG.ZSM");
        far_bank = regd_bank;
        far_call(zsm_write);
        tail = t_log_head;
        doc("W1.VCS", 0);
        t_saynum("CO W1 NOTES ", mdl_total);
        doc("PSG.VCS", 0);
        psg_n = 16;                     /* (as with the system sounds off: voices 14 and 15 too) */
        eng_stop();
        eng_silence();
        tail = t_log_head;
        t_say("CO ENGINE START");
        UI(t_play_toggle);
        next();
        break;
    case 3:
        drain();
        if (!waited(300))
            return;
        UI(t_play_toggle);
        drain();
        t_say("CO ENGINE END");
        psg_n = 14;
        eng_silence();
        cur_t = 2;
        t_a = V_SOUNDS;
        UI(t_view);
        next();
        break;
    case 4:
        if (!waited(10))
            return;
        snap("PSGSND.RAW");
        t_a = V_MIXER;
        UI(t_view);
        next();
        break;
    case 5:
        if (!waited(10))
            return;
        snap("PSGMIX.RAW");
        tone_on = 1;
        t_a = V_TRACKS;
        UI(t_view);
        next();
        break;
    case 6:
        if (!waited(10))
            return;
        snap("PSGTONE.RAW");
        dirty = 0;
        UI(t_quit);
        next();
        break;
    }
}

/* (V662, V663) the midi session: PSG.VCS exported as PSG.MID and read
   back (RT.VCS); IMP.MID (composer_files.py: four tracks, more channels
   than tracks, drums the kit lacks, a note past bar 128) imported and
   saved (IMP.VCS), the Tracks view after it (MIDIIMP); the import's box
   left open, the screen dumped */
static const unsigned int dump[] = { 60, 0, 0x2000, 0xFFFF, 0, 0 };
extern unsigned int script[];
void __fastcall__ term_play(const void *script);
static void midi_load(const char *n)
{
    strcpy(fname, n);
    far_bank = mid_bank;
    far_call(mid_load);
}

static void session_midi(void)
{
    switch (step) {
    case 0:
        to_documents();
        doc("PSG.VCS", 0);
        strcpy(fname, "PSG.MID");
        far_bank = mid_bank;
        far_call(mid_write);
        midi_load("PSG.MID");
        doc("RT.VCS", 1);
        midi_load("IMP.MID");
        doc("IMP.VCS", 1);
        t_a = V_TRACKS;
        UI(t_view);
        next();
        break;
    case 1:
        if (!waited(10))
            return;
        snap("MIDIIMP.RAW");
        dirty = 0;
        midi_load("IMP.MID");
        next();
        memcpy(script, dump, sizeof dump);
        term_play(script);
        co_alert(VA_OK, sb, gm);       /* (the box as the import shows it: dumped open) */
        break;
    }
}

/* (V664, V665) the edit session: EDIT.VCS's drums: steps 1-8 of bar 1
   taken by a press on the beats' strip and a drag, Ctrl+C; bar 2, a press
   at step 5, Ctrl+V; a press at step 11, Shift and a press at 12, Delete
   (EDIT2.VCS; the range shown: DRSEL); Tracks: Bass's region dragged to
   Keys' lane (EDIT3.VCS, RDRAG), then Keys' first region to the drums'
   lane: refused (EDIT4.VCS the same) */
#define DR(f) (far_bank = drum_bank, far_call(f))
#define RD(f) (far_bank = regd_bank, far_call(f))
static unsigned int sxp(unsigned char s) { return (22 + 3 * s + s / 4) * 8 + 12; }
static void dpress(unsigned char s, unsigned char mods)
{
    ev_x = sxp(s);
    ev_y = 84;
    ev_mods = mods;
    DR(drums_press);
    DR(drums_release);
}

static void dkey(unsigned char k)
{
    ev_k = k;
    ev_mods = 0;
    DR(drums_key);
}

/* a region dragged from lane a to lane b at x */
static void rdrag(unsigned char a, unsigned char b, unsigned int x)
{
    ev_x = x;
    ev_y = (8 + 4 * a) * 8 + 12;
    ev_mods = 0;
    RD(reg_press);
    ev_y = (8 + 4 * b) * 8 + 12;
    ev_x = x + 1;
    RD(reg_drag);
    ev_x = x;
    RD(reg_drag);
    RD(reg_release);
}

static void session_edit(void)
{
    switch (step) {
    case 0:
        to_documents();
        doc("EDIT.VCS", 0);
        cur_t = 0;
        t_a = V_DRUMS;
        UI(t_view);
        ev_x = sxp(0);                  /* steps 1-8: a press and a drag */
        ev_y = 84;
        ev_mods = 0;
        DR(drums_press);
        ev_x = sxp(7);
        DR(drums_drag);
        DR(drums_release);
        dkey(3);                        /* Ctrl+C */
        dkey(KEY_RIGHT);                /* (bar 2) */
        dpress(4, 0);
        dkey(22);                       /* Ctrl+V */
        dpress(10, 0);
        dpress(11, 1);                  /* (Shift) */
        dkey(KEY_DELETE);
        doc("EDIT2.VCS", 1);
        next();
        break;
    case 1:
        if (!waited(10))
            return;
        snap("DRSEL.RAW");
        t_a = V_TRACKS;
        UI(t_view);
        rdrag(1, 2, 150);               /* Bass's region (bar 1) to Keys' lane */
        doc("EDIT3.VCS", 1);
        rdrag(2, 0, 150);               /* (now Keys' first) to the drums: refused */
        doc("EDIT4.VCS", 1);
        t_a = V_TRACKS;
        UI(t_view);
        next();
        break;
    case 2:
        if (!waited(10))
            return;
        snap("RDRAG.RAW");
        dirty = 0;
        UI(t_quit);
        next();
        break;
    }
}

/* (V668) the rec2 session: a new song on Tracks with Tone shown, S typed
   (Try it's D: no solo), then takes on Keys (C4) and Pad (A4) in turn,
   each armed, its count-in, a key held, stopped; saved (REC2.VCS, the
   flags: none set), played from the start: both tracks heard */
void t_rec(void), t_key2(void), ui_redraw(void);
static unsigned char rtk;
static void take_arm(unsigned char t)
{
    cur_t = t;
    UI(t_rec);
    UI(t_play_toggle);                  /* (the count-in, then the take) */
}

static void flags(void)
{
    unsigned char t, s = 0, m = 0;
    for (t = 0; t < NT; ++t)
        s |= trk[t].solo << t, m |= trk[t].mute << t;
    t_saynum("CO REC2 SOLO ", s);
    t_saynum("CO REC2 MUTE ", m);
}

static void session_rec2(void)
{
    switch (step) {
    case 0:
        to_documents();
        tone_on = 1;
        t_a = V_TRACKS;
        UI(t_view);
        cur_t = 2;
        t_a = 's';                      /* (S on Tracks with Tone: Try it's D) */
        t_b = 0;
        UI(t_key2);
        flags();
        rtk = 0x1F;                     /* (A: C4 on Keys) */
        take_arm(2);
        next();
        break;
    case 1:
    case 4:                             /* the count-in's bar, then a key held */
        if (!e_run || !waited(140))
            return;
        rec_key(rtk);
        next();
        break;
    case 2:
    case 5:
        if (!waited(30))
            return;
        rec_key(rtk | 0x80);
        next();
        break;
    case 3:
        if (!waited(10))
            return;
        UI(t_play_toggle);              /* (stopped: the take kept, disarmed) */
        rtk = 0x24;                     /* (H: A4 on Pad) */
        take_arm(4);
        next();
        break;
    case 6:
        if (!waited(10))
            return;
        UI(t_play_toggle);
        flags();
        doc("REC2.VCS", 1);
        eng_stop();
        eng_silence();
        tail = t_log_head;
        t_say("CO ENGINE START");
        UI(t_play_toggle);
        next();
        break;
    case 7:
        drain();
        if (!waited(250))
            return;
        UI(t_play_toggle);
        drain();
        t_say("CO ENGINE END");
        {                               /* (V669) Q clicked three times by the pointer: 8, 16T, off */
            unsigned char i;
            for (i = 0; i < 3; ++i) {
                script[9 * i] = 30 * i + 20;
                script[9 * i + 3] = 30 * i + 24;
                script[9 * i + 6] = 30 * i + 30;
                script[9 * i + 1] = script[9 * i + 4] = script[9 * i + 7] = 36 * 8 + 8;
                script[9 * i + 2] = script[9 * i + 8] = 30;
                script[9 * i + 5] = 30 | 0x100;
            }
            script[27] = script[28] = script[29] = 0xFFFF;
            term_play(script);
        }
        next();
        break;
    case 8:
        if (!waited(180))
            return;
        snap("QA.RAW");                 /* (the toolbar after the clicks) */
        t_saynum("CO REC2 Q ", rec_q);
        UI(ui_redraw);
        next();
        break;
    case 9:
        if (!waited(10))
            return;
        snap("QB.RAW");                 /* (drawn whole again) */
        dirty = 0;
        UI(t_quit);
        next();
        break;
    }
}

/* composer_play.c's tick calls this every frame from frame 20 for the
   sessions S_PSG (16) on: t_c the session */
void t5_tick(void)
{
    if (t_c == 16)
        session_psg();
    else if (t_c == 17)
        session_midi();
    else if (t_c == 18)
        session_edit();
    else if (t_c == 19)
        session_rec2();
}

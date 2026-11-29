/* gate composer (DECISIONS V237-V258): Veranda Composer's test build, its
   third driver (in overlay 7's bank; composer_test4.c, the Tracks view's
   timings, in overlay 10's): undo and redo, Quit's question, Ctrl+R and
   the count-in; in the program's own banks, so the test build takes no
   more banks than before (a bank more and Alt+Tab found no room to put
   the program aside).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/composer/co.h"

#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma data-name ("OVL7DATA")
#pragma bss-name ("OVL7BSS")

#define UI(f) (far_bank = ui_bank, far_call(f))
extern char t_session[];
extern unsigned int script[];
void __fastcall__ term_play(const void *script);
void t_view(void), t_dark(void), t_quit(void), t_rec(void), t_save_as(void);


#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma data-name ("OVL7DATA")
#pragma bss-name ("OVL7BSS")
void t_open(void), t_length(void), t_play_toggle(void), trk_perf(void);
static void frames(unsigned char n)
{
    unsigned int f;
    while (n--) {
        f = e_ticks;
        while (e_ticks == f)
            ;
    }
}

static const unsigned int esc[] = { 40, 27, 0x8000, 0xFFFF, 0, 0 };
static void box(const unsigned int *sc)
{
    memcpy(script, sc, 12);             /* (main RAM: the player reads it in the interrupt) */
    term_play(script);
}

#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma data-name ("OVL7DATA")
#pragma bss-name ("OVL7BSS")
/* (V238) undo and redo: four edits on ENG1 (a note added, a note deleted,
   the volume, a region shortened), undone, two done again; ten more
   edits (the depth); SMP.VCS (the samples' pool takes the banks back) */
static void u_say(const char *a)
{
    strcpy(gm, a);
    strcat(gm, u_lab);
    t_say(gm);
}

static void u_edit(unsigned char k)
{
    u_trk = 1;
    UNDO(undo_push);
    if (k == 0) {
        nb.tick = 600;
        nb.dur = 24;
        nb.pitch = 90;
        nb.vel = 100;
        nb.flags = nb.spare = 0;
        mdl_insert(1);
    } else if (k == 1)
        mdl_delete(1, 0);
    else if (k == 2) {
        trk[1].vol = 3;
        trk_apply(1);
    } else {
        reg_sel = 1;                    /* (ENG1: region 1 is track 2's) */
        cr_a = 3;
        cr_w = 384;
        far_bank = reg_bank;
        far_call(reg_apply);
    }
    UNDO(undo_end);
    u_say("CO UNDO LABEL ");
}

static const unsigned int emenu[] = { 10, 136, 6, 14, 136, 0x106, 18, 136, 6, 60, 0, 0x2000, 0xFFFF, 0, 0 };
static void undo_test(void)
{
    unsigned char i;
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
    strcpy(fname, "ENG1.VCS");
    FILE_(t_open);
    t_a = V_ROLL;
    UI(t_view);
    strcpy(fname, "U0.VCS");
    FILE_(t_save_as);
    for (i = 0; i < 3; ++i)
        u_edit(i);
    t_a = V_TRACKS;
    UI(t_view);
    u_edit(3);                          /* (track 2's region shortened) */
    strcpy(fname, "U4.VCS");
    FILE_(t_save_as);
    for (i = 0; i < 4; ++i)
        UNDO(undo_do);
    UNDO(undo_do);                      /* (one too many: "Nothing to undo") */
    strcpy(fname, "UB.VCS");
    FILE_(t_save_as);
    UNDO(undo_redo);
    UNDO(undo_redo);
    u_say("CO UNDO AFTER REDO ");
    strcpy(fname, "UR.VCS");
    FILE_(t_save_as);
    for (i = 0; i < 12; ++i)
        u_edit(2 - (i & 1));            /* (volume, a delete: 12 steps) */
    for (i = 0; i < 12; ++i)
        UNDO(undo_do);
    strcpy(fname, "SMP.VCS");
    FILE_(t_open);                      /* (its samples: the pool, the undo's banks given back) */
    u_edit(2);
    t_saynum("CO UNDO POOL ", pool_bank != 0);
    dirty = 0;
}

/* composer_play.c's tick calls this every frame from frame 20 for the
   sessions S_PERF (12), S_QUIT (13) and S_UNDO (14): t_c the session */
static unsigned char t3_done;
void t3_tick(void)
{
    if (t3_done)
        return;
    t3_done = 1;
    if (t_c == 14) {
        undo_test();
        if (t_session[4]) {             /* (undodark) */
            t_a = 1;
            UI(t_dark);
        }
        u_edit(2);                      /* (the Edit menu opened: "Undo Volume"; the screen dumped) */
        co_status("");                 /* (the status left by the undos above: "Nothing to undo", stale) */
        memcpy(script, emenu, sizeof emenu);
        term_play(script);
    } else if (t_c == 13) {               /* (V242) Quit, "Save the changes?", Cancel: still running */
        unsigned char k, n;
        t_a = 18;                       /* (V258) Ctrl+R (Home's code 18 with Ctrl): armed, not rewound */
        t_b = 2;
        UI(t_key2);
        t_saynum("CO CTRL R ARMED ", rec_on);
        for (k = 0; k < 2; ++k) {       /* (V258) the count-in at 80 and 200 BPM: a bar's frames */
            t_a = k ? 200 : 80;
            UI(t_tempo);
            UI(t_play_toggle);
            for (n = 0; !e_run && n < 250; ++n)
                frames(1);
            t_saynum(k ? "CO COUNTIN 200 " : "CO COUNTIN 80 ", n);
            UI(t_play_toggle);
            UI(t_rec);
        }
        dirty = 1;
        box(esc);
        UI(t_quit);
        t_say("CO STILL RUNNING");
        dirty = 0;
        UI(t_quit);
    } else if (t_c == 12) {
        far_bank = pics_bank;
        far_call(trk_perf);
        dirty = 0;                      /* (no "Save the changes?") */
        UI(t_quit);
    }
}

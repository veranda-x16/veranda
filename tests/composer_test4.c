/* gate composer (DECISIONS V237): Veranda Composer's test build: the
   Tracks view's drawing timed (in overlay 10's bank; composer_test3.c's
   t3_tick calls it).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/composer/co.h"

#pragma code-name ("OVERLAY10")
#pragma rodata-name ("OVL10RO")
#pragma data-name ("OVL10DATA")
#pragma bss-name ("OVL10BSS")

#define UI(f) (far_bank = ui_bank, far_call(f))
void t_view(void), t_open(void), t_length(void), t_play_toggle(void);

static unsigned long t_cycles(void)
{
    unsigned long v;
    unsigned char *p = (unsigned char *)&v;
    p[0] = *(volatile unsigned char *)0x9FB8;
    p[1] = *(volatile unsigned char *)0x9FB9;
    p[2] = *(volatile unsigned char *)0x9FBA;
    p[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}

/* (V237) the Tracks view's drawing, timed (the emulator's cycle counter):
   World 1 (17 bars, 26 regions) drawn whole, the screen whole, a region
   moved, 64 bars scrolled by a page, the playhead's tick while playing */
void t_open(void), t_length(void), t_play_toggle(void);
void tracks_draw(void), tracks_key(void), tracks_tick(void), ui_redraw(void), tracks_header(void), reg_put(void);
#define TRK(f) (far_bank = trk_bank, far_call(f))
static void perf_say(const char *a, unsigned long c)
{
    t_saynum(a, c);
}

void trk_perf(void)
{
    unsigned long c, mx = 0, sum = 0;
    unsigned char i, n;
    unsigned int f;
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
    strcpy(fname, "W1.VCS");
    FILE_(t_open);
    t_a = V_TRACKS;
    UI(t_view);
    c = t_cycles();
    TRK(tracks_draw);
    perf_say("CO PERF FULL ", t_cycles() - c);
    c = t_cycles();
    UI(ui_redraw);
    perf_say("CO PERF SCR ", t_cycles() - c);
    for (i = 0; i < NT; ++i) {          /* (the parts: each header, each lane) */
        cur_t = i;
        c = t_cycles();
        TRK(tracks_header);
        perf_say("CO PERF HEADER ", t_cycles() - c);
        cr_a = i;
        c = t_cycles();
        far_bank = regd_bank;
        far_call(reg_lane);
        perf_say("CO PERF LANE ", t_cycles() - c);
    }
    cur_t = 0;
    c = t_cycles();
    far_bank = regd_bank;
    far_call(reg_ruler);
    perf_say("CO PERF RULER ", t_cycles() - c);
    t_a = 64;                           /* (64 bars: a page to scroll, room for a move) */
    t_b = 4;
    UI(t_length);
    for (i = 0; i < 64; ++i) {          /* the first region of track 1: a bar long */
        cr_a = i;
        far_bank = reg_bank;
        far_call(reg_get);
        if (rgbuf[0] == 1)
            break;
    }
    reg_sel = i;
    cr_a = 3;
    cr_w = (rgbuf[1] | rgbuf[2] << 8) + bar_ticks();
    c = t_cycles();
    far_bank = reg_bank;
    far_call(reg_apply);
    cr_a = 1;
    far_bank = regd_bank;
    far_call(reg_lane);
    perf_say("CO PERF MOVE ", t_cycles() - c);
    t_saynum("CO PERF MOVED ", cr_r);
    TRK(tracks_draw);
    ev_k = KEY_RIGHT;
    ev_mods = 0;
    c = t_cycles();
    TRK(tracks_key);
    perf_say("CO PERF SCROLL ", t_cycles() - c);
    ev_k = KEY_LEFT;
    ev_mods = KEYM_ARROW;
    TRK(tracks_key);
    UI(t_play_toggle);
    for (n = 0; n < 120; ++n) {
        f = e_ticks;
        while (e_ticks == f)
            ;
        c = t_cycles();
        TRK(tracks_tick);
        c = t_cycles() - c;
        sum += c;
        if (c > mx)
            mx = c;
    }
    UI(t_play_toggle);
    {                                   /* (V252) a region of 170 notes: its move refused, its notes kept */
        unsigned char r;
        unsigned int k;
        for (k = 0; k < 170; ++k) {
            nb.tick = k * 16;
            nb.dur = 12;
            nb.pitch = 60;
            nb.vel = 100;
            nb.flags = nb.spare = 0;
            mdl_insert(7);
        }
        rgbuf[0] = 7;
        rgbuf[1] = rgbuf[2] = 0;
        rgbuf[3] = (unsigned char)(16 * bar_ticks());
        rgbuf[4] = (unsigned char)((16 * bar_ticks()) >> 8);
        rgbuf[5] = 0;
        rgbuf[6] = 'B', rgbuf[7] = 0;
        far_bank = reg_bank;
        far_call(reg_put);
        for (r = 0; r < 64; ++r) {
            cr_a = r;
            far_call(reg_get);
            if (rgbuf[0] == 7)
                break;
        }
        reg_sel = r;
        cr_a = 1;
        cr_w = 32 * bar_ticks();
        far_call(reg_apply);
        t_saynum("CO BIGR ", cr_r);
        t_saynum("CO BIGN ", mdl_count(7));
    }
    perf_say("CO PERF TICK AVG ", sum / 120);
    perf_say("CO PERF TICK MAX ", mx);
}


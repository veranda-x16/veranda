/*
 * rec.c -- Veranda Composer: recording from the keyboard (overlay 11, with
 * tone.c: co.h; DECISIONS V234). The tick's part is in rec.inc (eng.s).
 *
 *   arm      (Record, Ctrl+R) the chosen track: the ROM's key number hook
 *            gets rec.inc's in front of Veranda's, so the recording keys
 *            (A-K and W E T Y U a piano from C4, Z X the octave; a kit's
 *            rows on A S D F G H J K and Q W E R T Y U I) play the track
 *            at once, with their releases; any other key is Veranda's
 *   a take   (Play while armed) a bar of clicks, then the song from its
 *            start, recording: each note from its key's press to its
 *            release goes into the track as it ends (marked NF_REC), a
 *            drum hit onto its row's step (its velocity set when the step
 *            is on already); with Cycle on each pass adds its notes
 *   its end  (Stop, the song's end, Alt+Tab, Quit) the notes' starts and
 *            ends put on the quantize grid (Off, 1/16, 1/8, 1/16
 *            triplets); a region made or lengthened over them
 *            (reg_take); the hook put back (disarmed)
 *   undo     (Edit > Undo the take, Ctrl+Z) while the take is the last
 *            change to the track: its notes as they were (a RAM bank holds
 *            them, taken at the first take) and its region
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY11")
#pragma rodata-name ("OVL11RO")
#pragma data-name ("OVL11DATA")
#pragma bss-name ("OVL11BSS")

#define KEYHDL (*(volatile unsigned int *)0x032E)

static unsigned int t0, t1, tn;

static void hook(unsigned char on)
{
    asm("php");
    asm("sei");
    if (on) {
        if (KEYHDL != (unsigned int)rec_hook) {
            rec_old = KEYHDL;
            KEYHDL = (unsigned int)rec_hook;
        }
    } else if (KEYHDL == (unsigned int)rec_hook)
        KEYHDL = rec_old;
    asm("plp");
}

void rec_arm(void)
{
    unsigned char i, t = cur_t;
    if (rec_on) {
        rec_off();
        return;
    }
    rec_t = t;
    rec_drum = trk[t].kind == 1;
    rec_vel = rv.vel;
    for (i = 0; i < 16; ++i)
        rec_dn[i] = i < ndrows ? drows[i].note : 0xFF;
    rq_clear();
    hook(1);
    rec_on = 0x80;
    co_status(rec_drum ? "Armed: A-K, Q-I play the rows" : "Armed: A-K, W-U play; Z X octave");
}

/* Play while armed: the take starts with the count-in */
void rec_go(void)
{
    u_trk = rec_t;                      /* (V238: the take one undo step) */
    UNDO(undo_push);
    t0 = 0xFFFF;
    t1 = tn = 0;
    rd_t = rd_h;
    rec_vel = rv.vel;
    e_beats = song.beats;
    cin_h = 0;                          /* (V244: its first click again) */
    e_cin = song.beats;
    co_status("Count-in: recording from the next bar");
}

/* the notes the tick recorded into the track */
void rec_drain(void)
{
    unsigned char i, t = rec_t, q;
    unsigned int k, e;
    while (rd_t != rd_h) {
        i = rd_t;
        nb.tick = rd_tl[i] | rd_th[i] << 8;
        nb.dur = rd_dl[i] | rd_dh[i] << 8;
        nb.pitch = rd_p[i];
        nb.vel = rd_v[i];
        nb.flags = nb.spare = 0;
        rd_t = (i + 1) & 7;
        if (!nb.dur) {                  /* a drum hit: onto its step */
            q = dstep;
            nb.tick = (nb.tick + q / 2) / q * q;
            if (nb.tick >= e_end)
                nb.tick = e_lstart;
            nb.dur = q;
            k = mdl_find(t, nb.tick, nb.pitch);
            if (k != 0xFFFF) {
                e = nb.vel;
                mdl_get(t, k);
                nb.vel = (unsigned char)e;
                mdl_put(t, k);
                goto got;
            }
        } else {
            if (nb.tick >= e_len)
                continue;
            if (nb.dur > e_len - nb.tick)
                nb.dur = e_len - nb.tick;
            nb.flags = NF_REC;
        }
        if (mdl_insert(t) == 0xFFFF) {
            co_status("The track is full");
            continue;
        }
got:    if (nb.tick < t0)
            t0 = nb.tick;
        e = nb.tick + nb.dur;
        if (e > t1)
            t1 = e;
        ++tn;
        dirty = 1;
    }
}

/* the take's end: its notes on the grid, its region, the hook back */
void rec_end(void)
{
    unsigned char t = rec_t, q = rec_q;
    unsigned int i, s, e;
    e_cin = 0;
    rec_drain();
    rec_on &= 0x80;
    for (i = 0; i < mdl_count(t);) {
        mdl_get(t, i);
        if (!(nb.flags & NF_REC)) {
            ++i;
            continue;
        }
        mdl_delete(t, i);
        nb.flags = 0;
        if (q) {
            s = (nb.tick + q / 2) / q * q;
            e = (nb.tick + nb.dur + q / 2) / q * q;
            if (s >= e_end && e_end > e_lstart) {   /* (V251) on the cycle's end: to its start, where it is heard */
                e -= e_end - e_lstart;
                s -= e_end - e_lstart;
            }
            if (s >= e_len)
                s -= q;
            if (e <= s)
                e = s + q;
            if (e > e_len)
                e = e_len;
            nb.tick = s;
            nb.dur = e - s;
        }
        if (mdl_find(t, nb.tick, nb.pitch) == 0xFFFF)
            mdl_insert(t);
    }
    if (tn) {
        cr_a = t;                       /* (reg.c, overlay 17: its region) */
        cr_w = t0;
        memcpy(rgbuf, &t1, 2);
        far_bank = reg_bank;
        far_call(reg_take);
        cr_a = t;                       /* (V251) every region the take touched: its linked copies */
        cr_w = t0;
        memcpy(rgbuf, &t1, 2);
        far_call(reg_sync_range);
    }
    u_name = 11;                        /* (V238) "Take" */
    UNDO(undo_end);
    strcpy(ui_num(sb, tn), tn == 1 ? " note recorded" : " notes recorded");
    if (tn)
        strcat(sb, "; Ctrl+Z undoes");
    co_status(sb);
#ifdef CO_TEST
    t_saynum("CO REC END NOTES ", tn);
#endif
    rec_off();
}

/* disarmed (Stop, Alt+Tab, Quit, Record again): the hook back */
void rec_off(void)
{
    if (rec_on & 0x40) {
        rec_end();
        return;
    }
    e_cin = 0;
    rec_on = 0;
    hook(0);
    if (!e_run)
        eng_stop();                     /* (a key held: silent) */
}



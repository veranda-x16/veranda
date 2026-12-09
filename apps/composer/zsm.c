/*
 * zsm.c -- Veranda Composer: File > Export ZSM... (overlay 18, with
 * regd.c: co.h; DECISIONS V233). The song as a ZSM v1 file, the format
 * ZSMKit plays (MIDI Player, games):
 *
 *   the music   the engine itself plays the song with its writes logged
 *               (eng.s's e_rec: the YM2151's registers, the samples' hits),
 *               a frame at a time from the start to the end (Cycle on: to
 *               the cycle's end, the loop point at its start); each
 *               frame's writes as YM commands, then a delay of a tick; a
 *               tick rate of 60
 *   the PSG     (V660) a PSG track's writes (the engine logs them with
 *               ft_colb + 512 set: a register 0-63) as ZSM's PSG commands;
 *               the header's PSG mask the voices written; a stop cuts the
 *               voices silent (no release tail left over the loop)
 *   the samples the slots played, each one an instrument of the PCM table
 *               (8-bit mono, its trimmed part; Loop mode looped), after
 *               the music; a hit as PCM commands: the volume (from the
 *               velocity), the rate (12,207 Hz, or the note's pitch: the
 *               nearest of VERA's rates) and the instrument; a Note or Loop
 *               sample stopped at its note's end, every one at a stop or the
 *               loop's end (V246: AUDIO_CTRL's FIFO reset)
 *
 * What does not carry over: ZSMKit plays one PCM voice, so a hit cuts the
 * one sounding (counted and reported); a pitched sample's rate is VERA's
 * nearest (up to a quarter of a semitone off); the engine's 59.52 Hz frame
 * is ZSM's 60 Hz tick (0.8 % faster); every frame's swing and repeats are
 * frames already, so they carry over.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY18")
#pragma rodata-name ("OVL18RO")
#pragma data-name ("OVL18DATA")
#pragma bss-name ("OVL18BSS")

static unsigned char fh, fn, ferr;
static unsigned long pos;               /* the bytes written */
static unsigned int delay, hits, cuts, lost;
static unsigned int hit_end;            /* the frame the sample sounding ends */
static unsigned char used[NSLOT + 1];
static unsigned int pstop, poff;       /* (V246) a Note or Loop sample's stop tick; the hit's off tick */
static unsigned int pmask, psgw;        /* (V660) the PSG voices written; the PSG writes */

static void flush(void)
{
    if (fn && !ferr && FWrite(fh, fbuf, fn))
        ferr = 1;
    fn = 0;
}

static void put8(unsigned char v)
{
    fbuf[fn++] = v;
    ++pos;
    if (fn == 255)
        flush();
}

static void delays(void)
{
    while (delay) {
        unsigned char d = delay > 127 ? 127 : (unsigned char)delay;
        put8(0x80 | d);
        delay -= d;
    }
}

/* 2^(k/12) x 64: the semitones' rates */
static const unsigned char semi[12] = { 64, 68, 72, 76, 81, 85, 91, 96, 102, 108, 114, 121 };

static void putn(const void *p, unsigned char n)
{
    const unsigned char *q = p;
    while (n--)
        put8(*q++);
}

/* a sample's hit: slot s at note p, velocity vel, at frame f */
static void hit(unsigned int f, unsigned char s, unsigned char p, unsigned char vel)
{
    unsigned int r = 128;               /* the rate x 4 (32: 12,207 Hz, the mixer's) */
    signed char d;
    unsigned char rate, v, e[8];
    struct sslot *q = slots + s;
    if (s < 1 || s > NSLOT || !q->len)
        return;
    used[s] = 1;
    rate = 32;
    if (q->mode) {                      /* Note and Loop: pitched */
        d = (signed char)(p - q->root);
        while (d < 0)
            d += 12, r >>= 1;
        while (d >= 12) {
            d -= 12;
            if (r < 512)
                r <<= 1;
        }
        if (r > 512)
            r = 512;
        r = (r * semi[d] + 128) >> 8;
        rate = r < 1 ? 1 : r > 128 ? 128 : (unsigned char)r;
    }
    if (f < hit_end)
        ++cuts;
    hit_end = f + (q->te - q->ts) / 51 * 8 / rate + 1;  /* (its frames: 60 x 128 / 48,828 a byte at the rate) */
    ++hits;
    v = vel >> 3;                       /* (the velocity, then the slot's volume) */
    v = v > q->vol * 2 ? v - q->vol * 2 : 1;
    e[0] = 0x40;                        /* EXTCMD: PCM, 6 bytes: AUDIO_CTRL (the volume), AUDIO_RATE, the instrument */
    e[1] = 0x06;
    e[2] = 0;
    e[3] = v;
    e[4] = 1;
    e[5] = rate;
    e[6] = 2;
    e[7] = s - 1;
    putn(e, 8);
}

/* the log (rec_n entries in ft_colb) into the file */
static void writes(unsigned int f)
{
    unsigned char i, n, k, r, s = 0, p = 60, v = 0, e[4];
    if (rec_n == 255)
        ++lost;
    for (i = 0; i < rec_n; i = k) {
        r = ft_colb[i];
        if (ft_colb[512 + i]) {          /* (V660) a PSG register: its command, the value */
            put8(r & 0x3F);
            put8(ft_colb[256 + i]);
            pmask |= 1 << (r >> 2);
            ++psgw;
            k = i + 1;
            continue;
        }
        if (r >= 2 && r <= 7) {         /* a sample's hit: its slot, note, velocity, off tick; 7 a stop (V246) */
            if (r == 2)
                s = ft_colb[256 + i];
            else if (r == 3)
                p = ft_colb[256 + i];
            else if (r == 4)
                v = ft_colb[256 + i];
            else if (r == 5)
                poff = ft_colb[256 + i];
            else if (r == 6) {
                poff |= ft_colb[256 + i] << 8;
                hit(f, s, p, v);
                pstop = s && slots[s].mode && poff != 0xFFFF ? poff : 0xFFFF;
            } else {
                e[0] = 0x40;            /* EXTCMD: PCM, AUDIO_CTRL's FIFO reset: silent */
                e[1] = 0x02;
                e[2] = 0;
                e[3] = 0x80;
                putn(e, 4);
                pstop = 0xFFFF;
            }
            k = i + 1;
            continue;
        }
        for (k = i, n = 0; k < rec_n && n < 63; ++k, ++n) {
            r = ft_colb[k];
            if ((r >= 2 && r <= 7) || ft_colb[512 + k])
                break;
        }
        put8(0x40 + n);
        for (; i < k; ++i) {
            put8(ft_colb[i]);
            put8(ft_colb[256 + i]);
        }
    }
    rec_n = 0;
}

/* a frame: its writes, then a tick */
static void frame(unsigned int f)
{
    if (rec_n) {
        delays();
        writes(f);
    }
    ++delay;
}

/* the PCM table and the samples (the slots played) */
static void pcm(void)
{
    unsigned char s, m = 0, k, r[16];
    unsigned long off = 0;
    unsigned int l, i;
    struct sslot *q;
    for (s = 1; s <= NSLOT; ++s)
        if (used[s])
            m = s;
    putn("PCM", 3);
    put8(m - 1);
    for (s = 1; s <= m; ++s) {
        q = slots + s;
        l = used[s] ? q->te - q->ts : 0;
        memset(r, 0, 16);
        r[0] = s - 1;                   /* (8-bit mono) */
        memcpy(r + 2, &off, 3);
        memcpy(r + 5, &l, 2);
        r[8] = q->mode == 2 ? 0x80 : 0;
        putn(r, 16);
        off += l;
    }
    for (s = 1; s <= m; ++s) {
        q = slots + s;
        if (used[s])
            for (i = q->ts; i < q->te; i += k) {
                k = q->te - i > 64 ? 64 : (unsigned char)(q->te - i);
                pool_get(q->page, i, smp_ob, k);
                putn(smp_ob, k);
            }
    }
}

void zsm_export(void)
{
    dlg_ty = dlg_zsm;
    dlg_mode = VRF_SAVE;
    strcpy(gm, "Export the song as ZSM");   /* (V236: the box reads it with its own bank mapped) */
    dlg_title = gm;
    strcpy(fname, "Song.zsm");
    far_bank = dlg_bank;
    far_call(dlg_run);
    dlg_ty = dlg_types;
    if (!dlg_r)
        return;
    if (!strchr(fname, '.') && strlen(fname) < 59)
        strcat(fname, ".zsm");
    zsm_write();
}

/* the song into fname */
void zsm_write(void)
{
    unsigned long loop = 0, pcmoff = 0;
    unsigned int f = 0;
    unsigned char h[16], n;
    fh = FOpen(fname, 'w');
    if (fh < 2) {
        co_status("The ZSM file could not be made");
        return;
    }
    SetPointer(PTR_BUSY);
    ferr = fn = 0;
    pos = 0;
    delay = hits = cuts = lost = pmask = psgw = 0;
    hit_end = 0;
    pstop = 0xFFFF;
    memset(used, 0, sizeof used);
    for (n = 0; n < 16; ++n)
        put8(0);
    eng_irq_off();                      /* (the frames rendered here, not by the interrupt) */
    eng_stop();
    rec_n = 0;
    e_rec = 0x80;
    eng_silence();                      /* (its LFO's writes the stream's first) */
    writes(0);
    e_loop = 0;                         /* (once to the end: the ZSM loops) */
    eng_play();
    for (;;) {
        if (song.loop && !loop && (f ? (e_pos + e_step) >> 16 : 0) >= song.lstart) {
            delays();                   /* (the loop point: the patches loaded again after it) */
            eng_forget();
            loop = pos;
        }
        eng_render();
        if (pstop <= e_now && rec_n < 255) {  /* (V246) a Note or Loop sample's end */
            ft_colb[rec_n] = 7;
            ++rec_n;
        }
        frame(f++);
        if (!e_run || f > 65000U)
            break;
    }
    e_rec = 0;
    eng_stop();
    cycle_apply();
    --delay;                            /* (the silent frames before the stop's; the stop's frame */
    delays();                           /* and the loop's start one tick, as the engine plays it) */
    put8(0x80);                         /* (the end of the music) */
    for (n = 1; n <= NSLOT; ++n)
        if (used[n])
            break;
    if (n <= NSLOT) {
        pcmoff = pos;
        pcm();
    }
    flush();
    /* the header: "zm", version 1, the loop point, the PCM table, the FM
       channels (all), the PSG voices written (V660), 60 ticks a second */
    memset(h, 0, 16);
    h[0] = 'z';
    h[1] = 'm';
    h[2] = 1;
    memcpy(h + 3, &loop, 3);
    memcpy(h + 6, &pcmoff, 3);
    h[9] = 0xFF;
    memcpy(h + 10, &pmask, 2);
    h[12] = 60;
    if (FSeek(fh, 0, 0) || FWrite(fh, h, 16))
        ferr = 1;
    if (FClose(fh))
        ferr = 1;
    eng_silence();
    slots_apply();
    eng_irq_on();
    SetPointer(PTR_ARROW);
    if (ferr) {
        co_status("The ZSM file could not be written");
        return;
    }
    strcpy(ui_num(sb, hits), " sample hits, ");    /* ("0 sample hits, 0 cut short") */
    strcpy(ui_num(sb + strlen(sb), cuts), lost ? " cut; frames lost" : " cut short");
    co_status(sb);
#ifdef CO_TEST
    t_saynum("CO ZSM HITS ", hits);
    t_saynum("CO ZSM CUTS ", cuts);
    t_saynum("CO ZSM LOST ", lost);
    t_saynum("CO ZSM PSG ", psgw);
#endif
}

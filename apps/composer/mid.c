/*
 * mid.c -- Veranda Composer: File > Export MIDI... and File > Import
 * MIDI... (overlay 19, with init.c: co.h; DECISIONS V662, V663).
 *
 * Export: a Standard MIDI File, type 1, 96 ticks a quarter note (Composer's
 * own): a first track with the song's title, its time signature and tempo,
 * then one track a Composer track: its name, its General MIDI program (a
 * PSG sound's nearest, a sample track's 0), its volume and pan, its notes
 * (Tone's octave added, the swing's off-beats later, a flat velocity 100);
 * the drum kit on channel 10 with its GM notes. A drum step's repeats and
 * flam are one hit (the status line says so).
 *
 * Import: a type 0 or 1 file (any division, not SMPTE time) into a new
 * song: each MIDI channel a Composer track in the order it first plays
 * (8 at most; channel 10 the drum kit), its first program, its volume and
 * pan; the first tempo (40-250) and time signature (3/4, else 4/4); the
 * notes' times at 96 a quarter, on the 1/32 grid (12 ticks), at least a
 * 1/32 long; the song as long as its notes (128 bars at most); the kit's
 * rows the drums it plays (16 at most). Left out, and counted in the box
 * after: notes on channels past 8 tracks, past bar 128, past 1,000 in a
 * track, drums the kit has no sound for (outside 27-87), past 32 held at
 * once, two on one step.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <vralert.h>

#pragma code-name ("OVERLAY19")
#pragma rodata-name ("OVL19RO")
#pragma data-name ("OVL19DATA")
#pragma bss-name ("OVL19BSS")

static unsigned char fh, fn, ferr;
static unsigned long pos;               /* the bytes written */

static void flush(void)
{
    if (fn && !ferr && FWrite(fh, fbuf, fn))
        ferr = 1;
    fn = 0;
}

static void __fastcall__ put8(unsigned char v)
{
    fbuf[fn++] = v;
    ++pos;
    if (fn == 255)
        flush();
}

/*---------------------------------------------------------------
  the export
 ---------------------------------------------------------------*/
static unsigned char dry;               /* (a chunk's first pass: its bytes counted, not written) */
static unsigned long cnt;
static void __fastcall__ out8(unsigned char v)
{
    if (dry)
        ++cnt;
    else
        put8(v);
}

static void outs(const char *s, unsigned char n)
{
    while (n--)
        out8(*s++);
}

static unsigned int last;               /* the last event's tick */
static void __fastcall__ delta(unsigned int t)
{
    unsigned int d = t - last;
    unsigned char b[3], n = 0;
    last = t;
    do {
        b[n++] = d & 0x7F;
        d >>= 7;
    } while (d);
    while (n > 1)
        out8(b[--n] | 0x80);
    out8(b[0]);
}

static void ev3(unsigned int t, unsigned char a, unsigned char b, unsigned char c)
{
    delta(t);
    out8(a);
    out8(b);
    out8(c);
}

static void __fastcall__ name_meta(const char *s)
{
    unsigned char n = strlen(s);
    outs("\0\xFF\x03", 3);
    out8(n);
    outs(s, n);
}

/* a PSG preset's nearest GM program (Square lead, Thin pulse, Saw bass,
   Triangle pad, Chip arp, Soft bell, Noise hat, Noise snare) */
static const unsigned char psg_gm[NPSG] = { 80, 80, 38, 89, 81, 10, 119, 118 };

#define NOFF 32
static unsigned int off_t[NOFF];
static unsigned char off_p[NOFF], noff, ch;
static unsigned int reps;               /* drum steps with repeats or a flam */

/* the note-offs due by tick t (all: 0xFFFF), in their order */
static void __fastcall__ offs(unsigned int t)
{
    unsigned char i, k;
    while (noff) {
        for (k = 0, i = 1; i < noff; ++i)
            if (off_t[i] < off_t[k])
                k = i;
        if (off_t[k] > t)
            return;
        ev3(off_t[k], 0x80 | ch, off_p[k], 64);
        --noff;
        off_t[k] = off_t[noff];
        off_p[k] = off_p[noff];
    }
}

/* the first track's events: the title, the time signature, the tempo */
static void __fastcall__ cond_events(unsigned char t)
{
    unsigned long us = 60000000UL / song.bpm;
    (void)t;
    name_meta(song.title);
    outs("\0\xFF\x58\x04", 4);
    out8(song.beats);
    outs("\x02\x18\x08\0\xFF\x51\x03", 7);
    out8((unsigned char)(us >> 16));
    out8((unsigned char)(us >> 8));
    out8((unsigned char)us);
    outs("\0\xFF\x2F\0", 4);
}

/* track t's events */
static void __fastcall__ trk_events(unsigned char t)
{
    struct track *k = trk + t;
    unsigned char sw = 0, p;
    unsigned int i, n = mdl_count(t), tick, o;
    last = 0;
    noff = 0;
    ch = k->kind == 1 ? 9 : t;
    name_meta(k->name);
    delta(0);
    out8(0xC0 | ch);
    out8(k->kind == K_PSG ? psg_gm[k->prog & 7] : k->kind ? 0 : k->prog & 127);
    ev3(0, 0xB0 | ch, 7, k->vol * 127 / 15);
    ev3(0, 0xB0 | ch, 10, k->pan == PAN_L ? 0 : k->pan == PAN_R ? 127 : 64);
    if (song.swing > 50)
        sw = (song.swing - 50) * 12 / 25;
    for (i = 0; i < n; ++i) {
        mdl_get(t, i);
        tick = nb.tick;
        if (sw && (tick % 48) == 24)
            tick += sw;
        p = nb.pitch;
        if (k->kind != 1 && k->kind != 2) {
            p += k->octave * 12;
            if (p & 0x80)
                p = nb.pitch;
        }
        if (k->kind == 1 && (nb.spare & 7) && !dry)
            ++reps;
        offs(tick);
        if (noff == NOFF)               /* (32 held: the first to end ends here) */
            off_t[0] = tick, offs(tick);
        ev3(tick, 0x90 | ch, p, k->flat ? 100 : nb.vel ? nb.vel : 1);
        o = tick + nb.dur;              /* (in two steps: cc65 read the wrong local in one) */
        off_t[noff] = o < tick ? 0xFFFF : o;
        off_p[noff++] = p;
    }
    offs(0xFFFF);
    delta(last);
    outs("\xFF\x2F\0", 3);
}

/* a chunk: its events counted, then its header and its events written */
static void chunk(void (*f)(unsigned char), unsigned char t)
{
    unsigned char k;
    dry = 1;
    cnt = 0;
    f(t);
    dry = 0;
    outs("MTrk", 4);
    for (k = 24; k < 32; k -= 8)
        out8((unsigned char)(cnt >> k));
    f(t);
}

/* the song into fname */
void mid_write(void)
{
    unsigned char t;
    fh = FOpen(fname, 'w');
    if (fh < 2) {
        co_status("The MIDI file could not be made");
        return;
    }
    SetPointer(PTR_BUSY);
    ferr = fn = 0;
    pos = 0;
    reps = 0;
    outs("MThd\0\0\0\x06\0\x01\0", 11);
    out8(NT + 1);
    outs("\0\x60", 2);
    chunk(cond_events, 0);
    for (t = 0; t < NT; ++t)
        chunk(trk_events, t);
    flush();
    if (FClose(fh))
        ferr = 1;
    SetPointer(PTR_ARROW);
    if (ferr) {
        co_status("The MIDI file could not be written");
        return;
    }
    strcpy(ui_num(sb, mdl_total), reps ? " notes; repeats, flams one hit" : " notes written");
    co_status(sb);
#ifdef CO_TEST
    t_saynum("CO MIDI BYTES ", pos);
    t_saynum("CO MIDI REPS ", reps);
#endif
}

/* the file box (its title and types in main RAM: gm, V236) */
static unsigned char box(unsigned char mode, const char *title, const char *types, const char *name)
{
    strcpy(gm, title);
    strcpy(gm + 26, types);
    dlg_ty = gm + 26;
    dlg_mode = mode;
    dlg_title = gm;
    strcpy(fname, name);
    far_bank = dlg_bank;
    far_call(dlg_run);
    dlg_ty = dlg_types;
    return dlg_r;
}

void mid_export(void)
{
    if (!box(VRF_SAVE, "Export the song as MIDI", "MIDI:MID", "Song.mid"))
        return;
    if (!strchr(fname, '.') && strlen(fname) < 59)
        strcat(fname, ".mid");
    mid_write();
}

/*---------------------------------------------------------------
  the import
 ---------------------------------------------------------------*/
static unsigned int bi, bn;
static unsigned char bad;
static unsigned long left;              /* the chunk's bytes not read */

static unsigned char rd(void)
{
    if (!left || bad) {
        bad = 1;
        return 0;
    }
    --left;
    if (bi == bn) {
        bn = FRead(fh, fbuf, 256);
        bi = 0;
        if (!bn) {
            bad = 1;
            return 0;
        }
    }
    return fbuf[bi++];
}

static unsigned long __fastcall__ rdn(unsigned char n)
{
    unsigned long v = 0;
    while (n--)
        v = v << 8 | rd();
    return v;
}

static unsigned long vlq(void)
{
    unsigned long v = 0;
    unsigned char b, k = 0;
    do {
        b = rd();
        v = v << 7 | (b & 0x7F);
    } while ((b & 0x80) && ++k < 4);
    return v;
}

static void __fastcall__ skip(unsigned long n)
{
    while (n-- && !bad)
        rd();
}

/* a chunk's header: 1 an MTrk (its length in left) */
static unsigned char chunk_head(void)
{
    char id[4];
    unsigned char k;
    left = 8;
    for (k = 0; k < 4; ++k)
        id[k] = rd();
    left = 4;
    left = rdn(4);
    return !memcmp(id, "MTrk", 4);
}

#define NOPEN 32
static unsigned char op_t[NOPEN], op_p[NOPEN], op_v[NOPEN], nopen;
static unsigned int op_s[NOPEN];
static unsigned char map[16], cprog[16], cvol[16], cpan[16], ntr;
static unsigned int div, maxend, lim, dropped[6], notes;
static unsigned char kit[8];            /* the drum notes played (27-87, bits) */
static unsigned char tset, sset, fmt1;  /* the first tempo, time signature seen; a type 1 file */
static unsigned int pset;               /* the channels whose first program was seen */
static char cname[13];                  /* the chunk's track name */
#define D_CHAN 0                        /* (dropped[]: on channels past 8 tracks) */
#define D_PAST 1                        /* past bar 128 */
#define D_FULL 2                        /* past 1,000 in a track */
#define D_KIT  3                        /* drums the kit has no sound for */
#define D_HELD 4                        /* past 32 held */
#define D_SAME 5                        /* two on one step */

/* a source tick on Composer's 1/32 grid */
static unsigned int __fastcall__ grid(unsigned long t)
{
    t = (t * PPQ + div / 2) / div;
    t = (t + 6) / 12 * 12;
    return t > 0xFFF0 ? 0xFFF0 : (unsigned int)t;
}

/* open note k ends at e */
static void __fastcall__ note_end(unsigned char k, unsigned int e)
{
    unsigned char t = op_t[k], p = op_p[k];
    unsigned int s = op_s[k];
    if (s >= lim) {
        ++dropped[D_PAST];
        return;
    }
    if (e > lim)
        e = lim;
    nb.tick = s;
    nb.dur = e - s;                     /* (no ternary: see trk_events) */
    if (nb.dur < 12)
        nb.dur = 12;
    nb.pitch = p;
    nb.vel = op_v[k];
    nb.flags = nb.spare = 0;
    if (trk[t].kind == 1) {
        if (p < DRUM0 || p >= DRUM0 + NDRUM) {
            ++dropped[D_KIT];
            return;
        }
        nb.dur = 12;
        kit[(p - DRUM0) >> 3] |= 1 << ((p - DRUM0) & 7);
    }
    if (mdl_find(t, s, p) != 0xFFFF) {
        ++dropped[D_SAME];
        return;
    }
    if (mdl_insert(t) == 0xFFFF) {
        ++dropped[D_FULL];
        return;
    }
    ++notes;
    if (s + nb.dur > maxend)
        maxend = s + nb.dur;
}

static void __fastcall__ close_note(unsigned char t, unsigned char p, unsigned int e)
{
    unsigned char k;
    for (k = 0; k < nopen; ++k)
        if (op_t[k] == t && (op_p[k] == p || p == 0xFF)) {
            note_end(k, e);
            --nopen;
            op_t[k] = op_t[nopen];
            op_p[k] = op_p[nopen];
            op_v[k] = op_v[nopen];
            op_s[k] = op_s[nopen];
            if (p != 0xFF)
                return;
            --k;
        }
}

/* channel c's track (a new one at its first note), 0xFE none left */
static unsigned char __fastcall__ chan_trk(unsigned char c)
{
    struct track *k;
    if (map[c] != 0xFF)
        return map[c];
    if (ntr == NT)
        return map[c] = 0xFE;
    k = trk + ntr;
    k->kind = c == 9;
    k->prog = cprog[c];
    k->vol = cvol[c];
    k->pan = cpan[c];
    k->custom = 0;
    if (cname[0])
        strcpy(k->name, cname);
    else {
        strcpy(k->name, c == 9 ? "Drums" : "Channel ");
        if (c != 9)
            ui_num(k->name + 8, c + 1);
    }
    return map[c] = ntr++;
}

/* an MTrk chunk's events */
static void events(void)
{
    unsigned long at = 0, n;
    unsigned char st = 0, b, c, d1, d2, t, ty;
    unsigned int e;
    cname[0] = 0;
    while (left && !bad) {
        at += vlq();
        b = rd();
        if (b == 0xFF) {                /* a meta event */
            ty = rd();
            n = vlq();
            if (ty == 0x51 && n == 3 && !tset) {
                n = rdn(3);
                n = n ? 60000000UL / n : 120;
                song.bpm = n < BPM_MIN ? BPM_MIN : n > BPM_MAX ? BPM_MAX : (unsigned char)n;
                tset = 1;               /* (the first tempo only) */
                continue;
            }
            if (ty == 0x58 && n == 4 && !sset) {
                song.beats = rd() == 3 ? 3 : 4;
                sset = 1;               /* (the first time signature only) */
                lim = (unsigned int)BARS_MAX * song.beats * PPQ;
                n = 3;
            } else if (ty == 0x03 && n && fmt1) {
                for (c = 0; n && c < 12; --n)
                    cname[c++] = rd();
                cname[c] = 0;
            }
            skip(n);
            continue;
        }
        if (b == 0xF0 || b == 0xF7) {
            skip(vlq());
            continue;
        }
        if (b & 0x80) {
            st = b;
            d1 = rd();
        } else if (st)
            d1 = b;
        else
            break;                      /* (data with no status: damaged) */
        ty = st & 0xF0;
        c = st & 15;
        d2 = ty == 0xC0 || ty == 0xD0 ? 0 : rd();
        if (ty == 0xC0) {
            if (!(pset & (1 << c))) {   /* (its first program kept) */
                pset |= 1 << c;
                cprog[c] = d1 & 127;
                if (map[c] < NT)
                    trk[map[c]].prog = d1 & 127;
            }
        } else if (ty == 0xB0 && (d1 == 7 || d1 == 10)) {
            if (d1 == 7)
                cvol[c] = d2 * 15 / 127;
            else
                cpan[c] = d2 < 43 ? PAN_L : d2 > 85 ? PAN_R : PAN_C;
            if (map[c] < NT) {
                trk[map[c]].vol = cvol[c];
                trk[map[c]].pan = cpan[c];
            }
        } else if (ty == 0x90 || ty == 0x80) {
            t = map[c];                 /* (a channel's first note-on gives it its track) */
            if (ty == 0x90 && d2)
                t = chan_trk(c);
            if (t >= NT) {
                if (ty == 0x90 && d2)
                    ++dropped[D_CHAN];
                continue;
            }
            e = grid(at);
            close_note(t, d1, e);
            if (ty == 0x90 && d2) {
                if (nopen == NOPEN) {
                    ++dropped[D_HELD];
                    continue;
                }
                op_t[nopen] = t;
                op_p[nopen] = d1 & 127;
                op_v[nopen] = d2;
                op_s[nopen++] = e;
            }
        }
    }
    for (t = 0; t < NT; ++t)            /* (notes held at the chunk's end end there) */
        close_note(t, 0xFF, grid(at));
}

static const char *const why[6] = { "on channels past 8 tracks", "past bar 128", "past 1,000 in a track",
    "drums the kit lacks", "held past 32 at once", "two on one step" };

void mid_import(void)
{
    f_ok = 1;
    if (dirty)
        FILE_(file_quit_ok);
    if (f_ok && box(VRF_OPEN, "Import a MIDI file", "MIDI:MID MIDI", ""))
        mid_load();
}

/* fname into a new song; the box says what was imported and left out
   (sb, gm; the test build logs them) */
void mid_load(void)
{
    unsigned char h[14], t, k, i;
    unsigned int ntrk, n, len;
    char *p;
    fh = FOpen(fname, 'r');
    if (fh < 2) {
        co_alert(VA_OK, "The MIDI file could not be opened.", "");
        return;
    }
    bi = bn = 0;
    bad = 0;
    left = 14;
    for (k = 0; k < 14; ++k)
        h[k] = rd();
    div = h[12] << 8 | h[13];
    ntrk = h[10] << 8 | h[11];
    if (bad || memcmp(h, "MThd\0\0\0\x06", 8) || h[9] > 1 || h[8] || !div || (div & 0x8000)) {
        FClose(fh);
        co_alert(VA_OK, "Not a MIDI file Composer reads:", "types 0 and 1, not SMPTE time.");
        return;
    }
    SetPointer(PTR_BUSY);
    song_new();
    docname[0] = 0;
    memset(map, 0xFF, 16);
    memset(cprog, 0, 16);
    memset(cvol, 12, 16);
    memset(cpan, PAN_C, 16);
    memset(dropped, 0, sizeof dropped);
    memset(kit, 0, sizeof kit);
    ntr = nopen = tset = sset = 0;
    notes = maxend = pset = 0;
    fmt1 = h[9];
    lim = (unsigned int)BARS_MAX * 4 * PPQ;
    for (n = 0; n < ntrk && !bad; ++n) {
        if (chunk_head())
            events();
        else
            skip(left);
    }
    FClose(fh);
    for (t = ntr; t < NT; ++t)          /* (the tracks no channel took: melodic, empty) */
        trk[t].kind = 0;
    len = song.beats * PPQ;
    song.bars = maxend ? (maxend + len - 1) / len : 1;
    if (song.bars > BARS_MAX)
        song.bars = BARS_MAX;
    for (t = 0; t < NT; ++t) {
        mdl_cut(t, song.bars * len);
        if (trk[t].kind != 1)
            patch_make(t);
    }
    for (k = i = 0; k < NDRUM && i < NDROW; ++k)  /* (the kit's rows: its drums played) */
        if (kit[k >> 3] & (1 << (k & 7))) {
            memset(drows + i, 0, sizeof drows[0]);
            drows[i].note = DRUM0 + k;
            drows[i++].vol = 12;
        }
    if (i) {
        ndrows = i;
        drow_cur = 0;
        drows_apply();
    }
    song_apply();
    far_bank = reg_bank;                /* (a region a track over the whole song) */
    far_call(reg_new_song);
    dirty = 1;
    far_bank = ui_bank;
    far_call(ui_redraw);
    SetPointer(PTR_ARROW);
    strcpy(ui_num(sb, ntr), " tracks and ");
    strcpy(ui_num(sb + strlen(sb), notes), " notes imported.");
    strcpy(gm, "Nothing was left out.");
    for (k = n = 0; k < 6; ++k)
        n += dropped[k];
    if (n) {                            /* ("Left out: 7, most on channels past 8 tracks": 46 at most, gm 48) */
        strcpy(gm, "Left out: ");
        p = ui_num(gm + 10, n);
        for (i = k = 0; k < 6; ++k)
            if (dropped[k] > dropped[i])
                i = k;
        strcpy(p, dropped[i] == n ? ", " : ", most ");
        strcat(p, why[i]);
    }
#ifdef CO_TEST
    t_say2("CO MIDI IMPORT ", sb);
    t_say2("CO MIDI LEFT ", gm);
    for (k = 0; k < 6; ++k)
        t_saynum("CO MIDI DROP ", dropped[k]);
    t_saynum("CO MIDI BARS ", song.bars);
    t_saynum("CO MIDI BPM ", song.bpm);
#else
    co_alert(VA_OK, sb, gm);
#endif
}

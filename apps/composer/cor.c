/*
 * cor.c -- Veranda Composer's work that main RAM need not hold (overlay
 * 18: co.h; DECISIONS V224): a track's patch with Tone's offsets, the drum
 * kit's rows into the engine, a new song, the sample slots into the
 * engine and the pool's room. main.c has a small call for each (cr_a in,
 * cr_r out), so every overlay calls them as before.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY8")
#pragma rodata-name ("OVL8RO")
#pragma data-name ("OVL8DATA")
#pragma bss-name ("OVL8BSS")

unsigned char cr_drum_colour_(unsigned char n), cr_drum_pic_(unsigned char n);

/* (V221) track t's patch: its GM program's from the presets, Tone's
   offsets over it (Bright: the modulators' TL; Attack: AR; Release: RR;
   Vibrato: PMS) */
typedef char trk_len_is_45[sizeof(struct track) == 45 ? 1 : -1];   /* (psg.inc's TRK_LEN) */
static signed char clampi(int v, int lo, int hi) { return (signed char)(v < lo ? lo : v > hi ? hi : v); }

void cr_patch_make(void)
{
    unsigned char t = cr_a;
    static const unsigned char carmask[8] = { 8, 8, 8, 8, 12, 14, 14, 15 };
    unsigned char *p = tk_patch[t], i, m;
    struct track *k = trk + t;
    if (k->kind == K_PSG) {             /* (V660) the PSG's: its base, then psg.inc's psg_make */
        pre_peek(p, PSG_BASE(t), 6);
        far_bank = vel_bank;
        far_call(psg_make);
        return;
    }
    pre_peek(p, k->custom ? CUSTOM_PATCH(t) : 26 * k->prog, 26);
    m = carmask[p[0] & 7];
    for (i = 0; i < 4; ++i) {
        if (!(m & (1 << i)))
            p[6 + i] = clampi((p[6 + i] & 0x7F) - k->bright * 3, 0, 127);
        p[10 + i] = (p[10 + i] & 0xE0) | clampi((p[10 + i] & 31) + k->attack * 3, 1, 31);
        p[22 + i] = (p[22 + i] & 0xF0) | clampi((p[22 + i] & 15) - k->release, 1, 15);
    }
    p[1] = (p[1] & 0x8F) | (k->vib << 4);
}

/*---------------------------------------------------------------
  (V222) the drum kit's rows
 ---------------------------------------------------------------*/
void cr_drum_colour(void)
{
    unsigned char n = cr_a;
    cr_r = cr_drum_colour_(n);
}

unsigned char cr_drum_colour_(unsigned char n)
{
    if (n & 0x80)
        return DUSK;
    switch (n) {
    case 35: case 36: return ORANGE;
    case 37: case 38: case 40: return RED;
    case 39: return PURPLE;
    case 42: case 44: case 46: return YELLOW;
    case 41: case 43: case 45: case 47: case 48: case 50: return GREEN;
    case 49: case 51: case 52: case 53: case 55: case 57: case 59: return CYAN;
    }
    return DUSK;
}

void cr_drum_pic(void)
{
    cr_r = cr_drum_pic_(cr_a);
}

unsigned char cr_drum_pic_(unsigned char n)
{
    if (n & 0x80)
        return PS_WAVE;
    switch (n) {
    case 35: case 36: return PS_KICK;
    case 37: case 38: case 40: return PS_SNARE;
    case 39: return PS_CLAP;
    case 42: case 44: return PS_HAT;
    case 46: return PS_OHAT;
    case 41: case 43: case 45: case 47: case 48: case 50: return PS_TOM;
    case 49: case 51: case 52: case 53: case 55: case 57: case 59: return PS_CRASH;
    }
    return PS_HIT;
}

/* the engine's table: a drum note's attenuation from its row's volume; $FF
   muted (its row muted, or another row soloed); a note no row has as is */
void cr_drows_apply(void)
{
    unsigned char i, so = 0, n;
    for (i = 0; i < ndrows; ++i)
        so |= drows[i].solo;
    memset(dr_att, 0, NDRUM);
    memset(dr_smp, 0, NDRUM);
    for (i = 0; i < ndrows; ++i) {
        n = drows[i].note - DRUM0;
        if (n >= NDRUM)
            continue;
        dr_att[n] = drows[i].mute || (so && !drows[i].solo) ? 0xFF : (15 - drows[i].vol) * 2 | drows[i].choke << 5;
        dr_smp[n] = drows[i].smp;
    }
}

void cr_drows_default(void)
{
    static const unsigned char dn[8] = { 36, 38, 42, 46, 39, 45, 50, 49 };
    unsigned char i;
    for (i = 0; i < 8; ++i) {
        drows[i].note = dn[i];
        drows[i].vol = 12;
        drows[i].mute = drows[i].solo = drows[i].smp = drows[i].steps = drows[i].choke = 0;
        drows[i].choke = i == 2 || i == 3;      /* (V229: the hats a choke group: closed cuts open) */
    }
    ndrows = 8;
    drow_cur = 0;
    cr_drows_apply();
}

static const char *const def_names[NT] = { "Drums", "Bass", "Keys", "Lead", "Pad", "Strings", "Arp", "Bells" };
static const unsigned char def_prog[NT] = { 0, 38, 4, 80, 89, 48, 81, 14 };
static const unsigned char def_col[NT] = { 10, 13, 8, 9, 6, 7, 11, 15 };  /* ORANGE SKY2 GREEN PURPLE YELLOW RED CYAN DUSK */

void cr_song_new(void)
{
    unsigned char t;
    memset(slots, 0, sizeof slots);
    for (t = 0; t < NDRUM; ++t)         /* (the ROM's drum kit again: a song may have changed it, V225) */
        eng_cap_drum(DRUM0 + t, PRE_DRUM + 28 * t);
    eng_silence();                      /* (the channels' patches forgotten) */
    if (e_run)
        eng_stop();
    memset(&song, 0, sizeof song);
    song.bpm = 120;
    song.bars = 2;
    song.beats = 4;
    song.loop = 1;
    song.key = 9 | 0x80;               /* (A minor) */
    song.swing = 50;
    eng_swing(50);
    drows_default();
    song.ntracks = NT;
    for (t = 0; t < NT; ++t) {
        memset(trk + t, 0, sizeof trk[0]);
        strcpy(trk[t].name, def_names[t]);
        trk[t].kind = t == 0;
        trk[t].prog = def_prog[t];
        trk[t].vol = 12;
        trk[t].pan = PAN_C;
        trk[t].colour = def_col[t];
        patch_make(t);
        mdl_clear(t);
    }
    mdl_total = 0;
    cur_t = 1;
    dirty = 0;
    cr_slots_apply();
    docname[0] = 0;
    song_apply();
    far_bank = reg_bank;                /* (V226) a region a track over the whole song */
    far_call(reg_new_song);
}

static unsigned int pend(void)
{
    unsigned char i;
    unsigned int e = 0, x;
    for (i = 1; i <= NSLOT; ++i)
        if (slots[i].len) {
            x = slots[i].page + ((slots[i].len + 255) >> 8);
            if (x > e)
                e = x;
        }
    return e;
}

void cr_pool_room(void)
{
    unsigned int e = pend(), p = (unsigned int)pool_kb << 2;     /* (V701: its pages) */
    cr_w = e >= p ? 0 : p - e == 256 ? 65535u : (p - e) << 8;
}

/* the engine's tables from the slots (their trims); the stream on while a
   slot has a sound */
void cr_slots_apply(void)
{
    unsigned char i, n = 0, b;
    unsigned long a;
    for (i = 1; i <= NSLOT; ++i) {
        struct sslot *s = slots + i;
        if (!s->len || s->te <= s->ts) {
            sl_lenl[i] = sl_lenh[i] = 0;
            continue;
        }
        ++n;
        a = ((unsigned long)s->page << 8) + s->ts;
        b = pool_bank + 1 + (unsigned char)(a >> 13);
        asm("php");
        asm("sei");
        sl_bank[i] = b;
        sl_hi[i] = 0xA0 + (unsigned char)((a >> 8) & 0x1F);
        sl_lo[i] = (unsigned char)a;
        sl_lenl[i] = (unsigned char)(s->te - s->ts);
        sl_lenh[i] = (unsigned char)((s->te - s->ts) >> 8);
        sl_root[i] = s->root;
        sl_mode[i] = s->mode;
        sl_vol[i] = s->vol;
        asm("plp");
    }
    nslots = n;
    if (n && !pcm_on)
        pcm_start();
    if (!n && pcm_on)
        pcm_stop();
}

void cr_pool_end(void) { cr_w = pend(); }

/*---------------------------------------------------------------
  (V232) the templates for a new song: its tracks' names and sounds, the
  tempo, the key, the swing and two bars of drums. Ours, small:
    0 Empty       the eight tracks of a new song, no notes
    1 Band        drums, bass, piano, guitar, organ, strings, brass, lead;
                  a rock beat at 110
    2 Electronic  a four-on-the-floor kick, off-beat hats, a clap; synth
                  bass, pads, arp, lead at 124
    3 Chiptune    square and saw leads, a fast beat with a light swing at 150
 ---------------------------------------------------------------*/
struct tpl {
    unsigned char bpm, key, swing;
    unsigned char prog[NT];             /* (track 0 the drums) */
    unsigned int beat[4];               /* kick, snare, closed hat, open hat or clap: a bar's 16 steps, bit 15 first */
    unsigned char beatn[4];
};
static const char *const tnames[3][NT] = {
    { "Drums", "Bass", "Piano", "Guitar", "Organ", "Strings", "Brass", "Lead" },
    { "Drums", "Sub", "Bass", "Pad", "Stab", "Arp", "Lead", "Bells" },
    { "Drums", "Lead", "Echo", "Bass", "Arp", "Pad", "Blip", "Bell" } };
static const struct tpl tpls[3] = {
    { 110, 4, 50, { 0, 33, 0, 27, 16, 48, 61, 29 },
      { 0x8080, 0x0808, 0xAAAA, 0x0000 }, { 36, 38, 42, 46 } },
    { 124, 9 | 0x80, 54, { 0, 38, 39, 89, 7, 81, 80, 14 },
      { 0x8888, 0x0808, 0x2222, 0x0000 }, { 36, 39, 42, 46 } },
    { 150, 0, 58, { 0, 80, 80, 38, 81, 88, 12, 9 },
      { 0x8822, 0x0808, 0xAAAA, 0x0001 }, { 36, 38, 42, 49 } } };

void cr_template(void)
{
    const struct tpl *p;
    unsigned char t, r, s, b, k = cr_a;     /* (cr_a: patch_make's own too) */
    if (!k)
        return;
    p = tpls + k - 1;
    song.bpm = p->bpm;
    song.key = p->key;
    song.swing = p->swing;
    for (t = 0; t < NT; ++t) {
        strcpy(trk[t].name, tnames[k - 1][t]);
        if (t)
            trk[t].prog = p->prog[t];
        patch_make(t);
        trk_apply(t);
    }
    for (b = 0; b < song.bars; ++b)
        for (r = 0; r < 4; ++r)
            for (s = 0; s < 16; ++s)
                if (p->beat[r] & (0x8000u >> s)) {
                    nb.tick = b * bar_ticks() + s * 24;
                    nb.dur = 24;
                    nb.pitch = p->beatn[r];
                    nb.vel = r == 2 && (s & 2) ? 70 : r == 0 && !s ? 120 : 100;
                    nb.flags = nb.spare = 0;
                    mdl_insert(0);
                }
    song_apply();
    eng_swing(song.swing);
    far_bank = reg_bank;
    far_call(reg_new_song);
    dirty = 0;
}

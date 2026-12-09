/*
 * tone.c -- Veranda Composer's Tone panel (overlay 11: co.h; the approved
 * design's "Tone", DECISIONS V221): under the Tracks view's lanes, for the
 * chosen track: its picture twice the size, six knobs, the octave, the
 * velocity's response (Feel or Flat), and Try it: a two-octave keyboard to
 * play the sound with the pointer or the keys A-K.
 *
 * The FM knobs are offsets over the sound's patch, which itself is not
 * touched (main.c, patch_make): Bright the modulators' TL, Attack and
 * Release every operator's AR and RR, Vibrato the channel's PMS with the
 * global LFO; Volume and Pan the track's own. A drum track has Volume and
 * Pan only (its kit's patches are the ROM's).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY11")
#pragma rodata-name ("OVL11RO")
#pragma data-name ("OVL11DATA")
#pragma bss-name ("OVL11BSS")

#define P0      42              /* the panel: card rows 42-56 */
#define KN_Y    47              /* the knobs' card row */
#define KB_X    55              /* Try it's keyboard: cards 55-78, rows 48-54 */
#define KB_Y    48
#define KB_LO   48              /* its first key: C3 */
#define WHITE_W 12
static unsigned char kdrag = 0xFF;      /* the knob dragged */
static unsigned int kd_y;
static signed char kd_v;
static unsigned char key_lit = 0xFF;    /* the key shown pressed */

enum { K_VOL, K_PAN, K_BRIGHT, K_ATT, K_REL, K_VIB, NKNOB };
static const char *const kname[NKNOB] = { "Volume", "Pan", "Bright", "Attack", "Release", "Vibrato" };
static const signed char kmin[NKNOB] = { 0, 0, -8, -8, -8, 0 };
static const signed char kmax[NKNOB] = { 15, 2, 8, 8, 8, 7 };

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static signed char kget(unsigned char i)
{
    struct track *k = trk + cur_t;
    switch (i) {
    case K_VOL: return k->vol;
    case K_PAN: return k->pan == PAN_L ? 0 : k->pan == PAN_C ? 1 : 2;
    case K_BRIGHT: return k->bright;
    case K_ATT: return k->attack;
    case K_REL: return k->release;
    }
    return k->vib;
}

static void kset(unsigned char i, signed char v)
{
    struct track *k = trk + cur_t;
    switch (i) {
    case K_VOL: k->vol = v; break;
    case K_PAN: k->pan = v == 0 ? PAN_L : v == 1 ? PAN_C : PAN_R; break;
    case K_BRIGHT: k->bright = v; break;
    case K_ATT: k->attack = v; break;
    case K_REL: k->release = v; break;
    default: k->vib = v; break;
    }
}

static unsigned char knobs_n(void) { return trk[cur_t].kind == 1 ? 2 : NKNOB; }
/* (V660) a PSG sound: Bright its pulse's width, Vibrato its wave (0-3) */
static signed char khi(unsigned char i) { return i == K_VIB && trk[cur_t].kind == K_PSG ? 3 : kmax[i]; }
static const char *const pwave[4] = { "Pulse", "Saw", "Triangle", "Noise" };

static void knob(unsigned char i)
{
    unsigned char x = 12 + i * 7, face;
    unsigned int cx = x * 8 + 12, w;
    signed char v = kget(i), lo = kmin[i], hi = khi(i);
    char *p = sb;
    const char *nm = kname[i];
    unsigned char psg = trk[cur_t].kind == K_PSG;
    if (psg && i == K_BRIGHT)
        nm = "Width";
    if (psg && i == K_VIB)
        nm = "Wave";
    face = (unsigned char)((unsigned int)(v - lo) * 16 / (hi - lo));
    clear(x * 8 - 16, KN_Y * 8 - 16, x * 8 + 39, KN_Y * 8 + 35);
    w = ft_width(nm, 0);
    ft_text(cx - w / 2, KN_Y * 8 - 16, nm, 0);
    PIC(pics_bank, lo < 0 || i == K_PAN ? P_KNOBB(face) : P_KNOB(face), x, KN_Y, 3, 3, PIC_COPY);
    if (i == K_PAN)
        strcpy(sb, v == 0 ? "Left" : v == 1 ? "Centre" : "Right");
    else if (i == K_VIB && psg)
        strcpy(sb, pwave[v & 3]);
    else if (i == K_VIB && !v)
        strcpy(sb, "Off");
    else {
        if (lo < 0 && v > 0)
            *p++ = '+';
        if (v < 0) {
            *p++ = '-';
            v = -v;
        }
        ui_num(p, (unsigned char)v);
    }
    w = ft_width(sb, FT_SMALL);
    ft_text(cx - w / 2, KN_Y * 8 + 24, sb, FT_SMALL);
}

void tone_knobs(void)
{
    unsigned char i;
    clear(12 * 8 - 16, KN_Y * 8 - 16, 54 * 8, KN_Y * 8 + 35);
    for (i = 0; i < knobs_n(); ++i)
        knob(i);
}

static void octave(void)
{
    char *p = sb;
    signed char o = trk[cur_t].octave;
    clear(20 * 8, 53 * 8, 22 * 8 - 1, 53 * 8 + 15);
    if (o > 0)
        *p++ = '+';
    if (o < 0) {
        *p++ = '-';
        o = -o;
    }
    ui_num(p, (unsigned char)o);
    ft_text(20 * 8 + 3, 53 * 8, sb, FT_BOLD);
}

static void feel(void)
{
    co_btn(33, 5, 53, "Feel", !trk[cur_t].flat);
    co_btn(38, 5, 53, "Flat", trk[cur_t].flat);
}

/* the keyboard's key k (0 the first white key's note KB_LO) shown pressed
   or not: the paper of its lower cards */
static unsigned char white_of(unsigned char n)
{
    static const unsigned char wi[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    return (unsigned char)((n - KB_LO) / 12 * 7 + wi[(n - KB_LO) % 12]);
}

static void key_paper(unsigned char n, unsigned char on)
{
    unsigned int x = KB_X * 8 + white_of(n) * WHITE_W;
    unsigned char c0 = (unsigned char)((x + 7) >> 3), c1 = (unsigned char)((x + WHITE_W) >> 3);
    theme_rect(c0, c1 > c0 ? c1 - c0 : 1, KB_Y + 4, 3, on ? hilite : PAPER);
}

static void try_it(void)
{
    theme_rect(KB_X, 24, KB_Y, 7, PAPER);
    PIC(kbd_bank, P_KBD_TRY, KB_X, KB_Y, 24, 7, PIC_COPY);
    key_lit = 0xFF;
}

void tone_draw(void)
{
    struct track *k = trk + cur_t;
    unsigned int x, w;
    clear(0, P0 * 8, 638, 455);
    theme_rect(0, 80, P0, 15, SIDEBAR);
    x = 8 + ft_text(8, P0 * 8 + 1, k->name, FT_BOLD) + 6;
    t_sound = cur_t;
    far_bank = trk_bank;
    far_call(trk_sound);
    strcpy(sb, gm);
    strcat(sb, k->kind == 1 ? "  .  FM drums, track " : k->kind == K_PSG ? "  .  PSG, track " : "  .  FM, track ");
    ui_num(sb + strlen(sb), cur_t + 1);
    ft_text(x, P0 * 8 + 1, sb, 0);
    co_btn(40, 13, P0, "Change sound", 0);
    /* the big picture: the 32 x 32 one doubled, on its tile */
    theme_rect(1, 8, 45, 7, PAPER);
    theme_rect(1, 8, 52, 1, k->colour);
    PIC(pics_bank, P_I32(trk_pic(cur_t)), 1, 45, 4, 4, PIC_2X);
    ui_rframe(7, 359, 72, 424);
    w = ft_width(gm, FT_SMALL);
    ft_text(40 - (w > 72 ? 36 : w / 2), 426, gm, FT_SMALL);
    tone_knobs();
    if (k->kind != 1) {
        ft_text(12 * 8, 432, "Octave", 0);
        co_btn(18, 2, 53, "-", 0);
        octave();
        co_btn(22, 2, 53, "+", 0);
        ft_text(26 * 8, 432, "Velocity", 0);
        feel();
    }
    ft_text(KB_X * 8, 359, "Try it", FT_BOLD);
    ft_text(KB_X * 8, 373, "click a key or type A-K", FT_SMALL);
    try_it();
}

static void changed(void)
{
    patch_make(cur_t);
    trk_apply(cur_t);
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

/* the note under the pointer on the keyboard, 0xFF none */
static unsigned char key_at(void)
{
    unsigned int x = ev_x - KB_X * 8, y = ev_y - KB_Y * 8;
    unsigned char w, n, r;
    static const unsigned char wn[7] = { 0, 2, 4, 5, 7, 9, 11 };
    if (ev_x < KB_X * 8 || x >= 16 * WHITE_W || ev_y < KB_Y * 8 || y >= 56)
        return 0xFF;
    w = (unsigned char)(x / WHITE_W);
    n = (unsigned char)(KB_LO + w / 7 * 12 + wn[w % 7]);
    if (y < 33) {                       /* the black keys' part */
        r = (unsigned char)(x % WHITE_W);
        if (r >= WHITE_W - WHITE_W / 3 && (wn[w % 7] == 0 || wn[w % 7] == 2 || wn[w % 7] == 5 || wn[w % 7] == 7 || wn[w % 7] == 9))
            return n + 1;
        if (r < WHITE_W / 3 && w && (wn[w % 7] == 2 || wn[w % 7] == 4 || wn[w % 7] == 7 || wn[w % 7] == 9 || wn[w % 7] == 11))
            return n - 1;
    }
    return n;
}

static void play(unsigned char n)
{
    static const unsigned char bk[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
    if (key_lit != 0xFF)
        key_paper(key_lit, 0);
    key_lit = 0xFF;
    if (!bk[n % 12]) {
        key_paper(n, 1);
        key_lit = n;
    }
    eng_audition(cur_t, trk[cur_t].kind == 1 ? n - 12 : n);
}

void tone_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3;
    unsigned char i, n;
    struct track *k = trk + cur_t;
    kdrag = 0xFF;
    n = key_at();
    if (n != 0xFF) {
        play(n);
        return;
    }
    if (cy >= P0 && cy < P0 + 2 && cx >= 40 && cx < 53) {
        far_bank = ui_bank;
        far_call(ui_sounds);
        return;
    }
    if (cy >= KN_Y - 2 && cy < KN_Y + 5) {
        for (i = 0; i < knobs_n(); ++i)
            if (cx >= 11 + i * 7 && cx < 16 + i * 7) {
                kdrag = i;
                kd_y = ev_y;
                kd_v = kget(i);
                return;
            }
        return;
    }
    if (cy >= 53 && cy < 55 && k->kind != 1) {
        if (cx >= 18 && cx < 20 && k->octave > -3)
            --k->octave;
        else if (cx >= 22 && cx < 24 && k->octave < 3)
            ++k->octave;
        else if (cx >= 33 && cx < 43) {
            k->flat = cx >= 38;
            changed();
            feel();
            return;
        } else
            return;
        changed();
        octave();
    }
}

void tone_drag(void)
{
    int v;
    if (kdrag == 0xFF)
        return;
    v = kd_v + ((int)kd_y - (int)ev_y) / (kdrag == K_PAN ? 12 : 4);
    if (v < kmin[kdrag])
        v = kmin[kdrag];
    if (v > khi(kdrag))
        v = khi(kdrag);
    if ((signed char)v == kget(kdrag))
        return;
    kset(kdrag, (signed char)v);
    changed();
    knob(kdrag);
    if (kdrag == K_VOL) {
        far_bank = trk_bank;
        far_call(tracks_header);
    }
}

void tone_release(void)
{
    kdrag = 0xFF;
    if (key_lit != 0xFF) {
        key_paper(key_lit, 0);
        key_lit = 0xFF;
    }
}

/* A-K: the white keys from C4, W E T Y U the black ones */
void tone_key(void)
{
    static const char keys[] = "awsedftgyhujk";
    const char *p = strchr(keys, ev_k | 0x20);
    if (!p || ev_k < 'A')
        return;
    play((unsigned char)(KB_LO + 12 + (p - keys)));
}

/*---------------------------------------------------------------
  (for Sounds, snd.c) the families' descriptions
 ---------------------------------------------------------------*/
/* about each family: two lines and what it is good for (original words) */
static const char *const about[57] = {
    "Struck strings: a bright attack that fades.", "Chords and melodies, soft or hard.", "Good for: ballads, pop, sketches.",
    "Tuned metal and wood, mallets and bells.", "Short notes that ring a little.", "Good for: arpeggios, music boxes.",
    "Sustained tones that hold while keyed.", "From church pipes to rock drawbars.", "Good for: pads, gospel, chiptune.",
    "Plucked strings, clean to overdriven.", "A quick attack, a moderate decay.", "Good for: riffs, strums, solos.",
    "Low and round, plucked or synthetic.", "Keeps the groove under the rest.", "Good for: house, funk, game loops.",
    "Bowed strings, solo to a section.", "A slower swell, warm and full.", "Good for: film, ballads, backing.",
    "Many voices: strings, choirs, hits.", "Thick, wide chords from one key.", "Good for: intros, swells, stabs.",
    "Trumpets, horns and synth brass.", "Bright and bold, with some bite.", "Good for: fanfares, funk, victory.",
    "Saxes, oboe, clarinet, bassoon.", "Breathy and nasal in turns.", "Good for: jazz lines, melodies.",
    "Flutes, recorders and whistles.", "Soft and airy, a pure tone.", "Good for: folk, calm themes.",
    "Synth leads: square, saw and more.", "Cuts through the mix for a tune.", "Good for: chiptune, synth-pop.",
    "Slow synth layers and textures.", "They swell in and hang in the air.", "Good for: ambient, backing chords.",
    "Synth effects: rain, crystals, sweeps.", "Colours more than notes.", "Good for: atmosphere, transitions.",
    "Instruments from around the world.", "Sitar, koto, kalimba and more.", "Good for: themes with a place in them.",
    "Tuned percussion: drums with pitch.", "Short and punchy.", "Good for: accents, rhythm parts.",
    "Sounds, not notes: wind, birds, phones.", "For effects at a moment.", "Good for: games, jokes, stingers.",
    "The ROM's kit of 61 FM drums.", "Kicks, snares, hats, toms, cymbals.", "Good for: the Drums view's steps.",
    "Your own short recordings (PCM).", "Played through VERA, mixed in software.", "Good for: hits, loops, voices.",
    "Pulse, saw, triangle and noise.", "Plays on VERA's PSG: one voice a note.", "Good for: chiptune, bleeps, hats." };


/* line t_a2 (a family's 3 a family) into gm */
void snd_about(void) { strcpy(gm, about[t_a2]); }

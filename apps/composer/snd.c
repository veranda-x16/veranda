/*
 * snd.c -- Veranda Composer's Sounds view (overlay 12: co.h; the approved
 * design's instrument browser, DECISIONS V221): a sound for the chosen
 * track. Above, its picture and "A sound for ..."; Show All, FM or
 * Samples; Favourites. At the left 18 family tiles (a picture on a tile of
 * the family's colour): the 16 General MIDI families, the drum kit and the
 * samples; under them about the sound (what it is, the chip it plays on)
 * and three quick knobs (Tone's Bright, Attack and Release). At the right
 * the family's sounds: a play button, the name, a chip tag (FM or PCM) and
 * a favourite star. Below, a keyboard to play the sound chosen, Use this
 * sound, Cancel and Undo.
 *
 * A click on a name plays C4 on it (the track sounds it, its own sound
 * kept aside); Use this sound keeps it, Cancel puts the track's sound back,
 * Undo the one before the last Use. The favourites last while Composer
 * runs.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY12")
#pragma rodata-name ("OVL12RO")
#pragma data-name ("OVL12DATA")
#pragma bss-name ("OVL12BSS")

#define TILE_Y  10
#define LIST_X  48
#define ABOUT_Y 34
#define KB_X    1
#define KB_Y    49
#define KB_LO   36
#define WHITE_W 16
#define F_DRUMS 16
#define F_SMP   17
#define F_PSG   18              /* (V660) the PSG's sounds: Show PSG */
#define C_PSG   0xC0            /* (a PSG sound's code: C_PSG + its preset) */
static unsigned char fam = 0xFF;        /* the family shown */
static unsigned char pick = 0xFF;       /* the sound picked (a program; 128 the kit; 0x80 + a slot) */
static unsigned char old_prog, old_kind, old_custom, old_vib, undo_prog = 0xFF, undo_kind;
static char old_pname[17];
static unsigned char show;              /* 0 all, 1 FM, 2 samples, 3 PSG */
static unsigned char favs[16], fav_only;
static unsigned char key_lit = 0xFF;

static const char *const fams[19] = { "Piano", "Chromatic", "Organ", "Guitar", "Bass", "Strings", "Ensemble",
    "Brass", "Reed", "Pipe", "Synth Lead", "Synth Pad", "Synth FX", "Ethnic", "Percussive", "Sound FX",
    "Drum kits", "Samples", "PSG sounds" };
/* (V660) the PSG's presets: their names; wave, width, attack, decay,
   sustain, release (co.h's PSG_BASE) */
static const char *const psg_names[NPSG] = { "Square lead", "Thin pulse", "Saw bass", "Triangle pad", "Chip arp",
    "Soft bell", "Noise hat", "Noise snare" };
static const unsigned char psg_base[NPSG][6] = {
    { 0, 63, 15, 8, 10, 10 }, { 0, 16, 15, 6, 8, 9 }, { 1, 63, 15, 9, 9, 12 }, { 2, 63, 6, 2, 12, 5 },
    { 0, 32, 15, 11, 4, 13 }, { 2, 63, 15, 5, 0, 4 }, { 3, 63, 15, 13, 0, 14 }, { 3, 63, 15, 10, 0, 11 } };
static unsigned char fam_of(unsigned char c)
{
    return c == 128 ? F_DRUMS : c >= C_PSG ? F_PSG : c > 128 ? F_SMP : c >> 3;
}
static const unsigned char famcol[18] = { SKY2, CYAN, DUSK, ORANGE, SKY2, RED, RED, YELLOW, YELLOW, GREEN,
    PURPLE, PURPLE, CYAN, ORANGE, GREEN, DUSK, ORANGE, DUSK };
static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static unsigned char fav(unsigned char p) { return favs[p >> 3] & (1 << (p & 7)); }

/* a button of h card rows (co_btn's look) */
static void btn(unsigned char x, unsigned char y, unsigned char w, unsigned char h, const char *t, unsigned char paper, unsigned char bold)
{
    unsigned int l = x * 8 + 1, r = (x + w) * 8 - 2, tp = y * 8 + 1, b = (y + h) * 8 - 2, tw = ft_width(t, bold);
    clear(l - 1, tp - 1, r + 1, b + 1);
    theme_rect(x, w, y, h, paper);
    ui_rframe(l, tp, r, b);
    WHorizontalLine(0xFF, l + 2, r, b + 1);
    WVerticalLine(0xFF, r + 1, tp + 2, b);
    ft_text(((l + r) >> 1) + 1 - (tw >> 1), ((tp + b) >> 1) - 7, t, bold);
}

static void header(void)
{
    char *p;
    clear(0, 48, 638, 79);
    theme_rect(0, 80, 6, 4, SIDEBAR);
    theme_rect(0, 4, 6, 3, PAPER);
    theme_rect(0, 4, 9, 1, trk[cur_t].colour);
    PIC(pics_bank, P_I32(trk_pic(cur_t)), 0, 6, 4, 4, PIC_COPY);
    strcpy(sb, "A sound for ");
    strcat(sb, trk[cur_t].name);
    ft_text(38, 48, sb, FT_BOLD);
    strcpy(sb, "track ");
    p = ui_num(sb + 6, cur_t + 1);
    strcpy(p, ": now ");
    t_sound = cur_t;
    far_bank = trk_bank;
    far_call(trk_sound);
    strcat(sb, gm);
    ft_text(38, 62, sb, FT_SMALL);
    ft_text(30 * 8, 54, "Show", FT_SMALL);
    co_btn(34, 7, 7, "All", show == 0);
    co_btn(41, 7, 7, "FM", show == 1);
    co_btn(48, 7, 7, "Samples", show == 2);
    co_btn(55, 7, 7, "PSG", show == 3);
    co_btn(64, 15, 7, "Favourites", fav_only);
    WHorizontalLine(0xFF, 0, 638, 79);
}

static void tile(unsigned char i)
{
    unsigned char x = (i % 6) * 8, y = TILE_Y + (i / 6) * 8, sel = i == fam, dim;
    unsigned int X = x * 8, Y = y * 8, w;
    dim = (show == 1 && i == F_SMP) || (show == 2 && i < F_SMP) || show == 3;
    clear(X, Y, X + 63, Y + 63);
    theme_rect(x, 8, y, 8, sel ? hilite : dim ? CHROME : PAPER);
    theme_rect(x + 2, 4, y + 1, 3, PAPER);
    theme_rect(x + 2, 4, y + 4, 1, famcol[i]);
    PIC(pics_bank, P_I32(i == F_DRUMS ? PI_DRUMS : i == F_SMP ? PI_SAMPLE : i), x + 2, y + 1, 4, 4, PIC_COPY);
    w = ft_width(fams[i], sel ? FT_SMALL | FT_BOLD : FT_SMALL);
    ft_text(X + 32 - w / 2, (y + 5) * 8 + 1, fams[i], sel ? FT_SMALL | FT_BOLD : FT_SMALL);
    ui_rframe(X + 1, Y + 1, X + 62, Y + 62);
    if (sel)
        ui_rframe(X + 2, Y + 2, X + 61, Y + 61);
}

static void knobs(void)
{
    static const char *const kn[3] = { "Bright", "Attack", "Release" };
    signed char v[3];
    unsigned char k, x;
    unsigned int w;
    char *p;
    v[0] = trk[cur_t].bright;
    v[1] = trk[cur_t].attack;
    v[2] = trk[cur_t].release;
    for (k = 0; k < 3; ++k) {
        const char *n = k || fam != F_PSG ? kn[k] : "Width";
        x = 3 + k * 7;
        clear(x * 8 - 16, 43 * 8 - 16, x * 8 + 39, 43 * 8 + 35);
        w = ft_width(n, 0);
        ft_text(x * 8 + 12 - w / 2, 43 * 8 - 16, n, 0);
        PIC(pics_bank, P_KNOBB((unsigned char)(v[k] + 8)), x, 43, 3, 3, PIC_COPY);
        p = sb;
        if (v[k] > 0)
            *p++ = '+';
        if (v[k] < 0)
            *p++ = '-';
        ui_num(p, v[k] < 0 ? -v[k] : v[k]);
        w = ft_width(sb, FT_SMALL);
        ft_text(x * 8 + 12 - w / 2, 43 * 8 + 24, sb, FT_SMALL);
    }
}

static void about_panel(void)
{
    unsigned char f = fam, k;
    clear(0, ABOUT_Y * 8, LIST_X * 8 - 2, 383);
    theme_rect(0, LIST_X, ABOUT_Y, 14, SIDEBAR);
    if (pick < 128) {
        gm_prog = pick;
        far_bank = trk_bank;
        far_call(gm_name);
        ft_text(8, 274, gm, FT_BOLD);
    } else
        ft_text(8, 274, fams[f], FT_BOLD);
    for (k = 0; k < 3; ++k) {
        t_a2 = f * 3 + k;
        far_bank = tone_bank;
        far_call(snd_about);
        if (k == 1 && f < F_DRUMS)
            strcpy(gm, "Plays on the YM2151: one FM voice a note.");
        ft_text(8, 290 + 12 * k, gm, FT_SMALL);
    }
    if (f < F_DRUMS || f == F_PSG) {
        knobs();
        ft_text(25 * 8, 328, "Tweak it here or in", FT_SMALL);
        ft_text(25 * 8, 338, "Tone on the Tracks view.", FT_SMALL);
        ft_text(25 * 8, 352, "Saved with the song.", FT_SMALL);
    }
    WVerticalLine(0xFF, 383, 80, 383);
}

static unsigned char nitems(void)
{
    if (fam == F_DRUMS)
        return 1;
    if (fam == F_SMP)
        return nslots;
    return 8;                           /* (a family's 8 programs; the PSG's NPSG presets) */
}

static unsigned char item_code(unsigned char k)
{
    if (fam == F_DRUMS)
        return 128;
    if (fam == F_SMP)
        return 0x80 | (k + 1);
    if (fam == F_PSG)
        return C_PSG + k;
    return (unsigned char)(fam * 8 + k);
}

static void item(unsigned char k)
{
    unsigned char y = 12 + k * 2, code = item_code(k), sel = code == pick, f;
    unsigned int Y = y * 8, tw;
    const char *chip = fam == F_SMP ? "PCM" : fam == F_PSG ? "PSG" : "FM";
    clear(LIST_X * 8, Y, 623, Y + 15);
    theme_rect(LIST_X, 30, y, 2, sel ? hilite : k & 1 ? SIDEBAR : PAPER);
    ui_rframe(49 * 8 + 1, Y + 1, 51 * 8 - 2, Y + 14);
    for (f = 0; f < 4; ++f)
        WVerticalLine(0xFF, 49 * 8 + 5 + f, Y + 4 + f, Y + 11 - f);
    if (code < 128) {
        gm_prog = code;
        far_bank = trk_bank;
        far_call(gm_name);
    } else if (code == 128)
        strcpy(gm, "FM drum kit (ROM)");
    else if (code >= C_PSG)
        strcpy(gm, psg_names[code - C_PSG]);
    else {
        t_slot = code & 0x7F;
        far_bank = smp_bank;
        far_call(smp_name);
    }
    ft_text(52 * 8, Y, gm, sel ? FT_BOLD : 0);
    tw = ft_width(chip, FT_SMALL) + 6;
    SetPattern(1);
    WRectangle(70 * 8, Y + 3, 70 * 8 + tw, Y + 13);
    ft_text(70 * 8 + 3, Y + 2, chip, FT_SMALL | FT_CUT);
    if (code < 128 && fav(code))
        PIC(pics_bank, P_I16(PS_STAR), 75, y, 2, 2, PIC_COPY);
    else
        ui_rframe(75 * 8 + 4, Y + 4, 75 * 8 + 11, Y + 11);
}

static void list(void)
{
    unsigned char k, n = nitems();
    char *p;
    clear(LIST_X * 8, 80, 623, 383);
    theme_rect(LIST_X, 30, TILE_Y, 38, PAPER);
    ft_text(49 * 8, 80, fams[fam], FT_BOLD);
    p = ui_num(sb, n);
    strcpy(p, fam == F_SMP ? (n == 1 ? " sample" : " samples") : fam == F_DRUMS ? " kit" : fam == F_PSG ? " sounds" : " FM sounds");
    ft_text(49 * 8 + ft_width(fams[fam], FT_BOLD) + 8, 82, sb, FT_SMALL);
    if (fam == F_SMP && !n)
        ft_text(49 * 8, 100, "No samples yet: import them in Samples.", FT_SMALL);
    for (k = 0; k < n; ++k)
        if (!fav_only || (item_code(k) < 128 && fav(item_code(k))))
            item(k);
    theme_rect(78, 2, TILE_Y, 38, CHROME);
    WHorizontalLine(0xFF, 0, 638, 383);
}

static void bottom(void)
{
    clear(0, 384, 638, 455);
    theme_rect(0, 80, 48, 9, CHROME);
    theme_rect(KB_X, 58, KB_Y, 7, PAPER);
    PIC(kbd_bank, P_KBD_SND, KB_X, KB_Y, 58, 7, PIC_COPY);
    key_lit = 0xFF;
    btn(61, 49, 18, 4, "Use this sound", GREEN, FT_BOLD);
    btn(61, 53, 9, 3, "Cancel", PAPER, 0);
    btn(70, 53, 9, 3, "Undo", PAPER, 0);
}

static unsigned char cur_code(void)
{
    struct track *k = trk + cur_t;
    return k->kind == 1 ? 128 : k->kind == 2 ? 0x80 | k->slot : k->kind == K_PSG ? C_PSG + (k->prog & 7) : k->prog;
}

void snd_draw(void)
{
    unsigned char i, c;
    struct track *k = trk + cur_t;
    if (fam == 0xFF || pick == 0xFF) {
        c = cur_code();
        pick = c;
        fam = fam_of(c);
        if (fam == F_PSG)
            show = 3;
        old_prog = k->prog;
        old_kind = k->kind;
        old_custom = k->custom;
        old_vib = k->vib;
        memcpy(old_pname, k->pname, 17);
    }
    header();
    if (show == 3)
        fam = F_PSG;
    else if (fam == F_PSG)
        fam = fam_of(cur_code() < C_PSG ? cur_code() : 0);
    for (i = 0; i < 18; ++i)
        tile(i);
    about_panel();
    list();
    bottom();
}

/* (V660) the track a PSG one, preset i: its base into the presets bank
   (through the stack: the bank mapped hides this overlay), its name, its wave */
static void psg_set(unsigned char i)
{
    struct track *k = trk + cur_t;
    unsigned char b[6];
    memcpy(b, psg_base[i], 6);
    pre_poke(b, PSG_BASE(cur_t), 6);
    k->kind = K_PSG;
    k->custom = 0;
    k->prog = i;
    k->vib = b[0];
    strcpy(k->pname, psg_names[i]);
}

/* the track sounds code c (kept aside: Cancel puts it back) */
static void try_sound(unsigned char c)
{
    struct track *k = trk + cur_t;
    if (c >= C_PSG) {                   /* (V660) a PSG preset: its base, its wave the Tone's */
        psg_set(c - C_PSG);
        patch_make(cur_t);
    } else if (c == 128)
        k->kind = 1;
    else if (c > 128) {
        k->kind = 2;
        k->slot = c & 0x7F;
    } else {
        k->kind = 0;
        k->prog = c;
        k->custom = 0;
        patch_make(cur_t);
    }
    trk_apply(cur_t);
    eng_audition(cur_t, k->kind == 1 ? 38 : 60);
}

static void back(void)
{
    struct track *k = trk + cur_t;
    if (old_kind == K_PSG)
        psg_set(old_prog & 7);
    k->prog = old_prog;
    k->kind = old_kind;
    k->custom = old_custom;
    k->vib = old_vib;
    memcpy(k->pname, old_pname, 17);
    if (k->kind != 1)
        patch_make(cur_t);
    trk_apply(cur_t);
}

/* leaving the view: what was tried and not used goes back */
void snd_leave(void)
{
    if (pick != 0xFF && pick != cur_code())
        ;
    back();
    pick = fam = 0xFF;
}

static void use(void)
{
    struct track *k = trk + cur_t;
    undo_prog = old_prog;
    undo_kind = old_kind;
    try_sound(pick);
    old_prog = k->prog;
    old_kind = k->kind;
    old_custom = k->custom;
    old_vib = k->vib;
    memcpy(old_pname, k->pname, 17);
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
    header();
    co_status("The track's sound is set");
    LOG("CO SOUND USED");
}

static void key_paper(unsigned char n, unsigned char on)
{
    static const unsigned char wi[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    unsigned int x = KB_X * 8 + ((n - KB_LO) / 12 * 7 + wi[(n - KB_LO) % 12]) * WHITE_W;
    theme_rect((unsigned char)((x + 7) >> 3), 2, KB_Y + 4, 3, on ? hilite : PAPER);
}

void snd_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3, x, y;
    unsigned char i, k, w, n, r;
    static const unsigned char wn[7] = { 0, 2, 4, 5, 7, 9, 11 };
    if (cy >= 7 && cy < 9) {
        if (cx >= 34 && cx < 62) {
            show = (unsigned char)((cx - 34) / 7);
            snd_draw();                 /* (V660: 3 the PSG's) */
        } else if (cx >= 64 && cx < 79) {
            fav_only = !fav_only;
            header();
            list();
        }
        return;
    }
    if (cy >= TILE_Y && cy < TILE_Y + 24 && cx < 48) {
        i = (unsigned char)((cy - TILE_Y) / 8 * 6 + cx / 8);
        if (i >= 18 || (show == 1 && i == F_SMP) || (show == 2 && i < F_SMP) || show == 3)
            return;
        k = fam;
        fam = i;
        tile(k);
        tile(i);
        about_panel();
        list();
        return;
    }
    if (cy >= 41 && cy < 47 && cx < 22 && (fam < F_DRUMS || fam == F_PSG)) {      /* the quick knobs: a click above or below */
        k = (unsigned char)((cx - 2) / 7);
        n = ev_y < 43 * 8 + 12;
        {
            signed char *v = k == 0 ? &trk[cur_t].bright : k == 1 ? &trk[cur_t].attack : &trk[cur_t].release;
            if (n && *v < 8)
                ++*v;
            else if (!n && *v > -8)
                --*v;
        }
        patch_make(cur_t);
        trk_apply(cur_t);
        knobs();
        dirty = 1;
        return;
    }
    if (cy >= 12 && cy < 47 && cx >= LIST_X && cx < 78) {
        k = (unsigned char)((cy - 12) / 2);
        if (k >= nitems())
            return;
        if (cx >= 75 && cx < 77 && item_code(k) < 128) {
            n = item_code(k);
            favs[n >> 3] ^= 1 << (n & 7);
            item(k);
            return;
        }
        n = pick;
        pick = item_code(k);
        for (i = 0; i < nitems(); ++i)
            if (item_code(i) == n || item_code(i) == pick)
                item(i);
        about_panel();
        try_sound(pick);
        return;
    }
    if (cy >= KB_Y && cy < KB_Y + 7 && cx >= KB_X && cx < KB_X + 58) {
        x = ev_x - KB_X * 8;
        y = ev_y - KB_Y * 8;
        w = (unsigned char)(x / WHITE_W);
        n = (unsigned char)(KB_LO + w / 7 * 12 + wn[w % 7]);
        r = (unsigned char)(x % WHITE_W);
        if (y < 33 && r >= WHITE_W - WHITE_W / 3 && wn[w % 7] != 4 && wn[w % 7] != 11)
            ++n;
        else if (y < 33 && r < WHITE_W / 3 && w && wn[w % 7] != 0 && wn[w % 7] != 5)
            --n;
        if (key_lit != 0xFF)
            key_paper(key_lit, 0);
        key_lit = 0xFF;
        if (n == KB_LO || (n - KB_LO) % 12 == 0 || wn[0] == 0) {
            static const unsigned char bk[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
            if (!bk[n % 12]) {
                key_paper(n, 1);
                key_lit = n;
            }
        }
        eng_audition(cur_t, n);
        return;
    }
    if (cx >= 61 && cx < 79 && cy >= 49 && cy < 56) {
        if (cy < 53)
            use();
        else if (cx < 70) {
            back();
            pick = cur_code();
            fam = fam_of(pick);
            snd_draw();
            co_status("Back to the track's sound");
        } else if (undo_prog != 0xFF) {
            old_prog = undo_prog;
            old_kind = undo_kind;
            old_custom = 0;
            back();
            undo_prog = 0xFF;
            pick = fam = 0xFF;
            snd_draw();
            co_status("The last change undone");
        }
    }
}

void snd_key(void)
{
    if (ev_k == CR)
        use();
}

#ifdef CO_TEST
void t_snd_pick(void) { fam = t_a >> 3; pick = t_a; try_sound(pick); }
void t_snd_use(void) { use(); }
#endif

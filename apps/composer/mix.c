/*
 * mix.c -- Veranda Composer's Mixer view (overlay 8, with cor.c: co.h; the approved
 * design's sixth tab, DECISIONS V231). A strip a track, 8 cards wide, and
 * the master's at the right:
 *
 *   rows 6-9    the instrument's picture on a tile of the track's colour
 *   rows 10-12  its name (bold), its sound
 *   rows 13-17  Pan: a knob (drag it up or down: left, centre, right)
 *   rows 19-46  Volume: a fader, 0-15 (drag its thumb or click on its
 *               track), the value under it
 *   rows 49-50  M and S, inverted when on
 *   rows 52-53  four note lights: the notes it sounds now
 *   rows 55-56  a band of the track's colour
 *
 * The values are the tracks' own (their headers on Tracks and Tone show
 * the same) and the master volume the control bar's: changed here, they
 * are changed there. The chosen track's strip has the highlight.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY8")
#pragma rodata-name ("OVL8RO")
#pragma data-name ("OVL8DATA")
#pragma bss-name ("OVL8BSS")

#define SW      8               /* a strip's cards */
#define FY0     160             /* the fader's travel: 15 at the top */
#define FY1     360
static unsigned char lights[NT];
static unsigned char drag_t = 0xFF, drag_k;     /* the strip dragged; 1 the fader, 2 the pan */
static unsigned int drag_y;
static unsigned char drag_v;

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static void ctext(unsigned int cx, unsigned int y, const char *s, unsigned char mode)
{
    ft_text(cx - ft_width(s, mode) / 2, y, s, mode);
}

static void small_btn(unsigned char cx, unsigned char cy, const char *t, unsigned char on)
{
    unsigned int x = (unsigned int)cx * 8 + 1, y = (unsigned int)cy * 8 + 1;
    theme_rect(cx, 2, cy, 2, PAPER);
    clear(x - 1, y - 1, x + 14, y + 14);
    if (on) {
        SetPattern(1);
        WRectangle(x, y, x + 13, y + 13);
        ft_text(x + 4, y, t, FT_BOLD | FT_CUT);
    } else {
        ui_rframe(x, y, x + 13, y + 13);
        ft_text(x + 4, y, t, 0);
    }
}

/* strip i's fader (i NT: the master's) at value v (0-15) */
static void fader(unsigned char i, unsigned char v)
{
    unsigned int x = i * SW * 8 + 32, y = FY1 - (unsigned int)(FY1 - FY0) * v / 15, k;
    clear(x - 12, FY0 - 6, x + 12, FY1 + 22);
    for (k = 0; k <= 15; k += 3)        /* (the scale) */
        WHorizontalLine(0xFF, x - 11, x - 8, FY1 - (unsigned int)(FY1 - FY0) * k / 15);
    WVerticalLine(0xFF, x - 1, FY0, FY1);
    WVerticalLine(0xFF, x, FY0, FY1);
    WVerticalLine(0xFF, x + 1, FY0, FY1);
    SetPattern(1);
    WRectangle(x - 1, y, x + 1, FY1);
    SetPattern(0);
    clear(x - 7, y - 5, x + 7, y + 5);
    ui_rframe(x - 7, y - 5, x + 7, y + 5);
    WHorizontalLine(0xFF, x - 4, x + 4, y);
    ui_num(sb, v);
    ctext(x, FY1 + 8, sb, FT_BOLD);
}

static void pan(unsigned char i)
{
    unsigned char x = i * SW + 2, p = trk[i].pan;
    unsigned int cx = x * 8 + 12;
    clear(i * SW * 8 + 2, 13 * 8, (i + 1) * SW * 8 - 3, 17 * 8 + 7);
    ctext(cx, 13 * 8 - 2, "Pan", FT_SMALL);
    PIC(pics_bank, P_KNOBB(p == PAN_L ? 0 : p == PAN_C ? 8 : 16), x, 14, 3, 3, PIC_COPY);
    ctext(cx, 17 * 8, p == PAN_L ? "Left" : p == PAN_C ? "Centre" : "Right", FT_SMALL);
}

static void light(unsigned char t, unsigned char n)
{
    unsigned int x0 = t * SW * 8 + 12, y = 52 * 8 + 4, x;
    unsigned char k;
    for (k = 0; k < 4; ++k) {
        x = x0 + k * 10;
        clear(x, y, x + 6, y + 7);
        if (k < n) {
            SetPattern(1);
            WRectangle(x, y, x + 6, y + 7);
            SetPattern(0);
        } else
            WFrameRectangle(0xFF, x, y, x + 6, y + 7);
    }
    lights[t] = n;
}

static void strip(unsigned char t)
{
    unsigned char x = t * SW, w;
    unsigned int X = x * 8;
    struct track *k = trk + t;
    clear(X, 48, X + SW * 8 - 1, 455);
    theme_rect(x, SW, 6, 49, t == cur_t ? hilite : t & 1 ? SIDEBAR : PAPER);
    theme_rect(x + 2, 4, 6, 3, PAPER);
    theme_rect(x + 2, 4, 9, 1, k->colour);
    PIC(pics_bank, P_I32(trk_pic(t)), x + 2, 6, 4, 4, PIC_COPY);
    ctext(X + 32, 80, k->name, FT_BOLD);
    t_sound = t;
    far_bank = trk_bank;
    far_call(trk_sound);
    for (w = (unsigned char)strlen(gm); w > 1 && ft_width(gm, FT_SMALL) > 60;) {
        while (gm[--w - 1] == ' ')      /* (too long: cut, "..." at its end) */
            --w;
        strcpy(gm + w, "...");
    }
    ctext(X + 32, 91, gm, FT_SMALL);
    pan(t);
    fader(t, k->vol);
    small_btn(x + 1, 49, "M", k->mute);
    small_btn(x + 5, 49, "S", k->solo);
    light(t, 0);
    theme_rect(x, SW, 55, 2, k->colour);
    WVerticalLine(0xFF, X + SW * 8 - 1, 48, 455);
}

static void master(void)
{
    unsigned char x = NT * SW;
    unsigned int X = x * 8;
    clear(X, 48, 638, 455);
    theme_rect(x, 80 - x, 6, 51, CHROME);
    theme_rect(x + 3, 2, 7, 2, PAPER);
    PIC(pics_bank, P_I16(PS_SPEAKER), x + 3, 7, 2, 2, PIC_COPY);
    ctext(X + 32, 80, "Master", FT_BOLD);
    ctext(X + 32, 91, "all tracks", FT_SMALL);
    fader(NT, 15 - song.master);
    ctext(X + 32, 49 * 8, "PCM too", FT_SMALL);
}

void mix_draw(void)
{
    unsigned char t;
    for (t = 0; t < NT; ++t)
        strip(t);
    master();
}

static void edited(void)
{
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

static void set_vol(unsigned char t, int v)
{
    v = v < 0 ? 0 : v > 15 ? 15 : v;
    if (t == NT) {
        if (15 - v == song.master)
            return;
        song.master = (unsigned char)(15 - v);
        e_master = song.master * 4;
        fader(NT, (unsigned char)v);
        far_bank = ui_bank;             /* (the control bar's slider too) */
        far_call(ui_master);
    } else {
        if (v == trk[t].vol)
            return;
        trk[t].vol = (unsigned char)v;
        trk_apply(t);
        fader(t, (unsigned char)v);
    }
    edited();
}

static int v_at(unsigned int y)
{
    return y >= FY1 ? 0 : y <= FY0 ? 15 : (int)((FY1 - y) * 15 + (FY1 - FY0) / 2) / (FY1 - FY0);
}

void mix_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3;
    unsigned char t = (unsigned char)(cx / SW), o, x;
    drag_t = 0xFF;
    if (t > NT)
        return;
    x = (unsigned char)(cx - t * SW);
    if (cy >= 19 && cy < 48) {          /* the fader */
        drag_t = t;
        drag_k = 1;
        set_vol(t, v_at(ev_y));
        return;
    }
    if (t == NT)
        return;
    if (cy >= 13 && cy < 18) {          /* the pan knob */
        drag_t = t;
        drag_k = 2;
        drag_y = ev_y;
        drag_v = trk[t].pan == PAN_L ? 0 : trk[t].pan == PAN_C ? 1 : 2;
        return;
    }
    if (cy >= 49 && cy < 51 && (x == 1 || x == 2 || x == 5 || x == 6)) {
        if (x < 3)
            trk[t].mute = !trk[t].mute;
        else
            trk[t].solo = !trk[t].solo;
        solo_apply();
        edited();
        small_btn(t * SW + 1, 49, "M", trk[t].mute);
        small_btn(t * SW + 5, 49, "S", trk[t].solo);
        return;
    }
    if (cy < 13) {                      /* the picture, the name: the track chosen, heard */
        o = cur_t;
        cur_t = t;
        if (o != t)
            strip(o);
        strip(t);
        eng_audition(t, trk[t].kind == 1 ? 36 : 60);
    }
}

void mix_drag(void)
{
    int d;
    static const unsigned char pans[3] = { PAN_L, PAN_C, PAN_R };
    if (drag_t == 0xFF)
        return;
    if (drag_k == 1) {
        set_vol(drag_t, v_at(ev_y));
        return;
    }
    d = drag_v + ((int)drag_y - (int)ev_y) / 12;
    d = d < 0 ? 0 : d > 2 ? 2 : d;
    if (pans[d] == trk[drag_t].pan)
        return;
    trk[drag_t].pan = pans[d];
    trk_apply(drag_t);
    pan(drag_t);
    edited();
}

void mix_release(void) { drag_t = 0xFF; }

/* the note lights while the song plays */
void mix_tick(void)
{
    unsigned char t, c, n[NT];
    memset(n, 0, NT);
    for (c = 0; c < 8; ++c)
        if (v_note[c] != 0xFF && n[v_trk[c] & 7] < 4)
            ++n[v_trk[c] & 7];
    for (t = 0; t < NT; ++t)
        if (n[t] != lights[t])
            light(t, n[t]);
}

#ifdef CO_TEST
void t_mix_vol(void) { set_vol(t_a, t_b); }
#endif

/*---------------------------------------------------------------
  (V232) File > New: the templates to start from (cor.c's), four tiles
 ---------------------------------------------------------------*/
static const char *const tn[4] = { "Empty", "Band", "Electronic", "Chiptune" };
static const char *const td[4][2] = { { "Eight tracks,", "no notes yet." }, { "A rock beat, bass,", "keys, guitar, 110." },
    { "Four on the floor,", "synths, 124." }, { "Squares and saws,", "a fast beat, 150." } };
static const unsigned char tp[4] = { PI_PIANO, PI_GUITAR, PI_PAD, PI_LEAD };
static const unsigned char tc[4] = { SIDEBAR, ORANGE, PURPLE, CYAN };

void tpl_draw(void)
{
    unsigned char i, x;
    unsigned int X;
    clear(0, 48, 638, 455);
    theme_rect(0, 80, 6, 51, PAPER);
    ft_text(16, 64, "A new song: start from", FT_BOLD);
    ft_text(16, 80, "Choose one; you can change everything later.", FT_SMALL);
    for (i = 0; i < 4; ++i) {
        x = 4 + i * 19;
        X = x * 8;
        theme_rect(x, 16, 13, 16, SIDEBAR);
        theme_rect(x + 6, 4, 15, 3, PAPER);
        theme_rect(x + 6, 4, 18, 1, tc[i]);
        PIC(pics_bank, P_I32(tp[i]), x + 6, 15, 4, 4, PIC_COPY);
        ui_rframe(X + 1, 13 * 8 + 1, X + 126, 29 * 8 - 2);
        ctext(X + 64, 21 * 8, tn[i], FT_BOLD);
        ctext(X + 64, 23 * 8, td[i][0], FT_SMALL);
        ctext(X + 64, 24 * 8 + 2, td[i][1], FT_SMALL);
    }
    co_status("Click a template");
}

void tpl_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3;
    unsigned char i;
    if (cy < 13 || cy >= 29 || cx < 4)
        return;
    i = (unsigned char)((cx - 4) / 19);
    if (i > 3 || cx - 4 - i * 19 >= 16)
        return;
    cr_a = i;
    cr_template();
    tpl_mode = 0;
    LOG("CO TEMPLATE");
}

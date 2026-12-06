/*
 * tracks.c -- Veranda Composer's Tracks view (overlay 4: co.h; the
 * approved design's "Tracks", DECISIONS V220): above, the cycle band and
 * the ruler; a lane a track, 4 card rows each: its header (a colour tab,
 * the instrument's picture on a tile of the track's colour, the name, the
 * sound, a volume slider, M and S inverted when on, four note lights: the
 * notes it sounds now) and its pattern as a region over the loop's bars
 * (its name, the notes drawn small; the chosen track's region with its
 * title strip inverted; a muted track's regions under a 50 % pattern).
 * Under the lanes the song's length, and Tone (tone.c, overlay 11) when
 * it is shown. And the programs' names (gm_name).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")
#include "../musickit/gmnames.h"

#define T0      18              /* the timeline: cards 18-77 */
#define TW      60
#define LANE0   8               /* the first lane's card row: 4 rows each */
#define LANE_H  4
#define INFO    40              /* the length's row */
static unsigned int ph_x = 0xFFFF;
static unsigned char lights[NT];        /* the note lights shown */
static unsigned char vdrag = 0xFF;      /* the track whose volume is dragged */
static unsigned char rdrag;             /* reg.c has the drag (V695: 2 once past DSLOP) */
static unsigned char px0, py0;          /* (V695) the press (low bytes): a click moves nothing, only a drag */
#define DSLOP   4

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

void gm_name(void)
{
    const char *p = gm_names;
    unsigned char i;
    for (i = gm_prog & 127; i; --i)
        p += strlen(p) + 1;
    strcpy(gm, p);
}

/* track t's sound into gm */
void trk_sound(void)
{
    unsigned char t = t_sound;
    if (trk[t].kind == 1)
        strcpy(gm, "FM drum kit");
    else if (trk[t].custom == 2 || trk[t].kind == K_PSG)   /* (V660: a PSG sound's name its preset's) */
        strcpy(gm, trk[t].pname);
    else {
        gm_prog = trk[t].prog;
        gm_name();
    }
}

/* (V223) the timeline's scale: a beat a card while the song fits in its 60
   cards, else 2 cards a bar, else a card a bar from bar trk_off (Left and
   Right scroll it); the lanes, the regions and the ruler are reg.c's
   (V226) */
#define t_off trk_off
#define REG(f) (far_bank = regd_bank, far_call(f))
#define REGT(f) (far_bank = reg_bank, far_call(f))
static unsigned char bar_w(void)
{
    if ((unsigned int)song.bars * song.beats <= TW)
        return song.beats;
    return song.bars * 2 <= TW ? 2 : 1;
}

/* tick t's x on the timeline (may be past it) */
static int x_of(unsigned int t)
{
    long d = (long)t - (long)t_off * bar_ticks();
    return T0 * 8 + (int)(d * 8 * bar_w() / (long)bar_ticks());
}

static void lane(unsigned char t)
{
    cr_a = t;
    REG(reg_lane);
}

static void ruler(void)
{
    clear(0, 48, T0 * 8 - 1, 63);
    theme_rect(0, T0, 6, 2, CHROME);
    ui_rframe(1, 49, 13, 62);
    ft_text(4, 48, "+", FT_BOLD);
    ui_num(sb, NT);
    strcat(sb, " tracks");
    ft_text(20, 49, sb, 0);
    WHorizontalLine(0xFF, 0, T0 * 8 - 1, 63);
    far_bank = frame_bank;               /* (ruler.c, overlay 9) */
    far_call(reg_ruler);
}

/*---------------------------------------------------------------
  a header: cards 0-17 of the lane's 4 rows
 ---------------------------------------------------------------*/
static void slider(unsigned int x0, unsigned int x1, unsigned int y, unsigned char v, unsigned char most)
{
    unsigned int k = x0 + (unsigned int)((unsigned long)(x1 - x0) * v / most);
    clear(x0 - 2, y - 3, x1 + 2, y + 4);
    WHorizontalLine(0xFF, x0, x1, y);
    WHorizontalLine(0xFF, x0, k, y + 1);
    clear(k - 1, y - 3, k + 1, y + 4);
    WFrameRectangle(0xFF, k - 1, y - 3, k + 1, y + 4);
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

static void light(unsigned char t, unsigned char n)
{
    unsigned int y = (LANE0 + LANE_H * t) * 8;
    unsigned char k;
    unsigned int x;
    for (k = 0; k < 4; ++k) {
        x = 14 * 8 + 3 + k * 7;
        clear(x, y + 21, x + 4, y + 27);
        if (k < n) {
            SetPattern(1);
            WRectangle(x, y + 21, x + 4, y + 27);
        } else
            WFrameRectangle(0xFF, x, y + 21, x + 4, y + 27);
    }
    lights[t] = n;
}

static void header(unsigned char t)
{
    unsigned char y0 = LANE0 + LANE_H * t, w;
    unsigned int y = (unsigned int)y0 << 3;
    struct track *k = trk + t;
    clear(0, y, 143, y + 31);
    theme_rect(0, 18, y0, 4, t == cur_t ? hilite : SIDEBAR);
    theme_rect(0, 1, y0, 4, k->colour);
    theme_rect(1, 4, y0, 3, PAPER);
    theme_rect(1, 4, y0 + 3, 1, k->colour);
    PIC(pics_bank, P_I32(trk_pic(t)), 1, y0, 4, 4, PIC_COPY);
    ft_text(44, y, k->name, FT_BOLD);
    t_sound = t;
    trk_sound();
    for (w = (unsigned char)strlen(gm); w && ft_width(gm, FT_SMALL) > 66; --w) {
        gm[w - 1] = '.';
        gm[w] = 0;
    }
    ft_text(44, y + 14, gm, FT_SMALL);
    slider(45, 104, y + 28, k->vol, 15);
    small_btn(14, y0, "M", k->mute);
    small_btn(16, y0, "S", k->solo);
    light(t, 0);
    WHorizontalLine(0xFF, 0, 143, y + 31);
    WVerticalLine(0xFF, 143, y, y + 31);
}

/*---------------------------------------------------------------
  a lane: its paper, the bars' dotted lines, the region
 ---------------------------------------------------------------*/
/*---------------------------------------------------------------
  the length under the lanes
 ---------------------------------------------------------------*/
static void info(void)
{
    unsigned long ms = (unsigned long)song.bars * song.beats * 60000UL / song.bpm;
    unsigned int s = (unsigned int)(ms / 1000);
    char *p;
    clear(0, INFO * 8, 638, INFO * 8 + 15);
    theme_rect(0, 80, INFO, 2, CHROME);
    p = ui_num(sb, song.bars);
    strcpy(p, song.bars == 1 ? " bar  .  " : " bars  .  ");
    p = ui_num(sb + strlen(sb), s / 60);
    *p++ = ':';
    *p++ = '0' + (s % 60) / 10;
    *p++ = '0' + s % 10;
    *p = 0;
    ft_text(6, INFO * 8 + 1, sb, FT_SMALL);
    ft_text(18 * 8, INFO * 8 + 1, "Drag: move; Shift: a linked copy; its edge: its length", FT_SMALL);
    WHorizontalLine(0xFF, 0, 638, INFO * 8 + 15);
}

void tracks_draw(void)
{
    unsigned char t;
    if (bar_w() > 1 || t_off >= song.bars)
        t_off = 0;
    ph_x = 0xFFFF;
    ruler();
    theme_rect(78, 2, LANE0, LANE_H * NT, CHROME);
    for (t = 0; t < NT; ++t) {
        header(t);
        lane(t);
    }
    info();
    if (tone_on) {
        far_bank = tone_bank;
        far_call(tone_draw);
    } else {
        clear(0, (INFO + 2) * 8, 638, 455);
        theme_rect(0, 80, INFO + 2, 15, PAPER);
    }
}

static void edited(void)
{
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

static void select_track(unsigned char t)
{
    unsigned char o = cur_t;
    cur_t = t;
    header(o);
    lane(o);
    header(t);
    lane(t);
    if (tone_on) {
        far_bank = tone_bank;
        far_call(tone_draw);
    }
}

/* the track's volume from the pointer on its slider */
static void vol_at(unsigned char t)
{
    int v = (int)((long)((int)ev_x - 45) * 15 / 59);
    if (v < 0)
        v = 0;
    if (v > 15)
        v = 15;
    if ((unsigned char)v == trk[t].vol)
        return;
    trk[t].vol = (unsigned char)v;
    trk_apply(t);
    edited();
    slider(45, 104, (LANE0 + LANE_H * t) * 8 + 28, (unsigned char)v, 15);
    if (tone_on && t == cur_t) {
        far_bank = tone_bank;
        far_call(tone_knobs);
    }
}

void tracks_press(void)
{
    unsigned int x = ev_x, y = ev_y, cx = x >> 3, cy = y >> 3, yy;
    unsigned char t;
    vdrag = 0xFF;
    rdrag = 0;
    if (cy >= INFO + 2) {
        if (tone_on) {
            far_bank = tone_bank;
            far_call(tone_press);
        }
        return;
    }
    if (cy >= 6 && cy < 8 && cx >= T0) {        /* the cycle band, the ruler: reg.c */
        rdrag = 1;
        px0 = (unsigned char)x;
        py0 = (unsigned char)y;
        REG(reg_press);
        info();
        return;
    }
    if (cy < 8 && cx < 2) {
        co_status("Eight tracks for now");
        return;
    }
    if (cy < LANE0 || cy >= LANE0 + LANE_H * NT)
        return;
    t = (unsigned char)((cy - LANE0) / LANE_H);
    yy = y - ((LANE0 + LANE_H * t) << 3);
    if (cx < 18) {
        if (cx >= 14 && yy < 16) {
            if (cx < 16)
                trk[t].mute = !trk[t].mute;
            else
                trk[t].solo = !trk[t].solo;
            solo_apply();
            edited();
            small_btn(14, LANE0 + LANE_H * t, "M", trk[t].mute);
            small_btn(16, LANE0 + LANE_H * t, "S", trk[t].solo);
            lane(t);
            return;
        }
        if (yy >= 23 && x >= 42 && x < 108) {   /* the volume */
            vdrag = t;
            vol_at(t);
            return;
        }
        if (cx >= 1 && cx < 5 && t == cur_t) {  /* the picture: Sounds */
            far_bank = ui_bank;
            far_call(ui_sounds);
            return;
        }
    }
    if (cx >= T0 && cx < T0 + TW) {             /* a region: reg.c */
        if (t != cur_t)
            select_track(t);
        rdrag = 1;
        px0 = (unsigned char)x;
        py0 = (unsigned char)y;
        REG(reg_press);
        return;
    }
    if (t == cur_t && dblClickCount) {
        dblClickCount = 0;
        far_bank = ui_bank;
        far_call(ui_edit_track);
        return;
    }
    if (t != cur_t)
        select_track(t);
    eng_audition(t, trk[t].kind == 1 ? 36 : 60);
    dblClickCount = CLICK_COUNT;
}

void tracks_drag(void)
{
    if (rdrag) {
        if (rdrag == 1) {               /* (V695) not before the pointer has gone DSLOP from the press */
            if ((unsigned char)((unsigned char)ev_x - px0 + DSLOP) <= 2 * DSLOP
                && (unsigned char)((unsigned char)ev_y - py0 + DSLOP) <= 2 * DSLOP)
                return;
            rdrag = 2;
        }
        REG(reg_drag);
    }
    else if (vdrag != 0xFF)
        vol_at(vdrag);
    else if (tone_on && ev_y >= (INFO + 2) * 8) {
        far_bank = tone_bank;
        far_call(tone_drag);
    }
}

void tracks_release(void)
{
    vdrag = 0xFF;
    if (rdrag) {
        rdrag = 0;
        REG(reg_release);
        info();
        return;
    }
    if (tone_on) {
        far_bank = tone_bank;
        far_call(tone_release);
    }
}

void tracks_key(void)
{
    unsigned char k = ev_k;
    if (k == KEY_UP || k == KEY_DOWN)
        select_track((unsigned char)((cur_t + (k == KEY_UP ? NT - 1 : 1)) & (NT - 1)));
    else if (k == CR) {
        far_bank = ui_bank;
        far_call(ui_edit_track);
    } else if ((k == KEY_RIGHT || (k == KEY_LEFT && (ev_mods & KEYM_ARROW))) && bar_w() == 1) {
        if (k == KEY_RIGHT && t_off + TW < song.bars)
            t_off += 8;
        else if (k == KEY_LEFT && t_off)
            t_off -= 8;
        else
            return;
        ruler();                        /* (V237: the headers stay) */
        for (k = 0; k < NT; ++k)
            lane(k);
    } else if (k == KEY_DELETE) {
        cr_a = 3;
        REGT(reg_cmd);
    } else if (tone_on) {
        far_bank = tone_bank;
        far_call(tone_key);
    }
}

/* the playhead over the lanes; the note lights */
void tracks_tick(void)
{
    int xp = x_of(e_now);
    unsigned int x = xp < T0 * 8 || xp >= (T0 + TW) * 8 ? 0xFFFE : (unsigned int)xp;
    unsigned char t, n[NT];
    eng_lights(n);                      /* (V660: the FM channels and the PSG voices) */
    for (t = 0; t < NT; ++t)
        if (n[t] != lights[t])
            light(t, n[t]);
    if (x == ph_x)
        return;
    ph_x = x;
    if (x == 0xFFFE)
        ph_hide();
    else
        ph_show(x, LANE0, LANE_H * NT);
}

/* the lights out when the song stops */
void tracks_idle(void)
{
    unsigned char t;
    for (t = 0; t < NT; ++t)
        if (lights[t])
            light(t, 0);
}

#ifdef CO_TEST
void t_set_prog(void) { trk[cur_t].prog = t_a; patch_make(cur_t); trk_apply(cur_t); }
#endif

/* the chosen track's header again (Tone's volume) */
void tracks_header(void) { header(cur_t); }

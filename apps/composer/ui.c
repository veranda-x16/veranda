/*
 * ui.c -- Veranda Composer's frame (overlay 1, mapped for good as appBank:
 * co.h), Veranda Look 3 "Sunroom": the menu bar with the song's name in it
 * (vr_bar_title, as Paint), the transport bar (Rewind, Stop, Play, Loop
 * as keys; the position in MIDI Player's big digits; the tempo, the time
 * signature, the length, the voices sounding), the tabs at the bottom
 * (Arrange, Piano Roll, Drums) with the status text, the keys and the
 * pointer, the main loop's work (the playhead, the position) and Alt+Tab.
 * The views draw and edit in their own overlays (roll.c, drums.c,
 * tracks.c), called through far_call.
 *
 * Drawing is on the foreground only (dispBufferOn = ST_WR_FORE); fills
 * stop short of the screen's last column (V206: the kernel fills whole
 * rows with the interrupt off, which would make the music's tick late).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <vrwin.h>
#include <theme.h>
#include "../sysui/sysui.h"

#pragma code-name ("OVERLAY1")

unsigned char view;
unsigned int ev_x, ev_y;
unsigned char ev_k, ev_mods;
static unsigned char dragging;          /* the view's drag: the button held */

#define CB_ROW  2               /* the control bar: card rows 2-5 */
#define CB_Y    16
#define VB_ROW  57              /* the view bar: card rows 57-59 */
#define VB_Y    456
#define ST_X    442             /* the status at the view bar's right */

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

/*---------------------------------------------------------------
  the control bar (card rows 2-5, V219): its ink a picture (pics.s, the
  frame's overlay), the buttons' state their papers; the display (the
  position in the big digits, the tempo, the metre, the key) and the
  master volume drawn here
 ---------------------------------------------------------------*/
struct cbtn { unsigned char x, w; };
enum { B_SOUNDS, B_TONE, B_REW, B_STOP, B_PLAY, B_CYCLE, B_REC, B_METRO, B_QUANT, NB };
static const struct cbtn cbtns[NB] = { { 0, 4 }, { 4, 4 }, { 15, 4 }, { 19, 4 }, { 23, 5 }, { 28, 4 }, { 32, 4 }, { 63, 4 }, { 36, 2 } };
static unsigned char flash_k = 0xFF, flash_n;
unsigned char tone_on = 1, metro_on;

#define DISP_X  38              /* the display: cards 38-61 */
#define BIG_X   39
#define BIG_Y   22
#define POS_W   8
#define MAST_L  (71 * 8)        /* the master volume's slider */
#define MAST_R  (78 * 8 + 4)

static void key_inv(unsigned char i)
{
    unsigned int l = (unsigned int)cbtns[i].x << 3, r = l + ((unsigned int)cbtns[i].w << 3) - 1;
    WInvertRectangle(l + 3, CB_Y + 3, r - 3, CB_Y + 28);
}

static void cpaper(unsigned char i)
{
    unsigned char c = PAPER;
    if (i == B_PLAY && e_run)
        c = GREEN;
    else if (i == B_CYCLE && song.loop)
        c = YELLOW;
    else if (i == B_REC && rec_on)     /* (V234) armed, recording */
        c = RED;
    else if ((i == B_TONE && tone_on && view == V_TRACKS) || (i == B_METRO && metro_on) || (i == B_SOUNDS && view == V_SOUNDS))
        c = hilite;
    theme_rect(cbtns[i].x, cbtns[i].w, CB_ROW, 4, c);
}

static void flash(unsigned char i)
{
    if (flash_k != 0xFF)
        key_inv(flash_k);
    flash_k = i;
    flash_n = 3;
    key_inv(i);
}

static unsigned char cbtn_at(unsigned int x)
{
    unsigned char i;
    x >>= 3;
    for (i = 0; i < NB; ++i)
        if (x >= cbtns[i].x && x < cbtns[i].x + cbtns[i].w)
            return i;
    return 0xFF;
}

/* the position, bar:beat, in the big digits: disp.c (overlay 10, V245) */
static void position(void) { far_bank = pics_bank; far_call(disp_pos); }

static const char *const keyn[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
#define TEMPO_X (BIG_X * 8 + POS_W * 8 + 4)

/* the display's tempo, metre and key */
static void fields(void)
{
    unsigned int x = TEMPO_X;
    char d[2], *p;
    clear(TEMPO_X, 17, (DISP_X + 24) * 8 - 3, 45);       /* (the field cleared first) */
    ui_num(sb, song.bpm);
    /* (plain: the UI font's zero has a slash, which in bold reads as an 8
       drawn over a 0; V696: a pixel between the digits, "150" read as "258") */
    d[1] = 0;
    for (p = sb; *p; ++p) {
        d[0] = *p;
        x += ft_text(x, 16, d, 0) + 1;
    }
    ft_text(x + 2, 16, "bpm", 0);
    ft_text(TEMPO_X, 29, song.beats == 3 ? "3/4" : "4/4", 0);
    strcpy(sb, keyn[song.key & 15]);
    strcat(sb, song.key & 0x80 ? " minor" : " major");
    ft_text(TEMPO_X + 28, 29, sb, 0);
}

static void master(void)
{
    unsigned int k = MAST_L + (unsigned int)(15 - song.master) * (MAST_R - MAST_L) / 15;
    clear(MAST_L - 3, 28, MAST_R + 3, 37);
    WHorizontalLine(0xFF, MAST_L, MAST_R, 32);
    WHorizontalLine(0xFF, MAST_L, k, 33);
    clear(k - 2, 29, k + 2, 36);
    WFrameRectangle(0xFF, k - 2, 29, k + 2, 36);
}

static void ctrlbar(void)
{
    unsigned char i;
    theme_rect(0, 80, CB_ROW, 4, CHROME);
    for (i = 0; i < B_QUANT; ++i)       /* (Q: its own, recu.c) */
        cpaper(i);
    theme_rect(DISP_X, 24, CB_ROW, 4, SKY2);
    PIC(frame_bank, P_CTRL, 0, CB_ROW, 80, 4, PIC_COPY);
    RECU(rec_qdraw);
    pos_force();
    fields();
    master();
}

/*---------------------------------------------------------------
  the view bar (card rows 57-59): six tabs of 9 cards, a picture and a
  word each (the picture pics.s's); the chosen one has paper and joins
  the view above; the voices and the status at its right
 ---------------------------------------------------------------*/
static const char *const tabn[6] = { "Tracks", "Notes", "Drums", "Sounds", "Samples", "Mixer" };

static void viewbar(void)
{
    unsigned int l, r, sx;
    theme_rect(0, 80, VB_ROW, 3, CHROME);
    PIC(frame_bank, P_VIEW, 0, VB_ROW, 80, 3, PIC_COPY);
    if (view < 6 && !tpl_mode) {     /* (choosing a template: no tab) */
        theme_rect(view * 9, 9, VB_ROW, 3, PAPER);
        l = view * 72;
        r = l + 71;
        WHorizontalLine(0, l + 1, r - 1, VB_Y);
        WVerticalLine(0xFF, l, VB_Y, 479);
        WVerticalLine(0xFF, r, VB_Y, 479);
        sx = l + (72 - 20 - ft_width(tabn[view], 0)) / 2 + 20;
        clear(sx, 461, r - 2, 476);
        ft_text(sx, 461, tabn[view], FT_BOLD);
    }
    co_status(0);
}

static unsigned char voices_shown = 0xFF;

static void voices(void)
{
    unsigned char n = eng_voices_on(), m = eng_psg_on();
    char *p;
    if (n + m * 9 == voices_shown)
        return;
    voices_shown = n + m * 9;
    clear(ST_X, 457, 638, 466);
    strcpy(sb, "Voices FM ");
    p = ui_num(sb + 10, n);
    *p++ = '/';
    p = ui_num(p, 8);
    strcpy(p, "  PSG ");               /* (V660) */
    p = ui_num(p + 6, m);
    *p++ = '/';
    ui_num(p, psg_n);
    ft_text(ST_X, 457, sb, FT_SMALL);
}

/*---------------------------------------------------------------
  the views
 ---------------------------------------------------------------*/
static void body(void)
{
    ph_hide();
    clear(0, 48, 638, VB_Y - 1);
    theme_rect(0, 80, 6, 51, PAPER);
    if (tpl_mode) {                     /* (V232) a new song: its template first */
        far_bank = mix_bank;
        far_call(tpl_draw);
        return;
    }
    switch (view) {
    case V_TRACKS: TRACKS(tracks_draw); break;
    case V_ROLL: ROLL(roll_draw); break;
    case V_DRUMS: DRUMS(drums_draw); break;
    case V_SOUNDS: far_bank = snd_bank; far_call(snd_draw); break;
    case V_SAMPLES: far_bank = smp_bank; far_call(smp_draw); break;
    case V_MIXER: far_bank = mix_bank; far_call(mix_draw); break;
    }
}

static void set_view(unsigned char v)
{
    if (v == view)
        return;
    if (view == V_SOUNDS) {
        far_bank = snd_bank;
        far_call(snd_leave);
    }
    view = v;
    viewbar();
    cpaper(B_TONE);
    cpaper(B_SOUNDS);
    body();
    LOG(v == V_ROLL ? "CO VIEW ROLL" : v == V_DRUMS ? "CO VIEW DRUMS" : v == V_SOUNDS ? "CO VIEW SOUNDS" :
        v == V_SAMPLES ? "CO VIEW SAMPLES" : v == V_MIXER ? "CO VIEW MIXER" : "CO VIEW TRACKS");
}

void ui_sounds(void) { set_view(V_SOUNDS); }
static void bars_by(signed char d);
void ui_bar_more(void) { bars_by(1); }

/* the editor of the current track's kind */
void ui_edit_track(void)
{
    set_view(trk[cur_t].kind == 1 || trk[cur_t].kind == 2 ? V_DRUMS : V_ROLL);
}

/*---------------------------------------------------------------
  playing
 ---------------------------------------------------------------*/
static void rec_stop(void);
static void play_toggle(void)
{
    if (e_run || e_cin) {
        eng_stop();
        ph_hide();
        LOG("CO STOP");
        rec_stop();
    } else if (rec_on) {                /* (V234) armed: the take, after the count-in */
        e_metro = metro_on;
        REC(rec_go);
        LOG("CO REC");
    } else {
        e_beats = song.beats;
        eng_play();
        LOG("CO PLAY");
    }
    cpaper(B_PLAY);
    position();
}

/* (V234) disarmed (a take ended): the hook back, the notes drawn */
static void rec_stop(void)
{
    if (!rec_on)
        return;
    REC(rec_off);
    cpaper(B_REC);
    body();
}

static void rec_btn(void)
{
    if (e_cin || (rec_on & 0x40)) {
        play_toggle();
        return;
    }
    REC(rec_arm);
    cpaper(B_REC);
}

static void rewind(void)
{
    unsigned char r = e_run;
    eng_stop();
    if (r)
        eng_play();
    pos_force();
}

static void loop_toggle(void)
{
    song.loop = !song.loop;
    cycle_apply();
    dirty = 1;
    cpaper(B_CYCLE);
    if (view == V_TRACKS) {
        far_bank = frame_bank;
        far_call(reg_ruler);
    }
}

void ui_cpaper(void) { cpaper(B_CYCLE); cpaper(B_REC); }

static void tempo_by(signed char d)
{
    int b = (int)song.bpm + d;
    if (b < BPM_MIN)
        b = BPM_MIN;
    if (b > BPM_MAX)
        b = BPM_MAX;
    if ((unsigned char)b == song.bpm)
        return;
    song.bpm = (unsigned char)b;
    eng_tempo(song.bpm);
    dirty = 1;
    fields();
}

/* the loop's length or its time signature changed: notes past it cut */
static unsigned char body_due;
static void length_set(unsigned char bars, unsigned char beats)
{
    unsigned char t;
    unsigned int len = bars * beats * PPQ;
    if (bars < 1 || bars > BARS_MAX)
        return;
    rec_hold();
    if (len < e_len && mdl_total && !ui_confirm("The notes after the new end will go.", "Shorten the loop?"))
        return;
    eng_stop();
    cr_w = e_len;
    song.bars = bars;
    song.beats = beats;
    for (t = 0; t < NT; ++t)
        mdl_cut(t, len);
    song_apply();
    far_bank = reg_bank;                /* (V226) the regions to the new length */
    far_call(reg_song_len);
    dirty = 1;
    ctrlbar();
    body_due = 1;                       /* (V258: drawn once the keys are taken, not at each [ or ]) */
}

static void sig_toggle(void) { length_set(song.bars, song.beats == 4 ? 3 : 4); }
static void bars_by(signed char d) { length_set((unsigned char)(song.bars + d), song.beats); }

/*---------------------------------------------------------------
  the menus
 ---------------------------------------------------------------*/
struct item { const char *text; unsigned char type; void *p; };
#define MENU(n) struct { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[n]; }
#define IH 14

static void m_about(void), m_quit(void);
static void rec_btn(void), m_undo(void), m_redo(void), m_rec(void);
static void m_new(void), m_open(void), m_save(void), m_saveas(void), m_revert(void), m_zsm(void), m_midx(void), m_midi(void);
static void m_del(void), m_all(void), m_none(void);
static void m_play(void), m_rew(void), m_loop(void), m_fast(void), m_slow(void), m_more(void), m_less(void), m_sig(void);
static void m_prev(void), m_next(void), m_mute(void), m_solo(void);
static void m_arr(void), m_roll(void), m_drums(void), m_snd(void), m_smp(void), m_mix(void);

static MENU(2) mapp = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { "About Veranda Composer...", MENU_ACTION, m_about }, { "\x1f" "Quit\tCtrl Q", MENU_ACTION, m_quit } } };
static MENU(8) mfile = { 14, 14 + 8 * IH, 0, 0, VERTICAL | 8, {
    { "New\tCtrl N", MENU_ACTION, m_new }, { "Open...\tCtrl O", MENU_ACTION, m_open },
    { "\x1f" "Save\tCtrl S", MENU_ACTION, m_save }, { "Save As...", MENU_ACTION, m_saveas },
    { "\x1f" "Revert", MENU_ACTION, m_revert }, { "Import MIDI...", MENU_ACTION, m_midi },
    { "Export MIDI...", MENU_ACTION, m_midx }, { "Export ZSM...", MENU_ACTION, m_zsm } } };
static MENU(5) medit = { 14, 14 + 5 * IH, 0, 0, VERTICAL | 5, {
    { u_lab, MENU_ACTION, m_undo }, { r_lab, MENU_ACTION, m_redo }, { "\x1f" "Delete\tDel", MENU_ACTION, m_del }, { "\x1f" "Select all\tCtrl A", MENU_ACTION, m_all },
    { "Select none\tEsc", MENU_ACTION, m_none } } };
static MENU(9) msong = { 14, 14 + 9 * IH, 0, 0, VERTICAL | 9, {
    { "Play or stop\tSpace", MENU_ACTION, m_play }, { "Record\tCtrl R", MENU_ACTION, m_rec }, { "Rewind\tHome", MENU_ACTION, m_rew },
    { "\x1f" "Cycle on or off\tL", MENU_ACTION, m_loop }, { "Faster\t+", MENU_ACTION, m_fast },
    { "\x1f" "Slower\t-", MENU_ACTION, m_slow }, { "A bar longer\t]", MENU_ACTION, m_more },
    { "A bar shorter\t[", MENU_ACTION, m_less }, { "3/4 or 4/4", MENU_ACTION, m_sig } } };
static void m_rren(void), m_rcopy(void), m_runiq(void), m_rdel(void);
static MENU(8) mtrack = { 14, 14 + 8 * IH, 0, 0, VERTICAL | 8, {
    { "Previous track\tCtrl Up", MENU_ACTION, m_prev }, { "\x1f" "Next track\tCtrl Down", MENU_ACTION, m_next },
    { "Mute\tM", MENU_ACTION, m_mute }, { "\x1f" "Solo\tS", MENU_ACTION, m_solo },
    { "Rename the region...", MENU_ACTION, m_rren }, { "Copy it after\tCtrl D", MENU_ACTION, m_rcopy },
    { "Make unique", MENU_ACTION, m_runiq }, { "Delete the region", MENU_ACTION, m_rdel } } };
static MENU(6) mview = { 14, 14 + 6 * IH, 0, 0, VERTICAL | 6, {
    { "Tracks\tF1", MENU_ACTION, m_arr }, { "Notes\tF2", MENU_ACTION, m_roll },
    { "Drums\tF3", MENU_ACTION, m_drums }, { "Sounds\tF4", MENU_ACTION, m_snd },
    { "Samples\tF5", MENU_ACTION, m_smp }, { "Mixer\tF6", MENU_ACTION, m_mix } } };
#define NMENU 6
static MENU(NMENU) mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | NMENU, {
    { "Composer", SUB_MENU, &mapp }, { "File", SUB_MENU, &mfile }, { "Edit", SUB_MENU, &medit },
    { "Song", SUB_MENU, &msong }, { "Track", SUB_MENU, &mtrack }, { "View", SUB_MENU, &mview } } };
static const char *const barnames[NMENU] = { "Composer", "File", "Edit", "Song", "Track", "View" };
static const char *const longest[NMENU] = { "About Veranda Composer...", "Open...\tCtrl O", "Select all\tCtrl A",
    "Cycle on or off\tL", "Rename the region...", "Samples\tF5" };
static unsigned int *const lefts[NMENU] = { &mapp.left, &mfile.left, &medit.left, &msong.left, &mtrack.left, &mview.left };
static unsigned int *const rights[NMENU] = { &mapp.right, &mfile.right, &medit.right, &msong.right, &mtrack.right, &mview.right };
unsigned int barx[NMENU], barl[NMENU];

static void m_about(void)
{
    GotoFirstMenu();
    ui_message("Veranda Composer 0.6: the YM2151, PSG and VERA PCM.",
               "Tracks, notes, drums, sounds, samples. MIT licence.");
}

static void quit(void)
{
    f_ok = 1;
    if (dirty)
        FILE_(file_quit_ok);
    if (!f_ok)
        return;
    LOG("CO QUIT");
    if (rec_on)
        REC(rec_off);
#ifdef CO_TEST
    TEST(co_test_quit);
#endif
    ph_hide();
    eng_stop();
    eng_irq_off();
    eng_silence();
    EnterDeskTop();
}

static void m_quit(void) { GotoFirstMenu(); quit(); }
static void m_new(void) { GotoFirstMenu(); FILE_(file_new); }
static void m_open(void) { GotoFirstMenu(); FILE_(file_open); }
static void m_save(void) { GotoFirstMenu(); FILE_(file_save); }
static void m_saveas(void) { GotoFirstMenu(); FILE_(file_save_as); }
static void m_revert(void) { GotoFirstMenu(); FILE_(file_revert); }
static void m_zsm(void) { GotoFirstMenu(); ph_hide(); far_bank = regd_bank; far_call(zsm_export); }
static void m_midx(void) { GotoFirstMenu(); ph_hide(); far_bank = mid_bank; far_call(mid_export); }   /* (V662) */
static void m_midi(void) { GotoFirstMenu(); ph_hide(); far_bank = mid_bank; far_call(mid_import); }   /* (V663) */
static void view_key(unsigned char k);
static void m_del(void) { GotoFirstMenu(); view_key(KEY_DELETE); }
static void m_all(void) { GotoFirstMenu(); view_key(1); }
static void m_none(void) { GotoFirstMenu(); view_key(KEY_ESC); }
static void m_play(void) { GotoFirstMenu(); play_toggle(); }
static void m_rew(void) { GotoFirstMenu(); rewind(); }
static void m_loop(void) { GotoFirstMenu(); loop_toggle(); }
static void m_fast(void) { GotoFirstMenu(); tempo_by(1); }
static void m_slow(void) { GotoFirstMenu(); tempo_by(-1); }
static void m_more(void) { GotoFirstMenu(); bars_by(1); }
static void m_less(void) { GotoFirstMenu(); bars_by(-1); }
static void m_sig(void) { GotoFirstMenu(); sig_toggle(); }
static void m_rec(void) { GotoFirstMenu(); rec_btn(); }
static void m_undo(void) { GotoFirstMenu(); UNDO(undo_do); body(); }
static void m_redo(void) { GotoFirstMenu(); UNDO(undo_redo); body(); }
static void track_step(signed char d);
static void mute_solo(unsigned char s);
static void m_prev(void) { GotoFirstMenu(); track_step(-1); }
static void m_next(void) { GotoFirstMenu(); track_step(1); }
static void m_mute(void) { GotoFirstMenu(); mute_solo(0); }
static void m_solo(void) { GotoFirstMenu(); mute_solo(1); }
static void m_arr(void) { GotoFirstMenu(); set_view(V_TRACKS); }
static void m_roll(void) { GotoFirstMenu(); ui_edit_track(); if (view != V_ROLL) set_view(V_ROLL); }
static void m_drums(void) { GotoFirstMenu(); set_view(V_DRUMS); }
static void m_snd(void) { GotoFirstMenu(); set_view(V_SOUNDS); }
/* (V226) the selected region (reg.c, on the Tracks view) */
static void region_cmd(unsigned char c)
{
    set_view(V_TRACKS);
    if (reg_sel != 0xFF) {              /* (V238) its track kept for the undo */
        cr_a = reg_sel;
        far_bank = reg_bank;
        far_call(reg_get);
        u_trk = rgbuf[0];
        UNDO(undo_push);
    }
    cr_a = c;
    far_bank = reg_bank;
    far_call(reg_cmd);
    UNDO(undo_end);
}
static void m_rren(void) { GotoFirstMenu(); region_cmd(0); }
static void m_rcopy(void) { GotoFirstMenu(); region_cmd(1); }
static void m_runiq(void) { GotoFirstMenu(); region_cmd(2); }
static void m_rdel(void) { GotoFirstMenu(); region_cmd(3); }
static void m_smp(void) { GotoFirstMenu(); set_view(V_SAMPLES); }
static void m_mix(void) { GotoFirstMenu(); set_view(V_MIXER); }
void ui_master(void) { master(); }

static void track_step(signed char d)
{
    cur_t = (unsigned char)((cur_t + d) & (NT - 1));
    body();
}

static void mute_solo(unsigned char s)
{
    struct track *k = trk + cur_t;
    if (s)
        k->solo = !k->solo;
    else
        k->mute = !k->mute;
    solo_apply();
    dirty = 1;
    if (view == V_TRACKS)
        body();
    co_status(s ? (k->solo ? "Solo on" : "Solo off") : (k->mute ? "Muted" : "Not muted"));
}

/*---------------------------------------------------------------
  the pointer and the keys
 ---------------------------------------------------------------*/
static void tone_toggle(void);
static void do_btn(unsigned char k)
{
    if (k == 0xFF)
        return;
    if (k != B_QUANT)                   /* (V669: Q redraws its label at once; inverted back over it, broken) */
        flash(k);
    switch (k) {
    case B_SOUNDS: set_view(V_SOUNDS); break;
    case B_TONE: tone_toggle(); break;
    case B_REW: rewind(); break;
    case B_STOP: if (e_run) play_toggle(); else rewind(); break;
    case B_PLAY: if (!e_run) play_toggle(); else rewind(); break;
    case B_CYCLE: loop_toggle(); break;
    case B_REC: rec_btn(); break;
    case B_QUANT: RECU(rec_qnext); break;
    case B_METRO:
        metro_on = !metro_on;
        e_metro = metro_on;
        cpaper(B_METRO);
        co_status(metro_on ? "The click on" : "The click off");
        break;
    }
}

static void tone_toggle(void)
{
    tone_on = !tone_on;
    cpaper(B_TONE);
    if (view == V_TRACKS)
        body();
    else
        set_view(V_TRACKS);
}

/* the view's press, drag and release (the button held: ev_x, ev_y) */
static void view_call2(unsigned char what);
static void view_call(unsigned char what)
{
    if (tpl_mode) {
        if (!what) {
            far_bank = mix_bank;
            far_call(tpl_press);
            if (!tpl_mode) {
                ctrlbar();
                viewbar();
                set_view(V_TRACKS);
                body();
            }
        }
        return;
    }
    view_call2(what);
}

static void view_call2(unsigned char what)
{
    static void (*const fn[3][3])(void) = {
        { tracks_press, tracks_drag, tracks_release },
        { roll_press, roll_drag, roll_release },
        { drums_press, drums_drag, drums_release } };
    static const unsigned char *const bk[3] = { &trk_bank, &roll_bank, &drum_bank };
    if (view > V_DRUMS) {
        if (view == V_SOUNDS) {
            if (!what) {
                far_bank = snd_bank;
                far_call(snd_press);
            }
            return;
        }
        if (view == V_MIXER) {
            far_bank = mix_bank;
            far_call(what == 0 ? mix_press : what == 1 ? mix_drag : mix_release);
            return;
        }
        far_bank = smp_bank;
        far_call(what == 0 ? smp_press : what == 1 ? smp_drag : smp_release);
        return;
    }
    far_bank = *bk[view];
    far_call(fn[view][what]);
}

#define DR_VIEW   1
#define DR_MASTER 2
#define DR_TEMPO  3
static unsigned int dr_y0;
static unsigned char dr_v0;

static void master_at(unsigned int x)
{
    int v = 15 - (int)((long)((int)x - MAST_L) * 15 / (MAST_R - MAST_L));
    if (v < 0)
        v = 0;
    if (v > 15)
        v = 15;
    if ((unsigned char)v == song.master)
        return;
    song.master = (unsigned char)v;
    e_master = (unsigned char)(v * 4);
    master();
}

static void drag(void)
{
    int d;
    switch (dragging) {
    case DR_VIEW: view_call(1); break;
    case DR_MASTER: master_at(ev_x); break;
    case DR_TEMPO:
        d = ((int)dr_y0 - (int)ev_y) / 2;
        d += dr_v0;
        if (d < BPM_MIN)
            d = BPM_MIN;
        if (d > BPM_MAX)
            d = BPM_MAX;
        if ((unsigned char)d != song.bpm)
            tempo_by((signed char)(d - song.bpm));
        break;
    }
}

/* (V238) an edit's start in the view: the track it may change kept for
   the undo (Sounds and Samples have their own) */
static void begin(void)
{
    unsigned char c = (unsigned char)(ev_y >> 3);
    if (view == V_TRACKS && c < 8 && reg_sel != 0xFF) {    /* (a key or a menu: the selected region's track) */
        cr_a = reg_sel;
        far_bank = reg_bank;
        far_call(reg_get);
        c = 8 + 4 * rgbuf[0];
    }
    u_trk = view == V_ROLL ? cur_t : view == V_DRUMS ? drum_t :
        view == V_TRACKS ? (c >= 8 && c < 40 ? (c - 8) >> 2 : cur_t) :
        view == V_MIXER ? (ev_x >> 6 < NT ? (unsigned char)(ev_x >> 6) : cur_t) : 0xFF;
    UNDO(undo_push);
}

static void released(void)
{
    if (dragging == DR_VIEW) {
        view_call(1);                   /* (V290) the drag to where it ended: no move seen while busy */
        view_call(2);
        UNDO(undo_end);
    }
    dragging = 0;
}

static void press_at(unsigned int x, unsigned int y);
/* (V290) a press is taken where the tick saw the button go down (rec.inc's
   Metro: press_x, press_y), so one the main loop takes late (a long
   drawing) is not taken where the pointer has moved to; and a press that
   only comes with its release (both while busy) is taken then, before it */
static unsigned char got_down;

static void pressed(void)
{
    unsigned int x, y;
    do {
        x = mouseXPos;
        y = mouseYPosW;
    } while (x != mouseXPos || y != mouseYPosW);
    ev_mods = GetKeyMods();
    if (!(mouseData & 0x80)) {          /* a press */
        if (press_ok == 1)
            x = press_x, y = press_y;
        press_ok = 0;
        got_down = 1;
        ev_x = x;
        ev_y = y;
        press_at(x, y);
        return;
    }
    if (!got_down && (press_ok & 1)) {  /* (its press never came: now) */
        ev_x = press_x;
        ev_y = press_y;
        press_at(press_x, press_y);
    }
    press_ok = got_down = 0;
    if (dragging) {                     /* a release */
        ev_x = x;
        ev_y = y;
        released();
    }
}

static void press_at(unsigned int x, unsigned int y)
{
    unsigned char t;
    if (y >= CB_Y && y < CB_Y + 32) {
        if (x >= MAST_L - 4 && x <= MAST_R + 4 && y >= 26) {
            dragging = DR_MASTER;
            master_at(x);
            return;
        }
        if (x >= TEMPO_X && x < TEMPO_X + 64 && y < 30) {    /* the tempo: dragged up or down */
            dragging = DR_TEMPO;
            dr_y0 = y;
            dr_v0 = song.bpm;
            return;
        }
        if (x >= TEMPO_X && x < TEMPO_X + 26 && y >= 30) {
            sig_toggle();
            return;
        }
        if (x >= TEMPO_X + 26 && x < TEMPO_X + 100 && y >= 30) {     /* the key: the next, Shift: major or minor */
            song.key = ev_mods & 1 ? song.key ^ 0x80 : (song.key & 0x80) | ((song.key & 15) + 1) % 12;
            dirty = 1;
            fields();
            if (view == V_ROLL)
                body();
            return;
        }
        do_btn(cbtn_at(x));
        return;
    }
    if (y >= VB_Y) {
        t = (unsigned char)(x / 72);
        if (t < 6)
            set_view(t);
        return;
    }
    if (y >= 48) {
        dragging = DR_VIEW;
        begin();
        view_call(0);
    }
}

static void view_key2(unsigned char k);
static void view_key(unsigned char k)
{
    ev_y = 0;                           /* (V238: the chosen track's) */
    begin();
    view_key2(k);
    UNDO(undo_end);
}

static void view_key2(unsigned char k)
{
    ev_k = k;
    switch (view) {
    case V_TRACKS: TRACKS(tracks_key); break;
    case V_ROLL: ROLL(roll_key); break;
    case V_DRUMS: DRUMS(drums_key); break;
    case V_SOUNDS: far_bank = snd_bank; far_call(snd_key); break;
    case V_SAMPLES: far_bank = smp_bank; far_call(smp_key); break;
    }
}

static void key(void)
{
    unsigned char k = keyData, m = keyDataMods;
    if (menuNumber)
        return;
    ev_mods = m;
    if (k == ' ')
        do_btn(e_run ? B_STOP : B_PLAY);
    else if (k == 'r' - 96 && (m & (2 | KEYM_ARROW)) == 2)   /* (V258: Ctrl+R's code is Home's, 18) */
        rec_btn();
    else if (k == KEY_HOME)
        do_btn(B_REW);
    else if (k == 'l' || k == 'L')
        do_btn(B_CYCLE);
    else if (k == '+' || k == '=')
        tempo_by(m & 1 ? 10 : 1);
    else if (k == '-')
        tempo_by(m & 1 ? -10 : -1);
    else if (k == ']')
        bars_by(1);
    else if (k == '[')
        bars_by(-1);
    else if (k <= KEY_F6 && !(m & 2))  /* F1-F6: the views (V520: not Ctrl + A-F, their codes) */
        set_view(k - KEY_F1);
    else if (k == KEY_TAB)
        set_view((unsigned char)((view + 1) % 6));
    else if (k == (SHORTCUT | 'q') || (k == 'q' - 96 && (m & (2 | KEYM_ARROW)) == 2))
        quit();
    else if (k == 's' - 96 && (m & 2))
        FILE_(file_save);
    else if (k == 'o' - 96 && (m & 2))
        FILE_(file_open);
    else if (k == 'n' - 96 && (m & 2))
        FILE_(file_new);
    else if (k == 'a' - 96 && (m & 2))
        view_key(1);
    else if (k == 'z' - 96 && (m & 2))
        m & 1 ? m_redo() : m_undo();    /* (V238: Ctrl+Shift+Z redo) */
    else if (k == 'y' - 96 && (m & 2))
        m_redo();
    else if (k == 'd' - 96 && (m & 2))
        region_cmd(1);
    else if ((k == KEY_UP || k == KEY_DOWN) && (m & 2) && (m & KEYM_ARROW))
        track_step(k == KEY_UP ? -1 : 1);
    else if (k == 'm' || k == 'M')
        mute_solo(0);
    else if ((k == 's' || k == 'S') && view != V_ROLL && !(view == V_TRACKS && tone_on))   /* (V668: there S plays Try it's D) */
        mute_solo(1);
    else
        view_key(k);
}

/*---------------------------------------------------------------
  the whole screen
 ---------------------------------------------------------------*/
static struct theme seen;

void ui_redraw(void)
{
    theme_palette();
    hilite = theme.hilite ? theme.hilite : SELECT;
    ph_colour(theme.dark ? INK : SKY);
    memcpy(&seen, &theme, sizeof seen);
    clear(0, 16, 638, 479);
    theme_menus();
    DoMenu((void *)&mbar, 0);
    ui_title();
    ctrlbar();
    viewbar();
    body();
}

/*---------------------------------------------------------------
  Alt+Tab: the music stops aside (its voices released); a redraw when
  the theme changed meanwhile
 ---------------------------------------------------------------*/
static unsigned char asided;

static void aside(void)
{
    if (e_run || e_cin)
        play_toggle();
    rec_stop();
    UNDO(undo_free);                    /* (V238) the steps' banks: the switcher's room */
    ph_hide();
    eng_irq_off();
    eng_silence();
    asided = 1;
    LOG("CO ASIDE");
}

/*---------------------------------------------------------------
  the main loop's work
 ---------------------------------------------------------------*/
static unsigned int last_tick;
static unsigned char was_run, menu_was, dirty_shown;

static void update(void)
{
    signed char w;
    appUnsaved = dirty ? 0x80 : 0;      /* (V500: the desktop's Shut down asks, V381) */
    if (asided) {
        asided = 0;
        eng_silence();                  /* (V248) the YM2151 as Composer left it: another program's LFO, noise */
        eng_irq_on();
        if (nslots)                     /* (V224) the samples' stream again */
            pcm_start();
        theme_load();
        if (memcmp(&seen, &theme, sizeof seen))
            ui_redraw();
        LOG("CO BACK");
    }
#ifdef CO_TEST
    TEST(co_test_tick);
#endif
    if (dragging) {
        if (mouseData & 0x80)
            released();
        else {
            ev_x = mouseXPos;
            ev_y = mouseYPosW;
            drag();
        }
    }
    if (menuNumber) {
        if (!menu_was)
            ph_hide();
        menu_was = 1;
        press_ok = 0;                   /* (V695) a press while a menu is open is the menu's: not one taken late (V290) */
        return;
    }
    menu_was = 0;
    if (rd_t != rd_h)                   /* (V234) notes recorded */
        REC(rec_drain);
    if (was_run != e_run) {             /* (the song stopped by itself) */
        was_run = e_run;
        cpaper(B_PLAY);
        if (!e_run && !e_cin && (rec_on & 0x40))
            rec_stop();
        if (e_run && (rec_on & 0x40))
            co_status("Recording: Stop ends the take");
        if (!e_run) {
            ph_hide();
            if (view == V_TRACKS)
                TRACKS(tracks_idle);
            else if (view == V_DRUMS)
                DRUMS(drums_idle);
        }
    }
    if (e_run) {
        switch (view) {
        case V_TRACKS: TRACKS(tracks_tick); break;
        case V_ROLL: ROLL(roll_tick); break;
        case V_DRUMS: DRUMS(drums_tick); break;
        case V_MIXER: far_bank = mix_bank; far_call(mix_tick); break;
        }
    }
    if (body_due && !(pressFlag & SET_KEYPRESS)) {    /* (V258) one drawing after several length changes */
        body_due = 0;
        body();
    }
    if ((unsigned int)(e_ticks - last_tick) < 3)
        return;
    last_tick = e_ticks;
    if (dirty != dirty_shown) {         /* (the title's mark: changed since saved) */
        dirty_shown = dirty;
        ui_title();
    }
    position();
    voices();
    if (flash_n && !--flash_n) {
        key_inv(flash_k);
        flash_k = 0xFF;
    }
    asm("sei");
    w = (signed char)mouseWheel;
    mouseWheel = 0;
    asm("cli");
    if (w)
        view_key(w < 0 ? KEY_UP : KEY_DOWN);
}

void ui_start(void)
{
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    WRectangle(0, 0, 639, 15);
    theme_load();
    ui_menus(barnames, NMENU, (unsigned int **)lefts, (unsigned int **)rights, longest, &mbar.right, barx, barl);
    barend = mbar.right;
    view = V_TRACKS;
    ui_redraw();
    otherPressVec = VR_FN(pressed);
    keyVector = VR_FN(key);
    asideVector = VR_FN(aside);
    appMain = VR_FN(update);
#ifdef CO_TEST
    TEST(co_test_start);
#endif
}

void ui_scroll(void) { vr_scroll(sc); }
void ui_scroll_hit(void) { sc_hit = vr_scroll_hit(sc, ev_x, ev_y); }

#ifdef CO_TEST
void t_play_toggle(void) { play_toggle(); }
void t_rec(void) { rec_btn(); }
void t_key2(void) { keyData = t_a; keyDataMods = t_b; key(); }
void t_aside(void) { TaskCtl(TASK_ASIDE, 0, 0); }
void t_view(void) { set_view(t_a); }
void t_key(void) { ev_mods = t_b; view_key(t_a); }
void t_quit(void) { quit(); }
void t_dark(void)
{
    unsigned char on = t_a;
    unsigned char p[PREFS_SIZE];
    SysPrefs(PREFS_GET, p);
    p[PREFS_LOOK] = on ? p[PREFS_LOOK] | LOOK_DARK : p[PREFS_LOOK] & ~LOOK_DARK;
    SysPrefs(PREFS_SET, p);
    theme_load();
    ui_redraw();
}
void t_length(void) { length_set(t_a, t_b); }
void t_tempo(void) { song.bpm = t_a; eng_tempo(t_a); fields(); }
void t_loop(void) { if (song.loop != t_a) loop_toggle(); }
#endif

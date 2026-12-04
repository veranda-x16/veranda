/*
 * main.c -- Veranda Composer's main RAM part (co.h says what is where):
 * the start, the overlays' banks, the presets captured from the ROM, the
 * song's state and how it reaches the engine.
 *
 * The presets: the ROM's 128 General MIDI patches and its drum kit (notes
 * 27-87), each loaded into YM2151 channel 7 by the ROM's own calls
 * (ym_loadpatch, ym_setdrum) and read back from its shadow (ym_read), into
 * a RAM bank: no ROM addresses are needed, and a song keeps the patches it
 * uses in its file, so it sounds the same on a later ROM.
 *
 * Started by the shell with a song (app.hdr's documents = VCS): r0L &
 * ST_LD_DATA, its name in dataLongName, its folder in curDirName.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>
#include <vrwin.h>

char sb[96];
struct song song;
struct track trk[NT];
unsigned char cur_t, dirty, hilite;
char docname[64];
unsigned char ui_bank, roll_bank, drum_bank, trk_bank, dlg_bank, file_bank, init_bank, frame_bank, pics_bank;
unsigned char snd_bank, smp_bank, tone_bank, kbd_bank, vel_bank, mid_bank;
struct drow drows[NDROW];
unsigned char fio_fh, fio_err, fwr_bank;
unsigned char nslots, t_slot, t_a2, reg_bank, trk_off, rgbuf[16], reg_sel = 0xFF, regd_bank, mix_bank, tpl_mode;
unsigned char rg_to = 0xFF;             /* (V665) reg_apply's move or copy to another track (0xFF: its own) */
struct sslot slots[NSLOT + 1];
const char dlg_wav[] = "Sounds:WAV ZCM";
const char dlg_zsm[] = "ZSM songs:ZSM";
unsigned char f_ok;
unsigned char u_trk = 0xFF, u_name;     /* (V238) the track an edit may change; the step's name, 0 guessed */
char u_lab[32] = "Undo\tCtrl Z", r_lab[32] = "Redo\tCtrl Y";   /* (the Edit menu's items: main RAM) */
unsigned int t_w2;                     /* (file.c: 1 the program may quit; main RAM: ui.c reads it, V242) */
unsigned char rec_q = 24;               /* (V234) the takes' quantize: ticks, 0 off */
const char *dlg_ty = dlg_types;
unsigned char pool_bank, smp_ob[64], imp_err, imp_bank;
unsigned int imp_len, imp_page;

/* (V661) up to n RAM banks into p (undo's), one left free if any was (Notes'
   copy needs one): how many */
unsigned char __fastcall__ banks_take(unsigned char *p, unsigned char n)
{
    unsigned char k = 0, b;
    while (k < n && (b = BankAlloc(1)) != 0)
        p[k++] = b;
    if (k > 2) {
        if ((b = BankAlloc(1)) != 0)
            BankFree(b);
        else
            BankFree(p[--k]);
    }
    return k;
}

/*---------------------------------------------------------------
  (V224) the sample pool
 ---------------------------------------------------------------*/
unsigned char pool_alloc(void)
{
    if (!pool_bank)
        pool_bank = BankAlloc(9);
    if (!pool_bank) {                   /* (V238) the undo's banks given back first */
        far_bank = trk_bank;
        far_call(undo_free);
        pool_bank = BankAlloc(9);
    }
    return pool_bank;
}

static unsigned char *pool_at(unsigned int page, unsigned int off, unsigned char *bank)
{
    unsigned long a = ((unsigned long)page << 8) + off;
    *bank = pool_bank + 1 + (unsigned char)(a >> 13);
    return (unsigned char *)(0xA000 + ((unsigned int)a & 0x1FFF));
}

void __fastcall__ pool_put(unsigned int page, unsigned int off, const void *src, unsigned char n)
{
    unsigned char b, *d = pool_at(page, off, &b);
    bk_put(b, d, src, n);
}

void __fastcall__ pool_get(unsigned int page, unsigned int off, void *dst, unsigned char n)
{
    unsigned char b, *s = pool_at(page, off, &b);
    bk_get(b, dst, s, n);
}

unsigned char dsteps[16][16], dpage, d_arg, dspare[16][16], dw_r, dw_s, dw_v, dw_sp, d_last;
unsigned char ndrows, drow_cur, dstep = 24, drow_redraw, drum_t, t_drum, drow_bank;
struct vrscroll dbar = { 78, 10, 26, 1, 0, 8, 16 };
struct rollv rv = { T_DRAW, 84, 1, 2, 96, 1, 0, 0, 0, 0, 24 };
unsigned char dlg_mode, dlg_r;
struct vrscroll *sc;
struct vrscroll vbar = { 78, 12, 35, 1, 0, 35, 128 };
struct vrscroll hbar = { 6, 55, 72, 0, 0, 72, 72 };
unsigned char sc_hit;
const char *dlg_title;



void __fastcall__ pre_peek(unsigned char *dst, unsigned int off, unsigned char n)
{
    unsigned char b = BANK;
    MAPBANK(pre_bank);
    memcpy(dst, (unsigned char *)0xA000 + off, n);
    MAPBANK(b);
}


char gm[48];
unsigned char gm_prog;
unsigned char fbuf[256];
char fname[64];

#include "../sysui/sysui.h"
/* a button in the approved design's look (V219): card-aligned, w cards
   by 2 card rows from card x, row; a frame with its corners cut and a
   shadow; the paper the highlight when on, the word bold */
void __fastcall__ co_btn(unsigned char x, unsigned char w, unsigned char row, const char *t, unsigned char on)
{
    unsigned int l = ((unsigned int)x << 3) + 1, r = ((unsigned int)(x + w) << 3) - 2, y = (unsigned int)row << 3, tw;
    SetPattern(0);
    WRectangle(l - 1, y, r + 1, y + 15);
    theme_rect(x, w, row, 2, on ? hilite : PAPER);
    ui_rframe(l, y + 1, r, y + 14);
    WHorizontalLine(0xFF, l + 2, r, y + 15);
    WVerticalLine(0xFF, r + 1, y + 3, y + 14);
    tw = ft_width(t, on);
    ft_text(((l + r + 1) >> 1) + 1 - (tw >> 1), y, t, on);
}

void __fastcall__ pre_poke(const unsigned char *src, unsigned int off, unsigned char n)
{
    unsigned char b = BANK;
    MAPBANK(pre_bank);
    memcpy((unsigned char *)0xA000 + off, src, n);
    MAPBANK(b);
}

/* (main RAM: every overlay calls them) the status text at the view
   bar's right, its second line; the title in the menu bar, after its items (barend) */
unsigned int barend;
static char st[56];                     /* (a status line: 196 pixels) */

/* (V245) a box or an alert about to take the keyboard: recording ends,
   the key hook goes back (an armed track took A-K, Z, X ...) */
void rec_hold(void)
{
    if (rec_on) {
        REC(rec_off);
        far_bank = ui_bank;
        far_call(ui_cpaper);
    }
}

/* (V254) an alert: the SDK's box in overlay 14 (with the keyboard's
   pictures; file.c's overlay had no room), its texts copied to main RAM
   first when they are in an overlay */
static char al_b[48];
const char *al_a, *al_bp;
unsigned char __fastcall__ co_alert(unsigned char kind, const char *a, const char *b)
{
    if ((unsigned int)a >= 0xA000) {
        strncpy(gm, a, 47);
        gm[47] = 0;
        a = gm;
    }
    if ((unsigned int)b >= 0xA000) {
        strncpy(al_b, b, 47);
        al_b[47] = 0;
        b = al_b;
    }
    al_a = a;
    al_bp = b;
    cr_a = kind;
    far_bank = kbd_bank;
    far_call(alert_run);
    return cr_r;
}

void co_status(const char *s)
{
    if (s)
        strncpy(st, s, sizeof st - 1);
    SetPattern(0);
    WRectangle(442, 468, 638, 479);
    ft_text(442, 467, st, FT_SMALL);
}

/* (V226) an edit of track t's notes: the song changed, the edited
   region's linked copies made the same (reg.c) */
void __fastcall__ co_edited(unsigned char t)
{
    cr_a = t;
    far_bank = reg_bank;
    far_call(reg_sync);
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

void ui_title(void)
{
    static char t[80];
    strcpy(t, "Composer - ");
    strcat(t, docname[0] ? docname : "Untitled");
    if (dirty)
        strcat(t, " *");
    vr_bar_title(t, barend);
}

/*---------------------------------------------------------------
  the song
 ---------------------------------------------------------------*/
/* (V226) the cycle into the engine: Cycle on, from lstart to lend (the
   song's end when 0 or past it); off, the whole song once */
void cycle_apply(void)
{
    unsigned int e = song.lend && song.lend <= e_len ? song.lend : e_len;
    if (song.lstart >= e || e - song.lstart < 8)     /* (V254: a cycle under a frame's step: from 0) */
        song.lstart = 0;
    asm("php");
    asm("sei");
    e_loop = song.loop;
    e_lstart = song.loop ? song.lstart : 0;
    e_end = song.loop ? e : e_len;
    asm("plp");
}

unsigned int bar_ticks(void) { return (unsigned int)song.beats * PPQ; }

static unsigned char any_drums(void)
{
    unsigned char t;
    for (t = 0; t < NT; ++t)
        if (trk[t].kind == 1)
            return 1;
    return 0;
}

void solo_apply(void)
{
    unsigned char t, s = 0;
    for (t = 0; t < NT; ++t)
        s |= trk[t].solo;
    for (t = 0; t < NT; ++t)
        tk_on[t] = !trk[t].mute && (!s || trk[t].solo);
}

void trk_apply(unsigned char t)
{
    static const unsigned char pans[3] = { 0x40, 0xC0, 0x80 };
    unsigned char d = any_drums(), i;
    struct track *k = trk + t;
    tk_drum[t] = k->kind;
    tk_att[t] = (unsigned char)((15 - k->vol) * 2);
    tk_pan[t] = pans[k->pan];
    tk_trans[t] = k->kind && k->kind != K_PSG ? 0 : k->octave * 12;
    tk_flat[t] = k->flat;
    tk_slot[t] = k->slot;
    eng_patch_gone(t);
    /* a drum track keeps channels 6 and 7; the others share 0-5 (all 8
       when there is no drum track) */
    for (i = 0; i < NT; ++i)
        tk_mask[i] = trk[i].kind == 1 ? 0xC0 : d ? 0x3F : 0xFF;
    solo_apply();
}

void song_apply(void)
{
    unsigned char t;
    eng_tempo(song.bpm);
    e_len = song.bars * bar_ticks();
    cycle_apply();
    e_master = song.master * 4;
    for (t = 0; t < NT; ++t)
        trk_apply(t);
}


/*---------------------------------------------------------------
  (V224) the calls into cor.c (overlay 18)
 ---------------------------------------------------------------*/
unsigned char t_sound, cr_a, cr_r, cor_bank;
unsigned int cr_w;
#define COR(f) (far_bank = cor_bank, far_call(f))
void patch_make(unsigned char t) { cr_a = t; COR(cr_patch_make); }
unsigned char __fastcall__ drum_colour(unsigned char n) { cr_a = n; COR(cr_drum_colour); return cr_r; }
unsigned char __fastcall__ drum_pic(unsigned char n) { cr_a = n; COR(cr_drum_pic); return cr_r; }
void drows_apply(void) { COR(cr_drows_apply); }
void drows_default(void) { COR(cr_drows_default); }
void song_new(void) { COR(cr_song_new); UNDO(undo_reset); }    /* (V238: a new or opened song: no steps) */
void slots_apply(void) { COR(cr_slots_apply); }
unsigned int pool_end(void) { COR(cr_pool_end); return cr_w; }
unsigned int pool_room(void) { COR(cr_pool_room); return cr_w; }

/*---------------------------------------------------------------
  the start
 ---------------------------------------------------------------*/
/* an overlay record's RAM bank (overlays = banked: run in place there) */
static unsigned char overlay_bank(unsigned char n)
{
    return LoadOverlay(n, 0) == 0 && r0 == 0xA000 ? r1L : 0;
}

#ifdef CO_PROF
unsigned long prof[8];
#endif
#ifdef CO_TEST
unsigned char test_bank, test2_bank, test3_bank, t_a, t_b, t_c;
unsigned int t_w;
#endif

#ifdef CO_TEST
/* (V661) the test build's second and third drivers' banks found for the
   sessions that use them (k: bit 0 composer_test2.c's, bit 1
   composer_test5.c's), their BSS cleared: the main session's build packs
   the first driver's record alone (ComposerM.cvt: every record takes a bank
   at the start, and with two more Alt+Tab found no room at 512 KB) */
void __fastcall__ t_load(unsigned char k)
{
    if (k & 1)
        test2_bank = overlay_bank(TEST_OVL + 1);
    if (k & 2)
        test3_bank = overlay_bank(TEST_OVL + 2);
    far_bank = pics_bank;
    far_call(t_bss);
}
#endif

int main(void)
{
    unsigned char doc = (unsigned char)(r0L & ST_LD_DATA);     /* (before anything uses r0) */
    unsigned char t, nbk, p[PREFS_SIZE];

    if (doc)
        strncpy(docname, (const char *)dataLongName, 63);
    ui_bank = overlay_bank(1);
    roll_bank = overlay_bank(2);
    drum_bank = overlay_bank(3);
    trk_bank = overlay_bank(4);
    dlg_bank = overlay_bank(5);
    file_bank = overlay_bank(6);
    init_bank = overlay_bank(16);       /* (V231: init.c, fwrite.c and imp.c share a bank; cor.c and mix.c one) */
    frame_bank = overlay_bank(9);
    pics_bank = overlay_bank(10);
    tone_bank = overlay_bank(11);
    vel_bank = overlay_bank(7);
    drow_bank = overlay_bank(15);
    fwr_bank = overlay_bank(16);
    imp_bank = init_bank;
    cor_bank = overlay_bank(8);
    reg_bank = overlay_bank(17);
    regd_bank = overlay_bank(18);
    mix_bank = cor_bank;
    snd_bank = overlay_bank(12);
    kbd_bank = overlay_bank(14);
    smp_bank = overlay_bank(13);
    mid_bank = overlay_bank(19);        /* (V660: init.c, mid.c) */
#ifdef CO_TEST
    test_bank = overlay_bank(TEST_OVL);
#endif
    pre_bank = BankAlloc(1);
    ft_bank = BankAlloc(1);
    nbk = BankAlloc(NT);
    if (!ui_bank || !roll_bank || !drum_bank || !trk_bank || !dlg_bank || !file_bank || !init_bank || !frame_bank || !pics_bank || !snd_bank || !smp_bank || !tone_bank || !vel_bank || !drow_bank || !fwr_bank || !imp_bank || !cor_bank || !reg_bank || !regd_bank || !mix_bank || !kbd_bank || !mid_bank || !pre_bank || !ft_bank || !nbk) {
        LogText("CO NO BANKS");
        EnterDeskTop();
    }
    for (t = 0; t < NT; ++t)
        tk_bank[t] = nbk + t;
    far_bank = pics_bank;               /* (V244) the overlays' BSS cleared (start.c, overlay 10) */
    far_call(ovl_bss_clear);
    SysPrefs(PREFS_GET, p);
    psg_n = (p[6] & PREFS_NOSOUND) ? 16 : 14;          /* (V218) */
    appBank = ui_bank;
    MAPBANK(ui_bank);
    cr_a = doc;                         /* (V244: the start's work in start.c, overlay 10) */
    far_bank = pics_bank;
    far_call(init_start);
    ui_start();
    LogText("CO RUNNING");
    if (doc)
        FILE_(file_open_doc);
    return 0;
}

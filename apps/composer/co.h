/*
 * co.h -- Veranda Composer (apps/composer; DECISIONS V217, V218): a loop
 * sketchpad on the YM2151, a native Veranda program.
 *
 * Where the code lives (app.hdr: overlays = banked):
 *   main RAM   main.c: the start, the overlays' banks, the presets'
 *              capture, the song's state; mdl.c: the notes in RAM banks
 *              (the only code that maps them besides the engine);
 *              eng.s: the playback engine (the interrupt's tick), far_call;
 *              ../sysui/sysui.c; the strings and buffers the kernel reads
 *   overlay 1  ui.c: the menus, the transport bar, the tabs, the status
 *              bar, the keys and the pointer; mapped for good as appBank
 *   overlay 2  roll.c: the piano roll (drawing and editing)
 *   overlay 3  drums.c: the drum grid
 *   overlay 4  tracks.c: the tracks' view (the arrangement's lanes, the
 *              headers), the instrument list, the General MIDI names
 *   overlay 5  dlg.c: the file dialog (the SDK's vrchoose.c compiled in)
 *   overlay 6  file.c: .VCS save and load, the alerts (vralert.c)
 *   overlay 8  init.c: the start's work (the fonts for ft.s)
 *   main RAM   ft.s: the fast text (V219); bk_put, bk_get
 *
 * MIT licence (see LICENSE).
 */
#ifndef CO_H
#define CO_H
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "../sysui/sysui.h"

/*---------------------------------------------------------------- ft.s: the fast text (V219) */
#define FT_BOLD  1
#define FT_SMALL 2              /* the system font (9 rows), else the UI font (12) */
#define FT_CUT   4              /* cut out of the ink, not drawn in it */
extern unsigned char ft_bank, ft_h;
unsigned int __fastcall__ ft_text(unsigned int x, unsigned int y, const char *s, unsigned char mode);
unsigned int __fastcall__ ft_width(const char *s, unsigned char mode);
/* the program's text is the fast text; sysui's boxes keep the kernel's */
#define ui_text(x, y, s, b) ft_text(x, y, s, b)
#define ui_width(s, b) ft_width(s, b)
/* n bytes (0: 256) between main RAM and a RAM bank's $A000-$BFFF */
void __fastcall__ bk_put(unsigned char bank, void *dst, const void *src, unsigned char n);
void __fastcall__ bk_get(unsigned char bank, void *dst, const void *src, unsigned char n);
void ft_capture(void);                  /* init.c (overlay 16), at the start */

#define MAPBANK(b) (*(volatile unsigned char *)0 = (b))
#define BANK       (*(volatile unsigned char *)0)

/*---------------------------------------------------------------- limits */
#define NT          8           /* tracks */
#define NOTE_MAX    1000        /* notes a track (one RAM bank: 8 bytes each) */
#define PPQ         96          /* ticks a quarter note */
#define BARS_MAX    128         /* (V223: a song of sections; the 16-bit ticks allow 170 in 4/4) */
#define BPM_MIN     40
#define BPM_MAX     250
#define DRUM0       27          /* the presets' first GM drum note */
#define NDRUM       61          /* 27-87 */

/*---------------------------------------------------------------- eng.s */
extern unsigned char far_bank;
void __fastcall__ far_call(void (*f)(void));
extern volatile unsigned char e_run;
extern unsigned char e_loop, e_master, e_metro;
extern unsigned int e_len;              /* the loop's ticks */
extern unsigned int e_lstart;           /* (V223) where the loop starts again */
extern unsigned int e_end;              /* (V226) where it plays to: the cycle's end, or the song's */
void cycle_apply(void);                 /* song.loop, lstart, lend into the engine */
extern unsigned long e_step, e_pos;     /* 16.16 */
extern volatile unsigned int e_ticks;   /* every interrupt */
extern volatile unsigned int e_frames;  /* frames played */
extern volatile unsigned int e_now;     /* the tick last played */
extern unsigned char tk_bank[NT], tk_nl[NT], tk_nh[NT], tk_on[NT], tk_lock[NT];
extern unsigned char tk_mask[NT], tk_drum[NT], tk_att[NT], tk_pan[NT], tk_flat[NT];
extern signed char tk_trans[NT];
extern unsigned char tk_patch[NT][26];
extern unsigned char kc_tab[128];
extern unsigned char pre_bank, psg_n;
extern unsigned char v_note[8], v_trk[8];
void eng_init(void);
void eng_irq_on(void);
void eng_irq_off(void);
void eng_play(void);
void eng_stop(void);
void eng_silence(void);
void __fastcall__ eng_tempo(unsigned char bpm);
void __fastcall__ eng_reseek(unsigned char t);
void __fastcall__ eng_patch_gone(unsigned char t);
void __fastcall__ eng_audition(unsigned char t, unsigned char pitch);
unsigned char eng_voices_on(void);
void __fastcall__ eng_cap_gm(unsigned char n, unsigned char *dst);
void __fastcall__ eng_cap_drum(unsigned char note, unsigned char *dst);
unsigned char __fastcall__ eng_kc_rom(unsigned char note);
#define PRE_GM   ((unsigned char *)0xA000)  /* the presets bank: GM patch n at + 26 n */
#define PRE_DRUM ((unsigned char *)0xB000)  /* drum d (note 27 + d) at + 28 d */

/*---------------------------------------------------------------- the song (main.c) */
struct note {
    unsigned int tick;          /* from the pattern's start */
    unsigned int dur;
    unsigned char pitch, vel, flags, spare;
};
#define NF_SEL   1              /* flags: selected */
#define NF_REC   0x80           /* (V234) recorded in the take still going (rec.c) */
#define SP_REP   3              /* (V229) spare: a drum step's repeats less one (0-3) */
#define SP_FLAM  4              /* a flam */

struct track {
    char name[13];
    unsigned char kind;         /* 0 melodic, 1 drums, 2 a sample, 3 (V660) the PSG's (melodic) */
    unsigned char prog;         /* the GM program (melodic) */
    unsigned char vol;          /* 0-15 */
    unsigned char pan;          /* PAN_L, PAN_C, PAN_R */
    unsigned char mute, solo;
    unsigned char colour;       /* a theme.h palette entry */
    signed char bright, attack, release;        /* (V221) Tone: offsets -8..8 over the patch */
    unsigned char vib;          /* Tone: vibrato 0-7 (the channel's PMS) */
    signed char octave;         /* -3..3 */
    unsigned char flat;         /* the velocity: 0 felt, 1 flat (every note at 100) */
    unsigned char custom;       /* (V223) a patch of its own (the presets bank's CUSTOM_PATCH): 1 one
                                   changed from the GM program prog, 2 one with none; its name pname */
    char pname[17];
    unsigned char slot;         /* (V224) a sample track's slot, 1-16 */
};
#define CUSTOM_PATCH(t) (0x0D00 + 26 * (t))     /* (an offset in the presets bank) */
/* (V660) a PSG track's sound (kind 3, prog its preset 0-7, vib its wave
   0-3: pulse, saw, triangle, noise): its base in the presets bank, 6
   bytes: wave, width 0-63, attack, decay (0-15: 15 the fastest), sustain
   (0-15), release (0-15: 15 the shortest); patch_make puts the engine's
   bytes in tk_patch (Tone's Bright the width, Attack and Release over it) */
#define PSG_BASE(t) (0x0E00 + 8 * (t))
#define K_PSG 3
#define NPSG 8
void __fastcall__ eng_lights(unsigned char *n);     /* each track's voices sounding, at most 4 */
unsigned char eng_psg_on(void);
void psg_make(void);                    /* (overlay 7) track cr_a's base in tk_patch made the engine's bytes */
#define PAN_L 0
#define PAN_C 1
#define PAN_R 2

struct song {
    char title[41];
    unsigned char bpm;          /* 40-250 */
    unsigned char bars;         /* 1-8 */
    unsigned char beats;        /* 3 or 4 (a quarter note each) */
    unsigned char loop;
    unsigned char ntracks;      /* 1-8 */
    unsigned char key;          /* (V219) the key: its root 0-11, + $80 minor */
    unsigned char master;       /* the master volume as attenuation, 0-15 (0 loudest) */
    unsigned char swing;        /* (V222) 50-75 %: the off-beat sixteenths later */
    unsigned int lstart;        /* (V223) the loop's start: Cycle plays from there after the end */
    unsigned int lend;          /* (V226) the cycle's end (0: the song's end) */
    unsigned char nsect;        /* the arrangement's sections (their names) */
};
#define NSECT 32
struct sect { unsigned int start; char name[10]; };
void reg_sect_get(void), reg_sect_put(void);     /* (reg.c keeps the sections) */
/* (V222) the song's drum kit: the Drums view's rows */
struct drow {
    unsigned char note;         /* a GM drum note, 27-87 */
    unsigned char vol;          /* 0-15 */
    unsigned char mute, solo;
    unsigned char smp;          /* (V224) its sound a sample slot's (1-16), 0 the FM drum's */
    unsigned char steps;        /* (V229) its own length in steps (0: the pattern's): it repeats through the song */
    unsigned char choke;        /* (V229) its choke group 1-3 (0 none): a hit cuts the group's others */
};
#define NDROW 16
extern struct drow drows[NDROW];
extern unsigned char ndrows, drow_cur, dstep, drow_redraw, drum_t, t_drum;
extern struct vrscroll dbar;
void drows_apply(void);                 /* the rows' volumes, mutes and solos into the engine */
void drows_default(void);
unsigned char __fastcall__ drum_colour(unsigned char note);
unsigned char __fastcall__ drum_pic(unsigned char note);    /* pics.h's I16 */
extern unsigned char drow_bank;         /* overlay 15: drow.c */
void drow_draw(void), drow_press(void), drow_add(void), drow_remove(void), drum_name(void);
#define DRUM_NAME() (far_bank = drow_bank, far_call(drum_name))
void drums_idle(void);
extern unsigned char dsteps[16][16];   /* the Drums view's bar: [row][step] velocity, 0 off */
extern unsigned char dpage, d_arg;     /* the bar shown; drow.c's argument */
extern unsigned char dspare[16][16];   /* (V229) the bar's steps' repeats (bits 0-1) and flam (bit 2) */
extern unsigned char dw_r, dw_s, dw_v, dw_sp, d_last;  /* step_write's step; the step last clicked */
void step_write(void), bar_load(void), bars_clear(void), bar_copy(void), drow_range(void);
void dlane(void), lane_bar(void), lane_info(void), lane_op(void), lane_v(void), humanize(void);
void ui_bar_more(void);
extern unsigned char dr_att[NDRUM], dr_smp[NDRUM], tk_slot[NT];     /* (eng.s) each drum note's attenuation, $FF muted */
void __fastcall__ eng_swing(unsigned char pc);
/* (V233) the ZSM export: e_rec $80 logs the YM2151's writes (and the
   samples' hits as registers 2-4) into ft_colb (256 registers, then 256
   values), rec_n of them; eng_render a frame's work */
extern unsigned char e_rec, rec_n, ft_colb[768];
void eng_render(void), eng_forget(void);
/* (V234) recording from the keyboard: rec.inc (the tick's part, the hook)
   and rec.c (overlay 11) */
extern unsigned char rec_on, rec_t, rec_vel, rec_drum, rec_dn[16], e_cin, e_beats, rec_q;
extern signed char rec_oct;
extern unsigned int rec_old;
extern unsigned char rd_tl[8], rd_th[8], rd_dl[8], rd_dh[8], rd_p[8], rd_v[8], rd_h, rd_t;
void rec_hook(void);
void __fastcall__ rec_key(unsigned char k);     /* (the gate) a key number as the hook gets it, bit 6 Shift */
void rq_clear(void);
unsigned char __fastcall__ co_alert(unsigned char kind, const char *a, const char *b);   /* (V254) */
extern const char *al_a, *al_bp;
void alert_run(void);
void undo_push(void), undo_end(void), undo_do(void), undo_redo(void), undo_reset(void), undo_free(void), reg_tab(void);
extern unsigned char u_trk, u_name, co_rev;
extern char u_lab[32], r_lab[32];
extern unsigned int t_w2;
#define UNDO(f) (far_bank = trk_bank, far_call(f))
void band_start(void), band_drag(void), band_end(void), roll2_key(void);   /* roll2.c (overlay 16, V239) */
void rec_hold(void);                    /* (V245) before a box or an alert: disarmed */
void disp_pos(void), disp_force(void);  /* disp.c (overlay 10) */
#define pos_force() (far_bank = pics_bank, far_call(disp_force))
void __fastcall__ ovl_zero(unsigned char bank), ovl_bss_clear(void), init_start(void);  /* (V244) */
extern unsigned int zr_a, zr_n;
extern unsigned char cin_h, press_ok;
extern unsigned int press_x, press_y;
#define REC(f) (far_bank = tone_bank, far_call(f))
void rec_qdraw(void), rec_qnext(void);  /* recu.c (overlay 9) */
void rec_arm(void), rec_go(void), rec_drain(void), rec_end(void), rec_off(void);
#define RECU(f) (far_bank = frame_bank, far_call(f))
void reg_take(void), reg_sync_range(void);
void zsm_export(void), zsm_write(void); /* zsm.c (overlay 18): File > Export ZSM; fname written */
void mid_export(void), mid_write(void), mid_import(void), mid_load(void);  /* (V662, V663) mid.c (overlay 19): File > Export MIDI, Import MIDI */
extern unsigned char f_ok;
extern const char dlg_zsm[];
/* pcm.s (V224): the samples' stream */
extern unsigned char pcm_on, pcm_cap, pcm_buf[256], vo_on[2], pa_slot, pa_pitch;
extern unsigned char sl_lo[17], sl_bank[17], sl_hi[17], sl_lenl[17], sl_lenh[17], sl_root[17], sl_mode[17], sl_vol[17];
void pcm_start(void), pcm_stop(void);
void __fastcall__ pcm_mix(unsigned char n);
void __fastcall__ pcm_hit(unsigned char vel);   /* (the gate) slot pa_slot at note pa_pitch */
extern struct song song;
extern struct track trk[NT];
extern unsigned char cur_t;             /* the track being edited */
extern unsigned char dirty;
extern char docname[64];                /* the document's name ("" untitled) */
extern char sb[96];                     /* a string for the kernel */
extern unsigned char hilite;
extern unsigned char ui_bank, roll_bank, drum_bank, trk_bank, dlg_bank, file_bank, init_bank;
/* the file dialog (dlg.c, overlay 5) */
#define VRF_OPEN 0
#define VRF_SAVE 1
extern unsigned char dlg_mode, dlg_r;
extern const char *dlg_title;
extern const char dlg_types[], dlg_wav[];
extern const char *dlg_ty;              /* the dialog's file types (dlg_types, or dlg_wav for Import) */
void dlg_run(void);
/* the scroll bars (the SDK's vrscroll.c in overlay 1: ui.c's ui_scroll,
   ui_scroll_hit for the others): the bar in sc (main RAM), the hit of
   ev_x, ev_y in sc_hit */
#include <vrwin.h>
extern struct vrscroll *sc;
extern struct vrscroll vbar, hbar;
extern unsigned char sc_hit;
void ui_scroll(void);
void ui_scroll_hit(void);
#define ROLL(f) (far_bank = roll_bank, far_call(f))
#define DRUMS(f) (far_bank = drum_bank, far_call(f))
#define TRACKS(f) (far_bank = trk_bank, far_call(f))
#define FILE_(f) (far_bank = file_bank, far_call(f))

void song_new(void);
void song_apply(void);                  /* the song's state into the engine */
void trk_apply(unsigned char t);        /* a track's (its patch, volume, pan, mute) */
void solo_apply(void);
void patch_make(unsigned char t);       /* track t's patch: its program's, Tone's offsets over it */
/* a track's picture (pics.h's I32 order: the GM families, then the kit) */
#define trk_pic(t) (trk[t].kind == 1 ? PI_DRUMS : trk[t].kind == 2 ? PI_SAMPLE : trk[t].kind == K_PSG ? PI_LEAD : trk[t].prog >> 3)
extern unsigned char t_sound;           /* trk_sound's track */
void trk_sound(void);                   /* (tracks.c) track t_sound's sound's name into gm */
void tracks_header(void), tracks_idle(void);
void tone_draw(void), tone_press(void), tone_drag(void), tone_release(void), tone_key(void), tone_knobs(void);
extern unsigned char tone_bank, kbd_bank;
/* reg.c (overlay 19, V226): the regions */
extern unsigned char reg_bank, trk_off, rgbuf[16];
void reg_clear(void), reg_new_song(void), reg_from_sects(void), reg_song_len(void), reg_get(void), reg_put(void);
void reg_at(void), reg_sync(void), reg_ruler(void), reg_lane(void), reg_press(void), reg_drag(void), reg_release(void);
void reg_cmd(void), ui_cpaper(void), reg_apply(void), reg_newbar(void);
extern unsigned char reg_sel, regd_bank, rg_to;
void reg_xdrop(void);
unsigned char __fastcall__ banks_take(unsigned char *p, unsigned char n);                   /* (V665) a move to another track: the notes left where it was deleted */   /* the region selected; regd.c's overlay (20) */       /* overlays 11 (tone.c), 14 (the keyboards' pictures) */
void ui_sounds(void);                   /* (ui.c) the Sounds view */
unsigned int bar_ticks(void);
void __fastcall__ pre_peek(unsigned char *dst, unsigned int off, unsigned char n);
void presets_capture(void);

/*---------------------------------------------------------------- mdl.c: the notes */
extern struct note nb;                  /* a note read or to write */
extern struct note vis[];               /* query results */
#define VIS_MAX 160
extern unsigned int vis_n;
unsigned int __fastcall__ mdl_count(unsigned char t);
void __fastcall__ mdl_get(unsigned char t, unsigned int i);     /* into nb */
void __fastcall__ mdl_put(unsigned char t, unsigned int i);     /* nb over note i (its tick and pitch kept) */
unsigned int __fastcall__ mdl_insert(unsigned char t);          /* nb: its index, 0xFFFF full */
void __fastcall__ mdl_delete(unsigned char t, unsigned int i);
unsigned int __fastcall__ mdl_find(unsigned char t, unsigned int tick, unsigned char pitch); /* 0xFFFF none */
unsigned int __fastcall__ mdl_hit(unsigned char t, unsigned int tick, unsigned char pitch); /* the note sounding there, 0xFFFF */
void __fastcall__ mdl_query(unsigned char t, unsigned int t0, unsigned int t1, unsigned char lo, unsigned char hi);
void __fastcall__ mdl_clear(unsigned char t);
void __fastcall__ mdl_cut(unsigned char t, unsigned int len);   /* notes at or after len gone, the rest ending by len */
unsigned char __fastcall__ mdl_sel_del(unsigned char t);        /* the selected notes deleted: how many */
void __fastcall__ mdl_sel_none(unsigned char t);
unsigned char __fastcall__ mdl_sel_move(unsigned char t, int dt, signed char dp);  /* 0 refused */
extern unsigned int mdl_total;          /* every track's notes */
extern unsigned int mdl_last;           /* (V226) the tick of the note last changed */
void __fastcall__ mdl_out(unsigned char t, unsigned int i, unsigned char n);
void __fastcall__ mdl_in(unsigned char t, unsigned int i, unsigned char n);
unsigned char __fastcall__ mdl_loaded(unsigned char t, unsigned int n, unsigned int len);
extern unsigned char fbuf[256];         /* the files' buffer (main RAM) */
extern char fname[64];                  /* a name for vr_file (main RAM) */
void __fastcall__ pre_poke(const unsigned char *src, unsigned int off, unsigned char n);

/*---------------------------------------------------------------- ui.c */
void ui_start(void);
void ui_redraw(void);                   /* everything again */
void co_status(const char *s);
void ui_title(void);                    /* (these two in main.c: any overlay calls them) */
void __fastcall__ co_edited(unsigned char t);   /* (V226) track t's notes changed: dirty, linked regions */
extern unsigned int barend;
void ui_edit_track(void);
/* a key in the Sunroom look: card x, w cards, 2 card rows from row; on: the highlight (main.c) */
void __fastcall__ co_btn(unsigned char x, unsigned char w, unsigned char row, const char *t, unsigned char on);
/* grid.s: 8 pixel rows of gr_w bytes from src to the foreground at card
   column gr_x, pixel row gr_y */
extern unsigned char gr_x, gr_w;
extern unsigned int gr_y;
void __fastcall__ co_rows(const unsigned char *src);
/* gr_w cards' paper colours from src into card row gr_y / 8 from gr_x (no
   menu or box open: the program draws only then) */
void __fastcall__ co_cmap(const unsigned char *src);
/* grid.s: a picture (pics.h) from a RAM bank to the foreground, card
   aligned; the papers the caller's (V219) */
extern unsigned char pk_bank, pk_x, pk_y, pk_w, pk_h;
extern unsigned int pk_src;
#define PIC_COPY 0
#define PIC_INV  1
#define PIC_2X   2
void __fastcall__ pic_put(unsigned char mode);
#define PIC(b, src, x, y, w, h, m) (pk_bank = (b), pk_src = (src), pk_x = (x), pk_y = (y), pk_w = (w), pk_h = (h), pic_put(m))
extern unsigned char frame_bank, pics_bank;     /* overlays 9 and 10 (pics.s) */
#include "pics.h"
/* main RAM buffers the kernel reads: a card row's 8 pixel rows (72 bytes each), its colours */
/* (V220: the piano roll's row buffers rb, gt, cb are its own overlay's: co_rows and co_cmap read them there) */
extern unsigned char view;              /* V_TRACKS, V_ROLL, V_DRUMS */
#define V_TRACKS 0
#define V_ROLL   1
#define V_DRUMS  2
#define V_SOUNDS 3
#define V_SAMPLES 4
#define V_MIXER  5
/* mix.c (overlay 21, V231): the Mixer */
void mix_draw(void), mix_press(void), mix_drag(void), mix_release(void), mix_tick(void), ui_master(void);
extern unsigned char mix_bank, tpl_mode;    /* (V232) the New song's templates shown */
void tpl_draw(void), tpl_press(void), cr_template(void);
extern unsigned char tone_on, metro_on;

/*---------------------------------------------------------------- the piano roll's two halves (V220) */
struct rollv {
    unsigned char tool;         /* T_DRAW, T_SEL, T_ERASE, T_RAMP */
    unsigned char ptop;         /* the top row's pitch */
    unsigned char zi, si;       /* the zoom, the snap (their tables' indexes) */
    unsigned char vel;          /* a new note's velocity */
    unsigned char scale;        /* the song's scale shown in the rows */
    unsigned char lane_drag;    /* the velocity lane has the drag */
    unsigned char rows_again;   /* (vel.c asks roll.c) the rows drawn again */
    unsigned char action;       /* (vel.c asks roll.c) RA_* */
    unsigned int vx;            /* the first tick shown */
    unsigned int len_last;      /* a new note's length */
};
extern struct rollv rv;
#define T_DRAW  0
#define T_SEL   1
#define T_ERASE 2
#define T_RAMP  3
#define RA_GRID 1
#define RA_ALL  2
#define RA_DRAW 3
#define RA_ZOUT 4
#define RA_ZIN  5
extern unsigned char vel_bank;          /* overlay 7: vel.c */
void vel_header(void), vel_tools(void), vel_ruler(void), vel_lane(void), vel_bottom(void);
void vel_press(void), vel_drag(void), vel_release(void);

/*---------------------------------------------------------------- roll.c, drums.c, tracks.c, file.c */
void roll_draw(void);                   /* the piano roll whole */
void roll_press(void);                  /* a press in it: ev_x, ev_y */
void roll_key(void);                    /* a key: ev_k */
void roll_drag(void);                   /* the button held: ev_x, ev_y */
void roll_release(void);
void roll_tick(void);                   /* the playhead's column (main loop) */
void drums_tick(void);
void tracks_tick(void);
void drums_draw(void);
void drums_press(void);
void drums_key(void);
void tracks_draw(void);
void tracks_press(void);
void tracks_drag(void);
void tracks_release(void);
void drums_drag(void);
void drums_release(void);
void snd_draw(void), snd_press(void), snd_key(void);   /* snd.c (overlay 12): Sounds */
void smp_draw(void), smp_press(void), smp_key(void), smp_drag(void), smp_release(void), smp_overviews(void);   /* smp.c (overlay 13): Samples */
extern unsigned char snd_bank, smp_bank, mid_bank;     /* (V660) mid_bank: overlay 19 */
void snd_leave(void), snd_about(void);
extern unsigned char t_a2;
extern unsigned char nslots, t_slot;    /* (V224) the samples' slots used; smp_name's slot */
void smp_name(void);                    /* slot t_slot's name into gm */
/* (V224) the sample slots (1-16; 0 unused) and their pool: 8 RAM banks
   from pool_bank + 1 (64 KB, 256 pages), taken at the first sample; the
   overviews (256 bytes a slot) in pool_bank itself */
struct sslot {
    char name[16];
    unsigned char page;         /* its first page in the pool */
    unsigned int len;           /* its bytes (0: the slot is empty) */
    unsigned int ts, te;        /* the trim: the part played */
    unsigned char mode;         /* 0 hit, 1 note, 2 loop */
    unsigned char root;         /* the note it sounds at as recorded */
    unsigned char vol;          /* 0-3: full, 3/4, 1/2, 1/4 */
};
#define NSLOT 16
extern struct sslot slots[NSLOT + 1];
extern unsigned char pool_bank, smp_ob[64], imp_err, imp_bank;
extern unsigned char pool_kb;            /* (V701) the pool in KB: 64, fewer at 512 KB */
extern unsigned int imp_len, imp_page;
unsigned char pool_alloc(void);         /* 0: no banks */
void __fastcall__ pool_put(unsigned int page, unsigned int off, const void *src, unsigned char n);
void __fastcall__ pool_get(unsigned int page, unsigned int off, void *dst, unsigned char n);
unsigned int pool_end(void);            /* the first free page */
unsigned int pool_room(void);           /* the bytes free */
void slots_apply(void);                 /* the slots into the engine's tables */
/* cor.c (overlay 18): main.c's calls hand them cr_a, take back cr_r, cr_w */
extern unsigned char cr_a, cr_r, cor_bank;
extern unsigned int cr_w;
void cr_patch_make(void), cr_drum_colour(void), cr_drum_pic(void), cr_drows_apply(void), cr_drows_default(void);
void cr_song_new(void), cr_slots_apply(void), cr_pool_end(void), cr_pool_room(void);
void imp_pool_alloc(void), imp_vkit(void), imp_smp_mem(void);  /* (V700, V701: imp.c's, cr_r, cr_w) */
void imp_file(void);                    /* imp.c (overlay 17): fname into slot t_slot */
void tracks_key(void);
void inst_choose(void);                 /* the instrument list for cur_t */
void gm_name(void);                     /* gm_prog's name into gm */
void file_save(void);                   /* Save (Save As when untitled) */
void file_save_as(void);
void file_open(void);
void file_open_doc(void);               /* docname, as the shell opened it */
void file_revert(void);
void file_new(void);                    /* New (asks to save) */
void file_quit_ok(void);                /* f_ok: 1 if the program may quit */
extern unsigned char f_ok;
extern unsigned char fio_fh, fio_err, fwr_bank;   /* the file being written; fwrite.c's overlay (16) */
void write_song(void);
extern unsigned int ev_x, ev_y;
extern unsigned char ev_k, ev_mods;
extern char gm[48];
extern unsigned char gm_prog;
/* the playhead: VERA sprites 2-7 (ph.s) */
void __fastcall__ ph_show(unsigned int x, unsigned char top, unsigned char rows);
void ph_hide(void);
void __fastcall__ ph_colour(unsigned char c);

/*---------------------------------------------------------------- the test build */
#ifdef CO_TEST
/* the test build's driver, tests/composer_play.c, is overlay 7 (test_bank);
   the hooks in the other overlays take their arguments in t_a, t_b, t_c, t_w */
extern unsigned char test_bank, test2_bank, test3_bank, t_a, t_b, t_c;
void __fastcall__ t_load(unsigned char k);
void t_bss(void);
extern unsigned int t_w;
#define TEST(f) (far_bank = test_bank, far_call(f))
void co_test_start(void);
void t_rec(void), t_key2(void), t_tempo(void);
void co_test_tick(void);
void co_test_quit(void);
void __fastcall__ t_say(const char *s);
void __fastcall__ t_say2(const char *a, const char *b);
void __fastcall__ t_saynum(const char *a, unsigned long v);
#define LOG(a) t_say(a)
#define LOG2(a, b) t_say2(a, b)
#else
#define LOG(a)
#define LOG2(a, b)
#endif

#endif

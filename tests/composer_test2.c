/* gate composer (DECISIONS V219-V229): Veranda Composer's test build, its
   second driver overlay (the one after tests/composer_play.c's): the fast
   text against the kernel's; the samples' mixer and import checks.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/composer/co.h"

static unsigned long t_cycles(void)
{
    unsigned long v;
    unsigned char *p = (unsigned char *)&v;
    p[0] = *(volatile unsigned char *)0x9FB8;
    p[1] = *(volatile unsigned char *)0x9FB9;
    p[2] = *(volatile unsigned char *)0x9FBA;
    p[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}
#define ln fname                         /* (a string for the kernel: main RAM) */

/* (V219) the fast text against the kernel's: a string drawn by each in
   both fonts, plain and bold, the same pixels; and their time */
static unsigned char vrow[48];
static void vrows(unsigned int y, unsigned char *d)
{
    unsigned char i;
    unsigned int a = y * 80;
    *(volatile unsigned char *)0x9F25 = 0;
    *(volatile unsigned char *)0x9F20 = (unsigned char)a;
    *(volatile unsigned char *)0x9F21 = (unsigned char)(a >> 8);
    *(volatile unsigned char *)0x9F22 = 0x10;
    for (i = 0; i < 40; ++i)
        d[i] = *(volatile unsigned char *)0x9F23;
}

void t_tempo(void);
static unsigned char tf[2][12 * 15];

/* the display's tempo field's 12 rows (bytes 47-61) into tf[k] */
static void tempo_rows(unsigned char k)
{
    unsigned char r;
    for (r = 0; r < 12; ++r) {
        vrows(18 + r, fbuf);
        memcpy(tf[k] + r * 15, fbuf + 47, 15);
    }
}

/* (the display) the tempo drawn over 128 and over ink: the same pixels,
   so the field is cleared before its text */
void tempo_check(void)
{
    t_a = 128;
    far_bank = ui_bank;
    far_call(t_tempo);
    t_a = 120;
    far_bank = ui_bank;
    far_call(t_tempo);
    tempo_rows(0);
    SetPattern(1);
    WRectangle(380, 18, 493, 45);
    SetPattern(0);
    t_a = 120;
    far_bank = ui_bank;
    far_call(t_tempo);
    tempo_rows(1);
    t_saynum("CO TEMPO FIELD SAME ", !memcmp(tf[0], tf[1], sizeof tf[0]));
}

void ft_check(void)
{
    static const char *const strs[2] = { "Velocity 127: Snare, Wg|y!", "FM . Hand clap 64 (Qj)" };
    unsigned char f, b, r, bad = 0, x;
    unsigned long c0, ck = 0, cf = 0;
    for (f = 0; f < 2; ++f)
        for (b = 0; b < 2; ++b) {
            x = 13 + f * 3 + b;
            strcpy(ln, strs[f]);
            SetPattern(0);
            WRectangle(0, 200, 400, 239);
            c0 = t_cycles();
            if (f)
                UseSystemFont();
            else
                UseFont(FONT_UI);
            currentMode = b ? SET_BOLD : 0;
            WPutString(ln, x, 200 + 2 + baselineOffset);
            currentMode = 0;
            UseSystemFont();
            ck += t_cycles() - c0;
            c0 = t_cycles();
            ft_text(x, 220, ln, (f ? FT_SMALL : 0) | b);
            cf += t_cycles() - c0;
            for (r = 0; r < 16; ++r) {
                vrows(200 + r, fbuf);
                vrows(220 + r, vrow);
                if (memcmp(fbuf, vrow, 40))
                    ++bad;
            }
        }
    t_saynum("CO FT BAD ROWS ", bad);
    t_saynum("CO FT KERNEL CYC ", ck);
    t_saynum("CO FT FAST CYC ", cf);
    t_saynum("CO FT CHARS ", 2 * (strlen(strs[0]) + strlen(strs[1])));
}


/*---------------------------------------------------------------
  (V224) the samples: import, the mixer's bytes, its cost, the FIFO's
  flags, the file with samples, the Samples view's screens
 ---------------------------------------------------------------*/
void t_import(void), t_smp_sel(void);
void t_view(void);
void t_save_as(void);
void t_dark(void);
void __fastcall__ snap(const char *name);

static unsigned int crc16(const unsigned char *p, unsigned int n, unsigned int c)
{
    unsigned char i;
    while (n--) {
        c ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 8; ++i)
            c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
    }
    return c;
}

static unsigned int slot_crc(unsigned char s)
{
    unsigned int i, c = 0xFFFF;
    unsigned char m;
    for (i = 0; i < slots[s].len; i += 64) {
        m = slots[s].len - i > 64 ? 64 : (unsigned char)(slots[s].len - i);
        pool_get(slots[s].page, i, smp_ob, m);
        c = crc16(smp_ob, m, c);
    }
    return c;
}

static void imp(unsigned char s, const char *n)
{
    strcpy(fname, n);
    t_a = s;
    far_bank = smp_bank;
    far_call(t_import);
    t_saynum("CO SMP LEN ", slots[s].len);
    t_saynum("CO SMP CRC ", slot_crc(s));
}

/* blocks of 205 bytes mixed (the stream off), each block's CRC; cycles */
static void mix_blocks(const char *what, unsigned char nb)
{
    unsigned long c0, c;
    unsigned char b;
    for (b = 0; b < nb; ++b) {
        c0 = t_cycles();
        pcm_mix(205);
        c = t_cycles() - c0;
        t_saynum("CO MIX CRC ", crc16(pcm_buf, 205, 0xFFFF));
        t_saynum("CO MIX CYC ", c);
    }
    t_say(what);
}

void t_open(void), t_rec(void), t_smp_del(void);

static void frames(unsigned char n)
{
    unsigned int f;
    while (n--) {
        f = e_ticks;
        while (e_ticks == f)
            ;
    }
}

void smp_test(void)
{
    unsigned char f;
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
    imp(1, "KICK.WAV");
    imp(2, "BASS.WAV");
    imp(3, "STEREO8.WAV");
    imp(4, "TEST.ZCM");
    imp(5, "FLOAT.WAV");                /* (refused: a float WAV) */
    imp(5, "LONG.WAV");                 /* (V253: 88,200 source frames) */
    imp(6, "ODD16.WAV");                /* (V253: a 16-bit WAV of an odd length) */
    t_saynum("CO POOL BANK ", pool_bank);
    {
        unsigned char b[64], n = 0;
        while (n < 64 && (b[n] = BankAlloc(1)) != 0)
            ++n;
        t_saynum("CO BANKS FREE ", n);
        while (n)
            BankFree(b[--n]);
    }
    /* the FIFO's flags without their interrupt: the stream started (400
       bytes in it), then a frame's later */
    pcm_stop();
    t_saynum("CO PCM STOPPED ISR AFLOW ", *(volatile unsigned char *)0x9F27 & 8);
    t_saynum("CO PCM STOPPED EMPTY ", *(volatile unsigned char *)0x9F3B & 0x40);
    pcm_start();
    f = *(volatile unsigned char *)0x9F27 & 8;
    t_saynum("CO PCM STARTED ISR AFLOW ", f);
    t_saynum("CO PCM STARTED EMPTY ", *(volatile unsigned char *)0x9F3B & 0x40);
    pcm_stop();
    /* the mixer: (the model in tests/samples_model.py does the same) */
    slots[2].mode = 1;
    slots_apply();
    pcm_stop();
    mix_blocks("CO MIX SILENT", 1);
    pa_slot = 1;
    pa_pitch = 60;
    pcm_hit(127);
    mix_blocks("CO MIX ONE ROOT", 2);
    pcm_stop();
    pa_slot = 2;
    pa_pitch = 67;
    pcm_hit(100);
    mix_blocks("CO MIX ONE PITCHED", 2);
    pa_slot = 1;
    pa_pitch = 55;
    pcm_hit(60);
    mix_blocks("CO MIX TWO PITCHED", 4);
    pcm_stop();
    /* a song with samples: the kick's row on slot 1, saved */
    drows[0].smp = 1;
    drows_apply();
    slots_apply();
    strcpy(fname, "S.VCS");
    far_bank = file_bank;
    far_call(t_save_as);
    t_a = 1;
    t_w = 400;                          /* (the kick shown, its start trimmed a little) */
    far_bank = smp_bank;
    far_call(t_smp_sel);
    t_a = V_SAMPLES;
    far_bank = ui_bank;
    far_call(t_view);
    snap("SAMPLES.RAW");
    t_a = 1;
    far_bank = ui_bank;
    far_call(t_dark);
    snap("DARKSMP.RAW");
    t_a = 0;
    far_bank = ui_bank;
    far_call(t_dark);
    /* (V246) a Note-mode sample stopped: an audition after its time, a
       song's note by Stop, a recording key's note by its release */
    pcm_start();
    pa_pitch = 60;
    pa_slot = 2;
    frames(5);
    t_saynum("CO SV AUD ON ", vo_on[0] | vo_on[1]);
    frames(40);
    t_saynum("CO SV AUD OFF ", vo_on[0] | vo_on[1]);
    trk[2].kind = 2;
    trk[2].slot = 2;
    trk_apply(2);
    nb.tick = 0;
    nb.dur = 380;
    nb.pitch = 60;
    nb.vel = 100;
    nb.flags = nb.spare = 0;
    mdl_insert(2);
    eng_play();
    frames(10);
    t_saynum("CO SV PLAY ON ", vo_on[0] | vo_on[1]);
    eng_stop();
    frames(1);
    t_saynum("CO SV STOP OFF ", vo_on[0] | vo_on[1]);
    cur_t = 2;
    far_bank = ui_bank;
    far_call(t_rec);
    rec_key(0x1F);
    frames(5);
    t_saynum("CO SV KEY ON ", vo_on[0] | vo_on[1]);
    rec_key(0x9F);
    frames(2);
    t_saynum("CO SV KEY OFF ", vo_on[0] | vo_on[1]);
    far_bank = ui_bank;
    far_call(t_rec);
    mdl_clear(2);
    /* (V243) a sample track (track 3 on slot 2) saved and opened again */
    trk[2].kind = 2;
    trk[2].slot = 2;
    strcpy(fname, "ST.VCS");
    far_bank = file_bank;
    far_call(t_save_as);
    trk[2].kind = 0;
    trk[2].slot = 0;
    strcpy(fname, "ST.VCS");
    far_bank = file_bank;
    far_call(t_open);
    t_saynum("CO ST KIND ", trk[2].kind);
    t_saynum("CO ST SLOT ", trk[2].slot);
    {                                   /* (V250) a full pool (256 pages): slot 1 deleted, the others moved down whole */
        unsigned char i, p, bad = 0;
        unsigned int q;
        for (i = 1; i <= NSLOT; ++i)
            slots[i].len = 0;
        slots[1].page = 0;
        slots[1].len = 127 * 256;
        slots[2].page = 127;
        slots[2].len = 127 * 256;
        slots[3].page = 254;
        slots[3].len = 512;
        for (q = 0; q < 256; ++q) {
            memset(smp_ob, (unsigned char)q, 64);
            for (p = 0; p < 4; ++p)
                pool_put(q, p * 64, smp_ob, 64);
        }
        t_saynum("CO POOL END ", pool_end());
        t_a = 1;
        far_bank = smp_bank;
        far_call(t_smp_del);
        for (q = 0; q < 129; ++q) {
            pool_get(q, 128, smp_ob, 1);
            bad += smp_ob[0] != (unsigned char)(q + 127);
        }
        t_saynum("CO POOL DEL PAGES ", slots[2].page | slots[3].page << 8);
        t_saynum("CO POOL DEL BAD ", bad);
    }
}

extern char t_session[];
extern unsigned int script[];
void __fastcall__ term_play(const void *script);
void t_view(void), t_dark(void), t_quit(void), t_rec(void), file_new(void);
#define UI(f) (far_bank = ui_bank, far_call(f))
/* (V236) the dlg sessions: every file box opened from Notes (Open, Save
   as, Import a sound, Export ZSM) and closed by Esc; dlg.c logs each
   title as the box reads it; then Export's box left open and the screen
   dumped (dlgdark: in dark mode) */
static const unsigned int esc[] = { 40, 27, 0x8000, 0xFFFF, 0, 0 };
static const unsigned int dump[] = { 60, 0, 0x2000, 0xFFFF, 0, 0 };
static void box(const unsigned int *sc)
{
    memcpy(script, sc, 12);             /* (main RAM: the player reads it in the interrupt) */
    term_play(script);
}

void ui_redraw(void);
static void dlg_test(void)
{
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
    if (t_session[3]) {
        t_a = 1;
        UI(t_dark);
    }
    t_a = V_ROLL;
    UI(t_view);
    box(esc);
    FILE_(file_open);
    box(esc);
    FILE_(file_save_as);
    t_a = V_SAMPLES;
    UI(t_view);
    ev_x = 40 * 8;
    ev_y = 7 * 8 + 4;
    box(esc);
    far_bank = smp_bank;
    far_call(smp_press);
    t_a = V_ROLL;
    UI(t_view);
    UI(t_rec);                          /* (V245: armed, then the box: disarmed) */
    t_saynum("CO DLG ARMED BEFORE ", rec_on);
    box(esc);
    far_bank = regd_bank;
    far_call(zsm_export);
    t_saynum("CO DLG ARMED AFTER ", rec_on | (*(unsigned int *)0x032E == (unsigned int)rec_hook));
    t_say("CO DLG LAST");
    box(dump);
    far_bank = regd_bank;               /* (zsm_export's own far_call left dlg_bank there) */
    far_call(zsm_export);
}


void t_save_as(void), t_rec(void), t_aside(void), t_loop(void), t_play_toggle(void), t_open(void);
/* (V234) the rec session: two takes typed through the key hook's own entry
   (rec_key: a key number, bit 7 its release, bit 6 Shift) when the song
   reaches each key's tick; REC1-3.VCS for the host; the hook checked
   after a take, Alt+Tab and Quit */
#define KEYHDL (*(volatile unsigned int *)0x032E)
/* tick, key: Bass (take 1): C4; E4 + G4; Shift D4; X (an octave up), C5 */
static const unsigned int rk1[] = { 26, 0x1F, 118, 0x9F, 194, 0x21, 194, 0x23, 310, 0xA1, 310, 0xA3,
    410, 0x60, 454, 0xE0, 500, 0x2F, 505, 0xAF, 530, 0x1F, 626, 0x9F, 0xFFFF };
/* the kit (take 2): A row 1, S row 2 (onto a step already on), Shift D row 3, A */
static const unsigned int rk2[] = { 2, 0x1F, 20, 0x9F, 100, 0x20, 110, 0xA0, 190, 0x61, 200, 0xE1,
    380, 0x1F, 390, 0x9F, 0xFFFF };
/* (V251) take 3: H's release, J pressed and released at the end */
static const unsigned int rk3[] = { 100, 0xA4, 758, 0x25, 765, 0xA5, 0xFFFF };
static const unsigned int *rk;
static unsigned char rki, snapped;

static unsigned char step;
static unsigned int t0;
static unsigned int now(void) { return e_ticks; }
static void next(void) { ++step; t0 = now(); }
static void open_doc(const char *n) { strcpy(fname, n); FILE_(t_open); }
static void save_doc(const char *n) { strcpy(fname, n); FILE_(t_save_as); }
static void hook_say(const char *a)
{
    t_saynum(a, KEYHDL);
}

static void rec_keys(void)
{
    unsigned int n;
    unsigned char k;
    while (rk[rki] != 0xFFFF) {
        asm("sei");
        n = e_now;
        if (n < rk[rki]) {
            asm("cli");
            return;
        }
        k = (unsigned char)rk[rki + 1];
        rec_key(k);
        asm("cli");
        strcpy(gm, "CO REC KEY ");
        strcpy(ui_num(gm + 11, k), " ");
        t_saynum(gm, n);
        rki += 2;
    }
}

static void session_rec(void)
{
    switch (step) {
    case 0:
        strcpy(sb, "/DOCUMENTS");
        if (!ChDir(sb))
            strcpy((char *)curDirName, sb);
        open_doc("REC.VCS");
        hook_say("CO HOOK BEFORE ");
        t_saynum("CO HOOK REC ", (unsigned int)rec_hook);
        cur_t = 1;
        t_a = V_ROLL;
        UI(t_view);
        UI(t_rec);
        hook_say("CO HOOK ARMED ");
        t_saynum("CO REC VEL ", rec_vel);
        t_saynum("CO REC Q ", rec_q);
        rk = rk1;
        rki = 0;
        snapped = 0;
        UI(t_play_toggle);
        next();
        break;
    case 1:
    case 4:
        if (!e_run)
            return;
        t_saynum("CO REC COUNTIN ", now() - t0);
        next();
        break;
    case 2:
    case 5:
        rec_keys();
        if (!snapped && e_now >= (step == 2 ? 640 : 420)) {
            snapped = 1;
            snap(step == 2 ? "REC.RAW" : "DARKREC.RAW");
        }
        if (e_run || rec_on)
            return;
        hook_say("CO HOOK AFTER ");
        if (step == 2) {
            save_doc("REC1.VCS");
            snap("RECNOTES.RAW");
            t_a = 1;
            UI(t_dark);
            snap("DARKNOTES.RAW");
            /* take 2: the kit, in dark mode */
            cur_t = 0;
            t_a = V_DRUMS;
            UI(t_view);
            UI(t_rec);
            rk = rk2;
            rki = 0;
            snapped = 0;
            UI(t_play_toggle);
            t0 = now();
            step = 4;
            return;
        }
        save_doc("REC2.VCS");
        t_a = 0;
        UI(t_dark);
        far_bank = trk_bank;
        far_call(undo_do);
        save_doc("REC3.VCS");
        /* (V251) take 3, cycling: H held from before the count-in's end,
           J pressed at the cycle's very end (onto its start) */
        t_a = 1;
        UI(t_loop);
        cur_t = 1;
        t_a = V_ROLL;
        UI(t_view);
        UI(t_rec);
        rec_key(0x24);
        rk = rk3;
        rki = 0;
        UI(t_play_toggle);
        step = 7;
        return;
    case 7:
        if (!e_run)
            return;
        step = 8;
        return;
    case 8:
        rec_keys();
        if (rk[rki] != 0xFFFF || e_now > 300)
            return;
        UI(t_play_toggle);
        hook_say("CO HOOK AFTER3 ");
        t_a = 0;
        UI(t_loop);
        save_doc("REC4.VCS");
        /* Alt+Tab while armed */
        UI(t_rec);
        hook_say("CO HOOK ARMED2 ");
        t_say("CO ASIDE NOW");
        UI(t_aside);
        step = 6;
        t0 = now();
        break;
    case 6:
        if (now() - t0 < 30)
            return;
        hook_say("CO HOOK BACK ");
        UI(t_rec);
        hook_say("CO HOOK ARMED3 ");
        UI(t_quit);
        break;
    }
}



/* (V239) a selection in Notes: a rubber band over bars 1-2 of ENG1's bass
   (pitches 18-52), the notes nudged up a semitone, copied and pasted at
   the first tick shown; the paste undone; SEL.RAW, DARKSEL.RAW */
void t_roll_view(void), t_roll_tool(void), t_key(void), t_key2(void), ui_redraw(void);
static void sel_test(void)
{
    strcpy(sb, "/DOCUMENTS");
    if (!ChDir(sb))
        strcpy((char *)curDirName, sb);
    strcpy(fname, "ENG1.VCS");
    FILE_(t_open);
    cur_t = 1;
    t_a = V_ROLL;
    UI(t_view);
    t_a = 52;
    t_b = 1;
    t_w = 0;
    t_c = 2;
    ROLL(t_roll_view);
    t_a = T_SEL;
    ROLL(t_roll_tool);
    UI(ui_redraw);
    ev_mods = 0;
    ev_x = 176;                         /* (tick 384, pitch 52: empty) */
    ev_y = 97;
    ROLL(roll_press);
    ev_x = 48;
    ev_y = 375;
    ROLL(roll_drag);
    ROLL(roll_release);
    snap("SEL.RAW");
    t_a = 1;
    UI(t_dark);
    snap("DARKSEL.RAW");
    t_a = 0;
    UI(t_dark);
    t_a = KEY_UP;                       /* (nudged up) */
    t_b = KEYM_ARROW;
    UI(t_key);
    t_a = 3;                            /* (Ctrl+C, Ctrl+V) */
    t_b = 2;
    UI(t_key);
    t_a = 22;
    UI(t_key);
    strcpy(fname, "SEL.VCS");
    FILE_(t_save_as);
    t_a = 26;                           /* (Ctrl+Z: the paste undone) */
    t_b = 2;
    UI(t_key2);
    strcpy(fname, "SEL2.VCS");
    FILE_(t_save_as);
    dirty = 0;
}

/* (V234-) the sessions run from here: composer_play.c's tick calls this
   every frame from frame 20, t_c the session (S_REC 10, S_DLG 11, S_PERF 12 ...) */
static unsigned char t2_done;          /* (V244: cleared at the start) */
void t2_tick(void)
{
    if (t_c == 10) {
        session_rec();
        return;
    }
    if (t2_done)
        return;
    t2_done = 1;
    if (t_c == 11)
        dlg_test();
    else if (t_c == 15) {
        sel_test();
        UI(t_quit);
    }
}

/* (V244) the overlays' BSS cleared at the start: 64 bytes of this one's
   (never written before this) all 0 */
static unsigned char zchk[64];
void bss_check(void)
{
    unsigned char i, n = 0;
    for (i = 0; i < 64; ++i)
        n += zchk[i] != 0;
    t_saynum("CO BSS NONZERO ", n);
}

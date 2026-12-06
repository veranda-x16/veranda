/*
 * smp.c -- Veranda Composer's Samples view (overlay 13: co.h; the approved
 * design's Samples, DECISIONS V224): the song's 16 sample slots.
 *
 *   rows 6-9    the picture, the slots used, the memory (of the pool's 64
 *               KB), Import WAV..., From a pack, Rename, Delete
 *   left        the 16 slots (number, kind: hit, note or loop; name, size);
 *               under them the packs on the card (the Veranda Kit, made by
 *               tools/mksamples.py)
 *   right       the slot's name and length; the waveform (from its 256-byte
 *               overview, so drawing never reads the whole sample), the
 *               kept part on paper and the trimmed parts chrome, the start
 *               and end handles to drag; Play; Plays as Hit, Note or Loop;
 *               its volume and root note; who uses it; a keyboard to play
 *               it at pitch
 *
 * The pool (main.c): 8 RAM banks from pool_bank + 1, taken at the first
 * sample; a slot's bytes in whole pages one after another; a slot deleted,
 * the ones after it moved down. The overviews: pool_bank, 256 bytes a slot.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY13")
#pragma rodata-name ("OVL13RO")
#pragma data-name ("OVL13DATA")
#pragma bss-name ("OVL13BSS")

#define WX      25              /* the waveform: cards 25-79, rows 13-29 */
#define WW      55
#define WY0     104
#define WY1     239
#define KB_X    26
#define KB_Y    52
#define KB_LO   48
static unsigned char cur = 1;           /* the slot shown */
static unsigned char hdrag;             /* 1 the start's handle, 2 the end's */
#define ov fbuf                         /* (the overview: main RAM's file buffer, free meanwhile) */
static const char *const kits[8] = { "KICK.WAV", "SNARE.WAV", "HAT.WAV", "OHAT.WAV", "CLAP.WAV", "TOM.WAV", "CRASH.WAV", "BASS.WAV" };
static const char *const kitn[8] = { "Kick", "Snare", "Closed hat", "Open hat", "Clap", "Tom", "Crash", "Pluck bass" };

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

void smp_name(void)
{
    if (t_slot >= 1 && t_slot <= NSLOT && slots[t_slot].len)
        strcpy(gm, slots[t_slot].name);
    else
        strcpy(gm, "(empty)");
}

static char *ms(char *p, unsigned int bytes)
{
    return ui_num(p, (unsigned long)bytes * 1000 / 12207);
}

/* slot s's overview: the loudest sample of each of 256 columns */
static void overview(unsigned char s)
{
    struct sslot *k = slots + s;
    unsigned int i, a, b, c;
    unsigned char m, v, n, j;
    for (c = 0; c < 256; ++c) {
        a = (unsigned int)((unsigned long)c * k->len / 256);
        b = (unsigned int)((unsigned long)(c + 1) * k->len / 256);
        m = 0;
        for (i = a; i < b; i += n) {
            n = b - i > 64 ? 64 : (unsigned char)(b - i);
            pool_get(k->page, i, smp_ob, n);
            for (j = 0; j < n; ++j) {
                v = (signed char)smp_ob[j] < 0 ? -(signed char)smp_ob[j] : smp_ob[j];
                if (v > m)
                    m = v;
            }
        }
        ov[c] = m;
    }
    bk_put(pool_bank, (void *)(0xA000 + 256 * s), ov, 0);
}

/*---------------------------------------------------------------
  drawing
 ---------------------------------------------------------------*/
static void header(void)
{
    unsigned int used = 0, w;
    unsigned char i, n = 0;
    char *p;
    for (i = 1; i <= NSLOT; ++i)
        if (slots[i].len) {
            ++n;
            used += (slots[i].len + 1023) >> 10;
        }
    clear(0, 48, 638, 79);
    theme_rect(0, 80, 6, 4, SIDEBAR);
    theme_rect(0, 4, 6, 3, PAPER);
    theme_rect(0, 4, 9, 1, DUSK);
    PIC(pics_bank, P_I32(PI_SAMPLE), 0, 6, 4, 4, PIC_COPY);
    ft_text(38, 48, "Samples", FT_BOLD);
    p = ui_num(sb, n);
    strcpy(p, " of 16 slots");
    ft_text(38, 62, sb, FT_SMALL);
    ft_text(18 * 8, 48, "Memory", FT_SMALL);
    cr_w = used;                        /* (V701: fewer than 64 at 512 KB) */
    far_bank = imp_bank;
    far_call(imp_smp_mem);
    ft_text(23 * 8, 48, sb, FT_BOLD);
    WFrameRectangle(0xFF, 18 * 8, 64, 35 * 8, 71);
    w = (unsigned int)((unsigned long)used * (17 * 8 - 4) / pool_kb);
    if (w) {
        SetPattern(1);
        WRectangle(18 * 8 + 2, 66, 18 * 8 + 2 + w, 69);
    }
    co_btn(37, 10, 7, "Import...", 0);
    co_btn(47, 10, 7, "From a pack", 0);
    co_btn(57, 8, 7, "Rename", 0);
    co_btn(65, 8, 7, "Delete", 0);
    WHorizontalLine(0xFF, 0, 638, 79);
}

static void slot_row(unsigned char i)
{
    unsigned char y = 10 + (i - 1) * 2;
    unsigned int Y = y * 8;
    struct sslot *s = slots + i;
    char *p;
    clear(0, Y, 191, Y + 15);
    theme_rect(0, 24, y, 2, i == cur ? hilite : i & 1 ? PAPER : SIDEBAR);
    ui_num(sb, i);
    ft_text(4, Y, sb, 0);
    if (!s->len) {
        ft_text(28, Y + 1, "empty", FT_SMALL);
        return;
    }
    PIC(pics_bank, P_I16(s->mode == 0 ? PS_HIT : s->mode == 1 ? PS_ONESHOT : PS_LOOP), 2, y, 2, 2, PIC_COPY);
    ft_text(36, Y, s->name, i == cur ? FT_BOLD : 0);
    p = ui_num(sb, (s->len * 10UL + 512) / 1024 / 10);
    *p++ = '.';
    p = ui_num(p, (s->len * 10UL + 512) / 1024 % 10);
    strcpy(p, " KB");
    ft_text(19 * 8, Y + 1, sb, FT_SMALL);
}

static void left(void)
{
    unsigned char i;
    for (i = 1; i <= NSLOT; ++i)
        slot_row(i);
    clear(0, 336, 191, 455);
    theme_rect(0, 24, 42, 15, SIDEBAR);
    ft_text(8, 336, "Packs on the card", FT_BOLD);
    co_btn(1, 22, 45, "Veranda Kit", 0);
    ft_text(8, 384, "Eight sounds made for Veranda,", FT_SMALL);
    ft_text(8, 394, "into the empty slots.", FT_SMALL);
    WVerticalLine(0xFF, 194, 80, 455);
}

static unsigned int hx(unsigned int b)         /* a byte's x on the waveform */
{
    struct sslot *s = slots + cur;
    return WX * 8 + (unsigned int)((unsigned long)b * (WW * 8 - 1) / (s->len ? s->len : 1));
}

static void wave(void)
{
    struct sslot *s = slots + cur;
    unsigned int x, c, h, xs, xe, mid = (WY0 + WY1) / 2;
    char *p;
    clear(WX * 8 - 4, 80, 638, 247);
    theme_rect(WX - 1, 81 - WX, 10, 21, PAPER);
    if (!s->len) {
        ft_text(WX * 8, 82, "An empty slot: Import... a WAV or ZCM,", 0);
        ft_text(WX * 8, 98, "or take the Veranda Kit from a pack.", 0);
        return;
    }
    ft_text(WX * 8, 80, s->name, FT_BOLD);
    p = ms(sb, s->len);
    strcpy(p, " ms  .  12 kHz  .  8 bit");
    ft_text(WX * 8 + ft_width(s->name, FT_BOLD) + 10, 82, sb, FT_SMALL);
    bk_get(pool_bank, ov, (void *)(0xA000 + 256 * cur), 0);
    xs = hx(s->ts);
    xe = hx(s->te);
    theme_rect(WX, (unsigned char)((xs >> 3) - WX), 13, 17, CHROME);
    if ((xe >> 3) + 1 < 80)
        theme_rect((unsigned char)((xe >> 3) + 1), (unsigned char)(79 - (xe >> 3)), 13, 17, CHROME);
    WHorizontalLine(0x88, WX * 8, 635, mid);
    for (x = 0; x < WW * 8 - 4; ++x) {
        c = (unsigned int)((unsigned long)x * 256 / (WW * 8));
        h = (unsigned int)ov[c] * (mid - WY0) / 128;
        if (h)
            WVerticalLine(0xFF, WX * 8 + x, mid - h, mid + h);
    }
    WVerticalLine(0xFF, xs, WY0 - 8, WY1);
    WVerticalLine(0xFF, xe, WY0 - 8, WY1);
    ft_text(xs + 2, WY0 - 10, "S", FT_SMALL | FT_BOLD);
    ft_text(xe > 9 ? xe - 7 : xe, WY0 - 10, "E", FT_SMALL | FT_BOLD);
    WFrameRectangle(0xFF, WX * 8 - 1, WY0 - 1, 636, WY1 + 1);
}

static void panel(void)
{
    struct sslot *s = slots + cur;
    unsigned int w;
    char *p;
    static const char *const keyn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    clear(WX * 8 - 4, 248, 638, 455);
    theme_rect(WX - 1, 81 - WX, 31, 26, PAPER);
    if (!s->len)
        return;
    co_btn(26, 6, 30, "Play", 0);
    strcpy(sb, "Start ");
    p = ms(sb + 6, s->ts);
    strcpy(p, " ms   End ");
    p = ms(p + 10, s->te);
    strcpy(p, " ms");
    ft_text(33 * 8, 249, sb, FT_SMALL);
    ft_text(26 * 8, 274, "Plays as", FT_SMALL);
    co_btn(32, 6, 34, "Hit", s->mode == 0);
    co_btn(38, 6, 34, "Note", s->mode == 1);
    co_btn(44, 6, 34, "Loop", s->mode == 2);
    ft_text(51 * 8, 274, s->mode == 0 ? "Hit: plays whole" : s->mode == 1 ? "Note: pitched, to the note's end" :
            "Loop: round while held", FT_SMALL);
    /* the volume and the root: a knob each (a click above: more, below: less) */
    w = ft_width("Volume", 0);
    ft_text(28 * 8 + 12 - w / 2, 39 * 8 - 16, "Volume", 0);
    PIC(pics_bank, P_KNOB((3 - s->vol) * 16 / 3), 28, 39, 3, 3, PIC_COPY);
    strcpy(sb, s->vol == 0 ? "100%" : s->vol == 1 ? "75%" : s->vol == 2 ? "50%" : "25%");
    ft_text(28 * 8 + 12 - ft_width(sb, FT_SMALL) / 2, 39 * 8 + 24, sb, FT_SMALL);
    w = ft_width("Root", 0);
    ft_text(35 * 8 + 12 - w / 2, 39 * 8 - 16, "Root", 0);
    PIC(pics_bank, P_KNOB((s->root - 24) * 16 / 72), 35, 39, 3, 3, PIC_COPY);
    strcpy(sb, keyn[s->root % 12]);
    ui_num(sb + strlen(sb), s->root / 12 - 1);
    ft_text(35 * 8 + 12 - ft_width(sb, FT_SMALL) / 2, 39 * 8 + 24, sb, FT_SMALL);
    ft_text(26 * 8, 352, "Used by", FT_BOLD);
    {
        unsigned char i, n = 0;
        strcpy(sb, "");
        for (i = 0; i < ndrows; ++i)
            if (drows[i].smp == cur)
                ++n;
        if (n) {
            ui_num(sb, n);
            strcat(sb, n == 1 ? " drum row" : " drum rows");
        }
        for (i = 0; i < NT; ++i)
            if (trk[i].kind == 2 && trk[i].slot == cur) {
                if (sb[0])
                    strcat(sb, ", ");
                strcat(sb, trk[i].name);
            }
        if (!sb[0])
            strcpy(sb, "nothing yet");
        ft_text(26 * 8, 366, sb, FT_SMALL);
    }
    ft_text(26 * 8, 384, "Play it on the keys (Note: pitched from Root)", FT_SMALL);
    theme_rect(KB_X, 53, KB_Y, 4, PAPER);
    PIC(kbd_bank, P_KBD_SMP, KB_X, KB_Y, 53, 4, PIC_COPY);
}

void smp_draw(void)
{
    header();
    left();
    wave();
    panel();
}

/*---------------------------------------------------------------
  the slots' work
 ---------------------------------------------------------------*/
static void edited(void)
{
    slots_apply();
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

/* fname into slot s (named n): 0 done */
static unsigned char import(unsigned char s, const char *n)
{
    struct sslot *k = slots + s;
    if (!pool_alloc()) {
        co_status("No RAM banks free for samples");
        return 1;
    }
    k->len = 0;
    t_slot = s;
    far_bank = imp_bank;
    far_call(imp_file);
    if (imp_err) {
        co_status(imp_err == 1 ? "The file could not be opened" : imp_err == 2 ?
                  "Not a sound Composer reads: try a 16-bit WAV" : "No room: delete a sample");
        return 1;
    }
    k->page = (unsigned char)imp_page;
    k->len = imp_len;
    k->ts = 0;
    k->te = imp_len;
    k->mode = 0;
    k->root = 60;
    k->vol = 0;
    strncpy(k->name, n, 15);
    k->name[15] = 0;
    overview(s);
    LOG("CO SAMPLE IMPORTED");
    return 0;
}

static unsigned char first_empty(void)
{
    unsigned char i;
    for (i = 1; i <= NSLOT; ++i)
        if (!slots[i].len)
            return i;
    return 0;
}

/* slot s emptied, the slots after it in the pool moved down */
static void del(unsigned char s)
{
    struct sslot *k = slots + s;
    unsigned char i, pg = k->page, np = (unsigned char)((k->len + 255) >> 8), m, o;
    unsigned int p, e = pool_end();
    if (!k->len)
        return;
    pcm_stop();
    for (p = pg + np; p < e; ++p)       /* (the pages after it, down; V250: by pages, a full pool's 256 fit) */
        for (o = 0; o < 4; ++o) {
            pool_get(p, o * 64, smp_ob, 64);
            pool_put(p - np, o * 64, smp_ob, 64);
        }
    for (i = 1; i <= NSLOT; ++i)
        if (slots[i].len && slots[i].page > pg)
            slots[i].page -= np;
    k->len = 0;
    for (i = 0; i < ndrows; ++i)
        if (drows[i].smp == s)
            drows[i].smp = 0;
    drows_apply();
    (void)m;
}

static void pack(void)
{
    unsigned char i, s, n = 0;
    far_bank = imp_bank;                /* (V700) the path in main RAM: imp.c's */
    far_call(imp_vkit);
    if (cr_r) {
        co_status("No /VERANDA/SAMPLES/VKIT on the card");
        return;
    }
    for (i = 0; i < 8; ++i) {
        s = first_empty();
        if (!s)
            break;
        strcpy(fname, kits[i]);
        if (!import(s, kitn[i]))
            ++n;
    }
    ChDir((void *)curDirName);
    ui_num(sb, n);
    strcat(sb, " sounds of the Veranda Kit taken");
    co_status(sb);
}

static void play(unsigned char note)
{
    pa_pitch = note;
    pa_slot = cur;
}

void smp_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3, x;
    struct sslot *s = slots + cur;
    unsigned char i, w, n;
    static const unsigned char wn[7] = { 0, 2, 4, 5, 7, 9, 11 };
    hdrag = 0;
    if (cy >= 7 && cy < 9) {
        if (cx >= 37 && cx < 47) {
            dlg_ty = dlg_wav;
            dlg_mode = VRF_OPEN;
            strcpy(gm, "Import a sound (WAV or ZCM)");  /* (V236: main RAM) */
            dlg_title = gm;
            far_bank = dlg_bank;
            far_call(dlg_run);
            dlg_ty = dlg_types;
            if (dlg_r) {
                i = s->len ? first_empty() : cur;
                if (!i)
                    co_status("Every slot is full");
                else if (!import(i, fname)) {
                    cur = i;
                    co_status("Imported");
                }
            }
            edited();
        } else if (cx >= 47 && cx < 57) {
            pack();
            edited();
        } else if (cx >= 57 && cx < 65 && s->len) {
            strcpy(sb, s->name);
            rec_hold();
            if (ui_ask("The sample's name:", sb, 15) && sb[0]) {
                strncpy(s->name, sb, 15);
                s->name[15] = 0;
            }
            edited();
        } else if (cx >= 65 && cx < 73 && s->len) {
            rec_hold();
            if (!ui_confirm("The sample goes, and the rows that use it", "go back to their FM drums."))
                return;
            del(cur);
            edited();
        } else
            return;
        smp_draw();
        return;
    }
    if (cx < 24 && cy >= 10 && cy < 42) {
        i = (unsigned char)(1 + (cy - 10) / 2);
        n = cur;
        cur = i;
        slot_row(n);
        slot_row(i);
        wave();
        panel();
        if (slots[i].len)
            play(slots[i].root);
        return;
    }
    if (cx < 24 && cy >= 45 && cy < 47) {
        pack();
        edited();
        smp_draw();
        return;
    }
    if (!s->len)
        return;
    if (cx >= WX && ev_y >= WY0 - 10 && ev_y <= WY1) {         /* a handle: the nearer one */
        x = ev_x;
        hdrag = (x < hx(s->ts) ? hx(s->ts) - x : x - hx(s->ts)) <= (x < hx(s->te) ? hx(s->te) - x : x - hx(s->te)) ? 1 : 2;
        smp_drag();
        return;
    }
    if (cy >= 30 && cy < 32 && cx >= 26 && cx < 32) {
        play(s->root);
        return;
    }
    if (cy >= 34 && cy < 36 && cx >= 32 && cx < 50) {
        s->mode = (unsigned char)((cx - 32) / 6);
        edited();
        panel();
        slot_row(cur);
        return;
    }
    if (cy >= 37 && cy < 43 && cx >= 27 && cx < 39) {
        i = ev_y < 39 * 8 + 12;
        if (cx < 32)
            s->vol = i ? (s->vol ? s->vol - 1 : 0) : (s->vol < 3 ? s->vol + 1 : 3);
        else
            s->root = i ? (s->root < 96 ? s->root + 1 : 96) : (s->root > 24 ? s->root - 1 : 24);
        edited();
        panel();
        return;
    }
    if (cy >= KB_Y && cy < KB_Y + 4 && cx >= KB_X && cx < KB_X + 53) {
        x = ev_x - KB_X * 8;
        w = (unsigned char)(x / 12);
        n = (unsigned char)(KB_LO + w / 7 * 12 + wn[w % 7]);
        play(n);
    }
}

void smp_drag(void)
{
    struct sslot *s = slots + cur;
    long b;
    if (!hdrag || ev_x < WX * 8)
        return;
    b = (long)(ev_x - WX * 8) * s->len / (WW * 8 - 1);
    if (b > s->len)
        b = s->len;
    if (hdrag == 1 && b + 64 < s->te)
        s->ts = (unsigned int)b;
    else if (hdrag == 2 && b > s->ts + 64)
        s->te = (unsigned int)b;
    else
        return;
    slots_apply();
    dirty = 1;
    wave();
    panel();
}

void smp_release(void) { hdrag = 0; }

void smp_key(void)
{
    if (ev_k == ' ' || ev_k == CR)
        play(slots[cur].root);
}

/* (file.c, a song read: the overviews made again) */
void smp_overviews(void)
{
    unsigned char i;
    for (i = 1; i <= NSLOT; ++i)
        if (slots[i].len)
            overview(i);
}

#ifdef CO_TEST
void t_import(void) { cur = t_a; import(t_a, fname); slots_apply(); }
void t_pack(void) { pack(); slots_apply(); }
void t_smp_sel(void) { cur = t_a; slots[cur].ts = t_w; }
#endif

#ifdef CO_TEST
void t_smp_del(void) { del(t_a); }
#endif

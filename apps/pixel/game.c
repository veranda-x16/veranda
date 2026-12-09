/* Pixel Editor (DECISIONS V820-V825): Try it, overlay 9.

   The tile map on VERA's layer 0 as a real tile layer (the tile set, the
   map and the palette in VRAM) and the sprite as a real VERA sprite (4),
   moved by the arrow keys or joystick 1 (the X16 ROM's joystick_get: 0 the
   keyboard's, 1 the first SNES pad), playing its "walk" animation while
   it moves and "idle" while it stands (else all frames, and the first),
   flipped across when it goes left; the attributes' solid cells (1) stop
   its hitbox, a ladder (2) lets it climb, hurt (3) puts it back where it
   started, water (4) slows its fall. G: gravity on or off (a platform
   game: Up, Z or X jumps); Esc: back to the editor as it was.

   One of the two is the document open, from memory; the other the last
   of its kind saved or opened (its name kept in sbank), from its files.
   VRAM: the canvas's picture room ($02800-$153FF, drawn again after):
   the tiles at $02800, the map after them (512-byte steps), the sprite's
   frames after the map (as many as fit). Kept and put back: palette
   entries 0-255, layer 0's registers, DC_VIDEO, sprite 4's attributes,
   blankDelay; the pointer off meanwhile.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <vrchoose.h>
#include <string.h>
#include "pixel.h"
#include "ui.h"
#pragma rodata-name ("OVL9RO")

#define VCTRL   (*(volatile unsigned char *)0x9F25)
#define VAL     (*(volatile unsigned char *)0x9F20)
#define VAM     (*(volatile unsigned char *)0x9F21)
#define VAH     (*(volatile unsigned char *)0x9F22)
#define VD      (*(volatile unsigned char *)0x9F23)
#define DCVIDEO (*(volatile unsigned char *)0x9F29)
#define L0REGS  ((volatile unsigned char *)0x9F2D)
#define VBASE   0x02800UL
#define VEND    0x15400UL
#define SPR     4
#define SATTR   (0x1FC00UL + SPR * 8)
#define PALV    0x1FA00UL

void show_all(void);
void __fastcall__ pack_row(const unsigned char *src, unsigned char *out);

#pragma bss-name (push, "OVL9BSS")
static unsigned char savpal[512], savl0[7], savspr[8], savvid;
static unsigned int savblank;
static unsigned char tw, th, tb, tn, sw, sh, sb, sr, sn, twl, thl;
static unsigned long tbase, mbase, sbase, tbytes, sbytes;
static int px, py, ax, ay, camx, camy, mapw, maph;
static int vy, acc;
static unsigned char hx0, hy0, hw, hh, grav, face, held[4];
static unsigned char awalk, aidle, aon, af, adir2, acnt;
#pragma bss-name (pop)

static void __fastcall__ vaddr(unsigned long a)
{
    VCTRL = 0;
    VAL = a;
    VAM = a >> 8;
    VAH = ((a >> 16) & 1) | 0x10;
}

/* the ROM's routines (KERNAL bank 0 is mapped) */
static unsigned char kv, kx, ky;
static void getin(void)
{
    __asm__("jsr $FFE4");
    __asm__("sta %v", kv);
}
static void __fastcall__ joyget(unsigned char n)
{
    kv = n;
    __asm__("lda %v", kv);
    __asm__("jsr $FF56");
    __asm__("sta %v", kv);
    __asm__("stx %v", kx);
    __asm__("sty %v", ky);
}
static unsigned char jiffy(void)
{
    __asm__("jsr $FFDE");
    __asm__("sta %v", kv);
    return kv;
}

static unsigned char __fastcall__ lg(unsigned char v)
{
    return v == 8 ? 0 : v == 16 ? 1 : v == 32 ? 2 : 3;
}

/*---------------------------------------------------------------
  the data into VRAM
 ---------------------------------------------------------------*/
/* frames 0..n-1 of the document open, packed (pack_row: fw, bpp) */
static void __fastcall__ frames_out(unsigned long at, unsigned char n)
{
    unsigned char k, y, i, b = fw * bpp / 8;
    vaddr(at);
    for (k = 0; k < n; ++k)
        for (y = 0; y < fh; ++y) {
            fr_get(k, y * fw, ptmp, fw);
            pack_row(ptmp, mbuf);
            for (i = 0; i < b; ++i)
                VD = mbuf[i];
        }
}

static unsigned char __fastcall__ load(unsigned long at, unsigned long max, unsigned int unit, unsigned int skip)
{
    gvaddr = at;
    gvmax = max;
    gvunit = unit;
    gvskip = skip;
    return ovc(ov11, f_vload);
}

static void __fastcall__ companion(const char *ext)
{
    char *d = strrchr(namebuf, '.');
    if (d)
        strcpy(d, ext);
}

/* the other one's name (sbank) to namebuf, asked for when none: 1 if there */
static unsigned char other(void)
{
    unsigned int at = mode == M_TILE ? 0xA040 : 0xA000;
    unsigned char h;
    BankCopy((void *)at, namebuf, 64, sbank, 0);
    if (namebuf[0] && (h = vr_fopen(namebuf, 'r')) != 0) {     /* (opened: FindFile missed plain files) */
        FClose(h);
        return 1;
    }
    strcpy(line, mode == M_TILE ? "Sprites:SPR" : "Tiles:TIL");   /* (main RAM: the box reads them) */
    strcpy(line + 16, mode == M_TILE ? "The sprite to try with" : "The tiles to try with");
    ftypes = line;
    namebuf[0] = 0;
    if (!file_dlg(VRF_OPEN, line + 16))
        return 0;
    BankCopy(namebuf, (void *)at, 64, 0, sbank);
    return 1;
}

static unsigned char setup(void)
{
    unsigned long a;
    unsigned char y, i;
    unsigned int n;
    if (mode == M_TILE) {
        tw = fw; th = fh; tb = bpp; tn = nfr;
        sw = sp_w; sh = sp_h; sb = sp_b; sr = 0;
        if (ovc(ov11, f2_fmt)) {
            sw = xw; sh = xh; sb = xb; sr = xr;
        }
        if (sb < 4)
            sb = 4;
    } else {
        sw = fw; sh = fh; sb = bpp; sr = prow;
        tw = ti_w; th = ti_h; tb = ti_b;
        if (ovc(ov11, f2_fmt)) {
            tw = xw; th = xh; tb = xb;
        }
        ovc(ov11, f2_openmap);          /* (the map and attributes into their banks) */
    }
    twl = 3 + (tw == 16);
    thl = 3 + (th == 16);
    tbytes = (unsigned long)tw * th * tb / 8;
    sbytes = (unsigned long)sw * sh * sb / 8;
    mapw = MW << twl;
    maph = MH << thl;
    tbase = VBASE;
    /* the tiles: the open set's, or the .til's (tn from its size) */
    if (mode == M_TILE) {
        frames_out(tbase, tn);
        a = tbytes * tn;
    } else {
        companion(".til");
        if (load(tbase, VEND - VBASE, tbytes, 0))
            return 0;
        a = fsz32;
        tn = a / tbytes;
    }
    mbase = (tbase + a + 511) & ~511UL;
    if (mbase + 2UL * MW * MH > VEND) {
        omsg("The map and its tiles are too big for", "Try it's 75 KB of video memory.");
        return 0;
    }
    vaddr(mbase);
    for (y = 0; ; ++y) {
        mxfer(0, y, 0, pix, MW * 2, 0);
        for (n = 0; n < MW * 2; ++n)
            VD = pix[n];
        if (y == (unsigned char)(MH - 1))
            break;
    }
    sbase = (mbase + 2UL * MW * MH + 31) & ~31UL;
    /* the sprite's frames */
    if (mode == M_SPRITE) {
        sn = (VEND - sbase) / sbytes < nfr ? (VEND - sbase) / sbytes : nfr;
        frames_out(sbase, sn);
    } else {
        BankCopy((void *)0xA040, namebuf, 64, sbank, 0);
        load(sbase, VEND - sbase, sbytes, 0);
        sn = fsz32 / sbytes;
        nanim = 0;
        ovc(ov11, f2_openani);
    }
    if (!sn) {
        omsg("The sprite has no frames", "that fit in video memory.");
        return 0;
    }
    /* the palette: the tiles' 256, a 4 bpp sprite's row from its own */
    if (mode == M_TILE) {
        vaddr(PALV);
        for (n = 0; n < 256; ++n) {
            VD = pal[n];
            VD = pal[n] >> 8;
        }
        if (sb == 4) {
            BankCopy((void *)0xA040, namebuf, 64, sbank, 0);
            companion(".pal");
            load(PALV + sr * 32, 32, 512, sr * 32);
        }
    } else {
        BankCopy((void *)0xA000, namebuf, 64, sbank, 0);
        companion(".pal");
        load(PALV, 512, 512, 0);
        if (sb == 4) {
            vaddr(PALV + sr * 32);
            for (n = sr * 16; n < sr * 16 + 16; ++n) {
                VD = pal[n];
                VD = pal[n] >> 8;
            }
        }
    }
    /* the animations: walk and idle by their names */
    awalk = aidle = 0xFF;
    for (i = 0; i < nanim; ++i) {
        if (!strcmp(anims[i].name, "walk") || !strcmp(anims[i].name, "Walk") || !strcmp(anims[i].name, "WALK"))
            awalk = i;
        if (!strcmp(anims[i].name, "idle") || !strcmp(anims[i].name, "Idle") || !strcmp(anims[i].name, "IDLE"))
            aidle = i;
    }
    hx0 = hbw ? hbx : 0;
    hy0 = hbw ? hby : 0;
    hw = hbw ? hbw : sw;
    hh = hbw ? hbh : sh;
    return 1;
}

/*---------------------------------------------------------------
  the game
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ att_at(int x, int y)
{
    if (x < 0 || y < 0 || x >= mapw || y >= maph)
        return 1;
    mxfer(1, (unsigned int)y >> thl, (unsigned int)x >> twl, mbuf + 95, 1, 0);
    return mbuf[95];
}

static unsigned char __fastcall__ hits(int x, int y)
{
    int l = x + hx0, t = y + hy0, r = l + hw - 1, b = t + hh - 1, i, j;
    for (j = t; ; j += th) {
        if (j > b)
            j = b;
        for (i = l; ; i += tw) {
            if (i > r)
                i = r;
            if (att_at(i, j) == 1)
                return 1;
            if (i == r)
                break;
        }
        if (j == b)
            break;
    }
    return 0;
}

/* the attribute under the hitbox's middle */
static unsigned char centre(void)
{
    return att_at(px + hx0 + hw / 2, py + hy0 + hh / 2);
}

static void __fastcall__ step(signed char dx, signed char dy)
{
    if (dx && !hits(px + dx, py))
        px += dx;
    if (dy && !hits(px, py + dy))
        py += dy;
}

/* the animation's frame: an (walk or idle), its timing */
static unsigned char frame(unsigned char moving)
{
    unsigned char an = moving ? awalk : aidle, first, last, fps, how;
    if (an != aon) {
        aon = an;
        acnt = adir2 = 0;
        af = 0xFF;
    }
    if (an == 0xFF) {
        first = 0;
        last = moving ? sn - 1 : 0;
        fps = 8;
        how = 0;
    } else {
        first = anims[an].first;
        last = anims[an].last;
        fps = anims[an].fps;
        how = anims[an].how;
    }
    if (last >= sn)
        last = sn - 1;
    if (first > last)
        first = last;
    if (af == 0xFF || af < first || af > last)
        af = first;
    acnt += fps;
    if (acnt >= 60) {
        acnt -= 60;
        if (how == 1) {
            if (adir2) {
                if (af > first) --af; else adir2 = 0;
            } else if (af < last) ++af;
            else { adir2 = 1; if (af > first) --af; }
        } else if (af < last)
            ++af;
        else if (how == 0)
            af = first;
    }
    return af;
}

/* (V831) the frame's picture: sprite 4's attributes and layer 0's scroll,
   worked out after the frame's work (show) and written together right
   after the next vertical blank's interrupt (flush), so that no part of
   the screen is drawn with the old scroll and another with the new */
#pragma bss-name (push, "OVL9BSS")
static unsigned char nx[12], nready;
static unsigned int nlate, nflush;
#pragma bss-name (pop)

static void show(unsigned char f)
{
    unsigned long a = sbase + f * sbytes;
    int x = px - camx, y = py - camy;
    nx[0] = a >> 5;
    nx[1] = ((a >> 13) & 15) | (sb == 8 ? 0x80 : 0);
    nx[2] = x;
    nx[3] = (x >> 8) & 3;
    nx[4] = y;
    nx[5] = (y >> 8) & 3;
    nx[6] = 0x0C | face;                /* in front of the layers; flipped across */
    nx[7] = lg(sh) << 6 | lg(sw) << 4 | (sb == 4 ? sr : 0);
    nx[8] = camx;
    nx[9] = camx >> 8;
    nx[10] = camy;
    nx[11] = camy >> 8;
    nready = 1;
}

/* the line VERA draws now (0-524; VGA: 480-524 the blank) */
static unsigned int scanline(void)
{
    return (*(volatile unsigned char *)0x9F26 & 0x40) << 2 | *(volatile unsigned char *)0x9F28;
}

/* called right after the jiffy (the VSYNC interrupt): all twelve bytes */
static void flush(void)
{
    unsigned int l;
    unsigned char i;
    if (!nready)
        return;
    VCTRL = 0;
    VAL = (unsigned char)SATTR;
    VAM = (unsigned char)(SATTR >> 8);
    VAH = 0x11;
    for (i = 0; i < 8; ++i)
        VD = nx[i];
    L0REGS[3] = nx[8];
    L0REGS[4] = nx[9];
    L0REGS[5] = nx[10];
    L0REGS[6] = nx[11];
    nready = 0;
    /* (the gate: written in VGA's blank, lines 480-524, every time) */
    l = scanline();
    ++nflush;
    if ((DCVIDEO & 3) == 1 && l < 480)
        ++nlate;
}

static void camera(void)
{
    camx = px + sw / 2 - 160;
    camy = py + sh / 2 - 120;
    if (camx > mapw - 320) camx = mapw - 320;
    if (camy > maph - 240) camy = maph - 240;
    if (camx < 0) camx = 0;
    if (camy < 0) camy = 0;
}

static void play(void)
{
    unsigned char t = jiffy(), k, j, moving, a, on, i;
    signed char dx, dy;
    /* the start: the middle of the map view, up until free */
    ax = ((mox + 12 * 8 / (tw * mz)) << twl) - sw / 2;
    ay = ((moy + 12 * 8 / (th * mz)) << thl) - sh / 2;
    if (ax < 0) ax = 0;
    if (ay < 0) ay = 0;
    while (ay > 0 && hits(ax, ay))
        ay -= th;
    px = ax;
    py = ay;
    vy = acc = 0;
    face = 0;
    aon = 0xFE;
    memset(held, 0, sizeof held);
    nready = 0;
    nlate = nflush = 0;
    for (;;) {
        while (jiffy() == t)
            ;
        flush();                        /* (V831) the last frame's picture, in the blank */
        t = jiffy();
        /* the keys typed (the ROM's buffer: the editor gets none of them) */
        for (;;) {
            getin();
            k = kv;
            if (!k)
                break;
            if (k == 27)
                return;
            if (k == 'g' || k == 'G') {
                grav = !grav;
                vy = acc = 0;
                olog(grav ? "PIXEL TRY GRAVITY ON" : "PIXEL TRY GRAVITY OFF");
            }
            i = k == 0x9D ? 0 : k == 0x1D ? 1 : k == 0x91 ? 2 : k == 0x11 ? 3 : k == ' ' ? 2 : 0xFF;
            if (i != 0xFF)
                held[i] = 12;           /* (a typed arrow: held 12 frames, as the keys repeat) */
        }
        joyget(0);
        j = kv;
        on = ky == 0;
        joyget(1);
        if (ky == 0)
            j &= kv;
        else if (!on)
            j = 0xFF;
        dx = dy = 0;
        if (!(j & 2) || held[0]) dx = -1;
        if (!(j & 1) || held[1]) dx = 1;
        if (!(j & 8) || held[2]) dy = -1;
        if (!(j & 4) || held[3]) dy = 1;
        for (i = 0; i < 4; ++i)
            if (held[i])
                --held[i];
        if (dx)
            face = dx < 0;
        moving = dx != 0;
        a = centre();
        if (!grav || a == 2) {          /* top-down, or on a ladder */
            step(dx, 0);
            step(dx, 0);
            step(0, dy);
            step(0, dy);
            moving |= dy != 0;
            vy = acc = 0;
        } else {
            step(dx, 0);
            step(dx, 0);
            if ((dy < 0 || !(j & 0x80)) && hits(px, py + 1))
                vy = -72;               /* a jump: from the ground */
            vy += 5;
            if (vy > (a == 4 ? 16 : 64))
                vy = a == 4 ? 16 : 64;
            acc += vy;
            while (acc >= 16) {
                acc -= 16;
                if (hits(px, py + 1)) {
                    vy = acc = 0;
                    break;
                }
                ++py;
            }
            while (acc <= -16) {
                acc += 16;
                if (hits(px, py - 1)) {
                    vy = acc = 0;
                    break;
                }
                --py;
            }
        }
        if (centre() == 3) {            /* hurt: back to the start */
            px = ax;
            py = ay;
            vy = acc = 0;
            olog("PIXEL TRY HURT");
        }
        camera();
        show(frame(moving));
    }
}

static char at[] = "PIXEL TRY AT 00000 00000";
static char bl[] = "PIXEL TRY FRAMES 00000 LATE 00000";

static void __fastcall__ put5(char *s, unsigned int v)
{
    unsigned char i;
    for (i = 5; i--; v /= 10)
        s[i] = '0' + v % 10;
}

unsigned char g_try(void)
{
    unsigned int n;
    unsigned char sv, sl[7], i;
    if (mode == M_ICON) {
        omsg("Try it runs a sprite over a tile map:", "open tiles or a sprite first.");
        return 0;
    }
    fr_store(cur);
    if (!other()) {
        fr_load(cur);
        return 0;
    }
    if (playing)
        BlockProcess(0);
    olog("PIXEL TRY START");
    MouseOff();
    savblank = blankDelay;
    blankDelay = 0;
    VCTRL = 0;
    savvid = DCVIDEO;
    for (i = 0; i < 7; ++i)
        savl0[i] = L0REGS[i];
    vaddr(PALV);
    for (n = 0; n < 512; ++n)
        savpal[n] = VD;
    vaddr(SATTR);
    for (i = 0; i < 8; ++i)
        savspr[i] = VD;
    DCVIDEO = savvid & ~0x10;           /* the picture's layer off while its room fills */
    sv = nanim;
    memcpy(sl, savl0, 7);
    if (setup()) {
        L0REGS[0] = (mhl - 5) << 6 | (mwl - 5) << 4 | (tb == 1 ? 0 : tb == 2 ? 1 : tb == 4 ? 2 : 3);
        L0REGS[1] = mbase >> 9;
        L0REGS[2] = (tbase >> 11) << 2 | (th == 16) << 1 | (tw == 16);
        VCTRL = 0;
        DCVIDEO = (savvid & 0x0F) | 0x50;     /* layer 0 and sprites; layer 1 (the screen) off */
        olog("PIXEL TRY RUNNING");
        play();
        put5(at + 13, px);
        put5(at + 19, py);
        LogText(at);
        put5(bl + 17, nflush);
        put5(bl + 28, nlate);
        LogText(bl);
    }
    /* everything back */
    VCTRL = 0;
    DCVIDEO = savvid & ~0x10;
    vaddr(SATTR);
    for (i = 0; i < 8; ++i)
        VD = savspr[i];
    vaddr(PALV);
    for (n = 0; n < 512; ++n)
        VD = savpal[n];
    for (i = 0; i < 7; ++i)
        L0REGS[i] = sl[i];
    vaddr(VBASE);                       /* the canvas's rows under the bar (show_all draws the rest) */
    for (n = 0; n < 320 * 14; ++n)
        VD = 0;
    if (mode == M_TILE) {
        nanim = 0;
        hbw = 0;
    } else
        nanim = sv;
    fr_load(cur);
    show_all();
    VCTRL = 0;
    DCVIDEO = savvid;
    blankDelay = savblank;
    MouseUp();
    if (playing) {
        InitProcesses(procs, 1);
        RestartProcess(0);
    }
    olog("PIXEL TRY END");
    return 0;
}

/* Veranda Pictures (DECISIONS V310, V450): the bars, the folder, the keys
   and the pointer, in overlay 10 (main.c maps it round the kernel's
   vectors; what it calls in main RAM puts it back).

   The bars (the approved design): the top one the name, "3 of 12" and
   the size shown; the bottom one the buttons (previous, play, next, zoom,
   info, wallpaper, folder) and a line of text; drawn into the canvas in
   the theme's entries 0-2, with the 1 bpp screen's ink; they hide after
   3 s without input and Tab shows or hides them. The theatre is entry
   16, $223 in both themes.

   Keys: Space or Right the next picture of the folder (its picture files
   in name order, case ignored; PgDn too), Backspace or Left the one
   before (PgUp), Tab the bars, D the dithering, P the slideshow (5 s), O
   another picture (the Open dialog), Esc quits; Esc while a picture opens
   stops it. (V451-V458) Z the zoom (the arrows then move the window), I
   the info, F the filmstrip, Return and . an animated GIF played or a
   frame at a time, S Save as a Veranda picture, W Use as wallpaper.

   The kernel reads strings below $A000 only: this overlay's go through
   main.c's kput, klog, kmsg.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#include "pictures.h"
#include <vrcanvas.h>
#include <theme.h>
#pragma code-name ("OVERLAY10")
#pragma rodata-name ("OVL10RO")
#pragma data-name ("OVL10DATA")
#pragma bss-name ("OVL10BSS")

#ifdef PICS_TEST
unsigned char __fastcall__ pt_start(unsigned char opts);
void pt_poll(void);
void pt_step(void);
void __fastcall__ pt_readspeed(const char *name);
#endif

/*---------------------------------------------------------------- the size shown, the zoom */
/* (V451) zoom: 0 the picture fitted (fw x fh), 1 at 100 %, 2 at 200 %;
   the zoomed picture vw x vh (the picture turned: pwt x pht times zoom),
   the window of it shown (zx, zy, dw x dh: at most 320 x 240) */
static unsigned char zoom;
static unsigned int zx, zy, vw, vh, pwt, pht, fw, fh;

/* (main.c's fit, after a decoder's header) the size shown dw x dh: the
   largest that fits 320 x 240, a small picture at its size or twice it
   when that fits, (V324) turned a quarter (EXIF's 5-8) the other way
   round; the decoders' pow_ x poh; (V451) zoomed: the window, and the
   decoders' window of their own frame (pc_*: picvars.c) */
void ui_fit(void)
{
    unsigned char t = porient >= 5;
    unsigned int w = t ? ph : pw, h = t ? pw : ph, fw_, fh_;
    pwt = w;
    pht = h;
    if (thumbing) {                     /* (V458) a thumbnail: the largest that fits 40 x 30 */
        if (w <= 20 && h <= 15) {
            dw = w * 2;
            dh = h * 2;
        } else if ((unsigned long)w * 30 >= (unsigned long)h * 40) {
            dw = w < 40 ? w : 40;
            dh = (unsigned int)((unsigned long)h * dw / w);
        } else {
            dh = h < 30 ? h : 30;
            dw = (unsigned int)((unsigned long)w * dh / h);
        }
        if (!dw)
            dw = 1;
        if (!dh)
            dh = 1;
        pow_ = t ? dh : dw;
        poh = t ? dw : dh;
        pc_on = 0;
        pc_x = pc_y = 0;
        pc_w = pow_;
        pc_h = poh;
        pc_y1 = poh;
        return;
    }
    if (w <= 160 && h <= 120) {
        fw = w * 2;
        fh = h * 2;
    } else if (w <= 320 && h <= 240) {
        fw = w;
        fh = h;
    } else if ((unsigned long)w * 240 >= (unsigned long)h * 320) {
        fw = 320;
        fh = (unsigned int)((unsigned long)h * 320 / w);
    } else {
        fh = 240;
        fw = (unsigned int)((unsigned long)w * 240 / h);
    }
    if (!fw)
        fw = 1;
    if (!fh)
        fh = 1;
    pc_on = 0;
    pc_x = pc_y = 0;
    if (!zoom) {
        dw = fw;
        dh = fh;
        pow_ = t ? dh : dw;
        poh = t ? dw : dh;
        pc_w = pow_;
        pc_h = poh;
    } else {
        vw = w * zoom;
        vh = h * zoom;
        dw = vw < 320 ? vw : 320;
        dh = vh < 240 ? vh : 240;
        if (zx > vw - dw)
            zx = vw - dw;
        if (zy > vh - dh)
            zy = vh - dh;
        fw_ = t ? vh : vw;              /* (the decoded frame) */
        fh_ = t ? vw : vh;
        pow_ = fw_;
        poh = fh_;
        pc_w = t ? dh : dw;
        pc_h = t ? dw : dh;
        switch (porient) {              /* (the window in the decoded frame: sinks.s turns it) */
        default: pc_x = zx; pc_y = zy; break;
        case 2: pc_x = fw_ - zx - dw; pc_y = zy; break;
        case 3: pc_x = fw_ - zx - dw; pc_y = fh_ - zy - dh; break;
        case 4: pc_x = zx; pc_y = fh_ - zy - dh; break;
        case 5: pc_x = zy; pc_y = zx; break;
        case 6: pc_x = zy; pc_y = fh_ - zx - dw; break;
        case 7: pc_x = fw_ - zy - dh; pc_y = fh_ - zx - dw; break;
        case 8: pc_x = fw_ - zy - dh; pc_y = zx; break;
        }
        pc_on = 1;
    }
    pc_y1 = pc_y + pc_h;
}

/*---------------------------------------------------------------- text */
static unsigned int width(const char *s)
{
    unsigned int w = 0;
    for (; *s; ++s)
        w += GetCharWidth(*s);
    return w;
}

/*---------------------------------------------------------------- the bars */
static void bar_top(void)
{
    unsigned int w, room;
    unsigned char n;
    if (!barson)
        return;
    crect(0, 0, 320, 15, C_CHROME);
    crect(0, 15, 320, 1, C_INK);
    ink_clear(0, 15);
    inkpart = 0;                        /* (V455: the bars' ink from overlay 11 through orow) */
    call2(ink11);
    WBitmapUp(orow, 0, 3, 0, 16 | 0x8000);
    UseFont(FONT_UI);
    currentMode = SET_PLAINTEXT;
    w = width(right);
    PutString(right, 316 - w, 2 + ubase);
    room = 316 - w - 12 - 22;
    currentMode = SET_BOLD;
    strcpy(tmp, cur);
    n = strlen(tmp);
    if (width(tmp) > room) {            /* (a long name cut, "...") */
        room -= width("...");
        while (n && width(tmp) > room)
            tmp[--n] = 0;
        strcpy(tmp + n, "...");
    }
    PutString(tmp, 22, 2 + ubase);
    currentMode = SET_PLAINTEXT;
}

static const unsigned char bx_x[7] = { 4, 28, 52, 92, 116, 140, 164 };

/* (V451) zoomed: the small map at the bottom bar's right (x 288-317, y
   219-237, on the paper): the picture in the chrome, the window in the ink */
static void minimap(void)
{
    unsigned int mw = 28, mh, x0, y0, rw, rh;
    mh = (unsigned int)((unsigned long)vh * 28 / vw);
    if (mh > 17) {
        mh = 17;
        mw = (unsigned int)((unsigned long)vw * 17 / vh);
    }
    if (!mw)
        mw = 1;
    if (!mh)
        mh = 1;
    x0 = 289 + (28 - mw) / 2;
    y0 = 220 + (17 - mh) / 2;
    crect(288, 219, 30, 19, C_PAPER);
    crect(x0, (unsigned char)y0, mw, (unsigned char)mh, C_CHROME);
    rw = (unsigned int)((unsigned long)dw * mw / vw);
    rh = (unsigned int)((unsigned long)dh * mh / vh);
    crect(x0 + (unsigned int)((unsigned long)zx * mw / vw), (unsigned char)(y0 + (unsigned int)((unsigned long)zy * mh / vh)),
          rw ? rw : 1, (unsigned char)(rh ? rh : 1), C_INK);
}

static void bar_bottom(void)
{
    unsigned char i;
    if (!barson)
        return;
    crect(0, 216, 320, 1, C_INK);
    crect(0, 217, 320, 23, C_CHROME);
    for (i = 0; i < 7; ++i)
        crect(bx_x[i], 219, 21, 19, C_PAPER);
    if (zoom && have)
        minimap();
    ink_clear(216, 239);
    inkpart = 1;
    call2(ink11);
    WBitmapUp(orow, 0, 40, 216, 12 | 0x8000);
    inkpart = 2;
    call2(ink11);
    WBitmapUp(orow, 0, 40, 228, 12 | 0x8000);
    bar_status();
}

static void bars_show(void)
{
    barson = 1;
    bar_top();
    bar_bottom();
    mark = frames;
}

static unsigned char animated;

static void bars_hide(void)
{
    if (!barson)
        return;
    barson = 0;
    ink_clear(0, 15);
    ink_clear(216, 239);
    if (animated) {                     /* (V454: lbank was the LZW's: the frame again) */
        fb_clip = 0;
        fb_blit();
    } else
        bars_put(1);
}

static void say(const char *s)
{
    strcpy(status, s);
    bar_status();
}

/* the top bar's right: "3 of 12  31%" */
static void set_right(unsigned char pct)
{
    char *p = dec(right, idx + 1);
    strcpy(p, " of ");
    p = dec(p + 4, nnames);
    if (pct) {
        strcpy(p, "  ");
        p = dec(p + 2, (unsigned int)((unsigned long)pow_ * 100 / pw));
        strcpy(p, "%");
    }
}

/*---------------------------------------------------------------- the folder */
/* (V455: files.c, overlay 11) the folder's picture files, in name order,
   with their quick copies' keys; idx the one named cur */
unsigned char scan11(void);
unsigned char kind11(void);
unsigned char qc_load(void);
unsigned char qc_save(void);
unsigned char save_as(void);
unsigned char save_doc(void);
#define QMIN 180                        /* (frames) a picture that took longer gets a quick copy */
static unsigned char noqc;              /* (the next opening decodes: D on a quick copy) */

static void scan(void)
{
    call11(scan11);
}

void __fastcall__ name_at(unsigned char i);

/*---------------------------------------------------------------- the screen */
/* a panel on the theatre: two lines */
static void panel(const char *a, const char *b)
{
    static const unsigned int theatre = 0x223;
    have = 0;
    vr_canvas_palette(&theatre, THEATRE, 1);
    canvas_fill(THEATRE);
    crect(40, 92, 240, 56, C_CHROME);
    crect(40, 92, 240, 1, C_INK);       /* (its frame) */
    crect(40, 147, 240, 1, C_INK);
    crect(40, 92, 1, 56, C_INK);
    crect(279, 92, 1, 56, C_INK);
    ink_clear(16, 215);
    UseFont(FONT_UI);
    currentMode = SET_PLAINTEXT;
    kput(a, 160 - width(a) / 2, 106 + ubase);
    kput(b, 160 - width(b) / 2, 122 + ubase);
    bars_put(0);
    set_right(0);
    strcpy(status, "Space: next");
    bars_show();
}

/* the store's picture: its palette, then onto the canvas */
extern unsigned char jprog;              /* (jpghdr.c, main RAM: V453) */

/*---------------------------------------------------------------- an animation */
/* (V454: anim.c, overlay 4) a GIF of more than one frame: played (Enter
   plays or stops it; . a frame at a time), its frames composed in the
   store (have 2 then: the canvas is the picture, the store is not) */
unsigned char anim_scan(void);
unsigned char anim_start(void);
unsigned char anim_next(void);
unsigned char anim_stop(void);
unsigned char wall_make(void);          /* (V457: wall.c, overlay 12) */
unsigned char strip_draw(void);         /* (V458: strip.c, overlay 4) */
unsigned char strip_next(void);
unsigned char strip_move(void);
static unsigned char strip_on;
static void redraw(void);

/* (V458) the strip: its next thumbnail (a PNG's: the picture above it
   again, and the top bar); all of them in the test build */
static void strip_more(void)
{
    do {
        if (call4(strip_next)) {
            dither_top(176);
            bar_top();
        }
#ifdef PICS_TEST
    } while (st_todo && !pend);
#else
    } while (0);
#endif
}

static void strip_open(void)
{
    bars_show();
    strip_on = 1;
    st_sel = idx;
    st_first = idx > 3 ? idx - 3 : 0;
    call4(strip_draw);
    strip_more();
}

/* the strip closed: the picture again */
static void strip_off(void)
{
    if (!strip_on)
        return;
    strip_on = 0;
    redraw();
}
static unsigned char playing;

static void anim_off(void)
{
    if (!animated)
        return;
    call4(anim_stop);
    animated = playing = 0;
    fb_clip = 0;                        /* (the whole frame again, then kept under the bars) */
    fb_blit();
    bars_put(0);
    if (barson)
        bars_show();
}

static void anim_frame(void)
{
    if (!animated) {
        if (call4(anim_start)) {
            playing = 0;
            say("Too large to play");
            return;
        }
        animated = 1;
        have = 2;
    }
    fb_clip = barson;
    if (call4(anim_next)) {
        anim_off();
        return;
    }
    shown_at = frames;
#ifdef PICS_TEST
    klog("PICS FRAME");
#endif
}

/* (V697) the quick copy waits until the picture has been looked at: written
   when the bars hide (3 s with no key or move), not before the picture can
   be left (2.4 s on an SD card, 1.3 s on the emulator's host folder, of
   15-19 s); a picture left sooner keeps none (the test build: at once) */
static unsigned char qc_due;

static void show(void)
{
    quant();
    draw();
    set_right(1);
    strcpy(status, kind == K_JPG && jprog ? "Its first scan (1/8)" : zoom ? "Arrows: move" : "Space: next");
    nframes = 1;
    if (kind == K_GIF) {                /* (V454) its frames */
        call4(anim_scan);
        if (nframes > 1) {
            strcpy(status, "Enter: play, stop");
#ifndef PICS_TEST
            playing = !zoom;            /* (the test's session steps them: .) */
#endif
        }
    }
    bars_show();
    qc_due = !zoom && dtime >= QMIN && nframes == 1;     /* (V455) its quick copy: ui_poll's (V697) */
    mark = frames;                      /* (the bars' 3 s from now) */
    shown_at = frames;
}

static unsigned char zooming;           /* (V451) a zoom's or pan's decode: PE_BIG keeps the view */

static void open_cur(void)
{
    unsigned char r;
    qc_due = 0;
    anim_off();
    have = 0;
    call11(kind11);
    set_right(0);
    strcpy(status, "Opening...");
    bars_show();
    if (kind == K_NONE) {
        panel("Veranda Pictures does not", "read this kind of file.");
        return;
    }
    r = noqc;
    noqc = 0;
    if (!zoom && !r && call11(qc_load)) {   /* (V455) its quick copy: no decode */
        ui_fit();                       /* (its fit, for the zoom: the key's sizes) */
        have = 2;
        bars_put(0);
        set_right(1);
        strcpy(status, "Space: next");
        bars_show();
        shown_at = frames;
        return;
    }
    r = decode();
    if (r == 0xFF) {
        panel("The picture could not be", "opened.");
        return;
    }
    if (r == PE_STOP) {
        panel("Stopped.", "Space: the next picture");
        return;
    }
    if (r == PE_BIG) {
        if (zooming) {
            zooming = PE_BIG;
            return;
        }
        panel("This picture is too large", "for Veranda Pictures.");
        return;
    }
    if (r == PE_PROG) {
        panel("Progressive JPEG pictures open", "in a later version.");
        return;
    }
    if (r) {
        panel("This picture is damaged", "or not of its kind.");
        return;
    }
    have = 1;
    show();
}

static void go(signed char d)
{
    if (!nnames)
        return;
    zoom = 0;
    zx = zy = 0;
    idx = (unsigned char)((idx + nnames + d) % nnames);
    name_at(idx);
    open_cur();
}

/* the canvas again (after a dialog box, the switcher) */
static void redraw(void)
{
    theme_palette();
    if (have == 1) {
        draw();
        bars_show();
    } else
        open_cur();
}

static void folder(void)
{
    if (choose()) {
        scan();
        open_cur();
    } else if (dirty)
        redraw();
}

/*---------------------------------------------------------------- the info */
unsigned char info11(void);             /* (V452: files.c, overlay 11) */
unsigned char info_close11(void);

/*---------------------------------------------------------------- zoom and pan */
/* (V451) the picture decoded again at zoom z, its window from (x, y)
   (ui_fit keeps it in the picture); a picture too large to decode at
   that size (JPEG's planes: PE_BIG before its first row) keeps the view
   it had: the store is as it was */
static void view(unsigned char z, unsigned int x, unsigned int y)
{
    unsigned int s[12];
    unsigned char sz = zoom, so = porient, son = pc_on, sh = have;
    s[0] = pw; s[1] = ph; s[2] = pow_; s[3] = poh; s[4] = dw; s[5] = dh;
    s[6] = pc_x; s[7] = pc_y; s[8] = pc_w; s[9] = pc_h; s[10] = zx; s[11] = zy;
    zoom = z;
    zx = x;
    zy = y;
    zooming = 1;
    open_cur();
    if (zooming == PE_BIG) {
        zy = s[11];                     /* (the old window) */
        zoom = sz;
        porient = so;
        pc_on = son;
        pw = s[0]; ph = s[1]; pow_ = s[2]; poh = s[3]; dw = s[4]; dh = s[5];
        pc_x = s[6]; pc_y = s[7]; pc_w = s[8]; pc_h = s[9]; zx = s[10];
        pc_y1 = pc_y + pc_h;
        rows_at();
        have = sh;
        set_right(1);
        strcpy(status, "Too large to zoom in");
        bars_show();
    }
    zooming = 0;
}

/* Z: fit, 100 %, 200 % (the ones that differ from the fit), keeping the
   window's middle */
static void zoom_next(void)
{
    unsigned char z = zoom;
    unsigned long mx, my;
    do
        z = (z + 1) % 3;
    while (z && fw == pwt * z && fh == pht * z);
    if (!z) {
        view(0, 0, 0);
        return;
    }
    mx = zoom ? (unsigned long)(zx + dw / 2) * z / zoom : (unsigned long)pwt * z / 2;
    my = zoom ? (unsigned long)(zy + dh / 2) * z / zoom : (unsigned long)pht * z / 2;
    view(z, mx > 160 ? (unsigned int)mx - 160 : 0, my > 120 ? (unsigned int)my - 120 : 0);
}

/* the arrows, zoomed: half a window that way, if there is more */
static void pan(signed char ax, signed char ay)
{
    unsigned int x = zx, y = zy;
    if (ax < 0)
        x = zx > dw / 2 ? zx - dw / 2 : 0;
    else if (ax > 0 && zx + dw < vw)
        x = zx + dw / 2;
    if (ay < 0)
        y = zy > dh / 2 ? zy - dh / 2 : 0;
    else if (ay > 0 && zy + dh < vh)
        y = zy + dh / 2;
    if (x != zx || y != zy)
        view(zoom, x, y);
}

/*---------------------------------------------------------------- input */
static const char *const dnames[3] = { "Diffusion", "Ordered dither", "No dither" };

static void key(unsigned char k)
{
    unsigned char r;
    mark = frames;
    if (strip_on) {                     /* (V458) the filmstrip's keys */
        r = st_sel;
        if (k == KEY_LEFT)              /* (V697: round at the ends, in the strip; Right on the last had closed */
            st_sel = st_sel ? st_sel - 1 : nnames - 1;          /* it and opened the first: Return then stopped */
        else if (k == KEY_RIGHT)                                 /* a GIF that had just started playing) */
            st_sel = st_sel + 1 < nnames ? st_sel + 1 : 0;
        else if (k == CR && st_sel != idx) {
            strip_on = 0;               /* (V697: not strip_off: the picture under it drawn again, even decoded, */
            go(st_sel - idx);           /* only to be replaced: the next one's drawing covers the strip) */
            return;
        } else if (k != CR) {
            strip_off();
            if (k == 'f' || k == 'F' || k == KEY_ESC)
                return;
        }
        if (strip_on) {
            if (st_sel != r) {
                if (st_sel < st_first || st_sel > st_first + 6) {
                    st_first = st_sel < st_first ? st_sel : st_sel - 6;
                    call4(strip_draw);  /* (scrolled: the slots again) */
                    strip_more();
                } else {
                    st_prev = r - st_first;   /* (the frames alone) */
                    call4(strip_move);
                }
            }
            return;
        }
    }
    if (info_on) {                      /* (V452) a key closes the info first */
        call11(info_close11);
        if (k == 'i' || k == 'I')
            return;
    }
    switch (k) {
    case KEY_ESC:
        quit();
        return;
    case KEY_RIGHT:
    case KEY_LEFT:
    case KEY_UP:
    case KEY_DOWN:
        if (zoom && have) {             /* (V451) zoomed: the arrows move the window */
            pan(k == KEY_RIGHT ? 1 : k == KEY_LEFT ? -1 : 0, k == KEY_DOWN ? 1 : k == KEY_UP ? -1 : 0);
            break;
        }
        if (k == KEY_UP || k == KEY_DOWN)
            break;
        go(k == KEY_RIGHT ? 1 : -1);
        break;
    case ' ':
    case KEY_PGDN:
        go(1);
        break;
    case KEY_PGUP:
        go(-1);
        break;
    case 'z':
    case 'Z':
        if (have)
            zoom_next();
        break;
    case 'i':
    case 'I':
        if (have)
            call11(info11);
        break;
    case CR:                            /* (V454) Return: an animation played or stopped */
        if (nframes > 1 && have && !zoom) {
            playing = !playing;
            if (!playing)
                anim_off();
        }
        break;
    case 'f':
    case 'F':
        if (have && nnames)
            strip_open();
        break;
    case 'w':
    case 'W':
        if (have) {                     /* (V457) the picture as the desktop's wallpaper */
            if (have != 1 || zoom) {    /* (the store: the picture fitted, decoded) */
                zoom = 0;
                noqc = 1;
                open_cur();
                if (have != 1)
                    break;
            }
            say("Making the wallpaper...");
            r = call12(wall_make);
            say(r ? "Could not make it" : "Wallpaper made");
        }
        break;
    case '.':
        if (nframes > 1 && have && !zoom) {
            playing = 0;
            anim_frame();
            mark = frames;              /* (the bars' 3 s from the frame) */
        }
        break;
    case 's':
    case 'S':
        if (have) {                     /* (V456) as a Colour Paint document */
            r = call11(save_as);
            if (dirty)
                redraw();               /* (the canvas under the box, before it is written) */
            if (!r)
                say(call11(save_doc) ? "Could not save it" : "Saved");
        }
        break;
    case KEY_TAB:
        if (barson)
            bars_hide();
        else
            bars_show();
        break;
    case 'd':
    case 'D':
        dmode = (dmode + 1) % 3;
        if (have == 2 && collide) {     /* (V455) a quick copy: the picture decoded again */
            noqc = 1;
            open_cur();
        } else if (have == 1) {
            emode = collide ? dmode : DM_NONE;
            draw();
            bars_show();
        }
        say(dnames[dmode]);
        break;
    case 'p':
    case 'P':
        slide = !slide;
        shown_at = frames;
        say(slide ? "Slideshow: P stops" : "Space: next");
        break;
    case 'o':
    case 'O':
        folder();
        break;
#ifdef PICS_TEST
    case 'r':
        pt_readspeed(cur);
        break;
#endif
    default:
        return;
    }
}

void ui_keys(void)
{
    unsigned char k = keyData;
    if ((keyDataMods & (2 | KEYM_ARROW)) == 2)   /* (V520) Ctrl + a letter: O the folder (Open), S save, Q quit (as
                                                    Esc); the others nothing (their codes are the arrows', Return's) */
        k = k == 'o' - 96 ? 'o' : k == 's' - 96 ? 's' : k == 'q' - 96 ? KEY_ESC : 0;
    if (k)
        key(k);
    while (pend) {                      /* (a key typed while a picture opened) */
        unsigned char k = pend;
        pend = 0;
        key(k);
    }
#ifdef PICS_TEST
    pt_step();
#endif
}

void ui_press(void)
{
    unsigned int mx = mouseXPos, my = mouseYPosW;
    unsigned char i;
    if (mouseData & 0x80)
        return;
    mark = frames;
    if (!barson) {
        bars_show();
        return;
    }
    if (my < 219 || my > 237)
        return;
    for (i = 0; i < 7; ++i)
        if (mx >= bx_x[i] && mx <= bx_x[i] + 20)
            break;
    switch (i) {
    case 0: go(-1); break;
    case 1: key('p'); break;
    case 2: go(1); break;
    case 3: key('z'); break;
    case 4: key('i'); break;
    case 5: key('w'); break;
    case 6: folder(); break;
    }
}

void ui_poll(void)
{
    unsigned int mx = mouseXPos, my = mouseYPosW;
    if (vr_canvas_back())               /* back from the switcher */
        redraw();
    if (mx != lastmx || my != lastmy) { /* the pointer moved: the bars */
        lastmx = mx;
        lastmy = my;
        mark = frames;
        if (!barson)
            bars_show();
    }
    if (barson && have && !strip_on && frames - mark >= BARS_IDLE)
        bars_hide();
    if (strip_on && st_todo)
        strip_more();
    if (playing && !info_on && frames - shown_at >= adelay)
        anim_frame();
    else if (slide && frames - shown_at >= SLIDE)
        go(1);
#ifdef PICS_TEST
    if (qc_due) {                       /* (its script types the next key 20 frames after a step) */
#else
    if (qc_due && !barson && have == 1 && !zoom && !strip_on && !info_on) {
#endif
        qc_due = 0;
        call11(qc_save);
    }
#ifdef PICS_TEST
    pt_poll();
#endif
}

void ui_start(void)
{
    unsigned char opts = sopts;
#ifdef PICS_TEST
    opts = pt_start(opts);
#endif
    if ((opts & ST_LD_DATA) && dataLongName[0]) {
        strcpy(cur, (char *)dataLongName);
        strcpy(tmp, "PICS DOC ");
        strcat(tmp, cur);
        LogText(tmp);
    } else if (!choose())
        quit();
    scan();
    open_cur();
#ifdef PICS_TEST
    pt_step();
#endif
}

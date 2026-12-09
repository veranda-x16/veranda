/* gate web (DECISIONS V395): Veranda Web's test build, its second
   overlay (18; tests/web_play.c's, overlay 17, ran out of room with stage
   W4): the page's model dumped (Mnn.RAW), a screen's state (NAME.ST: as
   web_play.c's was, and the pictures' table: "pic=link state sz tw th
   kind w h bytes why rows" a picture, "view=i state" the full view) and
   the screen's pictures appended to NAME.RAW (the tile map's 60 rows of 80
   entries, both bytes; the tiles $13000-$1ABFF; the palette's 256
   entries), what tests/web_look.py reads. Called through pdoor.s's bcall.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrnet.h>
#include <vrser.h>
#include <theme.h>
#include "../apps/web/web.h"
#pragma code-name ("OVERLAY18")
#pragma rodata-name ("OVL18RO")
#pragma bss-name ("OVL18BSS")

#define tl line
extern unsigned char crcbank, bOv18, bOv3, mp_have;

static unsigned char __fastcall__ wstr(unsigned char h, const char *k, const char *v)
{
    FWrite(h, (void *)k, strlen(k));
    if (v[0])
        FWrite(h, (void *)v, strlen(v));
    return FWrite(h, "\n", 1);
}

static void __fastcall__ wnum(unsigned char h, const char *k, unsigned int v)
{
    unum((char *)ln, v);
    wstr(h, k, (char *)ln);
}

static void __fastcall__ w16(unsigned char h, unsigned int v)
{
    FWrite(h, &v, 2);
}

static void __fastcall__ say(const char *s)
{
    strncpy(tl, s, 190);
    LogText(tl);
}

/* the page's model (Mnn.RAW, nn = npage); 0 failed */
unsigned char __fastcall__ wp_dump(unsigned char npage)
{
    unsigned char h, k, c[3];
    unsigned int i, n, o;
    char *p;
    strcpy(tl, VR_ROOTPATH "M00.RAW");
    p = tl + strlen(VR_ROOTPATH);
    p[1] = '0' + npage / 10;
    p[2] = '0' + npage % 10;
    h = FOpen(tl, 'w');
    if (h < 2 || h > 4) {
        say("WT DUMP FAILED");
        return 0;
    }
    memcpy(ln, "VWM1", 4);              /* (the kernel reads main RAM) */
    FWrite(h, ln, 4);
    c[0] = h_cs;
    c[1] = doc_full;
    c[2] = strlen(title);
    FWrite(h, c, 3);
    FWrite(h, title, c[2]);
    if (h_base == 0xFFFFFFUL)
        w16(h, 0xFFFF);
    else {
        n = heap_get(h_base, rel);
        w16(h, n);
        FWrite(h, rel, n);
    }
    w16(h, doc_links);
    for (i = 0; i < doc_links; ++i) {
        k = link_get(i, rel);
        n = strlen(rel);
        FWrite(h, &k, 1);
        w16(h, n);
        if (n)
            FWrite(h, rel, n);
    }
    w16(h, doc_len);
    for (o = 0; o < doc_len; o += n) {
        n = doc_len - o > 256 ? 256 : doc_len - o;
        doc_get(o, ln, n);
        FWrite(h, ln, n);
    }
    FClose(h);
    return 1;
}

/* NAME.ST's lines (h, the dump's number in the high byte) */
void __fastcall__ wp_state(unsigned int hnp)
{
    unsigned char h = (unsigned char)hnp, npage = hnp >> 8, i;
    unsigned int r;
    static struct pic P;
    wstr(h, "url=", fbusy ? hurl : cur);
    wstr(h, "title=", title[0] ? title : "Veranda Web");
    wstr(h, "left=", msg);
    wstr(h, "right=", right);
    wnum(h, "top=", v_top);
    if (v_focus)
        wnum(h, "focus=", v_focus - 1);
    wnum(h, "back=", hpos != 0);
    wnum(h, "fwd=", hpos + 1 < hn);
    wnum(h, "busy=", fbusy || pbusy);
    wnum(h, "dark=", v_dark);
    wnum(h, "dump=", npage);
    if (v_panel) {                      /* (V465) a failed fetch's panel: its kind, the host, the port, TLS, a page */
        wnum(h, "panel=", v_panel);
        wstr(h, "phost=", host);
        wnum(h, "pport=", hport);
        wnum(h, "ptls=", htls);
        wnum(h, "ppage=", fpage);
    }
    FWrite(h, "visited=", 8);
    for (r = 0; r < doc_links; ++r)
        if (link_vis(r)) {
            unum((char *)ln, r);
            strcat((char *)ln, " ");
            FWrite(h, ln, strlen((char *)ln));
        }
    FWrite(h, "\n", 1);
    wnum(h, "star=", v_star);
    wstr(h, "search=", sbuf);
    wnum(h, "scaret=", v_sedit);
    if (v_fld)
        wnum(h, "ffocus=", v_fld - 1);
    for (i = 0; i < nfld; ++i) {    /* the fields' table: "fld=n kind state value" */
        fld_get(i);
        strcpy(rel, "fld=");
        unum(rel + 4, i);
        strcat(rel, " ? ");
        rel[strlen(rel) - 2] = FL.k;
        unum(rel + strlen(rel), FL.s);
        strcat(rel, " ");
        if (FL.s >> 4) {
            cbx(CB_EDIT + ((FL.s >> 4) - 1) * EDITLEN, ln, EDITLEN, 0);
            ln[ln[0] + 1] = 0;
            strcat(rel, (char *)ln + 1);
        }
        strcat(rel, "\n");
        FWrite(h, rel, strlen(rel));
    }
    if (fd1) {
        strcpy(rel, "find=");
        unum(rel + 5, fd0);
        strcat(rel, " ");
        unum(rel + strlen(rel), fd1);
        strcat(rel, "\n");
        FWrite(h, rel, strlen(rel));
    }
    wnum(h, "marks=", v_marks);
    wstr(h, "ffbase=", ffbase);
    if (v_marks) {
        t_fh = h;
        mk(MK_DUMP);
    }
    for (i = 0; i < pnp; ++i) {         /* the pictures (V395) */
        BankCopy((void *)(CB_PIC + i * sizeof P), &P, sizeof P, crcbank, bOv18);
        row_get(P.row, &RW);
        strcpy(tl, "pic=");
        unum(tl + 4, P.link);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.st);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.sz);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.tw);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.th);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.kind);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.w);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.h);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.n);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.why);
        strcat(tl, " ");
        unum(tl + strlen(tl), RW.m);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.prow);
        strcat(tl, " ");
        unum(tl + strlen(tl), P.npal);   /* (V471: its palette rows, those asked of the modem's 1.1) */
        strcat(tl, " ");
        unum(tl + strlen(tl), P.nq);
        strcat(tl, "\n");
        FWrite(h, tl, strlen(tl));
    }
    wnum(h, "view=", pview & ~PV_CANV);
    wnum(h, "canvas=", pview >> 7);     /* (V473: the full view in the canvas) */
    BankCopy(&mp_have, &i, 1, bOv3, bOv18);
    wnum(h, "vpic=", i);                /* (V470: the modem's firmware: 0 not asked, 2 1.0, 3 none, 4 1.1) */
}

/* VRAM from a (n blocks of 256 bytes) to file h */
static void __fastcall__ vout(unsigned char h, unsigned long a, unsigned char n)
{
    unsigned int i;
    while (n--) {
        asm("sei");
        *(volatile unsigned char *)0x9F25 &= 0xFE;
        *(volatile unsigned char *)0x9F20 = (unsigned char)a;
        *(volatile unsigned char *)0x9F21 = (unsigned char)(a >> 8);
        *(volatile unsigned char *)0x9F22 = 0x10 | (unsigned char)(a >> 16);
        for (i = 0; i < 256; ++i)
            ln[i] = *(volatile unsigned char *)0x9F23;
        asm("cli");
        FWrite(h, ln, 256);
        a += 256;
    }
}

/* (V395) the pictures' part of NAME.RAW: the map's rows 0-59 (256 bytes
   each: the 80 entries and the shadow), the tiles, the palette */
void __fastcall__ wp_raw(unsigned char h)
{
    vout(h, 0x1AC00UL, 60);
    vout(h, 0x13000UL, 124);
    vout(h, 0x1FA00UL, 2);
}

/* (web_play.c's snap) the screen as the gate reads it, and its state
   (NAME.ST: the page's dump ldump), NAME web_play.c's shot */
extern char shot[12];
void __fastcall__ wp_snap(unsigned char ldump)
{
    const char *name = shot;
    unsigned char h, keep = dispBufferOn, x, y, i;
    unsigned int r;
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, name);
    strcat(tl, ".RAW");
    h = FOpen(tl, 'w');
    if (h < 2 || h > 4) {
        LogText("WT SNAP FAILED");
        return;
    }
    if (pview & PV_CANV) {              /* (V473) the canvas: "VCV1", the 1 bpp screen (320 x 240), the picture, the palette */
        FWrite(h, "VCV1", 4);
        vout(h, 0x00000UL, 38);
        vout(h, 0x02800UL, 150);
        vout(h, 0x02800UL + 38400UL, 150);
        vout(h, 0x1FA00UL, 2);
        FClose(h);
        goto st;
    }
    dispBufferOn = ST_WR_FORE;
    for (r = 0; r < 480; ++r) {
        ReadRow(ln, 0, 80, r);
        FWrite(h, ln, 80);
    }
    for (y = 0; y < 60; ++y) {          /* (the tile map: $1AC00 + 256 y + 2 x, its tiles) */
        asm("sei");
        *(volatile unsigned char *)0x9F25 &= 0xFE;
        *(volatile unsigned char *)0x9F20 = 0x00;
        *(volatile unsigned char *)0x9F21 = 0xAC + y;
        *(volatile unsigned char *)0x9F22 = 0x21;
        for (x = 0; x < 80; ++x)
            ln[x] = *(volatile unsigned char *)0x9F23;
        asm("cli");
        FWrite(h, ln, 80);
    }
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0x00;
    *(volatile unsigned char *)0x9F21 = 0xFA;
    *(volatile unsigned char *)0x9F22 = 0x11;
    for (i = 0; i < 32; ++i)
        ln[i] = *(volatile unsigned char *)0x9F23;
    asm("cli");
    FWrite(h, ln, 32);
    wp_raw(h);                          /* (V395: the map's entries, the tiles, the palette) */
    FClose(h);
st:
    /* the state (not while a page comes: its model is not dumped yet) */
    strcpy(tl, VR_ROOTPATH);
    strcat(tl, name);
    strcat(tl, ".ST");
    h = fbusy ? 0 : FOpen(tl, 'w');
    if (h >= 2 && h <= 4) {
        wp_state(h | ldump << 8);
        FClose(h);
    }
    dispBufferOn = keep;
    strcpy(tl, "WT SNAP ");
    strcat(tl, name);
    LogText(tl);
}

/* (ui.c's scroll_to, overlay 1's room) the emulator's cycle counter since
   the scroll began: "WT TIME SCROLL|PAGE|FULL cycles" */
void __fastcall__ wt_cyc(unsigned char what)
{
    unsigned long c = *(volatile unsigned char *)0x9FB8 | (unsigned int)*(volatile unsigned char *)0x9FB9 << 8
        | (unsigned long)*(volatile unsigned char *)0x9FBA << 16 | (unsigned long)*(volatile unsigned char *)0x9FBB << 24;
    strcpy(tl, "WT TIME ");
    strcat(tl, what == 0 ? "SCROLL " : what == 1 ? "PAGE " : "FULL ");
    unum(tl + strlen(tl), c);
    LogText(tl);
}

/* (V474, pic.c's: overlay 12's room) a picture's times and its end */
static unsigned int tf0, tf1, pt0;
static void __fastcall__ tl2(const char *s, unsigned int a, unsigned int b)
{
    strcpy(tl, s);
    unum(tl + strlen(tl), a);
    strcat(tl, " ");
    unum(tl + strlen(tl), b);
    LogText(tl);
}

void __fastcall__ wt_pic(unsigned int k)
{
    static struct pic P;
    unsigned int t = ser_now();
    switch ((unsigned char)k) {
    case WP_FETCH:
        tf0 = tf1 = t;
        break;
    case WP_DEC:
        tf1 = t;
        break;
    case WP_OVER:
        BankCopy((void *)(CB_PIC + (k >> 8) * sizeof P), &P, sizeof P, crcbank, bOv18);
        tl2("WT PIC ", P.link, P.st);
        tl2("WT PICTIME ", tf1 - tf0, t - tf1);
        break;
    case WP_VIEW:
        tl2("WT VIEWTIME ", tf1 - tf0, t - tf1);
        break;
    case WP_DONE:
        tl2("WT PICSDONE ", k >> 8, t - pt0);
        break;
    case WP_PAGE:
        pt0 = ft0;
    }
}

/* (web_play.c's, V474: pic.c's PC_WHERE was) picture i's row's top (the page's card row) */
unsigned int __fastcall__ wp_where(unsigned char i)
{
    static struct pic P;
    BankCopy((void *)(CB_PIC + i * sizeof P), &P, sizeof P, crcbank, bOv18);
    row_get(P.row, &RW);
    return RW.y;
}

/* (ui.c's ui_status, V473: overlay 1's room) "WT STATUS msg" */
void __fastcall__ wt_status(unsigned char u)
{
    (void)u;
    strcpy(tl, "WT STATUS ");
    strncat(tl, msg, 100);
    LogText(tl);
}

/* (ui.c's press) "WT PRESS x y" */
void __fastcall__ wt_press(unsigned char u)
{
    (void)u;
    strcpy(tl, "WT PRESS ");
    unum(tl + 9, mouseXPos);
    strcat(tl, " ");
    unum(tl + strlen(tl), mouseYPosW);
    LogText(tl);
}


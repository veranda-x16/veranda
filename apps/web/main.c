/* Veranda Web: a reader for the web's simple pages (C, MIT; DECISIONS
   V340-V343; veranda-dist/VERANDA_WEB_PLAN.md's stage W1).

   The pipeline: an address (typed, a link's, Back's), HTTP/1.1 through
   the Wi-Fi modem (http.c; https by the modem's TLS), the body as it
   comes (Content-Length, chunked, or to the close; gzip's header, its
   deflate stream through inflate with the stream's end given when the
   body ends, the trailer's CRC-32 and size checked), its charset, the
   HTML tokenizer and the page's model in RAM banks (html.c, doc.c), the
   rows (lay.c), drawn by typekit (draw.c, typekit.s) in the reader's
   look (chrome.c: stage W2, V360-V365); stage W3 (V370-V378) the search,
   forms, bookmarks, the cache, Find and saving (nav.c, marks.c, ours.c,
   status.c, text.c); W4 (V390-V397) pictures in pages (pic.c, quant.c,
   the SDK's decoders in overlays 12-16).

   This file, in main RAM: the start (tile mode on: the papers are the
   map's solid tiles, V101), the main loop's pass, the fetch's sink and
   its end, the overlays' doors, the helpers, the switcher's aside routine
   (vrnet's, then the spill file closed, the palette written again when
   back).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrnet.h>
#include <vrser.h>
#include <theme.h>
#include <vrprog.h>
#include "web.h"
#include "html.h"

char cur[URLMAX], hurl[URLMAX], rel[URLMAX], title[TITLEMAX];
char line[200], ename[12];
unsigned char ln[256], ob[256];
extern unsigned char iobuf[256];        /* (inflate.s's output: ln, iobuf.s) */
unsigned char net_on;
unsigned char bOv2, bOv3, bOv4, bOv5, bOv6, bOv7, bOv8, bOv10, bOv9, bOv11, bOv12, bOv13, bOv14, bOv15, bOv16, bOvT;
#ifdef WEB_TEST
unsigned char bOvP, bOv18;              /* (the test's second overlay) */
#endif
unsigned char fpic, pic_fh, pbusy, pview, pnolim, pnp;         /* (pictures: web.h) */
unsigned int pw, ph, pow_, poh;         /* (the SDK's picvars.c's, pixsink.h: ppal is picdraw.c's) */
unsigned char pdepth, pctype, pmode, perr;
unsigned int nv_a, fd0, fd1, set_limit, d_off;         /* (stage W3's, V370-V377) */
unsigned char nv_k, v_sedit, v_fld, v_star, v_marks, v_find, set_wiby, set_mpic, fanyway, fwarn, fdl;
char sbuf[48], ffbase[48];
unsigned int lay_end;
char msg[96], right[40];                /* (the status bar's) */
unsigned int v_top, v_focus;            /* (ui.c's, and the test's) */
unsigned char v_edit, hpos, hn, v_dark, v_back, v_panel;
unsigned int barx[6], barl[6];
unsigned char u_ret, u_based;            /* (url.c's) */
unsigned char hbank[2];                 /* (the history's banks, web.h) */
struct row RW, RW2;                     /* (lay.c's, draw.c's rows) */

/*---------------------------------------------------------------- the overlays' doors */
#define OVX(b, call) { unsigned char k_ = RAMBANK; RAMBANK = b; call; RAMBANK = k_; }

void html_start(void) OVX(bOv2, html_start_o())
void __fastcall__ html_feed(const unsigned char *b, unsigned int n) OVX(bOv2, html_feed_o(b, n))
void html_end(void) OVX(bOv2, html_end_o())
void u_resolve(void) OVX(bOv4, u_resolve_o())
void u_redirect(void) OVX(bOv4, u_redirect_o())
void u_typed(void) OVX(bOv4, u_typed_o())
void lay_start(void) OVX(bOv8, lay_start_o())
void lay_run(void) OVX(bOv8, lay_run_o())
unsigned int __fastcall__ ent_find(unsigned char n)
{
    unsigned int r;
    OVX(bOv6, r = ent_find_o(n));
    return r;
}
unsigned char __fastcall__ cs_find(char *s)
{
    unsigned char r;
    OVX(bOv6, r = cs_find_o(s));
    return r;
}
unsigned char tag_find(void)
{
    unsigned char r;
    OVX(bOv6, r = tag_find_o());
    return r;
}
void start_tag(void) OVX(bOv6, start_tag_o())
void end_tag(void) OVX(bOv6, end_tag_o())
void __fastcall__ d_page(unsigned int ra, unsigned int rb)
{
    if (pview) {                        /* (the full view over the page: its own) */
        pdo(PC_VDRAW);
        return;
    }
    OVX(bOv9, d_page_o(ra, rb));
}
/* (V392) pdo, pdraw: pdoor.s's; inflate.s (overlay 3) for png.c
   (overlay 16) too: pdoor.s's pic_zstart, pic_zfeed, pic_zrun */
void __fastcall__ z_start(unsigned long zsize);
void __fastcall__ z_feed(const unsigned char *b, unsigned int n);
unsigned char z_run(void);
extern unsigned int zcount;
void __fastcall__ d_msg(unsigned char e, unsigned int t) OVX(bOv5, d_msg_o(e, t))
void __fastcall__ d_link(unsigned int l) OVX(bOv9, d_link_o(l))
unsigned int __fastcall__ d_hit(unsigned int x, unsigned int y)
{
    unsigned int r;
    OVX(bOv9, r = d_hit_o(x, y));
    return r;
}
unsigned int __fastcall__ d_next(unsigned int l, signed char dir)
{
    unsigned int r;
    OVX(bOv9, r = d_next_o(l, dir));
    return r;
}
void c_all(void) OVX(bOv5, c_all_o())
void c_title(void) OVX(bOv5, c_title_o())
void c_sheet(void) OVX(bOv5, c_sheet_o())
void c_tool(void) OVX(bOv5, c_tool_o())
void __fastcall__ c_scroll(unsigned char all) OVX(bOv5, c_scroll_o(all))
void c_status(void) OVX(bOv5, c_status_o())
void c_palette(void) OVX(bOv5, c_palette_o())
void __fastcall__ c_field(unsigned char typed) OVX(bOv5, c_field_o(typed))
void c_search(void) OVX(bOv5, c_search_o())
unsigned char __fastcall__ nav(unsigned char op)
{
    unsigned char r;
    OVX(bOv10, r = nav_o(op));
    return r;
}
unsigned char __fastcall__ og(unsigned char op)
{
    unsigned char r;
    OVX(bOv8, r = og_o(op));
    return r;
}
unsigned char __fastcall__ cs(unsigned char op)
{
    unsigned char r;
    OVX(bOv5, r = cs_o(op));
    return r;
}
void tx(void) OVX(bOv6, tx_o())
unsigned char __fastcall__ mk(unsigned char op)
{
    unsigned char r;
    OVX(bOv11, r = mk_o(op));
    return r;
}
unsigned char __fastcall__ u_visited(unsigned int i)
{
    unsigned char r;
    OVX(bOv4, r = u_visited_o(i));
    return r;
}
void __fastcall__ u_visit(const char *s) OVX(bOv4, u_visit_o(s))

/* gzip.c and inflate.s (overlay 3; the SDK's src/pic) */
#define GZ_HEAD 0
#define GZ_BODY 1
#define GZ_BAD  2
extern unsigned char gz_state;
void gz_start(void);
unsigned int __fastcall__ gz_head(const unsigned char *b, unsigned int n);
unsigned char __fastcall__ gz_trail(const unsigned char *t, unsigned long crc, unsigned long size);
void z_eof(void);
#define Z_FULL 1
#define Z_END  2
#define Z_BAD  3
/* crc32.s */
void crc_init(void);
void crc_start(void);
void __fastcall__ crc_add(const void *buf, unsigned int n);
unsigned long crc_end(void);
extern unsigned char crcbank;

char *__fastcall__ unum(char *p, unsigned long v)
{
    char t[10];
    unsigned char n = 0;
    do {
        t[n++] = '0' + (unsigned char)(v % 10);
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

/*---------------------------------------------------------------- a box */
struct msgdlg {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2;
    unsigned char ok, okx, oky;
    unsigned char end, nx, ny, end2;
};
static struct msgdlg msgbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0C,
    DBVARSTR, TXT_LN_X, TXT_LN_3_Y, 0x0E,
    OK, DBI_X_0, DBI_Y_2,
    0
};
static const unsigned char nobtn[4] = { NO, DBI_X_2, DBI_Y_2, 0 };
#define msga line                       /* (the box's texts: line's room) */
#define msgb (line + 100)

static void __fastcall__ copy7(char *d, const char *s)
{
    unsigned char n = 0, c;
    while (n < 51 && (c = s[n]) != 0)
        d[n++] = c >= 32 && c < 127 ? c : '?';
    d[n] = 0;
}

#ifdef WEB_TEST
unsigned char t_box, t_nbox, t_boxed, t_aside, t_mods, t_ans = YES, t_fh, t_local;
#define tlog line                       /* (main RAM's room) */
void __fastcall__ wt_log(const char *s)
{
    strncpy(tlog, s, sizeof tlog - 1);
    LogText(tlog);
}
#endif

static unsigned char yn;

void __fastcall__ message(const char *a, const char *b)
{
    unsigned char r;
    copy7(msga, a);
    copy7(msgb, b);
    r5 = (unsigned int)msga;
    r6 = (unsigned int)msgb;
#ifdef WEB_TEST
    if (yn) {                           /* (the test's answer: no box) */
        LogText("WT ASK");
        yn = t_ans;
        return;
    }
    t_box = 1;
    ++t_nbox;
    strcpy((char *)ln, "WT BOX ");      /* (ln: line holds the box's texts) */
    strcat((char *)ln, msga);
    strcat((char *)ln, "|");
    strcat((char *)ln, msgb);
    LogText((char *)ln);
#endif
    r = DoDlgBox((void *)&msgbox);
#ifdef WEB_TEST
    t_box = 0;
    t_boxed = 1;
#endif
    yn = r;
}

/* a question: YES or NO (a box with both) */
unsigned char __fastcall__ ask(const char *a, const char *b)
{
    msgbox.ok = YES;
    memcpy(&msgbox.end, nobtn, 4);
    yn = 1;
    message(a, b);
    msgbox.ok = OK;
    msgbox.end = 0;
    return yn;
}

/*---------------------------------------------------------------- the fetch */
unsigned char fbusy, ferr, fgzbad, fpage;
unsigned long fout;
unsigned int ft0;
static unsigned char fgz, zfin, gtn, gzs;     /* (gzs: gz_state, read in overlay 3) */
static unsigned char gtail[8];          /* (the body's last 8 bytes so far: gzip's trailer to be) */

/* inflate's output so far: its CRC, to the tokenizer; 0 the stream is bad */
static unsigned char zrun(void)
{
    unsigned char r;
    unsigned int c;
    do {
        RAMBANK = bOv3;
        r = z_run();
        c = zcount;
        RAMBANK = appBank;
        if (c) {
            crc_add(iobuf, c);
            fout += c;
            html_feed(iobuf, c);
        }
        net_poll();                     /* (the next packet asked for while this one is inflated) */
    } while (r == Z_FULL && !doc_full);
    if (r == Z_END)
        zfin = 1;
    if (r == Z_BAD) {
        fgzbad = 1;
        return 0;
    }
    return 1;
}

/* n bytes of the deflate stream to inflate (256 at a time) */
static unsigned char __fastcall__ zbytes(const unsigned char *b, unsigned int n)
{
    unsigned int k;
    while (n && !zfin && !doc_full) {
        k = n > 256 ? 256 : n;
        RAMBANK = bOv3;
        z_feed(b, k);
        RAMBANK = appBank;
        if (!zrun())
            return 0;
        b += k;
        n -= k;
    }
    return 1;
}

/* hsink: the body's bytes (below $A000: http.c's); 0 stops it */
static unsigned char __fastcall__ sink(const unsigned char *b, unsigned int n)
{
    unsigned int k;
    if (fdl || fpic) {                  /* (a download: the bytes as they come, V377; a picture, V390) */
        fout += n;
        if (fpic && !pnolim && fout > PLIMIT)
            return 0;
        return !FWrite(fdl ? fdl : pic_fh, (void *)b, n);
    }
    if (!fpage)
        return 1;
    if (!fgz) {
        fout += n;
        html_feed(b, n);
        return !doc_full;
    }
    if (gzs == GZ_HEAD) {               /* gzip's header, as it comes */
        RAMBANK = bOv15;
        k = gz_head(b, n);
        gzs = gz_state;                 /* (gzip.c's: overlay 15's BSS, V411) */
        RAMBANK = appBank;
        if (gzs == GZ_BAD) {
            fgzbad = 1;
            return 0;
        }
        b += k;
        n -= k;
        if (gzs == GZ_HEAD)
            return 1;
    }
    /* the stream; the last 8 bytes held back (the trailer, when the body ends) */
    if (n >= 8) {
        if (!zbytes(gtail, gtn) || !zbytes(b, n - 8))
            return 0;
        memcpy(gtail, b + n - 8, 8);
        gtn = 8;
    } else if (gtn + n <= 8) {
        memcpy(gtail + gtn, b, n);
        gtn += n;
    } else {
        k = gtn + n - 8;
        if (!zbytes(gtail, k))
            return 0;
        memmove(gtail, gtail + k, gtn - k);
        gtn -= k;
        memcpy(gtail + gtn, b, n);
        gtn += n;
    }
    return !doc_full;
}

/* hhead: a page's headers have come: its model started */
static unsigned char head(void)
{
    unsigned char c;
    if (fdl || fpic) {
        fout = 0;
        return !fpic || (hstatus == 200 && (pnolim || hlen == 0xFFFFFFFFUL || hlen <= PLIMIT));
    }
    if (hctype == HT_OTHER)
        return 0;
    if (!fanyway && set_limit && hlen != 0xFFFFFFFFUL && hlen > (unsigned long)set_limit << 10) {
        fwarn = 1;                      /* (the size warning, V376) */
        return 0;
    }
    fanyway = 0;
    doc_clear();
    lay_start();
    lay_end = 0;
    c = hcset[0] ? cs_find(hcset) : 0xFF;
    h_csfixed = c != 0xFF;
    h_cs = h_csfixed ? c : CS_W1252;
    h_plain = hctype == HT_TEXT;
    html_start();
    fgz = hgzip;
    fgzbad = zfin = gtn = 0;
    fout = 0;
    if (fgz) {
        RAMBANK = bOv15;
        gz_start();
        gzs = GZ_HEAD;
        RAMBANK = bOv3;
        z_start(0xFFFFFFFFUL);          /* (its size not known: z_eof at the body's end, V342) */
        RAMBANK = appBank;
        crc_start();
    }
    fpage = 1;
    ui_head();
    return 1;
}

static unsigned char fdone;             /* stopped: f_poll says it ended */

void f_start(void)
{
    fpic = 0;
    fbusy = 1;
    fdone = fpage = 0;
    ferr = H_OK;
    ft0 = ser_now();
    hsink = sink;
    hhead = head;
    vr_busy(1);                         /* (V522) the busy pointer until it ends */
    http_get();
}

/* (pic.c's) hurl fetched into WEB.PIC (V390) */
void p_fetch(void)
{
    f_start();
    fpic = 1;
}

/* the body's end: inflate's last steps, the trailer */
static void gz_end(void)
{
    unsigned char bad = 1;
    if (gzs == GZ_BODY && !doc_full) {
        RAMBANK = bOv3;
        z_eof();
        RAMBANK = appBank;
        if (zrun() && zfin && gtn == 8) {
            RAMBANK = bOv15;
            bad = gz_trail(gtail, crc_end(), fout);
            RAMBANK = appBank;
        }
        if (bad)
            fgzbad = 1;
    }
}

static void __fastcall__ f_end(unsigned char r)
{
    if (fpage) {
        if (fgz && r == H_OK)
            gz_end();
        if (r == H_ELOCAL && doc_full)
            r = H_OK;                   /* (cut: the page as far as it fits) */
        html_end();
        spill_end();
        doc_done = 1;
        lay_run();
    }
    ferr = r;
    fbusy = 0;
    vr_busy(0);
}

void f_cancel(void)
{
    if (!fbusy)
        return;
    http_cancel();
    f_end(H_ECANCEL);
    fdone = 1;
}

unsigned char f_poll(void)
{
    unsigned char r;
    if (fdone) {
        fdone = 0;
        return 1;
    }
    if (!fbusy)
        return 0;
    r = http_poll();
    if (r == H_RUN)
        return 0;
    f_end(r);
    return 1;
}


/*---------------------------------------------------------------- the network */
static unsigned int net_aside;

static void aside(void)
{
    pdo(PC_ASIDE);                      /* (WEB.PIC closed, the picture's work stopped: V390) */
    if (net_aside)
        ((void (*)(void))net_aside)();
    spill_end();                        /* (the spill file closed: heap_add opens it again) */
    v_back = fbusy && !fpic ? 3 : 1;   /* (the palette's rows again when back: ui_tick; a page coming, V467) */
#ifdef WEB_TEST
    t_aside = 1;
    wt_log("WT ASIDE");
#endif
}

void net_restart(void)
{
    net_stop();
    net_on = net_start(0, 576) == NET_OK;
    net_aside = net_on ? asideVector : 0;
    asideVector = VR_FN(aside);
}

/*---------------------------------------------------------------- the main loop's pass */
static void tick(void)
{
    net_poll();                         /* (the modem looked for, kept, between pages too) */
    if (f_poll()) {
        if (fpic)
            pdo(PC_FETCHED);
        else
            ui_done();
    }
    ui_tick();
    if (!v_panel)
        pdo(PC_TICK);                   /* (V465: a panel shown: hurl kept for Try again) */
#ifdef WEB_TEST
    RAMBANK = bOvT;
    wt_tick();
    RAMBANK = appBank;
#endif
}

/* typekit's fonts' widths into lay.c's and draw.c's tables (their
   overlays': main RAM's room) */
static void widths(void)
{
    unsigned char b;
    for (b = 0; b < 2; ++b) {
        tkp.s = ln;
        tkp.f = b ? TF_SYS : 0;
        tk(TK_WIDTHS);
        OVX(bOv9, d_widths_o(b));
        OVX(bOv8, lay_widths_o(b));
    }
}

int main(void)
{
    LoadOverlay(1, 0);
    appBank = r1L;
    LoadOverlay(2, 0);
    bOv2 = r1L;
    LoadOverlay(3, 0);
    bOv3 = r1L;
    LoadOverlay(4, 0);
    bOv4 = r1L;
    LoadOverlay(5, 0);
    bOv5 = r1L;
    LoadOverlay(6, 0);
    bOv6 = r1L;
    LoadOverlay(7, 0);
    bOv7 = r1L;
    LoadOverlay(8, 0);
    bOv8 = r1L;
    LoadOverlay(9, 0);
    bOv9 = r1L;
    LoadOverlay(10, 0);
    bOv10 = r1L;
    LoadOverlay(11, 0);
    bOv11 = r1L;
    LoadOverlay(12, 0);
    bOv12 = r1L;
    LoadOverlay(13, 0);
    bOv13 = r1L;
    LoadOverlay(14, 0);
    bOv14 = r1L;
    LoadOverlay(15, 0);
    bOv15 = r1L;
    LoadOverlay(16, 0);
    bOv16 = r1L;
#ifdef WEB_TEST
    LoadOverlay(17, 0);
    bOvT = r1L;
    LoadOverlay(18, 0);
    bOvP = bOv18 = r1L;
#endif
    hbank[0] = appBank - 1;             /* (the loader's two spare banks: the history, V390) */
    hbank[1] = r1L + 1;
    RAMBANK = appBank;
    nav(NV_INIT);                       /* (the banks, the settings, the bookmarks: nav.c) */
    tk(TK_INIT);
    widths();
    ColorRect(0, 80, 0, 60, COLOR_TILES);   /* (tile mode: the papers solid tiles, V101) */
    tk(TK_TILES);
    OVX(bOv5, c_theme_o());
    net_restart();
    ui_start();
    appMain = VR_FN(tick);
    return 0;
}

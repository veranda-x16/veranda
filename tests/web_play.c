/* gate web (DECISIONS V340-V343): Veranda Web's test build (apps/web,
   make test: WEB_TEST; this file in overlay 9, its data in main RAM,
   where the pointer's player reads it from the interrupt;
   tests/term_play.s plays the mouse and the keys through mouseSource, as
   tests/gopher_play.c does for Veranda Gopher).

   WEB.TST: "main <port> <TLS port>" (tests/web_server.py's: plain HTTP,
   and its stand-in for https, which the emulator's modem makes a plain
   connection). The session: the start; FrogFind's home typed; its News
   link clicked (gzip and chunked, 159 links of up to 695 bytes: the heap
   spilled to WEB.URL); Back (the toolbar; the kept connection); 68k.news'
   redirect; http to https; read.php to read (an article); the reader's
   one-click page; CNN Lite's front (267 KB gzipped with a length) and an
   article (644 KB gzipped, chunked); wiby's search (chunked); a page with
   no charset; Polish in UTF-8, windows-1250 (its <meta>) and ISO-8859-2;
   the tokenizer's corners gzipped and not; text/plain; a page cut at
   64,000 bytes; 2,100 links; a slow server; a dropped connection; 30 s
   with nothing; the end.

   Every page that ends is dumped (MNN.RAW: tests/web_model.py's dump's
   form, read back from the banks and the spill file) and logged ("WT
   DUMP file scheme path prefix": the path after the host, the bytes it
   took when the page did not end well; "WT PAGE n error status frames rows
   links bytes received"). Screens (snap: the foreground's 480 rows of 80
   bytes, the cards' papers (the tile map's tiles: tile c is solid colour c),
   the palette; with each a state file NAME.ST, what tests/web_look.py needs
   to draw the same screen: the address, the title, the status bar's texts,
   the card row shown, the focused and the visited links, Back and Forward,
   dark mode, the page's dump), each light and dark (Ctrl+K, NAMED):
   START, HOME, NEWS (a link focused with Tab), NEWS2 (scrolled: lines,
   pages and back, each timed: "WT TIME SCROLL|PAGE|FULL cycles"), MENUD
   (View > Dark mode chosen from its menu: what the menu covered drawn
   again, RecoverVector), HOME2 (back:
   its News link visited), ARTICLE, CNN, POLISH, EDGE, EDGE2 (its end), LOOK (mock.py's typography page), SLOW (a page coming: its
   progress cards; no state: not compared) (DECISIONS V365).

   Stage W3 (V378), through the stand-in FrogFind (WEB.SET's frogfind=
   the server): the search field typed into (SEARCHT) and its results
   (SEARCH, the words in the field), a result followed, Back from the
   cache with no request (BACKC, "WT CACHED"), NPR's front opened
   simplified: FrogFind's one-click page (CONTINUE) and its Continue (SIMPLE),
   Find (FIND), the page bookmarked (STARRED: the star filled), saved as
   text ("WT TEXT name"), the Bookmarks page (MARKS), its FrogFind tile,
   FrogFind's form: Tab to its field, Polish typed (FORMT), Return; the
   options form's radio buttons by Tab and Space, Save; the size warning
   (WARN) and Open it anyway; a picture's address kept as a file in
   /DOCUMENTS (the box's answer YES: t_ans).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrnet.h>
#include <vrser.h>
#include <theme.h>
#include "../apps/web/web.h"
#pragma code-name ("OVERLAY17")
#pragma rodata-name ("OVL17RO")
#pragma bss-name ("OVL17BSS")

void __fastcall__ term_play(const unsigned int *script);
void term_dump(void);
void __fastcall__ ui_key(unsigned char k);
/* tests/web_pics.c (overlay 18, V395) */
unsigned char __fastcall__ wp_dump(unsigned char n);
void __fastcall__ wp_state(unsigned int hn);
void __fastcall__ wp_raw(unsigned char h);
void __fastcall__ wp_snap(unsigned char ldump);
/* (V390: through pdoor.s's bcall, main RAM's room) draw.c's d_find_o
   (overlay 9): link l's row's top, its x; ui.c's ui_idle, ui_key (1) */
#define t_link_xy(l, x) (bc_bank = bOv9, bc_fn = (unsigned int)d_find_o, bcall2((l), (unsigned int)(x)))
#define t_idle() ((unsigned char)CALL(appBank, ui_idle, 0))
static void __fastcall__ t_key(unsigned char k)
{
    CALL(appBank, ui_key, k);
}
static void w3(void);
static unsigned char pmode;             /* (V414) WEB.TST "pics ...": the pictures' session (the modem's firmware) */

#define F_BTN 0x100
#define F_KEY 0x8000

static unsigned int scr[3 * 64] = { 0 };     /* (main RAM, DATA: the interrupt's player reads it) */
static unsigned char ns;
static unsigned int tplay, tlen;
static unsigned char step, npage, ldump;      /* (ldump: the page shown's dump: a failed fetch keeps the page before, V465) */
static unsigned int t0, tstep_t, tlast, tmax;
#define tl line                         /* (main RAM's room) */
#pragma bss-name (push, "BSS")
static char port[8], tport[8];
char shot[12];                          /* (web_pics.c's wp_snap reads it) */
#pragma bss-name (pop)
static unsigned int xpos = 1;           /* (main RAM, DATA: draw.c's d_find_o writes it) */
static unsigned int stopper[3] = { 0xFFFF, 0xFFFF, 0 };

static void __fastcall__ say(const char *s)
{
    strncpy(tl, s, sizeof tl - 1);
    LogText(tl);
}

static void __fastcall__ logn(const char *k, unsigned long v)
{
    strcpy(tl, k);
    unum(tl + strlen(tl), v);
    LogText(tl);
}

static void S(unsigned int f, unsigned int x, unsigned int y, unsigned int fl)
{
    if (!ns)
        term_play(stopper);
    scr[ns++] = f;
    scr[ns++] = x;
    scr[ns++] = (y & 255) | (y > 255 ? 0x4000 : 0) | fl;
    if (f > tlen)
        tlen = f;
}

static void C(unsigned int f, unsigned int x, unsigned int y)
{
    S(f, x, y, 0);
    S(f + 3, x, y, F_BTN);
    S(f + 7, x, y, 0);
}

static unsigned int typed(unsigned int f, const char *s)
{
    while (*s) {
        S(f, (unsigned char)*s++, 0, F_KEY);
        f += 3;
    }
    return f;
}

static void go_(void)
{
    scr[ns++] = 0xFFFF;
    scr[ns++] = 0xFFFF;
    scr[ns++] = 0;
    term_play(scr);
    ns = 0;
    tplay = ser_frames;
}

static unsigned char played(void)
{
    return ser_frames - tplay > tlen + 40;
}

static unsigned char idle(void)
{
    return played() && t_idle() && !t_box;
}

static unsigned int now(void)
{
    unsigned int t;
    asm("sei");
    t = ser_frames;
    asm("cli");
    return t;
}

static void fail(const char *why)
{
    strcpy(tl, "WT TEST FAILED ");
    strcat(tl, why);
    LogText(tl);
    term_dump();
}

/* the screen as the gate reads it, and its state (NAME.ST) */
static void snap(const char *name)
{
    strcpy(shot, name);
    CALL(bOvP, wp_snap, ldump);         /* (tests/web_pics.c: overlay 17's room) */
    tlast = 0;
}

/* an address typed in the address line (from frame f): the server's,
   path p */
static void __fastcall__ type_at(unsigned int f, const char *p)
{
    C(f, 300, 40);
    strcpy((char *)ln, "http://127.0.0.1:");
    strcat((char *)ln, port);
    strcat((char *)ln, p);
    strcat((char *)ln, "\r");
    typed(f + 20, (char *)ln);
}

/* the page's model (Mnn.RAW, nn = npage); 0 failed (web_pics.c's) */
#define dump() ((unsigned char)CALL(bOvP, wp_dump, npage))

/* (called from ui.c's ui_done, this overlay mapped) a page has ended:
   its model dumped (tests/web_model.py's dump), logged */
void wt_page(void)
{
    unsigned char k;
    char *p;
    const char *path;
    ++npage;
    strcpy(tl, "WT PAGE ");
    p = unum(tl + 8, npage);
    *p++ = ' ';
    p = unum(p, ferr);
    *p++ = ' ';
    p = unum(p, hstatus);
    *p++ = ' ';
    p = unum(p, now() - ft0);
    *p++ = ' ';
    p = unum(p, doc_rows);
    *p++ = ' ';
    p = unum(p, doc_links);
    *p++ = ' ';
    p = unum(p, hrx);
    *p++ = ' ';
    p = unum(p, fout);
    *p++ = ' ';
    unum(p, hreused);
    LogText(tl);
    if (!fpage && !t_local)
        return;
    if (!dump())
        return;
    ldump = npage;
    if (t_local) {                      /* (a page of ours) */
        strcpy(tl, "WT DUMP M00.RAW local ");
        tl[9] = '0' + npage / 10;
        tl[10] = '0' + npage % 10;
        strcat(tl, cur);
        strcat(tl, " 0");
        LogText(tl);
        return;
    }
    /* "WT DUMP Mnn.RAW path prefix" */
    for (path = cur, k = 0; *path && k < 3; ++path)
        if (*path == '/')
            ++k;
    strcpy(tl, "WT DUMP ");
    strcat(tl, VR_ROOTPATH "M00.RAW" + strlen(VR_ROOTPATH));
    p = tl + 8;
    p[1] = '0' + npage / 10;
    p[2] = '0' + npage % 10;
    strcat(tl, cur[4] == 's' ? " https /" : " http /");
    strncat(tl, path, 80);
    strcat(tl, " ");
    unum(tl + strlen(tl), ferr == H_OK && !fgzbad ? 0 : fout);
    LogText(tl);
    if (fgzbad)
        say("WT GZIP BAD");
    if (heap_bad)
        say("WT HEAP BAD");
    logn("WT HEAP ", heap_len);
    tlast = 0;
}

extern char _STACKSIZE__[];             /* (the linker's __STACKSIZE__) */
static void the_end(void)
{
    {                                   /* (the C stack's depth, V390: as gate gemini's) */
        unsigned char *p = (unsigned char *)(0x8800 - (unsigned int)_STACKSIZE__);
        while (*p == 0xA5)
            ++p;
        logn("WT STACK ", 0x8800 - (unsigned int)p);
        logn("WT STACKSIZE ", (unsigned int)_STACKSIZE__);
    }
    logn("WT MAXGAP ", tmax);
    logn("WT LOST ", ser_lost);
    logn("WT OE ", ser_oe);
    logn("WT PACKETS ", net_stats.packets);
    logn("WT BADCRC ", net_stats.badcrc);
    say("WT END");
    term_dump();
}

/* the link whose address is u, clicked (from frame f) */
static void __fastcall__ click_link(unsigned int f, const char *u)
{
    unsigned int i, r;
    for (i = 0; i < doc_links; ++i) {
        link_get(i, rel);
        if (!strcmp(rel, u))
            break;
    }
    if (i == doc_links) {
        fail("NO LINK");
        return;
    }
    r = t_link_xy(i, &xpos);
    if (r == 0xFFFF) {
        fail("LINK NOT SHOWN");
        return;
    }
    logn("WT CLICK LINK ", i);
    C(f, xpos + 3, r + 8);
}

/* a screen light and dark: snap, View > Dark mode (Ctrl+K: ui.c's key),
   snap NAME"D", light again */

static void __fastcall__ shoot(const char *name)
{
    strcpy(shot, name);
    snap(shot);
    t_key(11);
    strcat(shot, "D");
    snap(shot);
    t_key(11);
}

/* n keys k (ui.c's key, through the test's door: t_key) */
static void __fastcall__ keys(unsigned char k, unsigned char n)
{
    while (n--)
        t_key(k);
}

/*---------------------------------------------------------------- stage W3's session (V378) */
static unsigned char s3, n3;

static void __fastcall__ ckey(unsigned char k)
{
    t_mods = 2;
    t_key(k);
    t_mods = 0;
}

static void __fastcall__ say_n(const char *k, unsigned char n)
{
    logn(k, n);
}

/* the next page has ended (npage past n3) and nothing is left to do */
static unsigned char next(void)
{
    if (!idle() || npage <= n3)
        return 0;
    n3 = npage;
    return 1;
}

static void w3(void)
{
    switch (s3) {
    case 0:                             /* the search field: a click, words typed */
        n3 = npage;
        C(10, 500, 40);
        typed(30, "commander x16");
        go_();
        break;
    case 1:
        if (!played())
            return;
        snap("SEARCHT");
        t_key(13);
        break;
    case 2:                             /* its results (the words in the field) */
        if (!next())
            return;
        shoot("SEARCH");
        click_link(10, "/read?a=https%3A%2F%2Fwww.commanderx16.com%2F&k=KTOKEN000000");
        go_();
        break;
    case 3:                             /* Back: from the cache */
        if (!next())
            return;
        C(10, 16, 40);
        go_();
        break;
    case 4:
        if (!next())
            return;
        shoot("BACKC");
        type_at(10, "/npr");            /* NPR's front (https), opened simplified */
        go_();
        break;
    case 5:
        if (!next())
            return;
        C(10, 54 * 8 + 10, 40);
        go_();
        break;
    case 6:                             /* FrogFind's one-click page, its Continue */
        if (!next())
            return;
        shoot("CONTINUE");
        strcpy((char *)ln + 128, "/read?a=https%3A%2F%2F127.0.0.1%3A");
        strcat((char *)ln + 128, tport);
        strcat((char *)ln + 128, "%2F&k=KTOKEN000000");
        strcpy(rel + 512, (char *)ln + 128);
        click_link(10, rel + 512);
        go_();
        break;
    case 7:                             /* Find, the star, the text */
        if (!next())
            return;
        shoot("SIMPLE");
        ckey(6);
        t_key('I');
        t_key('O');
        t_key('w');
        t_key('a');
        t_key(13);
        snap("FIND");
        t_key(KEY_ESC);
        ckey(4);
        shoot("STARRED");
        tx();
        strcpy(tl, "WT TEXT ");
        strcat(tl, msg + 20);
        LogText(tl);
        ckey(2);                        /* the Bookmarks page */
        break;
    case 8:
        if (!next())
            return;
        shoot("MARKS");
        C(10, 60, 158);                 /* its FrogFind tile */
        go_();
        break;
    case 9:                             /* FrogFind's form: Tab, Polish typed, Return */
        if (!next())
            return;
        t_key(KEY_TAB);
        t_key('z');
        t_key('a');
        t_key(0xBF);
        t_key(0xF3);
        t_key(0xB3);
        t_key(0xE5);
        snap("FORMT");
        t_key(13);
        break;
    case 10:
        if (!next())
            return;
        type_at(10, "/options");
        go_();
        break;
    case 11:                            /* the radio button sp=2 (the 8th item), Save (5 more) */
        if (!next())
            return;
        keys(KEY_TAB, 8);
        t_key(' ');
        keys(KEY_TAB, 5);               /* (the 5th past the page's end: a page down, V371) */
        say_n("WT FOCUS ", v_fld);
        t_key(13);
        break;
    case 12:                            /* the size warning */
        if (!next())
            return;
        set_limit = 1;
        type_at(10, "/about");
        go_();
        break;
    case 13:
        if (!next())
            return;
        shoot("WARN");
        set_limit = 128;
        click_link(10, "veranda:anyway");
        go_();
        break;
    case 14:                            /* a picture's address: kept as a file */
        if (!next())
            return;
        type_at(10, "/img/frogfind.gif");
        go_();
        break;
    case 15:                            /* Settings: typed as an address; the size 64, Save */
        if (!next())
            return;
        strcpy(tl, "WT DL ");
        strcat(tl, msg);
        LogText(tl);
        C(10, 300, 40);
        typed(30, "veranda:Settings\r");
        go_();
        break;
    case 16:
        if (!next())
            return;
        shoot("SETTINGS");
        keys(KEY_TAB, 5);
        keys(8, 3);
        t_key('6');
        t_key('4');
        keys(KEY_TAB, 4);               /* (the sites, V412's two radio buttons, Save) */
        t_key(13);
        break;
    case 17:
        if (!next())
            return;
        if (!pmode) {
            snap("SETTINGS2");
            strcpy(tl, "WT LIMIT ");
            unum(tl + 9, set_limit);
            LogText(tl);
        }
        type_at(10, "/p/pics.html");    /* (stage W4, V395: pictures) */
        go_();
        break;
    case 18:                            /* the pictures in a page, then a page down */
        if (!next())
            return;
        shoot("PICS");
        keys(0x82, 1);
        break;
    case 19:                            /* the large one's placeholder clicked: the full view */
        if (!idle())
            return;
        shoot("PICS2");
        nv_a = CALL(bOvP, wp_where, 2); /* (V474: web_pics.c's) */
        C(10, 312, BODYY + ((nv_a - v_top) << 3) + 16);
        go_();
        break;
    case 20:                            /* the view; S keeps the picture; Esc: the page */
        if (!idle() || !pview)
            return;
        shoot("VIEW");
        t_key('S');
        if (!pmode) {
            say(msg);
            t_key(KEY_ESC);
        }
        break;
    case 21:                            /* a FrogNews article and its thumbnail (mock-up web-picture) */
        if (pmode && pview && !fbusy && !pbusy && t_idle()) {
            say(msg);                   /* (V413: the modem made the view; S fetched its file) */
            t_key(KEY_ESC);
            return;
        }
        if (!idle() || pview)
            return;
        type_at(10, "/news?a=1");
        go_();
        break;
    case 22:
        if (!next())
            return;
        shoot("PICART");
        type_at(10, "/p/slowpics.html");
        go_();
        break;
    case 23:                            /* a picture coming slowly: Esc (V414: the modem's, at once) */
        if (npage <= n3 || (pmode ? !pbusy || fbusy : !fpic || fout < 1000))
            return;
        n3 = npage;
        t_key(KEY_ESC);
        break;
    case 24:
        if (!idle())
            return;
        shoot("PICSTOP");
        if (pmode) {                    /* (V468) the modem's statuses in their placeholders */
            type_at(10, "/p/badpics.html");
            go_();
            break;
        }
        the_end();
        step = 0xFF;
        return;
    case 25:                            /* (V414) Settings: the modem's pictures Off */
        if (!next())
            return;
        shoot("BADPICS");
        C(10, 300, 40);
        typed(30, "veranda:Settings\r");
        go_();
        break;
    case 26:
        if (!next())
            return;
        shoot("SETOFF");
        keys(KEY_TAB, 8);               /* (ff, se: two each; the size, the sites; Automatic, Off) */
        t_key(' ');
        keys(KEY_TAB, 1);
        t_key(13);
        break;
    case 27:                            /* the article again: its thumbnail the X16's */
        if (!next())
            return;
        strcpy(tl, "WT MPIC ");
        unum(tl + 8, set_mpic);
        LogText(tl);
        type_at(10, "/news?a=1");
        go_();
        break;
    case 28:
        if (!next())
            return;
        shoot("PICARTX");
        the_end();
        step = 0xFF;
        return;
    }
    ++s3;
    tstep_t = ser_frames;
}

/*---------------------------------------------------------------- stage W5's session (V460-V468) */
/* WEB.TST "w5 ...": the help (F1), Polish in windows-1252, windows-1250
   (its <meta charset>) and ISO-8859-2 (its <meta http-equiv>, named
   "ISO_8859-2"), every entity, the tables, a refresh followed after 2 s,
   one of 30 s not followed, the panels: refused (Try again with Return),
   the secure connection refused, no answer (the modem's stall= port),
   the connection dropped mid-page, nothing for 30 s; Alt+Tab while a slow
   page comes (the test desktop brings Veranda Web back after 3 s).
   "nomodem ...": no modem behind the UART: its panel, Try again. */
static unsigned char s5;
static unsigned int t5;
static const char *const w5p[] = { "HELP", "/p/polish1252.html", "PL1252", "/p/pl1250.html", "PL1250", "/p/pl88592.html",
                                   "PL88592", "/p/entities.html", "ENTS", "/p/table.html", "TABLE", "/p/tall.html",
                                   "TALL", "/p/refresh.html" };

/* an address typed whole (from frame f) */
static void __fastcall__ type_url(unsigned int f, const char *u)
{
    C(f, 300, 40);
    typed(f + 20, u);
}

/* a panel has come for the request since the last (a failed fetch's end) */
static unsigned char panel(void)
{
    if (!played() || fbusy || !v_panel || npage <= n3)
        return 0;
    n3 = npage;
    return 1;
}

static void w5(void)
{
    switch (s5) {
    case 0:                             /* the start: Veranda Web's help */
        if (!played() || !t_idle() || (pmode == 2 && net_state() != NET_READY))
            return;
        dump();
        snap("START");
        n3 = npage;
        if (pmode == 3) {               /* (no modem: an address, its panel) */
            type_at(10, "/");
            go_();
            s5 = 30;
            return;
        }
        t_key(KEY_F1);
        break;
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: /* a page: its screens, the next */
        if (!next())
            return;
        shoot(w5p[2 * s5 - 2]);
        type_at(10, w5p[2 * s5 - 1]);
        go_();
        break;
    case 8:                             /* "This page moves on in 2 s" */
        if (npage <= n3 || fbusy)
            return;
        n3 = npage;
        t5 = now();
        snap("REFRESH");
        break;
    case 9:                             /* the tables again, by itself */
        if (!next())
            return;
        logn("WT REFRESHED ", now() - t5);
        type_at(10, "/p/refresh30.html");
        go_();
        break;
    case 10:
        if (!next())
            return;
        shoot("REFR30");
        type_url(10, "http://127.0.0.1:1/\r");
        go_();
        break;
    case 11:                            /* refused (once more by itself, then the panel) */
        if (!panel())
            return;
        shoot("ERRCONN");
        t_key(13);                      /* (Try again) */
        break;
    case 12:
        if (!panel())
            return;
        type_url(10, "https://127.0.0.1:1/\r");
        go_();
        break;
    case 13:
        if (!panel())
            return;
        shoot("ERRTLS");
        type_url(10, "http://127.0.0.1:9/\r");
        go_();
        break;
    case 14:                            /* (the modem's stall=9: no answer in 15 s) */
        if (!panel())
            return;
        shoot("ERRSLOW");
        type_at(10, "/drop/frogfind-about.html");
        go_();
        break;
    case 15:
        if (!panel())
            return;
        shoot("ERRDROP");
        type_at(10, "/idle/npr-article.html");
        go_();
        break;
    case 16:
        if (!panel())
            return;
        shoot("ERRIDLE");
        t_key(KEY_ESC);                 /* (closed: the page under it) */
        snap("IDLEPAGE");
        type_at(10, "/slow/frogfind-search.html");
        go_();
        break;
    case 17:                            /* Alt+Tab while it comes */
        if (!fbusy || !fpage || hrx < 1500)
            return;
        say("WT TEST ASIDE");
        switchReq = SWITCH_ASIDE;
        break;
    case 18:
        if (!t_aside || !next())
            return;
        shoot("ALTTAB");
        the_end();
        step = 0xFF;
        return;
    case 30:                            /* no modem */
        if (!panel())
            return;
        shoot("NOMODEM");
        t_key(13);
        break;
    case 31:
        if (!panel())
            return;
        the_end();
        step = 0xFF;
        return;
    }
    ++s5;
    tstep_t = ser_frames;
}

static const char *const pages[] = {
    "/cnn/", "/cnn/article", "/wiby/?q=commodore+64", "/classic", "/p/polish.html", "/p/polish1250.html",
    "/p/polish88592.html", "/p/edge.html", "/raw/edge.html", "/p/plain.txt", "/p/long.html", "/p/links.html", "/p/look.html",
    "/slow/frogfind-search.html", "/drop/frogfind-about.html", "/idle/npr-article.html", 0
};
static unsigned char pi;

void wt_tick(void)
{
    unsigned char h;
    unsigned int f = now();
    if (t_boxed)
        t_boxed = tlast = 0;
    if (tlast && f - tlast > tmax)
        tmax = f - tlast;
    tlast = f;
    if (!step) {
        strcpy(tl, VR_ROOTPATH "WEB.TST");
        h = FOpen(tl, 'r');
        if (h < 2 || h > 4) {
            step = 0xFF;
            return;
        }
        tl[FRead(h, tl, 40)] = 0;
        FClose(h);
        for (h = 0; tl[h] && tl[h] != ' '; ++h)
            ;
        pmode = tl[0] == 'p' ? 1 : tl[0] == 'w' ? 2 : tl[0] == 'n' ? 3 : 0;
        strncpy(rel, tl + h + 1, 20);    /* "port tport" */
        for (h = 0; rel[h] >= '0' && rel[h] <= '9' && h < 7; ++h)
            port[h] = rel[h];
        port[h] = 0;
        strncpy(tport, rel + h + 1, 7);
        for (h = 0; tport[h] >= '0' && tport[h] <= '9'; ++h)
            ;
        tport[h] = 0;
        step = 1;
        t0 = tstep_t = ser_frames;
        say("WT TEST START");
        {                               /* (the C stack below here marked: its depth at the end) */
            unsigned char probe, *p;
            for (p = (unsigned char *)(0x8800 - (unsigned int)_STACKSIZE__); p < &probe - 48; ++p)
                *p = 0xA5;
        }
        return;
    }
    if (step == 0xFF)
        return;
    if (ser_frames - tstep_t > 60u * 200) {
        logn("WT TEST STUCK AT STEP ", step);
        snap("FAIL");
        fail("TIMEOUT");
        return;
    }
    if (pmode >= 2) {                   /* (V460-V468: stage W5's session) */
        w5();
        return;
    }
    switch (step) {
    case 1:                             /* the modem ready: FrogFind's home */
        if (net_state() != NET_READY || !played() || !t_idle())
            return;
        logn("WT NET READY ", ser_frames - t0);
        dump();                         /* (its own page: M00.RAW) */
        snap("START");
        type_at(10, "/");
        go_();
        break;
    case 2:                             /* its News link */
        if (!idle() || npage < 1)
            return;
        shoot("HOME");
        if (pmode) {                    /* (V414: on to the pictures) */
            step = 18;
            s3 = 17;
            n3 = npage - 1;
            tstep_t = ser_frames;
            return;
        }
        break;
    case 3:
        click_link(10, "/news");
        go_();
        break;
    case 4:                             /* FrogNews: links focused with Tab */
        if (!idle() || npage < 2)
            return;
        keys(9, 3);
        go_();
        break;
    case 5:
        if (!played())
            return;
        shoot("NEWS");
        break;
    case 6:                             /* scrolled: 6 lines down, 2 pages, a line up, Home, End, Home */
        keys(0x11, 6);
        keys(0x82, 2);
        keys(0x10, 1);
        go_();
        break;
    case 7:
        if (!played())
            return;
        shoot("NEWS2");
        break;
    case 8:                             /* View > Dark mode from the menu: what it covered drawn again (recover) */
        C(10, barx[5], 7);
        C(50, barl[5] + 20, 14 + 7);
        go_();
        break;
    case 9:
        if (!played())
            return;
        snap("MENUD");
        t_key(11);
        keys(0x83, 1);
        keys(0x12, 1);
        go_();
        break;
    case 10:                            /* Back: News visited */
        if (!played())
            return;
        C(10, 16, 40);
        go_();
        break;
    case 11:
        if (!idle() || npage < 3)
            return;
        shoot("HOME2");
        break;
    case 12:                            /* 68k.news' redirect */
        type_at(10, "/68k");
        go_();
        break;
    case 13:                            /* http to https */
        if (!idle() || npage < 4)
            return;
        type_at(10, "/npr");
        go_();
        break;
    case 14:                            /* read.php to read: an article */
        if (!idle() || npage < 5)
            return;
        type_at(10, "/read.php?a=npr1&k=KTOKEN000000");
        go_();
        break;
    case 15:
        if (!idle() || npage < 6)
            return;
        shoot("ARTICLE");
        break;
    case 16:                            /* the reader's one-click page */
        type_at(10, "/read?a=cnn1");
        go_();
        break;
    case 17:                            /* the rest, one after another */
        if (pi == 14 && fbusy && fpage && hrx > 3000 && shot[0] != 'S') {
            strcpy(shot, "SLOW");       /* (the slow page as it comes: the progress cards, the speed) */
            snap(shot);
            return;
        }
        if (!idle() || npage < 7 + pi)
            return;
        if (pi == 1 && shot[0] != 'C') {
            shoot("CNN");
            return;
        }
        if (pi == 5 && shot[0] != 'P') {
            shoot("POLISH");
            return;
        }
        if (pi == 8 && shot[0] != 'E') {
            shoot("EDGE");
            t_key(0x83);                /* (its end: pre, the rule, the fields) */
            shoot("EDGE2");
            return;
        }
        if (pi == 13 && shot[0] != 'L') {
            shoot("LOOK");
            return;
        }
        if (pages[pi]) {
            type_at(10, pages[pi++]);
            go_();
            tstep_t = ser_frames;
            return;
        }
        step = 18;
        s3 = 0;
        tstep_t = ser_frames;
        return;
    case 18:
        w3();
        return;
    }
    ++step;
    tstep_t = ser_frames;
}

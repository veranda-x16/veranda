/* Veranda Web: the interface (overlay 1, appBank: mapped for good;
   DECISIONS V340, V360-V365, V370-V377).

   The window (chrome.c's look, veranda-dist/web-design's mock-ups): the
   menu bar (the kernel's), the title band, the toolbar (Back, Forward,
   Reload or Stop, Home, the address field, Simplify, the search field,
   the bookmark star), the page (lay.c's rows, draw.c; or the Bookmarks
   page, marks.c), the scroll bar, the status bar. The kernel's tile mode
   (V101): each card's paper is a solid tile of the map, so the page's
   papers move with its rows.

   Scrolling (V363) moves what stays: the page's bitmap rows (its ink,
   cards 16-62) and its map rows (its papers, cards 14-62) through VERA's
   ports (typekit's TK_MOVE), then only the card rows uncovered are drawn;
   a page or more draws the whole page. The scroll bar at once, the status
   bar when no scroll came for 7 frames (V274's way).

   The keys: Up, Down (a line: 2 card rows), PgUp, PgDn (48 card rows), Home,
   End, the wheel (3 lines); Left or Backspace (Back), Right (Forward), Esc
   (Stop; the focus off); Tab and Shift+Tab (the next or the previous link
   or field shown: a link's cards on SELECT, a text field's cursor),
   Return (the focused link followed, a form sent, a button pressed);
   Ctrl+L (the address field), Ctrl+E (the search field), Ctrl+R (Reload),
   Ctrl+K (View > Dark mode), Ctrl+F and Ctrl+G (Find, Find again), Ctrl+B
   (the Bookmarks page), Ctrl+D (the page bookmarked, or not), Ctrl+O (Open
   simplified); typing starts a new address, or goes into the text field
   focused. A click on a link follows it; on a field focuses it, presses a
   button, sets a radio button or a check box.

   Going places (V373): a page left is kept in the cache when it fits
   (nav.c), and Back and Forward to it show it again with no request;
   pages of ours (veranda:...): the Bookmarks page, Settings, the help,
   the size warning.

   Menus and boxes come back through RecoverVector (recover): the back
   screen is inflate's window (V342), so what a menu covered is drawn again.

   The links visited (V364): a page's links are looked up a few at a time
   after it has come (url.c's u_visited_o: link_setvis), then the page is
   drawn again if any was.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <theme.h>
#include <vrnet.h>
#include <vrser.h>
#include <vrpath.h>
#include "web.h"
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")
#pragma bss-name ("OVL1BSS")

#define NONE 0xFFFF
#define N_NEW    0
#define N_BACK   1
#define N_FWD    2
#define N_RELOAD 3
#define N_DL     4
#define ABUFMAX 250
#define LINE    2               /* card rows a line */
#define PAGE    48              /* card rows a page */

static unsigned char nav_, navto, fresh, sfresh, ssearch;
static unsigned char rwait, rmoves, asidem, retried;    /* (V463) a refresh to follow, those followed; (V467) Alt+Tab;
                                                           (V466) asked again */
static unsigned int rt0;
static char abuf[ABUFMAX + 1];
static unsigned char alen;
static unsigned int upto, tshow, navtop;
static unsigned char lastnet = 0xFF, dragging, st_on;
static unsigned int grab;
static unsigned int vis_i;              /* the links visited: the next to look up, NONE done */
static unsigned char vis_any;
static char dlname[32];

#ifdef WEB_TEST
static void tpg(void)                   /* (V474: one call, overlay 1's room) */
{
    t_page();
}
#endif

/*---------------------------------------------------------------- the status bar */

void __fastcall__ ui_status(const char *s)
{
    strncpy(msg, s, sizeof msg - 1);
    c_status();
#ifdef WEB_TEST
    CALL(bOvP, wt_status, 0);           /* ("WT STATUS msg": tests/web_pics.c, overlay 1's room) */
#endif
}

static void where(void)
{
    cs(CS_WHERE);
    lastnet = nv_k;
}

/*---------------------------------------------------------------- the address field */

static void field(void)
{
    if (v_edit) {
        strcpy(line, abuf);
        c_field(1);
    } else
        c_field(0);
}

/*---------------------------------------------------------------- the page */

/* the page's card rows shown that are laid out, drawn as they come */
static void more(void)
{
    unsigned int e = v_top + SHOWN;
    if (v_marks)
        return;
    if (upto < v_top)
        upto = v_top;
    if (doc_tot < e)
        e = doc_tot;
    if (upto < e) {
        d_page(upto, e);
        upto = e;
    }
}

/* what is drawn: to the page's end laid out so far (more() draws the rest as it comes) */
static void drawn(void)
{
    upto = doc_tot < v_top + SHOWN ? (doc_tot > v_top ? doc_tot : v_top) : v_top + SHOWN;
}

static void page(void)
{
    if (v_marks) {
        mk(MK_DRAW);
        return;
    }
    d_page(v_top, v_top + SHOWN);
    drawn();
    c_scroll(0);
}

static unsigned int maxtop(void)
{
    return doc_tot > SHOWN ? doc_tot - SHOWN : 0;
}

static void pclose(void), recover(void);

static void __fastcall__ scroll_to(long t)
{
    unsigned int d, o = v_top;
    pclose();
    if (t > (long)maxtop())
        t = maxtop();
    if (t < 0)
        t = 0;
    if ((unsigned int)t == v_top)
        return;
#ifdef WEB_TEST
    *(volatile unsigned char *)0x9FB8 = 0;      /* (the emulator's cycle counter) */
#endif
    v_top = t;
    d = v_top > o ? v_top - o : o - v_top;
    if (v_top > o && d < SHOWN) {
        tkp.y = BROW + d;               /* the rows that stay, up */
        tkp.y1 = BROW;
        tkp.n = SHOWN - d;
        tkp.x = 16;
        tkp.x1 = 63;
        tkp.c = 14;
        tkp.f = 49;
        tk(TK_MOVE);
        d_page(v_top + SHOWN - d, v_top + SHOWN);
    } else if (v_top < o && d < SHOWN) {
        tkp.y = BROW;                   /* down */
        tkp.y1 = BROW + d;
        tkp.n = SHOWN - d;
        tkp.x = 16;
        tkp.x1 = 63;
        tkp.c = 14;
        tkp.f = 49;
        tk(TK_MOVE);
        d_page(v_top, v_top + d);
    } else
        d_page(v_top, v_top + SHOWN);
    drawn();
    c_scroll(0);
#ifdef WEB_TEST
    CALL(bOvP, wt_cyc, d <= 3 * LINE ? 0 : d < SHOWN ? 1 : 2);
#endif
    st_on = ser_frames | 1;
}

static void __fastcall__ scroll_by(int by)
{
    scroll_to((long)v_top + by);
}

/*---------------------------------------------------------------- the focus: a link or a field (V371) */

/* field f (+1) drawn again where it is shown */
static void __fastcall__ fdraw(unsigned char f)
{
    if (!f)
        return;
    fld_get(f - 1);
    nv_a = FL.off;
    nav(NV_ROW);
    d_page(nv_a, nv_a + 3);
}

static void __fastcall__ setfocus(unsigned int l, unsigned char f)
{
    unsigned int o = v_focus;
    unsigned char of = v_fld;
    v_focus = l;
    v_fld = f;
    if (o != l) {
        d_link(o);
        d_link(l);
    }
    if (of != f) {
        fdraw(of);
        fdraw(f);
    }
}

static void __fastcall__ tab(signed char dir)
{
    unsigned int k = NONE, l;
    if (v_focus)
        k = v_focus - 1;
    else if (v_fld) {
        fld_get(v_fld - 1);
        k = FL.rec;
    }
    l = d_next(k, dir);
    if (l == NONE && (dir > 0 ? v_top < maxtop() : v_top)) {
        scroll_by(dir > 0 ? PAGE : -PAGE);  /* (none more shown: a page on, V371) */
        l = d_next(k, dir);
    }
    if (l == NONE)
        l = d_next(NONE, dir);          /* (round to the first shown) */
    if (l == NONE)
        return;
    if (link_kind(l) == L_FIELD)
        setfocus(0, fld_find(d_off) + 1);
    else
        setfocus(l + 1, 0);
}

/* the history (nav.c's) */
static void __fastcall__ hist_put(unsigned char i, unsigned int top)
{
    nv_k = i;
    nv_a = top;
    nav(NV_HPUT);
}

static unsigned int __fastcall__ hist_get(unsigned char i)
{
    nv_k = i;
    nav(NV_HGET);
    return nv_a;
}

/*---------------------------------------------------------------- going places */

static void here_saved(void)
{
    if (hn && cur[0])
        hist_put(hpos | 0x80, v_top);    /* (its top only) */
}

/* the page in the model is the one shown now (cur: its address) */
static void newpage(void)
{
    pdo(PC_RESET);                      /* (the pictures of the page before gone, V390) */
    here_saved();
    if (nav_ == N_NEW) {
        if (hn)
            ++hpos;
        if (hpos == HISTMAX) {
            nav(NV_HSHIFT);
            --hpos;
        }
        hn = hpos + 1;
        navtop = 0;
    } else if (nav_ != N_RELOAD)
        hpos = navto;
    hist_put(hpos, navtop);
    v_top = 0;
    v_focus = 0;
    v_fld = 0;
    fd1 = 0;
    u_based = 0;
    vis_i = NONE;
    upto = 0;
    if (!ssearch)
        sbuf[0] = 0;
    ssearch = 0;
    if (v_marks) {
        v_marks = 0;
        c_sheet();
        c_scroll(1);
    }
    mk(MK_STAR);
    c_title();
    c_tool();
    page();
}

/* the page's headers came: the page shown now is the new one */
void ui_head(void)
{
#ifdef WEB_TEST
    t_local = 0;
#endif
    strcpy(cur, hurl);                  /* (after its redirects) */
    title[0] = 0;
    newpage();
}

/* a page that is whole in the model (the cache's, one of ours) shown */
static void whole(void)
{
    hist_put(hpos, v_top);              /* (with its title now) */
    if (navtop && !v_top) {             /* (Back: where it was) */
        v_top = navtop > maxtop() ? maxtop() : navtop;
        page();
    }
    more();
    c_title();
    c_tool();
    if (!v_marks)
        c_scroll(0);
    where();
    u_visit(cur);
    vis_i = 0;
    vis_any = 0;
    pdo(PC_PAGE);                       /* (its pictures next, V390) */
}

static void __fastcall__ fetch(unsigned char kind);
static void download(void);

static void ours(void)
{
    unsigned char r;
    if (!strcmp(hurl, MARKS_URL)) {
        og(OG_CSTORE);
        doc_clear();
        lay_start();
        doc_tot = 0;
        doc_done = 1;
        strcpy(cur, hurl);
        strcpy(title, "Bookmarks");
        newpage();
        v_marks = 1;
        page();
        mk(MK_COUNT);
    } else {
        og(OG_CSTORE);
        r = og(OG_LOCAL);
        if (r == 2) {                   /* (the size warning's Open anyway) */
            fanyway = 1;
            strcpy(hurl, cur);
            fetch(N_RELOAD);
            return;
        }
        if (!r)
            return;
        strcpy(cur, hurl);
        newpage();
        strcpy(msg, "A page of Veranda Web's own.");
    }
#ifdef WEB_TEST
    t_local = 1;
#endif
    whole();
    ui_status(msg);
#ifdef WEB_TEST
    tpg();
#endif
}

static void __fastcall__ fetch(unsigned char kind)
{
    pclose();
    rwait = 0;
    nav_ = kind;
    v_edit = v_sedit = v_find = 0;
    if (!strncmp(hurl, "veranda:", 8)) {
        ours();
        return;
    }
    if (kind == N_NEW && !fanyway && nav(NV_ALWAYS))
        nav(NV_SIMPLEH);                /* (a site always simplified: through FrogFind's reader) */
    if (kind != N_DL)
        og(OG_CSTORE);                 /* (the page shown into the cache, before it goes) */
    if (!net_on || net_state() == NET_FAULT)
        net_restart();
    pdo(PC_HALT);
    f_start();
    if (fbusy) {
        strcpy(msg, "Connecting to ");
        strncat(msg, host, 60);
        strcat(msg, " ...");
        strcpy(right, "Esc stops");
        ui_status(msg);
    }
    c_tool();
}

static void __fastcall__ go_hist(unsigned char i, unsigned char kind)
{
    f_cancel();
    navtop = hist_get(i);               /* (its address into hurl) */
    navto = i;
    if (strncmp(hurl, "veranda:", 8)) {
        og(OG_CSTORE);
        nav_ = kind;
        if (og(OG_CLOAD)) {            /* (from the cache: no request, V373) */
            v_edit = v_sedit = v_find = 0;
            newpage();
            whole();
            ui_status(msg);
#ifdef WEB_TEST
            wt_log("WT CACHED");
            tpg();
#endif
            return;
        }
    }
    fetch(kind);
}

static void back(void)
{
    if (!hpos) {
        Beep();
        return;
    }
    here_saved();
    go_hist(hpos - 1, N_BACK);
}

static void forward(void)
{
    if (hpos + 1 >= hn) {
        Beep();
        return;
    }
    here_saved();
    go_hist(hpos + 1, N_FWD);
}

static void reload(void)
{
    if (!hn)
        return;
    f_cancel();
    strcpy(hurl, cur);
    navtop = v_top;
    fetch(N_RELOAD);
}

static void __fastcall__ go_url(void)
{
    f_cancel();
    fetch(N_NEW);
}

static void home(void)
{
    f_cancel();
    strcpy(hurl, ffbase);
    go_url();
}

static void __fastcall__ go_ours(const char *u)
{
    f_cancel();
    strcpy(hurl, u);
    go_url();
}

/* link i (from 0) followed */
static void __fastcall__ follow(unsigned int i)
{
    unsigned char k;
    k = link_get(i, rel);
    if (k == 0xFF)
        return;
    u_resolve();
    if (u_ret == U_HTTP) {
        if (!fbusy)
            u_visit(hurl);              /* (CRC-32: not while gzip's runs) */
        link_setvis(i);
        go_url();
        return;
    }
    if (!strncmp(rel, "veranda:", 8)) { /* (a page of ours: the size warning's Open anyway) */
        strcpy(hurl, rel);
        fetch(N_NEW);
        return;
    }
    strcpy(msg, u_ret == U_OTHER ? "Veranda Web opens http and https addresses: " : "Not an address: ");
    strncat(msg, rel, 50);
    ui_status(msg);
}

/* field f's form sent */
static void __fastcall__ submit(unsigned char f)
{
    unsigned char r;
    nv_a = f;
    r = nav(NV_SUBMIT);
    if (r == 1) {
        if (strncmp(hurl, "veranda:", 8))
            go_url();
        else {                          /* (Settings saved: the page again) */
            fetch(N_RELOAD);
            ui_status("Settings saved.");
        }
    }
}

/* field f clicked or chosen with Return: a text field focused, a button
   pressed, a radio button or a check box set */
static void __fastcall__ use(unsigned char f)
{
    fld_get(f);
    if (FL.k == 'T') {
        setfocus(0, f + 1);
        return;
    }
    if (FL.k == 'S') {
        submit(f);
        return;
    }
    if (FL.k == 'R' || FL.k == 'C') {
        nv_a = f;
        nav(NV_TOGGLE);
        v_fld = 0;
        setfocus(0, f + 1);
    }
}

/*---------------------------------------------------------------- the address line, the search field */

static void __fastcall__ edit(unsigned char on)
{
    v_edit = on;
    if (on) {
        v_sedit = 0;
        c_search();
        strncpy(abuf, cur, ABUFMAX);
        abuf[ABUFMAX] = 0;
        alen = strlen(abuf);
        fresh = 1;
    }
    field();
}

static void __fastcall__ sedit(unsigned char on)
{
    if (on && v_edit)
        edit(0);
    v_sedit = on;
    sfresh = on;
    c_search();
}

/* key k into buf (n at most): 1 changed */
static unsigned char __fastcall__ typein(char *buf, unsigned char n, unsigned char k, unsigned char *fr)
{
    unsigned char l = strlen(buf);
    if (*fr && k >= 32) {
        l = 0;
        buf[0] = 0;
    }
    *fr = 0;
    if (k == 8) {
        if (l)
            buf[--l] = 0;
    } else if (k >= 32 && k != 127 && (k < 0x80 || k >= 0xA0) && l < n) {
        buf[l++] = k;
        buf[l] = 0;
    } else
        return 0;
    return 1;
}

static void go_addr(void)
{
    strcpy(rel, abuf);
    u_typed();
    v_edit = 0;
    if (u_ret != U_HTTP) {
        ui_status(u_ret == U_OTHER ? "Veranda Web opens http and https addresses." : "Type an address, or words to search for.");
        field();
        return;
    }
    go_url();
}

static void __fastcall__ field_key(unsigned char k)
{
    if (k == 13) {
        go_addr();
        return;
    }
    if (k == KEY_ESC) {
        edit(0);
        return;
    }
    alen = typein(abuf, ABUFMAX, k, &fresh);
    field();
}

static void __fastcall__ search_key(unsigned char k)
{
    if (k == 13) {
        v_sedit = 0;
        if (nav(NV_SEARCH)) {
            ssearch = 1;
            go_url();
        } else
            c_search();
        return;
    }
    if (k == KEY_ESC) {
        sedit(0);
        return;
    }
    if (typein(sbuf, sizeof sbuf - 1, k, &sfresh))
        c_search();
}

/*---------------------------------------------------------------- Find (V375) */

static void find(void)
{
    if (v_marks)
        return;
    nv_a = maxtop();
    if (nav(NV_FIND))                   /* (the match, its place shown, msg: nav.c) */
        page();
    where();
    ui_status(msg);
}

static void find_open(void)
{
    if (v_marks || !doc_len)
        return;
    v_find = 1;
    nv_k = 0;
    nav(NV_FINDKEY);
    right[0] = 0;
    c_status();
}

static void __fastcall__ find_key(unsigned char k)
{
    nv_k = k;
    k = nav(NV_FINDKEY);
    if (k == 1)
        find();
    else if (k == 2) {
        where();
        ui_status("");
    } else
        c_status();
}

/*---------------------------------------------------------------- a failed fetch's panel (V465) */

/* the panel (chrome.c's, the mock-ups' web-error and web-offline) over
   the page: kind k (PK_*), its text in the status bar */
static void __fastcall__ pshow(unsigned char k)
{
    v_panel = nv_k = k;
    cs(CS_PANEL);
    ui_status(msg);
}

/* the page under it drawn again */
static void pclose(void)
{
    if (!v_panel)
        return;
    v_panel = 0;
    r11 = PANELY * 8;
    r12 = (PANELY + PANELH + 1) * 8 - 1;
    r4 = 0;
    recover();
}

/* button b (1-3): Try again; Open simplified or Bookmarks; Back (the
   page that was shown) or Help */
static void __fastcall__ pact(unsigned char b)
{
    unsigned char k = v_panel;
    pclose();
    if (b == 1)
        go_url();
    else if (b == 2) {
        if (k == PK_OFF)
            go_ours(MARKS_URL);
        else if (nav(NV_SIMPLEH))
            go_url();
    } else if (b == 3 && k == PK_OFF)
        go_ours("veranda:Help");
}

/*---------------------------------------------------------------- an end */

/* a fetch that ended (f_poll): the page, a download, or why not */
void ui_done(void)
{
    unsigned char e = ferr, a = asidem, r = retried;
    unsigned long t = ser_now() - ft0;
    asidem = retried = 0;
    if ((a || (!r && e == H_ECONN && hnet != NET_ETIMEOUT)) && e != H_OK && e != H_ECANCEL && !fdl) {
        retried = !a;                   /* (V466: a refused connect once more; V467: Alt+Tab while it came) */
        if (fpage)
            reload();
        else
            go_url();
        return;
    }
    if (fdl) {                          /* (a download, V377) */
        FClose(fdl);
        fdl = 0;
        c_tool();
        if (e != H_OK) {
            ui_status("The download stopped: the file is cut.");
            return;
        }
        strcpy(msg, "Saved as /DOCUMENTS/");
        strcat(msg, dlname);
        strcat(msg, ": ");
        unum(msg + strlen(msg), (fout + 1023) >> 10);
        strcat(msg, " KB");
        ui_status(msg);
#ifdef WEB_TEST
        tpg();
#endif
        return;
    }
    if (fpage) {
        nav(NV_FIELDS);
        whole();
        d_msg(e, (unsigned int)t);      /* (chrome.c's: msg) */
        if (h_refresh && h_rdelay <= 5 && e == H_OK && nav_ != N_BACK && nav_ != N_FWD && rmoves < 5) {
            rwait = 1;                  /* (V463: a refresh followed after its seconds) */
            rt0 = ser_frames;
            strcpy(msg, "This page moves on in ");
            strcat(unum(msg + 22, h_rdelay), " s (Esc stays here).");
        } else
            rmoves = 0;
        ui_status(msg);
#ifdef WEB_TEST
        tpg();
#endif
        if (e == H_EDROP || e == H_ETIMEOUT)
            pshow(e == H_EDROP ? PK_DROP : PK_IDLE);
        return;
    }
    if (fwarn) {                        /* (the size warning: a page of ours, V376) */
        fwarn = 0;
        strcpy(cur, hurl);
        og(OG_WARN);
        newpage();
#ifdef WEB_TEST
        t_local = 1;
#endif
        whole();
        ui_status("Not opened: it is long.");
#ifdef WEB_TEST
        tpg();
#endif
        return;
    }
    c_tool();
    if (e == H_ECANCEL) {
        right[0] = 0;
        ui_status("Stopped.");
        return;
    }
    strcpy(msg, "Failed.");
    where();
    c_status();
    if (e == H_ETYPE) {                 /* (not a page: kept as a file if wanted) */
        if (ask("This address is not a page.", "Keep it in /DOCUMENTS?") == YES)
            download();
    } else if (e == H_EMODEM || e == H_ENOCARD)
        pshow(PK_OFF);
    else if (e == H_ECONN)
        pshow(hnet == NET_ETIMEOUT ? PK_SLOW : PK_CONN);
    else if (e == H_EDROP || e == H_ETIMEOUT)
        pshow(e == H_EDROP ? PK_DROP : PK_IDLE);
    else
        cs(CS_FAIL);
#ifdef WEB_TEST
    tpg();
#endif
}

/* hurl kept as a file in /DOCUMENTS */
static void download(void)
{
    cs(CS_DLNAME);
    strcpy(dlname, line);
    vr_cd(VR_DOCS);
    fdl = FOpen(line, 'w');
    if (fdl < 2 || fdl > 4) {
        fdl = 0;
        ui_status("The file could not be made in /DOCUMENTS.");
        return;
    }
    f_cancel();
    fetch(N_DL);
}

/* (the test's) nothing left to do: no page coming, the links looked up */
unsigned char ui_idle(void)
{
    return !fbusy && vis_i == NONE && !pbusy;
}

/* the scroll bar's thumb: its top, its bottom (chrome.c's) */
static unsigned int tb;
static unsigned int thumb(void)
{
    unsigned int a = (BROW + 2) * 8 + 2, b = (BROW + SHOWN - 2) * 8 - 3, y = b - a;
    if (doc_tot > SHOWN) {
        b = a + (unsigned int)((unsigned long)y * (v_top + SHOWN) / doc_tot);
        a += (unsigned int)((unsigned long)y * v_top / doc_tot);
        if (b < a + 12)
            b = a + 12;
    }
    tb = b;
    return a;
}

/* every pass: the rows as they come, the progress, the wheel, the scroll
   bar's drag, the links visited, the modem's state */
void ui_tick(void)
{
    unsigned int f, i;
    signed char w;
    unsigned char r;
    if (v_back) {                       /* (back from Alt+Tab: the palette rows again) */
        if (v_back & 2)
            asidem = 1;                 /* (V467: a page was coming: if it fails, it is asked again) */
        v_back = 0;
        c_palette();
        pdo(PC_BACK);                   /* (the pictures' rows are the shell's again: fetched again) */
    }
    if (menuNumber || (pview & PV_CANV))
        return;                         /* (nothing drawn under a menu; V473: nor over the canvas) */
    if (rwait && !fbusy && (unsigned int)(ser_frames - rt0) >= h_rdelay * 60u) {
        rwait = 0;                      /* (V463: the refresh's seconds are over) */
        ++rmoves;
        follow(h_refresh - 1);
    }
    if (st_on && (unsigned char)(ser_frames - st_on) > 6) {
        st_on = 0;
        where();
        c_status();
    }
    asm("sei");
    w = (signed char)mouseWheel;
    mouseWheel = 0;
    asm("cli");
    if (w)
        scroll_by(3 * LINE * w);
    if (dragging) {
        if (mouseData & 0x80)
            dragging = 0;
        else if (dragging > 1)
            scroll_by(dragging == 2 ? -LINE : LINE);
        else if (doc_tot > SHOWN) {
            f = mouseYPosW - grab;
            i = (BROW + 2) * 8 + 2;
            f = f < i ? 0 : f - i;
            scroll_to((long)f * doc_tot / ((BROW + SHOWN - 2) * 8 - 3 - i));
        }
    }
    if (fbusy && fpage) {               /* the rows laid out so far, drawn */
        lay_run();
        more();
    }
    if (fbusy && !fpic) {
        if (ser_frames - tshow < 60)
            return;
        tshow = ser_frames;
        d_msg(0xFF, 0);                 /* (draw.c's: msg and right, the speed) */
        if (fpage)
            c_scroll(0);
        c_status();
        return;
    }
    if (vis_i != NONE) {                /* the links visited, 4 a pass */
        for (r = 0; r < 4 && vis_i < doc_links; ++r, ++vis_i)
            if (link_kind(vis_i) == L_LINK && u_visited(vis_i)) {
                link_setvis(vis_i);
                vis_any = 1;
            }
        if (vis_i >= doc_links) {
            vis_i = NONE;
            if (vis_any && !v_marks)
                d_page(v_top, v_top + SHOWN);
        }
    }
    r = net_on ? net_state() : NET_OFF;
    if (r != lastnet) {
        where();
        c_status();
    }
}

/*---------------------------------------------------------------- menus and boxes over the page */

/* RecoverVector: what a menu or a box covered drawn again (draw.c's
   d_recover_o, overlay 9: this overlay's room), the address typed */
static void recover(void)
{
    CALL(bOv9, d_recover_o, 0);
    if (v_edit && r11 < 56 && r12 >= 32)
        field();
}

/*---------------------------------------------------------------- the menus */

static void m_about(void), m_quit(void), m_open(void), m_stop(void), m_reload(void), m_text(void), m_dl(void);
static void m_help(void), m_pic(void);
static void m_set(void), m_find(void), m_again(void), m_back(void), m_fwd(void), m_home(void), m_search(void);
static void m_simple(void), m_marks(void), m_mark(void), m_dark(void), m_always(void);

struct item { const char *text; unsigned char type; void *p; };
struct menu2 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[2]; };
struct menu5 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[5]; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };
struct menu6 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[6]; };
struct menu7 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[7]; };

#define IH 14
/* (the menus' texts in main RAM: the kernel reads them; cc65 puts a
   string literal in the file's literal pool, OVL1RO, so they are arrays
   of their own in RODATA) */
#pragma rodata-name (push, "RODATA")
static const char t_app[] = "Veranda Web", t_about[] = "About Veranda Web", t_quit[] = "\x1f" "Quit\tCtrl Q";
static const char t_help[] = "Help\tF1", t_pic[] = "Save picture\tS";
static const char t_file[] = "File", t_open[] = "Open address\tCtrl L", t_reload[] = "Reload\tCtrl R";
static const char t_stop[] = "Stop\tEsc", t_text[] = "\x1f" "Save as text", t_dl[] = "Download", t_set[] = "\x1f" "Settings";
static const char t_edit[] = "Edit", t_find[] = "Find\tCtrl F", t_again[] = "Find again\tCtrl G";
static const char t_go[] = "Go", t_back[] = "Back\tLeft", t_fwd[] = "Forward\tRight", t_home[] = "Home (FrogFind)";
static const char t_search[] = "Search\tCtrl E", t_simple[] = "\x1f" "Open simplified\tCtrl O";
static const char t_bm[] = "Bookmarks", t_marks[] = "Show bookmarks\tCtrl B", t_mark[] = "Bookmark this page\tCtrl D";
static const char t_view[] = "View", t_dark[] = "Dark mode\tCtrl K", t_always[] = "Always simplified (this site)";
const char *const barnames[6] = { t_app, t_file, t_edit, t_go, t_bm, t_view };
#pragma rodata-name (pop)
struct menu3 mapp = { 14, 14 + 3 * IH, 0, 0, VERTICAL | 3, {
    { t_about, MENU_ACTION, m_about }, { t_help, MENU_ACTION, m_help }, { t_quit, MENU_ACTION, m_quit } } };
struct menu7 mfile = { 14, 14 + 7 * IH, 0, 0, VERTICAL | 7, {
    { t_open, MENU_ACTION, m_open }, { t_reload, MENU_ACTION, m_reload }, { t_stop, MENU_ACTION, m_stop },
    { t_text, MENU_ACTION, m_text }, { t_pic, MENU_ACTION, m_pic }, { t_dl, MENU_ACTION, m_dl },
    { t_set, MENU_ACTION, m_set } } };
struct menu2 medit = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { t_find, MENU_ACTION, m_find }, { t_again, MENU_ACTION, m_again } } };
struct menu5 mgo = { 14, 14 + 5 * IH, 0, 0, VERTICAL | 5, {
    { t_back, MENU_ACTION, m_back }, { t_fwd, MENU_ACTION, m_fwd }, { t_home, MENU_ACTION, m_home },
    { t_search, MENU_ACTION, m_search }, { t_simple, MENU_ACTION, m_simple } } };
struct menu2 mbm = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { t_marks, MENU_ACTION, m_marks }, { t_mark, MENU_ACTION, m_mark } } };
struct menu2 mview = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { t_dark, MENU_ACTION, m_dark }, { t_always, MENU_ACTION, m_always } } };
struct menu6 u_mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 6, {
    { t_app, SUB_MENU, &mapp }, { t_file, SUB_MENU, &mfile }, { t_edit, SUB_MENU, &medit }, { t_go, SUB_MENU, &mgo },
    { t_bm, SUB_MENU, &mbm }, { t_view, SUB_MENU, &mview } } };

#pragma rodata-name (push, "RODATA")
struct menu6 *const u_lists[6] = { (struct menu6 *)&mapp, (struct menu6 *)&mfile, (struct menu6 *)&medit, (struct menu6 *)&mgo,
                                   (struct menu6 *)&mbm, (struct menu6 *)&mview };
#pragma rodata-name (pop)

static void m_about(void)
{
    GotoFirstMenu();
    message("Veranda Web 0.5, MIT licence.", "Simple web pages through the Wi-Fi modem.");
}

static void quit(void)
{
    f_cancel();
    if (fdl)
        FClose(fdl);
    net_stop();
    ColorRect(0, 80, 0, 60, 0xFF);      /* (tile mode off: palette entries 32-255 back) */
    EnterDeskTop();
}

static void dark(void)
{
    v_dark ^= 1;
    c_palette();
}

static void mark(void)
{
    mk(MK_TOGGLE);
    c_tool();
    c_status();
}

static void simple(void)
{
    if (nav(NV_SIMPLE))
        go_url();
}

static void m_quit(void) { GotoFirstMenu(); quit(); }
static void m_open(void) { GotoFirstMenu(); edit(1); }
static void m_stop(void) { GotoFirstMenu(); f_cancel(); }
static void m_reload(void) { GotoFirstMenu(); reload(); }
static void m_text(void) { GotoFirstMenu(); if (!v_marks && doc_len) { tx(); c_status(); } }
static void m_dl(void) { GotoFirstMenu(); if (!strncmp(cur, "http", 4)) { strcpy(hurl, cur); download(); } }
static void m_set(void) { GotoFirstMenu(); go_ours("veranda:Settings"); }
static void m_help(void) { GotoFirstMenu(); go_ours("veranda:Help"); }
/* (V466) File > Save picture: the full view's S; else how to get there */
static void m_pic(void)
{
    GotoFirstMenu();
    if (pview) {
        nv_k = 'S';
        pdo(PC_KEY);
    } else
        ui_status("Click a picture for its full view: Save picture keeps it.");
}
static void m_find(void) { GotoFirstMenu(); find_open(); }
static void m_again(void) { GotoFirstMenu(); find(); }
static void m_back(void) { GotoFirstMenu(); back(); }
static void m_fwd(void) { GotoFirstMenu(); forward(); }
static void m_home(void) { GotoFirstMenu(); home(); }
static void m_search(void) { GotoFirstMenu(); sedit(1); }
static void m_simple(void) { GotoFirstMenu(); simple(); }
static void m_marks(void) { GotoFirstMenu(); go_ours(MARKS_URL); }
static void m_mark(void) { GotoFirstMenu(); mark(); }
static void m_dark(void) { GotoFirstMenu(); dark(); }
static void m_always(void) { GotoFirstMenu(); nav(NV_ALWTOG); }

/*---------------------------------------------------------------- input */

static void press(void)
{
    unsigned int x = mouseXPos, y = mouseYPosW, l, a;
    if (mouseData & 0x80)
        return;
    if (pview) {                        /* (the view left; the toolbar's buttons then work; V473: not
                                           from the canvas, its pointer's place not the toolbar's) */
        if (pdo(PC_PRESS) == 2 || y >= BODYY)
            return;
    }
#ifdef WEB_TEST
    CALL(bOvP, wt_press, 0);            /* ("WT PRESS x y": tests/web_play.c) */
#endif
    if (y >= TOOLY && y < BODYY) {
        x >>= 3;
        if (x >= FX && x < FX + FW) {
            if (!v_edit)
                edit(1);                /* (the first click: the address chosen whole, typing replaces it) */
            else
                fresh = 0;              /* (a second: the cursor at its end) */
            field();
            return;
        }
        if (x >= 58 && x < 74) {
            if (!v_sedit)
                sedit(1);
            else
                sfresh = 0;
            return;
        }
        if (v_edit)
            edit(0);
        if (v_sedit)
            sedit(0);
        if (x >= 1 && x < 4)
            back();
        else if (x >= 4 && x < 7)
            forward();
        else if (x >= 7 && x < 10) {
            if (pbusy && pdo(PC_STOP))
                ;
            else if (fbusy)
                f_cancel();
            else
                reload();
        } else if (x >= 10 && x < 13)
            home();
        else if (x >= 54 && x < 57)
            simple();
        else if (x >= 75 && x < 78)
            mark();
        return;
    }
    if (y < TOOLY) {
        if (y >= 19 && y <= 28 && x >= 626 && x <= 635)
            quit();
        return;
    }
    if (y >= BODYY + SHOWN * 8)
        return;
    if (v_panel && x < SBX * 8) {       /* (V465: the panel's buttons; elsewhere it closes) */
        nv_a = x;
        nv_k = y >> 3;
        x = cs(CS_PHIT);
        if (x)
            pact(x);
        else
            pclose();
        return;
    }
    if (v_edit)
        edit(0);
    if (v_sedit)
        sedit(0);
    if (v_marks) {
        nv_a = x;
        nv_k = y >> 3;
        if (mk(MK_HIT))
            go_url();
        return;
    }
    if (x >= SBX * 8) {
        a = thumb();
        if (y < BODYY + 16)
            dragging = 2;
        else if (y >= BODYY + SHOWN * 8 - 16)
            dragging = 3;
        else if (y < a)
            scroll_by(-PAGE);
        else if (y > tb)
            scroll_by(PAGE);
        else {
            grab = y - a;
            dragging = 1;
        }
        return;
    }
    l = d_hit(x, y);
    if (l == 0xFFFE) {                  /* (a picture: V394) */
        nv_a = d_off;
        if (pdo(PC_CLICK) == 2)
            follow(nv_a - 1);
        return;
    }
    if (l == NONE) {
        use(fld_find(d_off));
        return;
    }
    if (v_fld)
        setfocus(0, 0);
    if (l)
        follow(l - 1);
}

static void __fastcall__ key2(unsigned char k, unsigned char m);

static void key(void)
{
    key2(keyData, keyDataMods);
}

#ifdef WEB_TEST
/* (the test's) a key as if typed (t_mods: its modifiers) */
void __fastcall__ ui_key(unsigned char k)
{
    key2(k, t_mods);
}
#endif

static void __fastcall__ key2(unsigned char k, unsigned char m)
{
    if (pview && !(k == 11 && (m & 2))) {   /* (a picture's full view: its keys, V394) */
        nv_k = k;
        pdo(PC_KEY);
        return;
    }
    if (v_panel && k != 11 && !v_edit && !v_sedit) {  /* (V465: the panel's: Return tries again, Esc closes it) */
        if (k == 13) {
            pact(1);
            return;
        }
        pclose();
        if (k == KEY_ESC)
            return;
    }
    if (k == KEY_F1 && !(m & 2)) {      /* (V464) the help (V520: not Ctrl + A, its code) */
        go_ours("veranda:Help");
        return;
    }
    if (m & 2) {
        switch (k) {
        case 12: edit(1); break;
        case 18: reload(); break;
        case 11: dark(); break;
        case 5: sedit(1); break;
        case 6: find_open(); break;
        case 7: find(); break;
        case 2: go_ours(MARKS_URL); break;
        case 4: mark(); break;
        case 15: simple(); break;
        case 17: if (!(m & KEYM_ARROW)) quit(); break;     /* (V520; the kernel's MenuKey first) */
        }
        return;
    }
    if (v_edit) {
        field_key(k);
        return;
    }
    if (v_sedit) {
        search_key(k);
        return;
    }
    if (v_find && !(m & KEYM_ARROW)) {
        find_key(k);
        return;
    }
    if (v_fld) {                        /* (a field focused) */
        fld_get(v_fld - 1);
        if (k == KEY_TAB)
            tab(m & 1 ? -1 : 1);
        else if (k == KEY_ESC)
            setfocus(0, 0);
        else if (FL.k == 'T' && (m & KEYM_ARROW) && (k == KEY_LEFT || k == KEY_RIGHT))
            ;
        else if (FL.k == 'T' && !(m & KEYM_ARROW)) {
            if (k == 13)
                submit(v_fld - 1);
            else {
                nv_a = v_fld - 1;
                nv_k = k;
                if (nav(NV_TYPE))
                    fdraw(v_fld);
            }
        } else if (k == 13 || (k == ' ' && FL.k != 'T'))
            use(v_fld - 1);
        else
            goto keys;
        return;
    }
keys:
    if (m & KEYM_ARROW) {
        switch (k) {
        case KEY_LEFT: back(); break;
        case KEY_RIGHT: forward(); break;
        case KEY_UP: scroll_by(-LINE); break;
        case KEY_DOWN: scroll_by(LINE); break;
        }
        return;
    }
    if (k == KEY_TAB)
        tab(m & 1 ? -1 : 1);
    else if (k == 11)
        dark();                         /* (Ctrl+K) */
    else if (k == 13) {
        if (v_focus)
            follow(v_focus - 1);
    } else if (k == KEY_ESC) {
        rwait = 0;                      /* (V463: the refresh not followed) */
        if (pbusy && pdo(PC_STOP))
            ;
        else if (fbusy)
            f_cancel();
        else
            setfocus(0, 0);
    } else if (k > 32 && k < 127) {
        edit(1);
        field_key(k);
    } else
        switch (k) {
        case KEY_UP: scroll_by(-LINE); break;
        case KEY_DOWN: scroll_by(LINE); break;
        case KEY_PGUP: scroll_by(-PAGE); break;
        case KEY_PGDN: scroll_by(PAGE); break;
        case KEY_HOME: scroll_to(0); break;
        case KEY_END: scroll_to(30000); break;
        case 8: back(); break;
        }
}

/* (V473, pic.c's) the screen again after the full view's canvas (SetVideoMode
   640 x 480): tile mode, the palette, the menus, everything drawn */
void ui_again(void)
{
    dispBufferOn = ST_WR_FORE;
    ColorRect(0, 80, 0, 60, COLOR_TILES);
    tk(TK_TILES);
    c_palette();
    DoMenu((void *)&u_mbar, 0);
    c_all();
}

void ui_start(void)
{
    dispBufferOn = ST_WR_FORE;
    tkp.cb = 480;
    tkp.cx = 80;
    c_palette();
    cs(CS_LAYOUT);
    DoMenu((void *)&u_mbar, 0);
    og(OG_START);                       /* (its own page: the same reader as the web's) */
    v_top = upto = 0;
    where();
    strcpy(msg, "Type an address, or words to search for.");
    c_all();
    page();
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    RecoverVector = VR_FN(recover);
}

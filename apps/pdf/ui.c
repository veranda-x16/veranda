/* Veranda PDF on the X16: the window, the menus, the keys, opening a
   file (overlay 1, mapped for good as appBank; main() in main RAM;
   DECISIONS V555, stage 3 V593-V595).

   The window as View's (vrwin.h, Look 3 "Sunroom"): the menu bar, the
   title band (the file's name), the text, the scroll bar, the status bar
   ("Page n of m"). The menus: Veranda PDF (About, Quit), File (Open),
   Go (Contents, Find, Find again, Go to page, Next page, Previous page,
   First page, Last page); the kernel runs the keys they show (V520) but
   Ctrl Shift G, which key() runs. Opening: the SDK's Open box (vrchoose,
   overlay 2) or the shell's document (a double click on a .pdf: the info
   block's documents), at the page last read in it (alert.c's lp_get,
   overlay 13; lp_put as it closes); a PDF it cannot read is refused in a
   box (alert.c's alert_x) that says why: not a PDF, a password needed,
   an encryption not read, damaged, no pages, no text (pictures only, a
   scan). The contents (outl.c's ol_build, overlay 12) shown by disp.c.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <vrwin.h>
#include <vrchoose.h>
#include <vrprog.h>
#include <theme.h>
#include <string.h>
#include <stdlib.h>
#include "pdf.h"
#include "ui.h"

#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")

char docname[64];
static u8 bDlg;
#ifdef PDF_TEST
static u8 bOv7;
#endif
u8 ui_box;                              /* (the test build: a box is open) */

#ifdef PDF_TEST
void pdf_test(void), pdf_doc_end(void);
#define TLOG(s) LogText(s)
#else
#define TLOG(s)
#endif

static const struct vrwin win = { 0, 2, 80, 58, 0, 2, 0 };

static void title(void)
{
    vr_win_title(&win, docname[0] ? docname : "Veranda PDF");
}

/*---------------------------------------------------------------
  opening
 ---------------------------------------------------------------*/
static void close_doc(void)
{
    if (cp) {                           /* (V595) the page read now, remembered */
        kobj = cur;
        dbank = bOv13;
        door(lp_put);
    }
    toc = 0;
    if (fh)
        FClose(fh);
    fh = 0;
    docname[0] = 0;
    cp = 0;
    npages = 0;
    nlines = 0;
    cache_clear();
}

#define R_NOOPEN 10
#define R_NOTEXT 11

static void FASTCALL refuse(u8 e)
{
#ifdef PDF_TEST
    strcpy(line, "PDF REFUSED ");
    utoa(e, line + strlen(line), 10);
    LogText(line);
#endif
    vr_busy(0);
    ui_box = 1;
    oarg = e;                           /* (V594: the box and its texts in overlay 9) */
    dbank = bOv13;
    door(alert_x);
    ui_box = 0;
    close_doc();
    title();
    blank();
    page_status();
}

void FASTCALL open_doc(const char *name)
{
    u8 e;
    u16 k;
    struct pc *p;
    close_doc();
    strcpy(docname, name);
    title();
    blank();
    strcpy(fname, name);
    fh = vr_fopen(fname, 'r');
    if (!fh) {
        refuse(R_NOOPEN);
        return;
    }
    file_size();
    status("Reading the PDF ...");
    vr_busy(1);
    e = doc_open_x();
    if (e) {
        refuse(e);
        return;
    }
    /* no text on the first pages (up to 8): pictures only */
    for (k = 0; k < npages && k < 8; ++k) {
        if (k) {
            strcpy(line, "Reading page ");
            utoa(k + 1, line + strlen(line), 10);
            strcat(line, " ...");
            status(line);
        }
        p = get_page(k);
        if (p->chars || (p->note & LN_CID))
            break;
    }
    if (k == npages || k == 8) {
        refuse(R_NOTEXT);
        return;
    }
    vr_busy(0);
#ifdef PDF_TEST
    strcpy(line, "PDF OPEN ");
    strcat(line, docname);
    strcat(line, " PAGES ");
    utoa(npages, line + strlen(line), 10);
    if (repaired)
        strcat(line, " REPAIRED");
    LogText(line);
#endif
    kobj = 0;                           /* (V595) the page last read in it */
    dbank = bOv13;
    door(lp_get);
    cur = 0;
    show_page(kobj < npages ? kobj : 0, 0);
}

/* (main RAM: the Open box runs with its own bank mapped, not overlay 1's) */
#pragma rodata-name (push, "RODATA")
static const char ptypes[] = "PDF documents:PDF";
static const char ptitle[] = "Open a PDF";
#pragma rodata-name (pop)
static char pick[VRF_NAME + 1];

#pragma code-name (push, "CODE")
static unsigned char file_dlg(void)
{
    unsigned char r, b = RAMBANK;
    vr_file_types = ptypes;
    RAMBANK = bDlg;
    r = vr_file(VRF_OPEN, ptitle, pick);
    RAMBANK = b;
    return r;
}
#pragma code-name (pop)

void choose(void)
{
    if (file_dlg())
        open_doc(pick);
    else
        page_status();
}

/*---------------------------------------------------------------
  the boxes: Find, Go to page
 ---------------------------------------------------------------*/
struct box3 {                   /* text, an input through r5, OK, CANCEL */
    unsigned char pos;
    unsigned char t1, x1, y1; const char *s1;
    unsigned char t2, x2, y2, reg2, max2;
    unsigned char ok, okx, oky;
    unsigned char cn, cnx, cny;
    unsigned char end;
};
/* (the boxes' tables in main RAM: the kernel reads them while its own
   bank is mapped) */
#pragma rodata-name (push, "RODATA")
static const char t_findc[] = "Find:";
static const struct box3 findBox = {
    DEF_DB_POS | 1,
    DBTXTSTR, TXT_LN_X, TXT_LN_1_Y, t_findc,
    DBGETSTRING, TXT_LN_X, TXT_LN_2_Y, 0x0C, 24,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};
static char gtext[48];
static char gnum[8];
static const struct box3 gotoBox = {
    DEF_DB_POS | 1,
    DBTXTSTR, TXT_LN_X, TXT_LN_1_Y, gtext,
    DBGETSTRING, TXT_LN_X, TXT_LN_2_Y, 0x0C, 5,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};
#pragma rodata-name (pop)

/* (V693) the box's answer: OK, or Return in its field (the kernel's
   DBGETSTRING, as in Veranda Edit); Return closed the box unsearched */
static u8 box_ok(u8 r)
{
    return r == OK || r == DBGETSTRING;
}

static void do_find(void)
{
    if (toc)
        show_page(cur, 0);              /* (from the contents: the page being read) */
    vr_busy(1);
    if (find_next()) {
        vr_busy(0);
        strcpy(line, "\"");
        strcat(line, pat);
        strcat(line, "\" on page ");
        utoa(cur + 1, line + strlen(line), 10);
        status(line);
#ifdef PDF_TEST
        LogText(line);
#endif
    } else {
        vr_busy(0);
        Beep();
        strcpy(line, "\"");
        strcat(line, pat);
        strcat(line, "\" is not in this PDF.");
        status(line);
#ifdef PDF_TEST
        LogText(line);
#endif
    }
}

void m_find(void)
{
    GotoFirstMenu();
    if (!cp)
        return;
    r5 = (unsigned int)pat;
    ui_box = 1;
    if (!box_ok(DoDlgBox((void *)&findBox)) || !pat[0]) {
        ui_box = 0;
        draw_text();
        return;
    }
    ui_box = 0;
    mlen = 0;
    do_find();
}

void m_again(void)
{
    GotoFirstMenu();
    if (cp && pat[0])
        do_find();
}

static void goto_box(void)
{
    u16 k;
    if (!cp)
        return;
    strcpy(gtext, "Go to page (1 - ");
    utoa(npages, gtext + strlen(gtext), 10);
    strcat(gtext, "):");
    gnum[0] = 0;
    r5 = (unsigned int)gnum;
    ui_box = 1;
    if (!box_ok(DoDlgBox((void *)&gotoBox)) || !gnum[0]) {
        ui_box = 0;
        draw_text();
        return;
    }
    ui_box = 0;
    k = atoi(gnum);
    if (k < 1 || k > npages) {
        Beep();
        draw_text();
        strcpy(line, "There is no page ");
        strcat(line, gnum);
        strcat(line, ".");
        status(line);
        return;
    }
    show_page(k - 1, 0);
}

void m_goto(void)
{
    GotoFirstMenu();
    goto_box();
}

/* (V593) the contents: the outline's items, read each time */
static void contents(void)
{
    u8 n;
    if (!cp || toc)
        return;
    status("Reading the contents ...");
    vr_busy(1);
    dbank = bOv12;
    n = door(ol_build);
    vr_busy(0);
    if (!n) {
        status("This PDF has no contents (no bookmarks).");
        return;
    }
    toc_show();
}

void m_toc(void)
{
    GotoFirstMenu();
    contents();
}

#ifdef PDF_TEST
/* (tests/pdf_play.c's calls, through its door: their arguments here) */
char *t_name;
u16 t_k;
int t_at;
void t_open(void)
{
    open_doc(t_name);
}
void t_show(void)
{
    show_page(t_k, 0);
}
void t_go(void)
{
    go_line(t_at);
}
void t_find(void)
{
    mlen = 0;
    do_find();
}
void t_again(void)
{
    do_find();
}
void t_later(void)
{
    appMain = 0;
    goto_box();
}
void t_toc(void)
{
    contents();
    t_at = toc ? (int)nlines : 0;        /* (toc is overlay 1's: the test reads t_at) */
}
void t_tkey(void)
{
    toc_key((u8)t_k);
}
#endif

/*---------------------------------------------------------------
  the menus
 ---------------------------------------------------------------*/
struct item { const char *text; unsigned char type; void *p; };
struct menu1 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[1]; };
struct menu2 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[2]; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };
struct menu8 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[8]; };

static void m_about(void), m_quit(void), m_open(void), m_next(void), m_prev(void), m_first(void), m_last(void);

/* (the menus' texts in main RAM: the kernel draws the bar again with
   whatever bank is mapped then) */
#pragma rodata-name (push, "RODATA")
/* (named, not literals: cc65 puts a file's literals in the last
   segment named, OVL1RO) */
static const char m_t1[] = "About Veranda PDF";
static const char m_t2[] = "\x1f" "Quit\tCtrl Q";
static const char m_t3[] = "Open...\tCtrl O";
static const char m_t4[] = "\x1f" "Find...\tCtrl F";
static const char m_t14[] = "Contents...\tCtrl T";
static const char m_t5[] = "Find again\tCtrl G";
static const char m_t6[] = "\x1f" "Go to page...\tCtrl Shift G";
static const char m_t7[] = "Next page\tCtrl Right";
static const char m_t8[] = "Previous page\tCtrl Left";
static const char m_t9[] = "First page\tHome";
static const char m_t10[] = "Last page\tEnd";
static const char m_t11[] = "Veranda PDF";
static const char m_t12[] = "File";
static const char m_t13[] = "Go";
static struct menu2 mpdf = { 15, 15 + 2 * 14, 0, 0, VERTICAL | 2, {
    { m_t1, MENU_ACTION, m_about }, { m_t2, MENU_ACTION, m_quit } } };
static struct menu1 mfile = { 15, 15 + 1 * 14, 0, 0, VERTICAL | 1, {
    { m_t3, MENU_ACTION, m_open } } };
static struct menu8 mgo = { 15, 15 + 8 * 14, 0, 0, VERTICAL | 8, {
    { m_t14, MENU_ACTION, m_toc },
    { m_t4, MENU_ACTION, m_find }, { m_t5, MENU_ACTION, m_again },
    { m_t6, MENU_ACTION, m_goto },
    { m_t7, MENU_ACTION, m_next }, { m_t8, MENU_ACTION, m_prev },
    { m_t9, MENU_ACTION, m_first }, { m_t10, MENU_ACTION, m_last } } };
static struct menu3 mbar = { 0, 14, 0, 200, HORIZONTAL | UN_CONSTRAINED | 3, {
    { m_t11, SUB_MENU, &mpdf }, { m_t12, SUB_MENU, &mfile }, { m_t13, SUB_MENU, &mgo } } };
#pragma rodata-name (pop)

static void m_about(void)
{
    GotoFirstMenu();
    status("Veranda PDF 1.2: the text of PDF files, reflowed. MIT licence");
}

static void m_open(void)
{
    GotoFirstMenu();
    choose();
}

static void m_quit(void)
{
    GotoFirstMenu();
    close_doc();
    EnterDeskTop();
}

static void m_next(void)
{
    GotoFirstMenu();
    if (cp && cur + 1 < npages)
        show_page(cur + 1, 0);
}

static void m_prev(void)
{
    GotoFirstMenu();
    if (cp && cur)
        show_page(cur - 1, 0);
}

static void m_first(void)
{
    GotoFirstMenu();
    if (cp)
        show_page(0, 0);
}

static void m_last(void)
{
    GotoFirstMenu();
    if (cp)
        show_page(npages - 1, 1);
}

/* the scroll bar: its arrows a line, its track a screen */
static struct vrscroll sb = { 78, 4, 54, 1 };
static void press(void)
{
    u8 h;
    if ((mouseData & 0x80) || !cp)
        return;
    if (toc && mouseXPos < 8 * TCOLS && mouseYPosW >= AREAY && mouseYPosW < AREAY + 8 * ROWS) {
        toc_click((u8)((unsigned)(mouseYPosW - AREAY) >> 3));     /* (V593) a click on an item: its page */
        return;
    }
    sb.first = top;
    sb.shown = ROWS;
    sb.total = nlines;
    h = vr_scroll_hit(&sb, mouseXPos, mouseYPosW);
    if (h == VS_BACK) go_line((int)top - 1);
    else if (h == VS_FWD) go_line(top + 1);
    else if (h == VS_PGBACK) go_line((int)top - (ROWS - 1));
    else if (h == VS_PGFWD) go_line(top + ROWS - 1);
}

static void onkey(void)
{
    u8 k = keyData, m = keyDataMods;
    if ((m & 3) == 3 && (k == 'g' || k == 'G' || k == 7)) {
        goto_box();                     /* Ctrl Shift G */
        return;
    }
    if ((m & (2 | KEYM_ARROW)) == 2)
        return;                         /* (V520) Ctrl + a letter: the menus' (the kernel's) */
    if (toc && !(m & 2)) {
        toc_key(k);                     /* (V593) the contents' keys */
        return;
    }
    if (k == KEY_ESC) {
        choose();
        return;
    }
    if (!cp)
        return;
    if (m & 2) {                        /* Ctrl + an arrow: a page */
        if (k == KEY_RIGHT) m_next();
        else if (k == KEY_LEFT) m_prev();
        else if (k == KEY_PGDN) m_next();
        else if (k == KEY_PGUP) m_prev();
        return;
    }
    if (k == KEY_DOWN) go_line(top + 1);
    else if (k == KEY_UP) go_line((int)top - 1);
    else if (k == KEY_PGDN || k == ' ') go_line(top + ROWS - 1);
    else if (k == KEY_PGUP) go_line((int)top - (ROWS - 1));
    else if (k == KEY_HOME) m_first();
    else if (k == KEY_END) m_last();
    else if (k == KEY_RIGHT) m_next();
    else if (k == KEY_LEFT && (m & KEYM_ARROW)) m_prev();
}

/* each list's width: its widest item (a key 24 pixels after its text) + 16 */
static void menu_widths(void)
{
    static struct item *const its[3] = { mpdf.i, mfile.i, mgo.i };
    static unsigned int *const rights[3] = { &mpdf.right, &mfile.right, &mgo.right };
    static const unsigned char ns[3] = { 2, 1, 8 };
    unsigned char i, j;
    unsigned int w, t, mx;
    const char *s;
    UseFont(FONT_UI);
    for (i = 0; i < 3; ++i) {
        for (mx = 0, j = 0; j < ns[i]; ++j) {
            s = its[i][j].text;
            w = t = 0;
            if (*s == 0x1F)
                ++s;
            for (; *s; ++s)
                if (*s == '\t') {
                    t = w + 24;
                    w = 0;
                } else
                    w += GetCharWidth(*s);
            if (t + w > mx)
                mx = t + w;
        }
        *rights[i] = mx + 16;
    }
    UseSystemFont();
}

static void frame(void)
{
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    WRectangle(0, 0, 639, 15);
    vr_win(&win, "Veranda PDF");
    menu_widths();
    theme_menus();
    DoMenu((void *)&mbar, 0);
}

/*---------------------------------------------------------------
  the start (main RAM)
 ---------------------------------------------------------------*/
#pragma code-name ("CODE")
int main(void)
{
    unsigned char opts = r0L, n, d;
    LoadOverlay(1, 0);                  /* (overlay 1: mapped for good, as appBank) */
    appBank = r1L;
    LoadOverlay(2, 0);                  /* the Open box (vrchoose) */
    bDlg = r1L;
    LoadOverlay(3, 0);                  /* inflate */
    bOv3 = r1L;
    LoadOverlay(4, 0);                  /* the objects */
    bOv4 = r1L;
    LoadOverlay(5, 0);                  /* the fonts */
    bOv5 = r1L;
    LoadOverlay(6, 0);                  /* the content streams' operators */
    bOv6 = r1L;
    LoadOverlay(8, 0);                  /* the CMaps */
    bOv8 = r1L;
    LoadOverlay(9, 0);                  /* the filters */
    bOv9 = r1L;
    LoadOverlay(10, 0);                 /* the cross-reference tables, the page tree */
    bOv10 = r1L;
    LoadOverlay(11, 0);                 /* the security handler */
    bOv11 = r1L;
    LoadOverlay(12, 0);                 /* the contents */
    bOv12 = r1L;
    LoadOverlay(13, 0);                 /* a refusal's box, the pages last read */
    bOv13 = r1L;
#ifdef PDF_TEST
    LoadOverlay(7, 0);                  /* the test */
    bOv7 = r1L;
#endif
    RAMBANK = appBank;
    font_load8();
    frame();
    keyVector = VR_FN(onkey);
    otherPressVec = VR_FN(press);
    d = BankAlloc(1);                   /* (a bank kept for the Open box's list) */
    bPl = BankAlloc(2);
    bFm = BankAlloc(2);
    bLs = BankAlloc(1);
    bOt = BankAlloc(6);                 /* (the objects' offsets: a repair's table, else a cache) */
    bSc = BankAlloc(SCSIZE >> 13);      /* (the streams kept decoded: object streams, CMaps) */
    bCt = BankAlloc(NCT >> 2);          /* (the Type0 fonts' tables) */
    for (n = 32; n >= 4; n -= 4)        /* the pages' text: up to 256 KB */
        if ((bPool = BankAlloc(n)) != 0)
            break;
    if (d)
        BankFree(d);
    if (!bPl || !bFm || !bLs || !bOt || !bSc || !bCt || !bPool) {
        status("Not enough memory (RAM banks).");
        return 0;
    }
    nPool = n;
    psize = (u32)(n - 1) << 13;         /* (V593: the last bank the contents') */
    if (curDirName[0] != '/') {
        strcpy((char *)curDirName, "/");
        ChDir("/");
    } else
        ChDir((char *)curDirName);
    LogText("PDF RUNNING");
#ifdef PDF_TEST
    strcpy(line, "PDF POOL ");
    utoa(n, line + 9, 10);
    LogText(line);
#endif
#ifdef PDF_TEST
    if (!(opts & ST_LD_DATA)) {
        RAMBANK = bOv7;
        pdf_test();
        RAMBANK = appBank;
        return 0;
    }
#endif
    if (opts & ST_LD_DATA) {            /* the shell's document (its whole name: V82) */
        strcpy(line, (char *)dataLongName);
#ifdef PDF_TEST
        {
            static char m[90];
            strcpy(m, "PDF DOC ");
            strcat(m, line);
            LogText(m);
        }
#endif
        open_doc(line);
#ifdef PDF_TEST
        RAMBANK = bOv7;
        pdf_doc_end();
#endif
        return 0;
    }
    choose();
    return 0;
}

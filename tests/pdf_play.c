/* gate pdf (DECISIONS V556): Veranda PDF's test build (apps/pdf, make
   test: PDF_TEST), its code in overlay 7 (the doors into overlay 1 in
   main RAM). PDF.TST in the folder names the session:
     main     each file PDFTEST.LST names (a line each) opened in turn:
              its pages' text into PDFOUT.TXT ("=== page n of m" before
              each page, the set's bytes: tools/gate_pdf.sh compares it
              with pdfhost's), its first page's screen into Sn.RAW (n its
              place in the list), the time to open it and to read every
              page ("PDF TIME OPEN name cycles", "PDF TIME ALL ..."); a
              refusal's box answered with Return (tests/term_play.s
              presses it); then on write-letter.pdf: page 2 (Ctrl Right),
              Down, Page Down past the page's end, Find "kraków" (case
              and Polish letters) in polish.pdf, Find again: NAV*.RAW;
              (stage 3, V596) the contents of outline.pdf (TOC1.TXT: the
              lines and pages as pdfhost -T writes them, TOC1.RAW its
              screen; Down, Down, Return: "PDF TOC WENT TO PAGE 3"), of
              rc4x.pdf (TOC2.TXT) and of plain.pdf (none: TOC3.TXT);
              book.pdf left at page 7 and opened again there ("PDF
              REOPENED AT PAGE 7"), then at page 1 (forgotten: 1)
     goto     write-letter.pdf, then Go to page with "5" typed: the
              emulator stops in the box (the screenshot)
     refuse   encrypted.pdf: the emulator stops in the box
     shot     the file SHOT.LST names, then the keys SHOT.KEY holds (d
              Down, n Page Down, r the next page, t the contents, v an
              item down in them), then a dump
   Each session ends with "PDF DONE" and dump.bin (the screen).
   The snapshots: as tests/view_play.c's (the foreground's 480 rows, the
   cards' colours, palette entries 0 and 1).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <stdlib.h>
#include "../apps/pdf/pdf.h"
#include "../apps/pdf/ui.h"

void __fastcall__ term_play(const unsigned int *script);
void term_dump(void);
extern u8 ui_box;
extern char *t_name;
extern u16 t_k;
extern int t_at;
void t_open(void), t_show(void), t_go(void), t_find(void), t_again(void), m_goto(void), t_later(void);
void t_toc(void), t_tkey(void);

#define F_KEY  0x8000
#define F_WAIT 0x1000
#define F_END  0x2000

/*---------------------------------------------------------------
  main RAM: the door into overlay 1 (appBank)
 ---------------------------------------------------------------*/
static void FASTCALL door1(void (*f)(void))
{
    u8 s = RAMBANK;
    RAMBANK = appBank;
    f();
    RAMBANK = s;
}

/* (main RAM: ReadRow's row, the script, the names given to the kernel
   and to overlay 1; initialised, so DATA: cc65 puts a file's statics
   without a value in the last BSS segment named, OVL7BSS) */
static unsigned char wrow[80] = { 0 };
static unsigned int scr[3 * 12] = { 0 };
/* (V596: here, not in overlay 7's rodata: term_play.s reads a script in the
   interrupt, whatever bank is mapped then; there a page's reading could
   see another bank's bytes as the script) */
static unsigned int stop[3] = { 0xFFFF, 0xFFFF, 0 };
static char kname[64] = { 0 };

#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma bss-name ("OVL7BSS")

static char *FASTCALL kn(const char *s)
{
    strcpy(kname, s);
    return kname;
}

static u8 FASTCALL kopen(const char *s, u8 mode)
{
    return FOpen(kn(s), mode);
}

static char msg[80];
static u8 ns;

static void S(unsigned int f, unsigned int x, unsigned int y)
{
    scr[ns++] = f;
    scr[ns++] = x;
    scr[ns++] = y;
}

static void play(void)
{
    S(0xFFFF, 0xFFFF, 0);
    term_play(scr);
    ns = 0;
}

static void snap(const char *name)
{
    unsigned char h, x, y, i;
    unsigned int r;
    h = kopen(name, 'w');
    if (h < 2) {
        LogText("PDF SNAP FAILED");
        return;
    }
    dispBufferOn = ST_WR_FORE;
    for (r = 0; r < 480; ++r) {
        ReadRow(wrow, 0, 80, r);
        FWrite(h, wrow, 80);
    }
    for (y = 0; y < 60; ++y) {
        for (x = 0; x < 80; ++x)
            wrow[x] = GetCardColor(x, y);
        FWrite(h, wrow, 80);
    }
    asm("sei");
    *(volatile unsigned char *)0x9F25 &= 0xFE;
    *(volatile unsigned char *)0x9F20 = 0x00;
    *(volatile unsigned char *)0x9F21 = 0xFA;
    *(volatile unsigned char *)0x9F22 = 0x11;
    for (i = 0; i < 4; ++i)
        wrow[i] = *(volatile unsigned char *)0x9F23;
    asm("cli");
    FWrite(h, wrow, 4);
    FClose(h);
}

/* the emulator's cycle counter (a read of $9FB8 latches it) since the last
   clock0(), in hexadecimal after "PDF TIME what name " */
static void clock0(void)
{
    *(volatile unsigned char *)0x9FB8 = 0;
}

static u32 tpages;                      /* (the pages' own time: get_page's cycles, summed) */
static u32 cnow(void)
{
    u32 v;
    unsigned char *c = (unsigned char *)&v;
    c[0] = *(volatile unsigned char *)0x9FB8;
    c[1] = *(volatile unsigned char *)0x9FB9;
    c[2] = *(volatile unsigned char *)0x9FBA;
    c[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}

static u32 tval;
static void ctime(const char *what, const char *name)
{
    unsigned char c[4], i, n;
    *(u32 *)c = tval ? tval : cnow();
    tval = 0;
    strcpy(msg, "PDF TIME ");
    strcat(msg, what);
    strcat(msg, " ");
    strcat(msg, name);
    strcat(msg, " ");
    n = strlen(msg);
    for (i = 4; i-- > 0;) {
        msg[n++] = "0123456789ABCDEF"[c[i] >> 4];
        msg[n++] = "0123456789ABCDEF"[c[i] & 15];
    }
    msg[n] = 0;
    LogText(msg);
}

/* a line of a text file into msg (0: none) */
static u8 rline(u8 h)
{
    u8 n = 0, c;
    for (;;) {
        if (FRead(h, &c, 1) != 1)
            break;
        if (c == '\n')
            break;
        if (c != '\r' && n < 60)
            msg[n++] = c;
    }
    msg[n] = 0;
    return n;
}

static u8 out;

static void FASTCALL wr(const char *s)
{
    u8 n = strlen(s);
    memcpy(wrow, s, n);
    FWrite(out, wrow, n);
}

#ifdef PDF_PROF
/* (V587) the cycles of each part since the last: "PDF PROF n a0 .. a7" in hex (n 0: the open) */
static void FASTCALL prof_log(u16 n)
{
    static char pl[90];
    u8 j;
    strcpy(pl, "PDF PROF ");
    utoa(n, pl + strlen(pl), 10);
    for (j = 0; j < 8; ++j) {
        strcat(pl, " ");
        ultoa(prof[j], pl + strlen(pl), 16);
    }
    LogText(pl);
    memset(prof, 0, sizeof prof);
}
#endif

/* every page's text into PDFOUT.TXT */
static void dump_text(void)
{
    u16 k, i, n;
    struct pc *e;
    static char hd[90];
    for (k = 0; k < npages; ++k) {
#ifdef PDF_PROF
        memset(prof, 0, sizeof prof);
#endif
        {
            u32 t0 = cnow();
            e = get_page(k);
            tpages += cnow() - t0;
        }
#ifdef PDF_PROF
        prof_log(k + 1);
#endif
        strcpy(hd, "=== page ");
        utoa(k + 1, hd + strlen(hd), 10);
        strcat(hd, " of ");
        utoa(npages, hd + strlen(hd), 10);
        strcat(hd, "\n");
        wr(hd);
        for (i = 0; i < e->len; i += n) {
            n = e->len - i > 80 ? 80 : e->len - i;
            {
                u16 j;
                for (j = 0; j < n; ++j)
                    wrow[j] = pb(e->off + i + j);
            }
            FWrite(out, wrow, n);
        }
    }
}

static void where(void)
{
    strcpy(msg, "PDF AT PAGE ");
    utoa(cur + 1, msg + strlen(msg), 10);
    strcat(msg, " LINE ");
    utoa(top, msg + strlen(msg), 10);
    LogText(msg);
}

static void FASTCALL open1(const char *name)
{
    t_name = kn(name);
    door1(t_open);
}

/* (V596) the contents of the file open: shown, their lines and pages
   into the file f (as pdfhost -T writes them), "PDF TOC n" */
static void FASTCALL toc_dump(const char *f)
{
    u16 i, n;
    u16 v;
    door1(t_toc);
    strcpy(msg, "PDF TOC ");
    utoa(t_at, msg + strlen(msg), 10);  /* (the items: toc is overlay 1's, not readable here) */
    LogText(msg);
    out = kopen(f, 'w');
    for (i = 0; t_at && i < ol_len; i += n) {
        n = ol_len - i > 80 ? 80 : ol_len - i;
        pcopy(psize + 512 + i, wrow, n);
        FWrite(out, wrow, n);
    }
    wr("PAGES");
    for (i = 0; i < (u16)t_at; ++i) {
        pcopy(psize + 2 * i, (u8 *)&v, 2);
        strcpy(msg, " ");
        utoa(v == 0xFFFF ? 0 : v + 1, msg + 1, 10);
        wr(msg);
    }
    wr("\n");
    FClose(out);
}

static void FASTCALL tkey(u8 k)
{
    t_k = k;
    door1(t_tkey);
}

static void FASTCALL atpage(const char *what)
{
    strcpy(msg, what);
    utoa(cur + 1, msg + strlen(msg), 10);
    LogText(msg);
}

static void main_session(void)
{
    u8 h, n = 0;
    static char names[24][20];
    static char sn[8];
    u8 i;
    h = kopen("PDFTEST.LST", 'r');
    if (h < 2) {
        LogText("PDF NO LIST");
        return;
    }
    while (n < 24 && rline(h))
        strcpy(names[n++], msg);
    FClose(h);
    out = kopen("PDFOUT.TXT", 'w');
    for (i = 0; i < n; ++i) {
        /* a box (a refusal) is answered with Return */
        S(0, (unsigned int)&ui_box, F_WAIT);
        S(20, 13, F_KEY);
        play();
        strcpy(msg, "PDF FILE ");
        strcat(msg, names[i]);
        LogText(msg);
        wr("##### ");
        wr(names[i]);
        wr("\n");
        clock0();
        open1(names[i]);
        ctime("OPEN", names[i]);
#ifdef PDF_PROF
        prof_log(0);
#endif
        term_play(stop);
        if (!cp) {
            wr("REFUSED\n");
            continue;
        }
        strcpy(sn, "S");
        utoa(i + 1, sn + 1, 10);
        strcat(sn, ".RAW");
        snap(sn);
        clock0();
        dump_text();
        ctime("ALL", names[i]);
        tval = tpages ? tpages : 1;     /* "PDF TIME PAGES name": the pages read (not the first: open's), no writing */
        tpages = 0;
        ctime("PAGES", names[i]);
    }
    FClose(out);
    /* moving about in write-letter.pdf: page 2, Down, Page Down twice
       (each screen's page and first line logged: "PDF AT PAGE p LINE t") */
    open1("write-letter.pdf");
    t_k = 1;
    clock0();
    door1(t_show);
    ctime("TURN", "write-letter.pdf");     /* (the page read before: its wrapping and drawing only) */
    where();
    snap("NAV1.RAW");
    t_at = top + 1;
    door1(t_go);
    where();
    snap("NAV2.RAW");
    t_at = top + ROWS - 1;
    door1(t_go);
    t_at = top + ROWS - 1;
    door1(t_go);
    where();
    snap("NAV3.RAW");
    open1("polish.pdf");
    strcpy(pat, "krak\xF3w");          /* (kraków: case ignored) */
    door1(t_find);
    snap("FIND1.RAW");
    open1("book.pdf");
    strcpy(pat, "chapter 3");
    door1(t_find);
    strcpy(msg, "PDF FOUND ON PAGE ");
    utoa(cur + 1, msg + strlen(msg), 10);
    LogText(msg);
    door1(t_again);
    strcpy(msg, "PDF FOUND ON PAGE ");
    utoa(cur + 1, msg + strlen(msg), 10);
    LogText(msg);
    snap("FIND2.RAW");
    /* (V596) the contents: outline.pdf's (its screen; Down twice and
       Return go to the third item's page), rc4x.pdf's (encrypted titles,
       named destinations) */
    open1("outline.pdf");
    toc_dump("TOC1.TXT");
    snap("TOC1.RAW");
    tkey(KEY_DOWN);
    tkey(KEY_DOWN);
    tkey(13);
    atpage("PDF TOC WENT TO PAGE ");
    open1("rc4x.pdf");
    toc_dump("TOC2.TXT");
    open1("plain.pdf");
    toc_dump("TOC3.TXT");               /* (none) */
    /* the page last read: book.pdf left at page 7, opened again there */
    open1("book.pdf");
    t_k = 6;
    door1(t_show);
    open1("plain.pdf");
    open1("book.pdf");
    atpage("PDF REOPENED AT PAGE ");
    t_k = 0;                            /* (page 1: forgotten) */
    door1(t_show);
    open1("plain.pdf");
    open1("book.pdf");
    atpage("PDF REOPENED AT PAGE ");
}

/* (V587) the C stack's deepest use ($8500-$87FF: its bottom 512 bytes
   filled with a mark at the start, the first byte changed found at the
   end): "PDF STACK n" */
static void stack_fill(void)
{
    memset((void *)0x8500, 0xA5, 0x200);
}

static void stack_used(void)
{
    u16 a;
    for (a = 0x8500; a < 0x8700 && *(u8 *)a == 0xA5; ++a)
        ;
    strcpy(msg, "PDF STACK ");
    utoa(0x8800 - a, msg + strlen(msg), 10);
    LogText(msg);
}

void pdf_test(void)
{
    u8 h;
    static char sess[16];
    stack_fill();
    sess[0] = 0;
    ChDir(kn("/"));                     /* (the files: in the top folder) */
    strcpy((char *)curDirName, "/");
    h = kopen("PDF.TST", 'r');
    if (h >= 2) {
        rline(h);
        strcpy(sess, msg);
        FClose(h);
    }
    strcpy(msg, "PDF SESSION ");
    strcat(msg, sess);
    LogText(msg);
    if (!strcmp(sess, "goto")) {
        open1("write-letter.pdf");
        S(0, (unsigned int)&ui_box, F_WAIT);
        S(20, '5', F_KEY);
        S(40, 0, F_END);
        play();
        appMain = (unsigned int)t_later;    /* (the box from the main loop, once: main() returns first) */
        return;
    } else if (!strcmp(sess, "refuse")) {
        S(0, (unsigned int)&ui_box, F_WAIT);
        S(30, 0, F_END);
        play();
        open1("encrypted.pdf");
    } else if (!strcmp(sess, "shot")) {
        h = kopen("SHOT.LST", 'r');
        if (h >= 2) {
            rline(h);
            FClose(h);
            strcpy(sess, msg);
            open1(sess);
        }
        h = kopen("SHOT.KEY", 'r');
        if (h >= 2) {
            rline(h);
            FClose(h);
            for (h = 0; msg[h]; ++h) {
                if (msg[h] == 't') {    /* (V596) the contents; v: an item down */
                    door1(t_toc);
                    continue;
                }
                if (msg[h] == 'v') {
                    tkey(KEY_DOWN);
                    continue;
                }
                if (msg[h] == 'd')
                    t_at = top + 1;
                else if (msg[h] == 'n')
                    t_at = top + ROWS - 1;
                else {
                    t_k = cur + 1;
                    door1(t_show);
                    continue;
                }
                door1(t_go);
            }
        }
    } else
        main_session();
    stack_used();
    LogText("PDF DONE");
    term_dump();
}

/* (started by the shell with a document) its first page's screen */
void pdf_doc_end(void)
{
    snap("DOC.RAW");
    LogText("PDF DONE");
    term_dump();
}

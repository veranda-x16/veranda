/* Veranda Console (DECISIONS V404): the keys, the line being typed (after
   the prompt, wrapped over the rows it needs), the history (the last 32
   lines, a bank), Tab's completion of file and folder names, the feed
   (text pasted, a script's lines, the start file: each line typed as if
   by the keys), the jobs' keys, the start and the menus.

   MIT licence (LICENSE). */
#include <string.h>
#include <scrap.h>
#include <theme.h>
#include "con.h"

char ln[LMAX + 2];
unsigned char ln_n, ln_c;
unsigned char busy, feed_b, echo_on = 1, ask;
static char saved[LMAX + 2];
static unsigned char plen, drawn, started, tabs;
static unsigned int feed_at, feed_n;
static unsigned char hist_b, hist_n, hist_h, hist_i;
static unsigned char feed_script;       /* the feed is a script's (ECHO OFF ends with it) */
extern unsigned char nolog;             /* (scr.c: the test build's log) */

/*---------------------------------------------------------------
  the line
 ---------------------------------------------------------------*/
void prompt(void)
{
    scr_endl();
    anc_y = ccy;
    scr_puts(cwd);
    scr_puts("> ");
    plen = ccol;
    ln_n = ln_c = 0;
    ln[0] = 0;
    drawn = 0;
    hist_i = 0;
    cur_on = 1;
    line_draw();
}

/* the line from its first row again; the cursor's place; ccy, ccol at
   its end */
void line_draw(void)
{
    unsigned char i, ey, ex;
    unsigned int p;
    nolog = 1;
    ccy = anc_y;
    ccol = plen;
    for (i = 0; i < ln_n; ++i)
        scr_put(ln[i]);
    ey = ccy;
    ex = ccol;
    for (; i < drawn; ++i)
        scr_put(' ');
    drawn = ln_n;
    ccy = ey;
    ccol = ex;
    p = plen + ln_c;
    cur_y = anc_y + (unsigned char)(p / W);
    cur_x = (unsigned char)(p % W);
    if (cur_y >= H) {                   /* (the cursor past the last row: one more) */
        ccy = H - 1;
        ccol = W;
        scr_nl();
        cur_y = H - 1;
        ccy = ey - 1;
        ccol = ex;
    }
    nolog = 0;
    scr_show();
}

static void ins(unsigned char c)
{
    if (ln_n >= LMAX)
        return;
    memmove(ln + ln_c + 1, ln + ln_c, ln_n - ln_c);
    ln[ln_c++] = c;
    ln[++ln_n] = 0;
}

static void del(void)
{
    if (ln_c >= ln_n)
        return;
    memmove(ln + ln_c, ln + ln_c + 1, ln_n - ln_c);
    --ln_n;
}

/* the line ends: Return */
static void hist_add(void);
static void enter(void)
{
    static char run[LMAX + 2];
    ccy = anc_y;
    ccol = plen;
    nolog = 1;
    {
        unsigned char i;
        for (i = 0; i < ln_n; ++i)
            scr_put(ln[i]);
    }
    nolog = 0;
    cur_on = 0;
    scr_nl();
    hist_add();
    strcpy(run, ln);
    tabs = 0;
    run_line(run);
    if (!running && !busy && !ask)
        prompt();
    else
        scr_show();
}

/*---------------------------------------------------------------
  the history: 32 slots of 256 bytes in hist_b, [length][text]
 ---------------------------------------------------------------*/
void hist_init(void)
{
    hist_b = BankAlloc(1);
}

static void hist_add(void)
{
    unsigned char last;
    if (!hist_b || !ln_n || *skipb(ln) == 0)
        return;
    if (hist_n) {
        last = (hist_h - 1) & 31;
        RAMBANK = hist_b;
        if (*(unsigned char *)(0xA000 + last * 256) == ln_n && !memcmp((void *)(0xA001 + last * 256), ln, ln_n)) {
            RAMBANK = appBank;
            return;
        }
    }
    RAMBANK = hist_b;
    *(unsigned char *)(0xA000 + hist_h * 256) = ln_n;
    memcpy((void *)(0xA001 + hist_h * 256), ln, ln_n);
    RAMBANK = appBank;
    hist_h = (hist_h + 1) & 31;
    if (hist_n < 32)
        ++hist_n;
}

static void hist_get(void)
{
    unsigned char s = (hist_h - hist_i) & 31;
    RAMBANK = hist_b;
    ln_n = *(unsigned char *)(0xA000 + s * 256);
    memcpy(ln, (void *)(0xA001 + s * 256), ln_n);
    RAMBANK = appBank;
    ln[ln_n] = 0;
    ln_c = ln_n;
}

static void hist_move(signed char d)
{
    if (d < 0) {                        /* Up: older */
        if (hist_i >= hist_n)
            return;
        if (!hist_i)
            strcpy(saved, ln);
        ++hist_i;
        hist_get();
    } else {
        if (!hist_i)
            return;
        if (!--hist_i) {
            strcpy(ln, saved);
            ln_n = ln_c = strlen(ln);
        } else
            hist_get();
    }
    line_draw();
}

/*---------------------------------------------------------------
  Tab: the name being typed completed from the folder's entries
 ---------------------------------------------------------------*/
static unsigned char lc(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c | 0x20 : c;
}

static void complete(void)
{
    unsigned char ws, i, q = 0, n = 0, cl = 0, isdir = 0, slash = 0xFF, pl, k;
    char *pre;
    for (i = 0; i < ln_c; ++i)
        if (ln[i] == '"')
            q ^= 1;
    for (ws = ln_c; ws; --ws) {
        if (q ? ln[ws - 1] == '"' : ln[ws - 1] == ' ')
            break;
    }
    /* t2: the word so far; its folder part */
    pl = ln_c - ws;
    if (pl > PATHMAX)
        return;
    memcpy(t2, ln + ws, pl);
    t2[pl] = 0;
    for (i = 0; i < pl; ++i)
        if (t2[i] == '/')
            slash = i;
    pre = t2;
    if (slash != 0xFF) {
        pre = t2 + slash + 1;
        t2[slash] = 0;
        if (ChDir(slash ? t2 : "/")) {
            t2[slash] = '/';
            cd_to(cwd);
            return;
        }
        t2[slash] = '/';
    }
    pl = strlen(pre);
    if (tabs == 1) {                    /* a second Tab: the names that fit */
        scr_endl();
        k = 0;
    }
    if (!DirOpen("*")) {
        while (!DirNext(de)) {
            char *nm = (char *)de + 3;
            if (nm[0] == '.' && (!nm[1] || (nm[1] == '.' && !nm[2])))
                continue;
            for (i = 0; i < pl && lc(nm[i]) == lc(pre[i]); ++i)
                ;
            if (i < pl)
                continue;
            if (tabs == 1) {
                if (ccol && ccol + strlen(nm) + 2 > W)
                    scr_nl();
                scr_puts(nm);
                if (de[0] == 'D')
                    scr_put('/');
                scr_puts("  ");
                continue;
            }
            if (!n++) {
                strcpy(t1, nm);
                cl = strlen(t1);
                isdir = de[0] == 'D';
            } else {
                for (i = 0; i < cl && lc(t1[i]) == lc(nm[i]); ++i)
                    ;
                cl = i;
            }
        }
    }
    cd_to(cwd);
    if (tabs == 1) {
        tabs = 0;
        scr_endl();
        anc_y = ccy;
        scr_puts(cwd);
        scr_puts("> ");
        drawn = 0;
        line_draw();
        return;
    }
    if (!n)
        return;
    t1[cl] = 0;
    /* a name with blanks outside quotes: one opened before the word */
    if (!q && strchr(t1, ' ')) {
        ln_c = ws;
        ins('"');
        ++ws;
        q = 1;
    }
    ln_c = ws + (pre - t2);
    for (i = 0; i < pl; ++i)
        del();
    for (i = 0; i < cl; ++i)
        ins(t1[i]);
    if (n == 1) {
        if (isdir)
            ins('/');
        else if (q)
            ins('"');
        tabs = 0;
    } else
        tabs = cl == pl ? 1 : 0;
    line_draw();
}

/*---------------------------------------------------------------
  the feed: a bank of text typed line by line (paste, scripts)
 ---------------------------------------------------------------*/
void feed_text(unsigned char b, unsigned int n)
{
    feed_stop();
    feed_b = b;
    feed_at = 0;
    feed_n = n;
    feed_script = 0;
}

void feed_stop(void)
{
    if (feed_b)
        BankFree(feed_b);
    feed_b = 0;
    if (feed_script)
        echo_on = 1;
    feed_script = 0;
}

void feed_script_on(void)
{
    feed_script = 1;
}

static void feed_step(void)
{
    unsigned char c;
    while (feed_at < feed_n) {
        RAMBANK = feed_b;
        c = *(unsigned char *)(0xA000 + feed_at);
        RAMBANK = appBank;
        ++feed_at;
        if (c == 10 && feed_at >= 2) {  /* CR LF: one end */
            RAMBANK = feed_b;
            c = *(unsigned char *)(0xA000 + feed_at - 2);
            RAMBANK = appBank;
            if (c == 13)
                continue;
            c = 10;
        }
        if (c == 13 || c == 10) {
            if (!echo_on && feed_script) {
                /* (ECHO OFF: the line runs without its prompt) */
                static char run[LMAX + 2];
                ccy = anc_y;
                ccol = 0;
                nolog = 1;
                {
                    unsigned char i;
                    for (i = 0; i < plen + ln_n && i < W; ++i)
                        scr_put(' ');
                }
                nolog = 0;
                ccy = anc_y;
                ccol = 0;
                cur_on = 0;
                strcpy(run, ln);
                run_line(run);
                if (!running && !busy && !ask)
                    prompt();
            } else
                enter();
            return;
        }
        if (c == 9)
            c = ' ';
        if (c >= 32 && c != 127)
            ins(c);
    }
    feed_stop();
    if (ln_n)
        line_draw();
}

/*---------------------------------------------------------------
  the keys
 ---------------------------------------------------------------*/
void m_copy(void);
void m_paste(void);
static void cancel(void)
{
    feed_stop();
    ccy = anc_y;
    ccol = plen;
    {
        unsigned char i;
        nolog = 1;
        for (i = 0; i < ln_n; ++i)
            scr_put(ln[i]);
        nolog = 0;
    }
    scr_puts("^C");
    cur_on = 0;
    scr_nl();
    prompt();
}

void con_key(void)
{
    unsigned char k = keyData, m = keyDataMods, ctrl = m & 2;
    if (running)
        return;
    if (ask) {                          /* a question: Y or N */
        ask = 0;
        dos_answer(k == 'y' || k == 'Y');
        if (!busy && !running)
            prompt();
        return;
    }
    if (busy) {                         /* a job's keys: Ctrl+C or Esc stops it, MORE goes on */
        if ((ctrl && k == 3) || k == KEY_ESC || k == KEY_STOP || k == 'q' || k == 'Q') {
            job_stop();
            feed_stop();
            if (!busy)
                prompt();
        } else
            job_key();
        return;
    }
    if (vofs && !(k == KEY_PGUP || k == KEY_PGDN || ((m & KEYM_ARROW) && (k == KEY_UP || k == KEY_DOWN)) || k == KEY_END || (ctrl && k == 3)))
        scr_view(0);
    if (sel_on && !(ctrl && k == 3)) {
        sel_on = 0;
        if (vofs)
            scr_view(0);
        else
            scr_all();
    }
    if (m & KEYM_ARROW) {
        if (vofs && (k == KEY_UP || k == KEY_DOWN)) {
            scr_view(k == KEY_UP ? 1 : -1);
            return;
        }
        switch (k) {
        case KEY_LEFT:
            if (ln_c)
                --ln_c;
            break;
        case KEY_RIGHT:
            if (ln_c < ln_n)
                ++ln_c;
            break;
        case KEY_UP:
            hist_move(-1);
            return;
        case KEY_DOWN:
            hist_move(1);
            return;
        }
        tabs = 0;
        line_draw();
        return;
    }
    if (ctrl && k >= 1 && k <= 26) {
        switch (k + 0x60) {
        case 'c':
            if (sel_on)
                m_copy();
            else
                cancel();
            return;
        case 'v':
            m_paste();
            return;
        case 'l':
            m_cls();
            return;
        case 'q':
            m_quit();
            return;
        case 'r':
            m_run();
            return;
        case 'a':
            ln_c = 0;
            break;
        case 'e':
            ln_c = ln_n;
            break;
        case 'u':
            ln_n = ln_c = 0;
            ln[0] = 0;
            break;
        default:
            return;
        }
        line_draw();
        return;
    }
    if (k != KEY_TAB)
        tabs = 0;
    switch (k) {
    case KEY_HOME:
        ln_c = 0;
        break;
    case KEY_END:
        if (vofs) {
            scr_view(0);
            return;
        }
        ln_c = ln_n;
        break;
    case KEY_PGUP:
        scr_view(H - 2);
        return;
    case KEY_PGDN:
        scr_view(-(H - 2));
        return;
    case 8:
        if (!ln_c)
            return;
        --ln_c;
        del();
        break;
    case KEY_DELETE:
        del();
        break;
    case CR:
    case 0x8D:
        enter();
        return;
    case KEY_TAB:
        complete();
        if (tabs == 1 && ln_c != ln_n)
            tabs = 0;
        return;
    case KEY_ESC:
        ln_n = ln_c = 0;
        ln[0] = 0;
        break;
    case KEY_F1:
        strcpy(ln, "HELP");
        ln_n = ln_c = 4;
        line_draw();
        enter();
        return;
    default:
        if ((k >= 32 && k < 127) || (k >= 0xA0 && !(m & 4)))
            ins(k);
        else
            return;
    }
    line_draw();
}

/*---------------------------------------------------------------
  the main loop's pass; the start; the runtime's answer
 ---------------------------------------------------------------*/
unsigned char quit_req;
void con_tick(void)
{
    signed char w;
    edit_idle = 1;
    if (quit_req)
        EnterDeskTop();
    scr_drag();
    if (mouseWheel) {
        w = (signed char)mouseWheel;
        mouseWheel = 0;
        if (!running && !busy)
            scr_view(w * 3);
    }
    if (running)
        return;
    if (busy) {
        job_step();
        if (!busy && !ask && !running)
            prompt();
        return;
    }
    if (ask)
        return;
    if (feed_b)
        feed_step();
#ifdef IDE_TEST
    if (test_log) {
        con_log(test_log);
        test_log = 0;
    }
#endif
}

static const char start_file[] = "AUTOEXEC.BAT";
static void con_start(void)
{
    unsigned char opts = ide_opts;
    con_sb = BankAlloc(1);
    con_sbp = (unsigned char *)0xA000;
    con_sv[0] = BankAlloc(1);
    con_sv[1] = BankAlloc(1);
    if (con_sv[0]) {
        RAMBANK = con_sv[0];
        *(unsigned int *)0xA000 = 0;
        RAMBANK = appBank;
    }
    hist_init();
    bas_init();
    longNames = LONG_NAMES;
    /* the folder: a document's (a .BAT double-clicked), else the
       working folder (V71: /DOCUMENTS from the system's folders) */
    if (!(opts & ST_LD_DATA) && (!curDirName[0] || !curDirName[1] || !memcmp((char *)curDirName, "/VERANDA", 8)))
        strcpy((char *)curDirName, VR_DOCSDIR);
    if (cd_to((char *)curDirName))
        cd_to("/");
    scr_cls();
    scr_window();
    scr_line("Veranda Console 1.0: VeraBASIC and DOS commands.");
    scr_line("Type HELP for the commands, BASIC lines run at once (PRINT 2+2).");
    if (opts & ST_LD_DATA) {
        strcpy(t1, (char *)dataLongName);
        if (is_ext(t1, ".BAT")) {
            prompt();
            strcpy(ln, t1);
            ln_n = ln_c = strlen(ln);
            line_draw();
            enter();
            return;
        }
    }
    prompt();
    /* the start file, AUTOEXEC.BAT in /DOCUMENTS, typed as a script */
    if (!(opts & ST_LD_DATA)) {
        unsigned char h = FOpen((char *)start_file, 'r');
        if (h >= 2 && h <= 9 && dosStatus < 20) {
            FClose(h);
            strcpy(ln, start_file);
            ln_n = ln_c = strlen(ln);
            line_draw();
            enter();
        }
    }
}

/* the keys typed while a line ran and the runtime did not read (its
   queue, kq): typed ahead into the next line */
extern unsigned char kq[32], kqh, kqt;
void typeahead(void)
{
    unsigned char k;
    while (kqh != kqt && !running && !busy && !ask) {
        k = kq[kqh];
        kqh = (kqh + 1) & 31;
        if (k == CR) {
            enter();
            continue;
        }
        if ((k >= 32 && k < 127) || k >= 0xA0)
            ins(k);
        else if (k == 8 && ln_c) {
            --ln_c;
            del();
        }
        line_draw();
    }
}

unsigned char scr_kept;                 /* (main.c's ide_back: 1 the console's screen as it was) */
void con_back(void)
{
    scr_kept = ide_req;
    ide_req = IR_NONE;
    if (!started) {
        started = 1;
        con_start();
        return;
    }
    bas_back();
}

/*---------------------------------------------------------------
  the menus' actions
 ---------------------------------------------------------------*/
struct msgbox {
    unsigned char pos;
    unsigned char t1, x1, y1; const char *s1;
    unsigned char t2, x2, y2; const char *s2;
    unsigned char ok, okx, oky;
    unsigned char end;
};
static struct msgbox box = { DEF_DB_POS | 1,
    DBTXTSTR, TXT_LN_X, TXT_LN_1_Y, 0, DBTXTSTR, TXT_LN_X, TXT_LN_2_Y, 0,
    OK, DBI_X_2, DBI_Y_2, 0 };

void __fastcall__ message2(const char *a, const char *b)
{
    box.s1 = a;
    box.s2 = b;
    DoDlgBox((void *)&box);
}

/* a question of three lines, OK and Cancel (the texts copied below $A000:
   a bank may ask): 1 for OK */
struct qbox {
    unsigned char pos, w;
    unsigned char t1, x1, y1; const char *s1;
    unsigned char t2, x2, y2; const char *s2;
    unsigned char t3, x3, y3; const char *s3;
    unsigned char ok, okx, oky;
    unsigned char cn, cnx, cny;
    unsigned char end;
};
static char qa[48], qb[48], qc[48];
static struct qbox qbox = {
    DEF_DB_POS | DB_WIDTH | 1, 0,
    DBTXTSTR, TXT_LN_X, TXT_LN_1_Y, qa,
    DBTXTSTR, TXT_LN_X, TXT_LN_2_Y, qb,
    DBTXTSTR, TXT_LN_X, TXT_LN_3_Y, qc,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};
unsigned char __fastcall__ ask_box(const char *a, const char *b, const char *c)
{
    strncpy(qa, a, 47);
    strncpy(qb, b, 47);
    strncpy(qc, c, 47);
    return DoDlgBox((void *)&qbox) == OK;
}

void m_about(void)
{
    GotoFirstMenu();
    message2("Veranda Console 1.0", "VeraBASIC and DOS commands (MIT licence).");
}

/* a command from a menu: typed, as if by the keys */
static void typed(const char *s)
{
    GotoFirstMenu();
    if (running || busy || ask)
        return;
    if (vofs)
        scr_view(0);
    strcpy(ln, s);
    ln_n = ln_c = strlen(ln);
    line_draw();
    enter();
}

void m_help(void) { typed("HELP"); }
void m_run(void) { typed("RUN"); }
void m_list(void) { typed("LIST"); }
void m_new(void) { typed("NEW"); }
void m_quit(void)
{
    GotoFirstMenu();
    EnterDeskTop();
}

void m_cls(void)
{
    GotoFirstMenu();
    if (running || busy)
        return;
    scr_cls();
    vofs = 0;
    prompt();
}

void m_copy(void)
{
    GotoFirstMenu();
    scr_copy();
    if (!vofs && !busy && !running)
        line_draw();
}

/* the Text Scrap typed in (its lines run one after the other) */
void m_paste(void)
{
    unsigned char b;
    unsigned int n;
    GotoFirstMenu();
    if (running || busy || ask)
        return;
    if (vofs)
        scr_view(0);
    b = BankAlloc(1);
    if (!b)
        return;
    RAMBANK = b;
    n = scrap_get_text((char *)0xA000, 8191);
    RAMBANK = appBank;
    if (!n) {
        BankFree(b);
        return;
    }
    feed_text(b, n);
    feed_step();
}

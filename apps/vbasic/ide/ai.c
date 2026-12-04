/* VeraBASIC, the editor: B_AI, AI help (DECISIONS V600): the Ask menu's
   Fix or change my program... (V680), Write a program..., Explain the error.

   The editor does no network work and keeps no sign-in: Veranda Ask
   does, with the sign-in or API key the user set up there, through the
   request files of docs/AIREQ.md (V199; V600: the action "custom", the
   editor's own message and system prompt). The editor writes in
   /VERANDA/.SYSTEM:
     AI.SYS     what VeraBASIC is (aitext.c's ai_sys, B_AIT): the system prompt
     AI.IN      the message: the task, the program (Fix: the selection or
                the whole text; Explain: the error, or the break with its
                call stack, watches and variables as the debugger's pane
                has them, and TRON's last lines), 8,192 characters of
                program at most
     AI.REQ     AIREQ 1, action custom, title, answer code (Fix, Write),
                back VeraBASIC
     START.REQ  /VERANDA/APPS/AI/Veranda Ask
   and goes aside (TaskCtl TASK_ASIDE): the desktop starts Veranda Ask,
   which shows the message, sends it only on Send, shows the answer as it
   comes, then Use this, Try again, Cancel, and brings VeraBASIC back.
   asideVector (keys.c's ai_aside) marks that it went; back, ide_tick
   calls ai_back: AI.RES, then AI.OUT (Fix, Write: the answer's code
   block, ISO-8859-16, CR at each line's end) made the editor's text
   (Latin-1, LF; the letters Latin-1 has not as their plain letter) and
   put in place of the program or the selection (Fix), at the cursor or
   in place of the selected description (Write), as one undo step: Edit >
   Undo takes it back; Explain's answer (and an answer with no code
   block) as a help page (AIHELP.HLP in /VERANDA/.SYSTEM, help.c's
   HF_ASK).

   This bank is at $A000 while its code runs: names and buffers the
   kernel reads are main RAM's (ide.h's scratch); nothing here passes its
   own tables to another bank.

   MIT licence (LICENSE). */
#include <string.h>
#include <vrpath.h>
#include "ide.h"
#include "dbgshare.h"

#define FN   ide_msgb                   /* a file's name (main RAM; a box's second line otherwise) */
#define OB   IDE_OUT                    /* a line being written (main RAM, IDE_OUTN) */
#define PMAX 8192                       /* the program's characters at most */
#define DMAX 2048                       /* a selected description's */

/* (B11BSS: set before each use) */
static unsigned char act, nob, ah;
#define lo ai_st.lo                     /* (V673: in LOW, kept while Check runs) */
#define hi ai_st.hi
#define sent_len ai_st.sent_len
#define from_sel ai_st.from_sel         /* Write: the selection was the description */
#define tries ai_st.tries               /* answers checked so far for this request */
#define ins0 ai_st.ins0                 /* Ask's program's lines in the text */
#define ins1 ai_st.ins1
static unsigned long eline;             /* Explain: the line (from 1) */
static char res[48];                    /* AI.RES's result line */
static unsigned int eln;               /* (V673) the error's line in Ask's program */
static char emsg[100];                  /* (V673) the error's words */

/* the letters as the other set has them (Latin-1 <-> ISO-8859-16, $A0-$FF;
   one not there: its plain letter, else ?) */
static const unsigned char to16[96] = {
    0xA0, 0x3F, 0x63, 0x4C, 0x3F, 0x59, 0x7C, 0xA7, 0x3F, 0xA9, 0x61, 0xAB, 0x2D, 0xAD, 0x3F, 0x3F,
    0xB0, 0xB1, 0x32, 0x33, 0x3F, 0x75, 0xB6, 0xB7, 0x3F, 0x31, 0x6F, 0xBB, 0x3F, 0x3F, 0x3F, 0x3F,
    0xC0, 0xC1, 0xC2, 0x41, 0xC4, 0x41, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
    0x44, 0x4E, 0xD2, 0xD3, 0xD4, 0x4F, 0xD6, 0x78, 0x4F, 0xD9, 0xDA, 0xDB, 0xDC, 0x59, 0x54, 0xDF,
    0xE0, 0xE1, 0xE2, 0x61, 0xE4, 0x61, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF,
    0x64, 0x6E, 0xF2, 0xF3, 0xF4, 0x6F, 0xF6, 0x2F, 0x6F, 0xF9, 0xFA, 0xFB, 0xFC, 0x79, 0x74, 0xFF };
static const unsigned char tol1[96] = {
    0xA0, 0x41, 0x61, 0x4C, 0x45, 0x3F, 0x53, 0xA7, 0x73, 0xA9, 0x53, 0xAB, 0x5A, 0xAD, 0x7A, 0x5A,
    0xB0, 0xB1, 0x43, 0x6C, 0x5A, 0x3F, 0xB6, 0xB7, 0x7A, 0x63, 0x73, 0xBB, 0x3F, 0x3F, 0x59, 0x7A,
    0xC0, 0xC1, 0xC2, 0x41, 0xC4, 0x43, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
    0x44, 0x4E, 0xD2, 0xD3, 0xD4, 0x4F, 0xD6, 0x53, 0x55, 0xD9, 0xDA, 0xDB, 0xDC, 0x45, 0x54, 0xDF,
    0xE0, 0xE1, 0xE2, 0x61, 0xE4, 0x63, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF,
    0x64, 0x6E, 0xF2, 0xF3, 0xF4, 0x6F, 0xF6, 0x73, 0x75, 0xF9, 0xFA, 0xFB, 0xFC, 0x65, 0x74, 0xFF };

/* (the bank's first bytes, ide.cfg's B11HDR: "VA" and LOW's routines as
   linked, which aiload.c's ai_up compares with its own before it runs any) */
#pragma rodata-name (push, "B11HDR")
const void *const ai_hdr[6] = { (void *)0x4156, message, xcall, ide_fread, ed_insert, view_status_msg };
#pragma rodata-name (pop)

/* the texts: B_AIT's (aitext.c), copied out a piece at a time (ide_bget) */
extern const char t_fix[], t_write[], t_expl[], t_retry[];
static const char *const titles[3] = { "Fix or change my program", "Write a program", "Explain the error" };

/*---------------------------------------------------------------
  files in /VERANDA/.SYSTEM
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ fo(const char *name, unsigned char mode)
{
    unsigned char h;
    strcpy(FN, name);
    vr_cd(VR_DATA);
    h = FOpen(FN, mode);
    if (h < 2 || h > 4)
        return 0;
    if (mode == 'r' && dosStatus >= 20) {
        FClose(h);                      /* (CMDR-DOS opens a file that is not there) */
        return 0;
    }
    return h;
}

static void __fastcall__ del(const char *name)
{
    strcpy(FN, name);
    vr_cd(VR_DATA);
    FDelete(FN);
}

/* OB's nob bytes out to ah */
static void flush(void)
{
    if (nob)
        FWrite(ah, OB, nob);
    nob = 0;
}

static void __fastcall__ pc(unsigned char c)
{
    OB[nob++] = c;
    if (nob == 248)
        flush();
}

static void __fastcall__ ps(const char *s)
{
    while (*s)
        pc(*s++);
}

static void __fastcall__ pn(unsigned long n)
{
    char b[12];
    *tk_put_ul(b, n) = 0;
    ps(b);
}

/* a B_AIT text (aitext.c) to its 0, a piece at a time (ide_bget: not
   across $C000) */
static void __fastcall__ pt(const char *s)
{
    unsigned char i, n;
    flush();
    for (;;) {
        n = (unsigned int)s > 0xBF80 ? (unsigned char)(0xC000 - (unsigned int)s) : 128;
        bg_bank = ide_banks[B_AIT];
        bg_at = (void *)s;
        bg_to = OB;
        bg_n = n;
        ide_bget();
        for (i = 0; i < n && OB[i]; ++i)
            ;
        nob = i;
        flush();
        if (i < n || (unsigned int)(s += n) >= 0xC000)
            return;
    }
}

/* (V670) AI.SYS: VBASICAI.BIN's third part (B_AIT's ai_copysys) */
static unsigned char copy_sys(void)
{
    XCALL(B_AIT, ai_copysys);
    return AIS[3];
}

/* a file of one text (fromt: B_AIT's, else this bank's or main RAM's) */
static unsigned char __fastcall__ put_file(const char *name, const char *s, unsigned char fromt)
{
    ah = fo(name, 'w');
    if (!ah)
        return 0;
    nob = 0;
    if (fromt)
        pt(s);
    else
        ps(s);
    flush();
    return !FClose(ah);
}

/* the editor's text [a, b) into the open file: Latin-1 made ISO-8859-16
   (TAB two blanks, $80-$9F left out) */
static void __fastcall__ put_text(unsigned long a, unsigned long b)
{
    unsigned int k, i;
    unsigned char c;
    flush();
    while (a < b) {
        k = b - a > 256 ? 256 : (unsigned int)(b - a);
        gb_a = a;
        gb_n = k;
        gb_lp = iobuf;
        gb_read();
        for (i = 0; i < k; ++i) {
            c = iobuf[i];
            if (c == 9) {
                pc(' ');
                c = ' ';
            } else if (c >= 0xA0)
                c = to16[c - 0xA0];
            else if (c >= 0x80 || (c < 32 && c != 10))
                continue;
            pc(c);
        }
        a += k;
    }
}

/*---------------------------------------------------------------
  the request
 ---------------------------------------------------------------*/
/* the line start at or before p; the line end (its LF's place) at or after p */
static unsigned long __fastcall__ lstart(unsigned long p)
{
    gb_a = p;
    gb_line_start();
    return gb_a;
}

static unsigned long __fastcall__ lend(unsigned long p)
{
    while (p < gb_len && tx_get(p) != 10)
        ++p;
    return p;
}

/* the program's place: [lo, hi) (Explain: PMAX characters around the
   line, when it is longer) */
static void around(void)
{
    unsigned long p;
    lo = 0;
    hi = gb_len;
    if (hi <= PMAX)
        return;
    gb_a = 0;
    gb_n = eline > 1 ? eline - 1 : 0;
    gb_fwd_lines();
    p = gb_a;
    lo = p > PMAX / 2 ? lstart(p - PMAX / 2) : 0;
    hi = lo + PMAX < gb_len ? lstart(lo + PMAX) : gb_len;
}

static void lines_of(void)
{
    gb_a = 0;
    gb_b = lo;
    gb_count();
    pn(gb_r + 1);
    ps(" to ");
    gb_b = hi;
    gb_count();
    pn(gb_r + (hi == gb_len));
}

/* AI.IN: the message */
static unsigned char put_in(void)
{
    ah = fo("AI.IN", 'w');
    if (!ah)
        return 0;
    nob = 0;
    if (act == 0)
        pt(t_fix);
    else if (act == 1) {
        pt(t_write);
        if (from_sel) {
            put_text(lo, hi);
            ps("\n");
        }
    } else {
        pt(t_expl);
        flush();
        ai_h = ah;
        XCALL(B_AIT, ai_dbg);           /* what happened (into ai_h: this file) */
    }
    if (act != 1) {
        ps("\nThe program");
        if (docname[0]) {
            ps(" (");
            ps(docname);
            ps(")");
        }
        if (lo || hi < gb_len) {
            ps(", lines ");
            lines_of();
            ps(act ? " of it" : " (the part chosen)");
        }
        ps(":\n```basic\n");
        put_text(lo, hi);
        if (hi && tx_get(hi - 1) != 10)
            pc(10);
        ps("```\n");
        if (!act)
            ps("\nWhat to change (optional):\n");  /* (V680: Ask adds what is typed in its field) */
    }
    flush();
    return !FClose(ah);
}

static unsigned char put_req(void)
{
    ah = fo("AI.REQ", 'w');
    if (!ah)
        return 0;
    nob = 0;
    ps("AIREQ 1\r\naction custom\r\ntitle ");
    ps(titles[act]);
    if (tries) {                        /* (V673) a retry: sent and used with no click */
        ps(" (try ");
        pn(tries + 1);
        ps(" of 3)\r\nauto");
    }
    if (act == 1 && !from_sel && !tries)
        ps("\r\ninput");                /* (V676: the description typed in Ask's field) */
    if (!act && !tries)
        ps("\r\ninput optional");       /* (V680: what to change, typed in Ask's field, or nothing) */
    ps(act < 2 ? "\r\nanswer code\r\n" : "\r\n");
    ps("back VeraBASIC\r\n");
    flush();
    return !FClose(ah);
}

static const char err_none[] = "Nothing to explain yet";

/* the request written (its message by m), then aside to Veranda Ask */
static void __fastcall__ send(unsigned char (*m)(void))
{
    unsigned char n;
    n = copy_sys() && m() && put_req() && put_file("START.REQ", "/VERANDA/APPS/AI/Veranda Ask\r\n", 0);
    doc_dir();
    if (!n) {
        del("AI.SYS");
        del("AI.IN");
        del("AI.REQ");
        doc_dir();
        message("Cannot write the request for Veranda Ask", "(in /VERANDA/.SYSTEM; VBASICAI.BIN in HELP).");
        return;
    }
    ide_log("IDE AI ASK ");
    ide_log(titles[act]);
    ide_logn(" ", tries);
    ide_log("\n");
    ai_wait = 0x40 | act;
    asideVector = (unsigned int)ai_aside;  /* (B_VIEW's: the kernel calls it with appBank mapped) */
    TaskCtl(TASK_ASIDE, 0, 0);
}

/* (B_CMD's do_ai*: the menu's) */
static void go(void)
{
    ai_wait = 0;
    from_sel = 0;
    lo = sel_lo();
    hi = sel_hi();
    if (act == 0) {                     /* Fix: the selection, else the whole text */
        if (lo == hi) {
            lo = 0;
            hi = gb_len;
        }
        if (hi == lo) {
            view_status_msg("There is no program to fix");
            return;
        }
        if (hi - lo > PMAX) {
            message("The program is too long for AI help: 8,192", "characters at most. Select a part to fix.");
            return;
        }
    } else if (act == 1) {              /* Write: the selection is the description, else a box */
        if (hi > lo) {
            from_sel = 1;
            if (hi - lo > DMAX) {
                message("The description is too long:", "2,048 characters at most.");
                return;
            }
        }                               /* (V676: else typed in Veranda Ask's field: "input") */
    } else {                            /* Explain: the error shown, or the break */
        if (dbg_paused)
            eline = stop_line;
        else if (err_line && (ai_last == IA_RTERR || ai_last == IA_ERR))
            eline = err_line;
        else {
            message(err_none, "(Run or check the program first.)");
            return;
        }
        around();
    }
    sent_len = gb_len;
    del("AI.OUT");
    del("AI.RES");
    tries = 0;
    view_status_msg("Asking Veranda Ask: send, then Use this");
    send(put_in);
}

static void __fastcall__ start(unsigned char a)
{
    menus_off();
    act = a;
    if (help_open)
        return;
    if (dbg_paused && a < 2) {
        view_status_msg("A program is stopped: Run > Stop ends it first");
        return;
    }
    go();
}

/* (V676, ide_tick's: ai_wait bit 4) a retry sent: after a pass of the
   editor's main loop, not from inside the one that brought the answer */
static unsigned char put_retry(void);

void ai_resend(void)
{
    act = ai_wait & 3;
    ai_wait = 0;
    send(put_retry);
}

/* the Ask menu's items (LOW's mn_ai: the item in ai_h) */
void ai_menu(void)
{
    start(ai_h);
}

/*---------------------------------------------------------------
  the answer
 ---------------------------------------------------------------*/
static void failed(void);
static void __fastcall__ put(unsigned char check);
static unsigned char lint(void);
/* AI.OUT made the editor's: CR (CR LF, LF) a line feed, ISO-8859-16 made
   Latin-1, TAB two blanks, other control characters left out; to the
   cursor (ins 1, one undo step with what was done before it), or into
   the open file ah (ins 0: a help page's lines, at most 76 columns, broken
   at a blank; "@" written "(at)"; nb: the lines) */
static unsigned int nl;
static unsigned char col, last;

static void __fastcall__ hc(unsigned char c)
{
    if (c == 10) {
        pc(10);
        ++nl;
        col = 0;
        return;
    }
    if (col >= 76) {
        pc(10);
        ++nl;
        col = 0;
        if (c == ' ')
            return;
    }
    if (c == '@') {
        ps("(at)");
        col += 4;
        return;
    }
    pc(c);
    ++col;
}

static unsigned char __fastcall__ take(unsigned char h, unsigned char ins)
{
    unsigned int k, i, n;
    unsigned char c, cr = 0, *o = iobuf + 256, full = 0;
    nl = col = 0;
    last = 10;
    for (;;) {
        k = FRead(h, iobuf, 128);
        for (i = n = 0; i < k; ++i) {
            c = iobuf[i];
            if (c == 10 && cr) {
                cr = 0;
                continue;
            }
            cr = c == 13;
            if (cr)
                c = 10;
            else if (c == 9) {
                o[n++] = ' ';
                c = ' ';
            } else if (c >= 0xA0)
                c = tol1[c - 0xA0];
            else if (c >= 0x80 || (c < 32 && c != 10))
                continue;
            o[n++] = c;
        }
        if (n) {
            last = o[n - 1];
            if (ins) {
                if (!full && ed_insert(o, n))
                    full = 1;
            } else
                for (i = 0; i < n && nl < 300; ++i)
                    hc(o[i]);
        }
        if (k < 128)
            break;
    }
    return full;
}

/* the answer as a help page: AIHELP.HLP's "= Ask's answer" */
static void show_page(unsigned char h, const char *what)
{
    ah = fo("AIHELP.HLP", 'w');
    if (ah) {
        nob = 0;
        ps("= Ask's answer\n");
        ps(what);
        ps("\n\n");
        take(h, 0);
        ps("\n");
        flush();
        FClose(ah);
    }
    doc_dir();
    strcpy(help_req, "Ask's answer");
    help_file = HF_ASK;
    XCALL(B_HELP, help_free);           /* (an older answer's copy) */
    XCALL(B_VIEW, view_off);
    XCALL(B_HELP, help_show);
}

/* a line feed at the cursor (from main RAM: ed_insert maps the text's banks) */
static void newline(void)
{
    OB[0] = 10;
    ed_insert(OB, 1);
}

static void log_text(void);

/* (V673) the lint (B_AIT's ailint.c) on AI.OUT, read twice: 1 clean, else
   eln and emsg */
static unsigned char lint(void)
{
    unsigned char i;
    for (i = 0; i < 2; ++i) {
        ai_h = fo("AI.OUT", 'r');
        if (!ai_h)
            return 1;
        AIS[2] = i;
        XCALL(B_AIT, ai_lint);
        FClose(ai_h);
    }
    doc_dir();
    eln = AIS[0] | AIS[1] << 8;
    if (!eln)
        return 1;
    strncpy(emsg, AIE, sizeof emsg - 1);
    ide_logn("IDE AI LINT ", eln);
    ide_log(" ");
    ide_log(emsg);
    ide_log("\n");
    return 0;
}

/* AI.OUT (all of it, or only its line `only`, from 1) into the open file ah */
static void __fastcall__ put_out(unsigned int only)
{
    unsigned char h, c;
    unsigned int k, i, l = 1;
    h = fo("AI.OUT", 'r');
    if (!h)
        return;
    do {
        k = FRead(h, iobuf, 256);
        for (i = 0; i < k; ++i) {
            c = iobuf[i];
            if (c == 13)
                ++l;
            if (!only || (l == only && c != 13))
                pc(c);
        }
    } while (k == 256);
    FClose(h);
}

/* the retry's message: the task, the error, its line, the program */
static unsigned char put_retry(void)
{
    ah = fo("AI.IN", 'w');
    if (!ah)
        return 0;
    nob = 0;
    pt(t_retry);
    ps("Check says, in line ");
    pn(eln);
    ps(" of it: ");
    ps(emsg);
    ps("\nThat line is: ");
    put_out(eln);
    ps("\n\nThe program:\n```basic\n");
    put_out(0);
    ps("\n```\n");
    flush();
    return !FClose(ah);
}

/* (V673) Ask's program did not pass: asked again (twice at most, with the
   error), then a box: put it in anyway, or not */
static void failed(void)
{
    char *p;
    if (++tries < 3) {
        p = tk_put_s((char *)IDE_REC + 64, "Ask's program has an error: asking again (");
        *tk_put_ul(p, tries + 1) = 0;
        strcat((char *)IDE_REC + 64, " of 3)");
        view_status_msg((char *)IDE_REC + 64);
        ai_wait = 0x10 | act;           /* (V676: sent at the next pass, ai_resend: the editor shown first) */
        return;
    }
    p = tk_put_s((char *)IDE_REC + 64, "Ask's program has an error in its line ");
    *tk_put_ul(p, eln) = 0;
    strcat((char *)IDE_REC + 64, ":");
    strcpy((char *)IDE_REC + 128, emsg);
    strcpy((char *)IDE_REC + 128 + 50, "... Put it in anyway?");
    if (strlen(emsg) < 50)
        strcat(strcpy((char *)IDE_REC + 128, emsg), " Put it in anyway?");
    if (yesno((char *)IDE_REC + 64, (char *)IDE_REC + 128))
        put(0);
    else
        view_status_msg("Ask's program not put in: nothing changed");
}

/* AI.OUT put in (Fix: in place of what was sent; Write: at the cursor or
   in place of the description), one undo step; check 1: then Check */
static void __fastcall__ put(unsigned char check)
{
    unsigned char h, k;
    h = fo("AI.OUT", 'r');
    if (!h)
        return;
    undo_step();
    if (act == 0 || from_sel) {         /* in place of what was sent */
        move_to(lo, 0);
        move_to(hi, 1);
        ed_delete_sel();
    } else if (cur != cur_ls)
        newline();
    ins0 = (unsigned int)cur_line + 1;
    k = take(h, 1);
    ins1 = (unsigned int)cur_line + 1;
    FClose(h);
    if (last != 10 && cur < gb_len)
        newline();
    memset(dirty, 1, ROWS);
    bars_dirty |= B_STATUS | B_TITLE | B_SCROLL;
    need_fix = 1;
    if (k) {
        message("Not enough memory for the whole answer", "(Edit > Undo takes it back).");
        return;
    }
    if (check) {                        /* (V673) Check, as Ctrl+K: fmt_answer gives ai_checked its answer */
        view_status_msg("Checking Ask's program...");
        req_arg = IR_CHECK;
        XCALL(B_CMD, ide_request_x);
        if (ide_req == IR_CHECK) {
            ai_wait = 0x20 | act;
            return;
        }
    }
    view_status_msg(check ? "Ask's program put in (not checked)" : "Ask's program put in, with its error");
#ifdef IDE_TEST
    log_text();
#endif
}

/* (the test build) the text's lines to the log (B_AIT's ai_logtext) */
static void log_text(void)
{
#ifdef IDE_TEST
    XCALL(B_AIT, ai_logtext);
#endif
}

/* AI.RES's value of key k ("message", "code"), into res; 0 none */
static unsigned char __fastcall__ value(const char *k)
{
    unsigned char n = strlen(k), i = 0, j;
    char *p = (char *)iobuf;
    while (p[i]) {
        for (j = i; p[j] && p[j] != 13 && p[j] != 10; ++j)
            ;
        if (!memcmp(p + i, k, n) && p[i + n] == ' ') {
            i += n + 1;
            j -= i;
            if (j > sizeof res - 1)
                j = sizeof res - 1;
            memcpy(res, p + i, j);
            res[j] = 0;
            return 1;
        }
        for (i = j; p[i] == 13 || p[i] == 10; ++i)
            ;
    }
    return 0;
}

/* back from the desktop (ide_tick's, ai_wait bit 7): the answer used */
void ai_back(void)
{
    unsigned char h, n, k;
    ai_wait &= 0x7F;
    act = ai_wait & 3;
    h = fo("AI.REQ", 'r');
    if (h) {                            /* Veranda Ask never read it: not started */
        FClose(h);
        ai_wait = 0;
        del("AI.REQ");
        del("AI.IN");
        del("AI.SYS");
        del("START.REQ");
        doc_dir();
        message("Veranda Ask did not start (is it in", "/VERANDA/APPS/AI, and memory for it?).");
        return;
    }
    h = fo("AI.RES", 'r');
    if (!h) {
        doc_dir();
        asideVector = (unsigned int)ai_aside;  /* (the next time it comes back) */
        view_status_msg("Veranda Ask has not answered yet: it is aside");
        return;
    }
    n = FRead(h, iobuf, 255);
    FClose(h);
    del("AI.RES");
    iobuf[n] = 0;
    ai_wait = 0;
    asideVector = 0;
    for (k = 0; k < n && iobuf[k] != 13 && iobuf[k] != 10; ++k)
        ;
    while (iobuf[k] == 13 || iobuf[k] == 10)        /* the result: the second line */
        ++k;
    for (n = 0; n < sizeof res - 1 && iobuf[k + n] >= 32; ++n)
        res[n] = iobuf[k + n];
    res[n] = 0;
    ide_log("IDE AI RES ");
    ide_log(res);
    ide_log("\n");
    if (strcmp(res, "ok")) {
        del("AI.OUT");
        doc_dir();
        if (!strcmp(res, "cancelled"))
            view_status_msg("Ask: cancelled, nothing changed");
        else if (!strcmp(res, "error not-set-up"))
            message("AI help needs Veranda Ask, set up: sign in", "once in Veranda Ask (or give it an API key).");
        else {
            if (!value("message"))
                strcpy(res, "(no reason given)");
            message("Veranda Ask could not answer:", res);
        }
        return;
    }
    h = fo("AI.OUT", 'r');
    if (!h) {
        doc_dir();
        message("Veranda Ask said ok, but its answer", "(AI.OUT) is not there.");
        return;
    }
    if (act == 2 || !value("code") || res[0] != '1') {
        show_page(h, act == 2 ? "Why the program stopped, and how to fix it:"
                              : "(No program in the answer: nothing was changed.)");
        FClose(h);
    } else {
        FClose(h);
        XCALL(B_CMD, ide_redraw_menu);  /* (V676: the menus drawn again: a retry puts the editor aside again
                                           at once, and the switcher then brought back a menu list open) */
        if (gb_len != sent_len)
            message("The program changed while Ask worked:", "the answer was not put in.");
        else if (lint())
            put(1);
        else
            failed();
        if (ai_wait)
            return;                     /* (being checked, or asked again: AI.OUT kept) */
    }
    del("AI.OUT");
    doc_dir();
}

/* (V673) Check's answer on Ask's program (fmt_answer's, ai_wait bit 5):
   passed, or an error in its lines (taken out again by Undo, then asked
   again), or an error elsewhere in the text (not Ask's: kept) */
void ai_checked(void)
{
    unsigned char r = ide_res;
    char *p = vt_msg;
    act = ai_wait & 3;
    ai_wait = 0;
    ide_logn("IDE AI CHECK ", r);
    ide_logn(" ", vt_erl);
    ide_log("\n");
    if (r == IA_ERR && vt_erl >= ins0 && vt_erl <= ins1) {
        eln = vt_erl - ins0 + 1;
        if (!memcmp(p, "Line ", 5)) {   /* ("Line 12: ...": the editor's line, not the program's) */
            while (*p && *p != ':')
                ++p;
            p += 2;
        }
        strncpy(emsg, p, sizeof emsg - 1);
        undo();                         /* (the program as it was) */
        memset(dirty, 1, ROWS);
        bars_dirty |= B_STATUS | B_TITLE | B_SCROLL;
        need_fix = 1;
        failed();
        if (ai_wait)
            return;
    } else if (r == IA_OK)
        view_status_msg(act ? "Ask's program put in and checked: Undo (Ctrl+Z) takes it out"
                            : "Ask's fix put in and checked: Undo (Ctrl+Z) gives the old one back");
    else {
        strcpy(emsg, "Ask's program put in; Check: ");
        strncat(emsg, vt_msg, 60);
        view_status_msg(emsg);
    }
#ifdef IDE_TEST
    log_text();
#endif
    del("AI.OUT");
    doc_dir();
}


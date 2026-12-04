/* VeraBASIC, the editor: B_AIT, AI help's lint (DECISIONS V673): what
   VeraBASIC's Check passes but a run refuses, in a program Veranda Ask
   wrote, before it goes into the editor (ai.c's ai_back; Check after it):

   - a keyword where a variable must be: the names of INPUT, LINE INPUT,
     READ, GET, FOR, LOCAL, SHARED, CONST, and a statement that starts
     "word =" (LINE INPUT "?"; TASK$: TASK$ is the keyword of TASK$(i),
     and the run says Syntax error; Check does not look at a statement's
     arguments, and prepare's overlay has no room for it)
   - a name used as name(...) that is no array (no DIM or REDIM, never
     given a value as name(...) =, by READ or INPUT) and no FUNCTION or
     SUB: UCASE$(a$), INSTR(...), other BASICs' functions, which Check
     takes for arrays that need no DIM
   - PRINT USING

   The program: AI.OUT, open as ai_h (ISO-8859-16, CR at each line's end),
   read twice: AIS[2] 0 the names declared, 1 the checks. The answer: AIS's
   first two bytes the line (from 1; 0: none found), AIE the words. Names
   are kept as hashes (two bytes each).

   MIT licence (LICENSE). */
#include <string.h>
#include <vrpath.h>
#include "ide.h"

#pragma bss-name (push, "B12BSS")
#define NH 160
#define NU 48
static unsigned int hd[NH];             /* arrays made or given a value, FUNCTIONs, SUBs, parameters */
static unsigned char nh;
static unsigned int uh[NU], ul[NU];     /* name(...) read: its hash, its line, */
static char un[NU][16];                 /* its name */
static unsigned char nu, bad;
static char w[36];                      /* the word (upper case) */
static unsigned char wn, p, n;
static unsigned int lno;
#pragma bss-name (pop)
#define LB ((char *)lexbuf)             /* (main RAM: the line) */

static unsigned int hash(void)
{
    unsigned int h = 7;
    unsigned char i;
    for (i = 0; i < wn; ++i)
        h = h * 31 + (unsigned char)w[i];
    return h | 1;
}

/* w a keyword? (B_LEX's table: kw_is) */
static unsigned char iskw(void)
{
    strcpy(XNAME, w);
    XCALL(B_LEX, kw_is);
    return x_ok;
}

static unsigned char __fastcall__ is(const char *s)
{
    return !strcmp(w, s);
}

static void __fastcall__ lint_err(const char *a, const char *b)
{
    if (bad)
        return;
    bad = 1;
    AIS[0] = (unsigned char)lno;
    AIS[1] = lno >> 8;
    tk_put_s(tk_put_s(tk_put_s(AIE, a), w), b)[0] = 0;
}

/* the next word at p (letters, digits, _, then $ or %) into w */
static void word(void)
{
    unsigned char c;
    wn = 0;
    while (p < n) {
        c = LB[p];
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            break;
        if (wn < 33)
            w[wn++] = c;
        ++p;
    }
    if (p < n && (LB[p] == '$' || LB[p] == '%'))
        w[wn++] = LB[p++];
    w[wn] = 0;
    while (p < n && LB[p] == ' ')
        ++p;
}

static void __fastcall__ decl(unsigned int h)
{
    if (nh < NH)
        hd[nh++] = h;
}

#define C_NONE 0
#define C_TGT  1                        /* names that get a value: INPUT, READ, GET, FOR, LOCAL ... */
#define C_DECL 2                        /* DIM, REDIM: arrays made */
#define C_PROC 3                        /* SUB, FUNCTION: its name and parameters */

/* one line in LB (n bytes) */
static void line(unsigned char pass)
{
    unsigned char c, st = 1, at, ctx = C_NONE, dp = 0;
    p = 0;
    while (p < n) {
        c = LB[p];
        if (c == ' ') {
            ++p;
            continue;
        }
        if (c == '"') {                 /* a string */
            for (++p; p < n && LB[p] != '"'; ++p)
                ;
            ++p;
            st = 0;
            continue;
        }
        if (c == '\'')
            return;
        at = st;
        st = 0;
        if (c == ':') {
            ++p;
            st = 1;
            ctx = C_NONE;
            dp = 0;
            continue;
        }
        if ((c >= '0' && c <= '9') || c == '$' || c == '%' || c == '.') {
            for (++p; p < n && ((LB[p] >= '0' && LB[p] <= '9') || (LB[p] >= 'A' && LB[p] <= 'F')
                                || LB[p] == '.' || LB[p] == 'E' || LB[p] == 'e'); ++p)
                ;
            st = at && c != '.';        /* (a line number: the statement after it) */
            continue;
        }
        c &= 0xDF;
        if (c < 'A' || c > 'Z') {       /* punctuation */
            c = LB[p++];
            if (c == '(')
                ++dp;
            else if (c == ')' && dp)
                --dp;
            else if (c == '=' && !dp && ctx == C_TGT)
                ctx = C_NONE;           /* (FOR i =, CONST n =) */
            continue;
        }
        word();
        if (iskw()) {
            if (is("REM") || (is("DATA") && at))
                return;
            if (is("THEN") || is("ELSE")) {
                st = 1;
                ctx = C_NONE;
                continue;
            }
            if (is("TO") || is("STEP")) {
                ctx = C_NONE;
                continue;
            }
            if (pass && ((ctx == C_TGT && !dp) || (at && LB[p] == '=' && !is("TI$")))) {
                lint_err("", " is a VeraBASIC keyword, not a variable: use another name");
                continue;
            }
            if (is("INPUT") || is("READ") || is("GET") || is("FOR") || is("LOCAL") || is("SHARED") || is("CONST"))
                ctx = C_TGT;
            else if (is("DIM") || is("REDIM"))
                ctx = C_DECL;
            else if (is("SUB") || is("FUNCTION"))
                ctx = at ? C_PROC : C_NONE;
            if (ctx == C_TGT && LB[p] == '#')   /* (INPUT #h, ...: the handle) */
                while (p < n && LB[p] != ',')
                    ++p;
            continue;
        }
        if (is("USING")) {
            if (pass)
                lint_err("PRINT ", " is not VeraBASIC: make the text with STR$, LEFT$ and RIGHT$");
            continue;
        }
        if (!pass) {
            if (ctx == C_DECL || ctx == C_PROC || (LB[p] == '(' && (ctx == C_TGT || at)))
                decl(hash());           /* (made, a procedure or a parameter, given a value, a SUB called) */
        } else if (LB[p] == '(' && !at && ctx != C_DECL && ctx != C_PROC && ctx != C_TGT && nu < NU) {
            uh[nu] = hash();
            strncpy(un[nu], w, 15);
            un[nu][15] = 0;
            ul[nu++] = lno;
        }
    }
}

/* the program (ai_h) a line at a time */
static void run(unsigned char pass)
{
    unsigned int k, i;
    unsigned char c;
    lno = 1;
    n = 0;
    for (;;) {
        k = FRead(ai_h, iobuf, 128);
        for (i = 0; i < k; ++i) {
            c = iobuf[i];
            if (c == 13 || c == 10) {
                line(pass);
                ++lno;
                n = 0;
            } else if (n < 250)
                LB[n++] = c == 9 ? ' ' : c;
        }
        if (k < 128)
            break;
    }
    if (n)
        line(pass);
}

/* (ai.c's: AI.OUT open as ai_h at its start; AIS[2] the pass) */
void ai_lint(void)
{
    unsigned char i, j;
    if (!AIS[2]) {
        nh = nu = bad = 0;
        AIS[0] = AIS[1] = 0;
        AIE[0] = 0;
        run(0);
        return;
    }
    run(1);
    for (i = 0; i < nu && !bad; ++i) {
        for (j = 0; j < nh && hd[j] != uh[i]; ++j)
            ;
        if (j == nh) {
            lno = ul[i];
            strcpy(w, un[i]);
            lint_err("", " is not a VeraBASIC function (and no array made by DIM, no FUNCTION)");
        }
    }
}

/*---------------------------------------------------------------
  (here for B_AI's room) AI.SYS written; the test build's text log
 ---------------------------------------------------------------*/
/* (V670) AI.SYS in /VERANDA/.SYSTEM: VBASICAI.BIN's third part (from
   16,384: vbasic/gen/AISYS.TXT, the system prompt tools/vbgen.py makes
   from the keyword table); AIS[3] 1 when written */
void ai_copysys(void)
{
    unsigned char hs, hd, i;
    unsigned int k;
    AIS[3] = 0;
    strcpy(ide_msgb, "AI.SYS");
    vr_cd(VR_DATA);
    hd = FOpen(ide_msgb, 'w');
    if (hd < 2 || hd > 4)
        return;
    strcpy(ide_msgb, VR_HELPDIR);
    ChDir(ide_msgb);
    strcpy(ide_msgb, "VBASICAI.BIN");
    hs = FOpen(ide_msgb, 'r');
    if (hs >= 2 && hs <= 4) {
        if (dosStatus < 20) {
            for (i = 0; i < 64; ++i)    /* (the code: 16,384 bytes) */
                FRead(hs, iobuf, 256);
            do {
                k = FRead(hs, iobuf, 256);
                if (k) {
                    FWrite(hd, iobuf, k);
                    AIS[3] = 1;
                }
            } while (k == 256);
        }
        FClose(hs);
    }
    if (FClose(hd))
        AIS[3] = 0;
}

#ifdef IDE_TEST
/* (the test build) the text's lines to the log: "IDE AI TEXT ..." */
void ai_logtext(void)
{
    unsigned long a = 0, e;
    unsigned char k;
    char *o = (char *)IDE_OUT;
    while (a < gb_len) {
        for (e = a; e < gb_len && tx_get(e) != 10; ++e)
            ;
        k = e - a > 70 ? 70 : (unsigned char)(e - a);
        gb_a = a;
        gb_n = k;
        gb_lp = o;
        gb_read();
        o[k] = 0;
        ide_log("IDE AI TEXT ");
        ide_log(o);
        ide_log("\n");
        a = e + 1;
    }
    ide_logn("IDE AI END ", gb_len);
    ide_logn(" ", cur);
    ide_logn(" ", cur_line);
    ide_log("\n");
}
#endif

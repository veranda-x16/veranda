/* VeraBASIC, the editor: B_AIT, AI help's texts (DECISIONS V600, V673):
   the tasks that start the message (the retry's too): B_AI's ai.c copies them out with ide_bget (this bank is not
   mapped while ai.c runs). And Explain's account of what happened
   (ai_dbg), from the debugger's state (dbg.c's dbg_aiget).

   MIT licence (LICENSE). */
#include <string.h>
#include "ide.h"
#include "dbgshare.h"

/* (V670) the system prompt is not here: vbasic/gen/AISYS.TXT (tools/vbgen.py
   makes it from vbasic/keywords.tbl), VBASICAI.BIN's tail, copied to AI.SYS
   (ai.c's copy_sys) */

const char t_fix[] = "Task: fix or change this VeraBASIC program. If something is asked under \"What to "
    "change\" at the end, change the program as asked, keeping it working VeraBASIC. If nothing is asked there, "
    "find what is wrong (errors, and lines that cannot work as meant) and correct it. Either way keep everything "
    "else as it is: its lines, line numbers, names, comments and layout. Answer with the whole program in one "
    "code block (```basic), then at most three short lines saying what you changed.\n";
const char t_write[] = "Task: write a VeraBASIC program that does what is described below. Answer with "
    "the whole program in one code block (```basic), then at most three short lines on how to use it.\n\n"
    "What it should do:\n";
/* (V673) a program that did not pass Check (or the lint), sent back */
const char t_retry[] = "Task: the VeraBASIC program below, your last answer, does not pass VeraBASIC's "
    "Check. Fix that error (and the same mistake anywhere else in it), change nothing more, and answer with the "
    "whole program in one code block (```basic).\n\n";
const char t_expl[] = "Task: explain to the person who wrote this VeraBASIC program what went wrong where "
    "it stopped (an error, or a break in the debugger: then judge from the variables), and how to fix it. Be "
    "short and plain: what the error means, which line causes it and why, and the change to make (only the "
    "lines that change). Plain text, no Markdown headings or tables; code lines indented by four spaces.\n\n";

/*---------------------------------------------------------------
  Explain: what happened, into the open file ai_h, as the editor has it:
  the error (the debugger's pane's words: number, message, line,
  procedure, statement; Check's message), or the break: its line and
  why, the call stack, the watches and the variables the pane shows
  (their values the runtime's answers); TRON's last lines
 ---------------------------------------------------------------*/
#define WB ((char *)IDE_OUT)            /* (main RAM: ai.c's buffer is empty meanwhile) */
#define TB ((char *)IDE_REC + 192)      /* (an answer: 24) */
static char *wp;
static char nb[8];
static const char *const why[] = { "", "a breakpoint", "a step", "STOP", "paused", "the start" };

static void __fastcall__ ws(const char *s)
{
    while (*s && wp < WB + 240)
        *wp++ = *s++;
}

static void __fastcall__ wn(unsigned int n)
{
    *tk_put_ul(nb, n) = 0;
    ws(nb);
}

static void wl(void)
{
    *wp++ = 10;
    FWrite(ai_h, WB, wp - WB);
    wp = WB;
}

static void __fastcall__ wres(unsigned char r)
{
    dget(DI_RES + r * DI_RESW, TB, DI_RESW);
    TB[DI_RESW - 1] = 0;
    ws(TB);
}

static void __fastcall__ wproc(unsigned char p)
{
    x_proc = p;
    XCALL(B_HELP, fmt_procname);
    ws(XNAME);
}

void ai_dbg(void)
{
    unsigned char i, k, b[6], *a = AIS;
    XCALL(B_DBG, dbg_aiget);
    wp = WB;
    if (dbg_paused) {
        ws("What happened: the program is stopped in the debugger at line ");
        wn(a[AS_SRC] | a[AS_SRC + 1] << 8);
        ws(" (lines counted from 1), because of ");
        ws(why[a[AS_WHY] < 6 ? a[AS_WHY] : 0]);
        ws(", in ");
        wproc(a[AS_PROC]);
        ws(".");
        wl();
        ws("Call stack, innermost first:");
        wl();
        for (i = 0; i < a[AS_NSTK] && i < DI_STKN; ++i) {
            dget(DI_STACK + i * 6, b, 6);
            ws(b[0] == 2 ? "  a GOSUB in " : "  ");
            wproc(b[1]);
            if (b[2] | b[3]) {
                ws(", line ");
                wn(b[2] | b[3] << 8);
            }
            wl();
        }
        for (i = 0; i < 4; ++i)
            if (a[AS_WATCH + i * 40] && !a[AS_WBAD + i] && i < nreq) {
                ws("Watch: ");
                ws((char *)a + AS_WATCH + i * 40);
                ws(" = ");
                wres(i);
                wl();
            }
        if (!a[AS_ARR] && nv) {
            ws("Variables as the debugger shows them (locals first):");
            wl();
            for (k = 0; k < a[AS_VROWS] && a[AS_VTOP] + k < nv && a[AS_VREQ0] + k < nreq; ++k) {
                dget(DI_VARS + (a[AS_VTOP] + k) * 6, b, 6);
                x_off = b[4] | b[5] << 8;
                XCALL(B_HELP, fmt_symname);
                ws("  ");
                ws(XNAME);
                ws(b[3] & 2 ? "() bounds " : " = ");
                wres(a[AS_VREQ0] + k);
                wl();
            }
        }
    } else if (ai_last == IA_RTERR) {
        ws("What happened: ");
        ws(AIE);
        ws(" (lines counted from 1).");
        wl();
        ws("The program has ended: its variables are not kept.");
        wl();
    } else {
        ws("What happened: Check found an error: ");
        ws(vt_msg);
        wl();
    }
    dget(DI_RCNT, &k, 1);               /* TRON's trace: its last lines */
    if (k) {
        dget(DI_RHEAD, &i, 1);
        if (k > 16)
            k = 16;
        ws("The last lines run (TRON), oldest first:");
        i = (unsigned char)((i + DI_RN - k) % DI_RN);
        while (k--) {
            dget(DI_RING + i * 4, b, 4);
            ws(" ");
            wn(b[2] | b[3] << 8);
            i = i + 1 == DI_RN ? 0 : i + 1;
        }
        wl();
    }
}

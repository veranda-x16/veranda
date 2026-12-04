/* Veranda Console (DECISIONS V400-V409): the front end's declarations.

   Veranda Console is VeraBASIC's runtime (apps/vbasic built with VB_IDE
   and VB_CON) with this front end in the editor's place: its main RAM
   part (LOW, ide.cfg's way: con.cfg) takes the interpreter's code's place
   while no line runs, and gives it back for each BASIC line or program
   (ide/ideshare.h: ide_req IR_RUN, the answer in ide_res). The screen is
   the runtime's console: CON_H rows of CON_W cards in its bank (cbank),
   drawn by main.c's con_flush; rows that scroll off go to the scrollback
   (vbcon.s con_sbrow for the runtime's lines, scr.c for ours).

     LOW    scr.c   the console's text, the cursor, the scrollback's view,
                    the selection, the window and the menus
            edit.c  the keys, the line being typed, the history, Tab's
                    completion, the feed (pasted text, scripts), the start
            bas.c   the program in memory (numbered lines), NEW, LIST, RUN,
                    LOAD, SAVE, the text given to the runtime, its answer
            util.c  words, names, the folder, the shared buffers, the
                    banks' kernel calls and doors, the jobs
     B_HELP help.c  HELP (record 5)
     B_CMD  cmd.c   a line's meaning: the commands, else BASIC (record 15)
     B_DOS  dos.c   the file commands, the X16's DOS forms, programs and
                    documents started (record 16)
   What the kernel reads and what two parts share is LOW's (main RAM): a
   bank's own variables are only its code's.

   MIT licence (LICENSE). */
#ifndef CON_H
#define CON_H

#include <veranda.h>
#include <vr.h>
#include "ideshare.h"

#define RAMBANK (*(volatile unsigned char *)0)
#define W       78              /* the console: CON_W columns, CON_H rows */
#define H       54
#define X0      1               /* its first card column, card row */
#define Y0      4
#define SBROWS  104             /* the scrollback's rows (vbcon.s) */
#define LMAX    250             /* a line's characters */
#define PATHMAX 63
#define CON_RECS 17             /* the banks the records hold (1-17) */

/* the banks (ide_banks[]) */
#define B_HELP 0
#define B_CMD  1
#define B_DOS  2

/* the runtime's (main link: tools/vbceq.py equates) */
extern unsigned char cbank, ctop, ccy, ccol, cscroll, cdirty[], cwait;
extern unsigned char con_sb, con_sbh, con_sbn, con_sv[2], con_si;
extern unsigned char *con_sbp;
extern unsigned char vb_font[2048];
extern char docname[70];
extern unsigned char vt_src, vt_err;
extern unsigned int vt_srclen, vt_erl, vb_esrc, vb_erl;
extern char vt_msg[];
extern unsigned char vb_errno;
extern unsigned char vx_ovl7;
extern unsigned int dynbase;
void con_flush(void);
extern unsigned char edit_idle, test_log;

/* low.s */
void __fastcall__ xcall(unsigned char bank, void (*f)(void));
#define XCALL(b, f) xcall(ide_banks[b], f)

/* scr.c */
extern unsigned char anc_y;             /* the line being typed: its first row (scrolls with it) */
extern unsigned char vofs;              /* the scrollback's view: rows back (0: the live screen) */
extern unsigned char sel_on, sel_a, sel_b;
extern unsigned char cur_x, cur_y, cur_on;      /* the editor's cursor (screen) */
extern unsigned char nolog;
void __fastcall__ scr_put(unsigned char c);
void __fastcall__ scr_puts(const char *s);
void scr_nl(void);
void __fastcall__ scr_line(const char *s);      /* s, then a new line */
void scr_endl(void);                    /* a new line if the cursor is not at a line's start */
void scr_cls(void);
void scr_show(void);                    /* the dirty rows drawn, the cursor */
void scr_all(void);                     /* every row drawn again */
void __fastcall__ scr_view(int d);      /* the scrollback's view moved by d rows (0: back to live) */
void scr_window(void);                  /* the window, the menus, the status bar */
void scr_bar(void);                     /* the menu bar again */
void __fastcall__ scr_status(const char *right);
void scr_copy(void);                    /* the selection's rows to the Text Scrap */
void scr_press(void);                   /* otherPressVec's */
void scr_drag(void);                    /* (the tick: the selection while the button is held) */
void __fastcall__ scr_putu(unsigned long n, unsigned char commas);
#ifdef IDE_TEST
void __fastcall__ con_log(unsigned char n);
#endif

/* edit.c */
extern char ln[LMAX + 2];               /* the line being typed */
extern unsigned char ln_n, ln_c;        /* its length, the cursor */
extern unsigned char busy;              /* a job runs (TYPE, MORE, LIST): its keys */
extern unsigned char feed_b;            /* the feed's bank (0: none) */
extern unsigned char echo_on;
extern unsigned char ask;               /* a question waits for Y or N (DEL *.*) */
extern unsigned char quit_req;
void prompt(void);
void line_draw(void);
void con_key(void);
void con_tick(void);
void con_back(void);
void feed_text(unsigned char b, unsigned int n);
void feed_stop(void);
void feed_script_on(void);
void __fastcall__ message2(const char *a, const char *b);
unsigned char __fastcall__ ask_box(const char *a, const char *b, const char *c);   /* OK: 1 */
void m_about(void), m_help(void), m_quit(void), m_copy(void), m_paste(void), m_cls(void);
void m_run(void), m_list(void), m_new(void);

/* util.c */
extern char cwd[PATHMAX + 1];           /* the current folder ("/" the top) */
extern unsigned char lastst;            /* the last DOS status (two digits) */
extern char t1[PATHMAX + 8], t2[PATHMAX + 8];   /* names (main RAM) */
extern char dir[PATHMAX + 2], sdir[PATHMAX + 2];
extern char kb1[PATHMAX + 8], kb2[PATHMAX + 8], big[PATHMAX * 2 + 64];
extern unsigned char de[128];           /* DirNext's entry */
extern unsigned char io[256];           /* a file's bytes */
extern char help_arg[16];
extern unsigned char job;               /* busy's kind: 1 TYPE, 2 MORE, 3 LIST */
extern char *xa;                        /* the doors' arguments, answer */
extern unsigned char xb, xr;
char *skipb(char *s);
unsigned char __fastcall__ upc(unsigned char c);
unsigned char __fastcall__ word_is(const char *s, const char *w);
char *__fastcall__ arg(char *s, char *out);       /* the next argument (quotes): past it */
unsigned char __fastcall__ is_ext(const char *n, const char *e);
unsigned char __fastcall__ wild(const char *p, const char *n);
void cwd_set(void);
unsigned char __fastcall__ cd_to(const char *p);    /* 0, or the kernel's error */
void __fastcall__ say_err(unsigned char e);
void __fastcall__ k_tobasic(const char *cmd);
void __fastcall__ run_line(char *s);    /* a line typed (or fed): cmd.c */
void __fastcall__ c_dir(char *a, unsigned char x16);
void __fastcall__ c_copy(char *a);
void __fastcall__ c_del(char *a);
void __fastcall__ c_ren(char *a);
void __fastcall__ c_type(char *a, unsigned char more);
void __fastcall__ c_dos(char *a);       /* the X16's DOS"..." and @ (a: the command) */
void c_status(void);
void __fastcall__ dos_answer(unsigned char yes);
unsigned char __fastcall__ try_file(char *s);    /* a program or document's name: started */
void job_list(void), job_done(void), job_step(void), job_stop(void), job_key(void);

/* bas.c */
extern unsigned char prog_b, prog_nb;   /* the program: its run of banks, how many */
extern unsigned int prog_len;
extern unsigned char running;           /* a line or program is with the runtime */
extern char prog_name[PATHMAX + 1];
void bas_init(void);
void __fastcall__ bas_line(char *s);    /* "10 PRINT X": stored (or line 10 deleted) */
void __fastcall__ bas_imm(const char *s);       /* a line run at once */
void __fastcall__ bas_run(char *a);
void __fastcall__ bas_list(char *a);
void bas_new(void);
void bas_clr(void);
void __fastcall__ bas_load(char *a, unsigned char run);
void __fastcall__ bas_save(char *a);
void bas_back(void);                    /* the runtime's answer */
void list_step(void);
unsigned int bas_lines(void);

/* help.c (B_HELP) */
void help_show(void);

#endif

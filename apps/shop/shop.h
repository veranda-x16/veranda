/* Veranda Shop (DECISIONS V480-V489): what its files share. MIT licence
   (see LICENSE). */
#ifndef SHOP_H
#define SHOP_H

#include "../sysui/sysui.h"
#include <vrhttp.h>

/*---------------------------------------------------------------- the source (Veranda Update's UPDATE.CFG, read only) */
#define SRC_GITHUB 0
#define SRC_PC     1
struct cfg {
    unsigned char src;
    char repo[48];              /* owner/repo */
    char pc[40];                /* host:port */
    char gh[40];                /* GitHub's host[:port] (github.com; a gate's stand-in) */
    unsigned char test;         /* the Test channel */
};
extern struct cfg C;

/*---------------------------------------------------------------- the catalogue (cat.c, overlay 2) */
#define NCAT 6                  /* categories (tabs) at most */
extern unsigned char ncat;
extern char catname[NCAT][24];   /* (main RAM: the toolbar's; their ids cat.c's) */

/* a program: PROG_SIZE bytes in the bank pbank (P is the one looked at) */
#define PS_UNKNOWN 0            /* the card not looked at yet */
#define PS_NONE    1            /* not installed */
#define PS_PART    2            /* its program's file missing, some of its others there */
#define PS_OK      3            /* installed, every file the catalogue's */
#define PS_UPD     4            /* installed, a file changed or missing: an update */
struct prog {
    char id[16];
    char name[32];
    char ver[16];
    char by[32];
    unsigned long size;         /* its files' bytes */
    unsigned int about, needs, data, base;      /* texts (txt_get), 0xFFFF none */
    unsigned char nabout, nneeds, ndata;
    unsigned char cat;          /* its category's index */
    unsigned char f0, nf;       /* its files: f0 ... f0 + nf - 1 in the file table */
    unsigned char st;           /* PS_ */
    unsigned char nchg;         /* (PS_UPD) files to fetch */
    unsigned long tchg;         /*   their bytes */
    unsigned int ssize;         /* (V502) its picture's bytes (a "shot" line), 0 none */
    unsigned long scrc;
    char sasset[14];
};
#define PROG_SIZE sizeof(struct prog)
#define PROG_MAX 40
extern struct prog P;
extern unsigned char nprog, pbank;
void __fastcall__ prog_get(unsigned char i);
void __fastcall__ prog_put(unsigned char i);

/* a file of a program: FENT_SIZE bytes in the banks fbank, fbank + 1 (F the one looked at) */
#define K_SYSTEM 0
#define K_APP    1
#define K_DOC    6              /* doc-sample: an example in /DOCUMENTS, the user's once there */
#define FS_UNKNOWN 0
#define FS_SAME    1
#define FS_CHANGED 2
#define FS_NEW     3            /* not on the card */
#define FS_SKIP    4            /* a doc-sample the card has: never replaced */
#define FS_SIZE    5            /* its size the list's, its CRC-32 not read yet (V487: read in the background) */
struct fent {
    unsigned long size, crc;
    unsigned char kind, st, ready, prog;
    char min[11];               /* "-" or YYYY-MM-DD: the oldest Veranda it may go on */
    char asset[14];
    char path[64];
};
#define FENT_SIZE sizeof(struct fent)
#define FENT_PER_BANK 81
#define FENT_MAX 160
extern struct fent F;
extern unsigned char nfent, fbank;
void __fastcall__ fent_get(unsigned char i);
void __fastcall__ fent_put(unsigned char i);

/* texts: back to back in the banks tbank, tbank + 1 (16 KB), none across two */
extern unsigned char tbank;
extern char txt[128];           /* txt_get's (main RAM) */
const char *__fastcall__ txt_get(unsigned int at, unsigned char n);   /* the n-th line from at, into txt */

extern char lbuild[16], ldate[11], ltag[48];    /* the catalogue's build, date and tag */
extern unsigned char lfrom;     /* where it came from: 0 none, 1 the package's (/VERANDA/SHOP.LST), 2 fetched (.SYSTEM) */
extern char idate[11];          /* the card's Veranda (VERANDA/UPDATE.LST's build date), "" not known */
/* the catalogue in folder dir, file name read: 0 or why not (a list the
   X16 refuses is refused whole) */
const char *__fastcall__ cat_load(const char *dir, const char *name);
const char *__fastcall__ cat_load_o(const char *dir, const char *name);
void cfg_load(void), cfg_load_o(void);          /* UPDATE.CFG and the card's build date */

/* (V502) a program's picture for its page: tools/mkshot.py's VSH1 (160 x
   120, 1 bit a pixel, packed), fetched into the bank sbank when its page
   opens (not a job: Install, Refresh and the card's look stop it) */
#define SHOT_MAX 8000
#define SHOT_W   20             /* (bytes: 160 pixels) */
#define SHOT_H   120
#define SH_NONE  0              /* shot_of's: none or not fetched */
#define SH_RUN   1              /*   coming */
#define SH_OK    2              /*   in sbank, whole */
#define SH_FAIL  3              /*   it did not come */
extern unsigned char sbank, shot_of, shot_st;   /* (main RAM) */

/*---------------------------------------------------------------- the jobs (job.c, overlay 1) */
enum { J_NONE, J_SCAN, J_CAT, J_DL };
extern unsigned char job;
extern unsigned char scanned;   /* every program looked at */
extern unsigned char vcur;      /* (V487) the next file whose CRC-32 is to be read in the background, 0xFF none */
extern unsigned char online;    /* 0 not tried, 1 the catalogue came, 2 it did not (offline) */
extern char offwhy[48];         /* why not */
extern unsigned char cur;       /* the file being worked on */
extern unsigned char wprog;     /* the program being installed */
extern unsigned long tfetch, tdone, dl_el;
extern unsigned char ifetch, nfetch;
extern char dl_spd[28];
extern unsigned char slept;
void job_scan(void);            /* the card looked at again, every program */
void cat_reload(void);          /* the list kept (.SYSTEM/SHOP.LST), else the package's (/VERANDA/SHOP.LST), else none */
void job_cat(void);             /* the catalogue fetched */
void __fastcall__ job_install(unsigned char i);   /* program i installed or brought up to date */
void job_tick(void);
void __fastcall__ job_stop(const char *why);
void job_aside(void), job_wake(void);
void vstop(void);               /* (V687) the CRC-32 read in the background stopped (its file again later) */
const char *__fastcall__ http_why(unsigned char e);

/*---------------------------------------------------------------- the card (swap.c, overlay 4) */
#define DL_DIR  "/VERANDA/.SYSTEM/SHOPDL"       /* the Shop's own (not Update's UPD: neither disturbs the other) */
#define SYS_DL  "VERANDA/.SYSTEM/SHOPDL/"
#define UPD_ON  "VERANDA/.SYSTEM/UPD/SWAP.ON"   /* Veranda Update's swap not finished */
unsigned char __fastcall__ fcheck(const char *p, unsigned long size, unsigned long crc);
unsigned char __fastcall__ fcheck_o(const char *p, unsigned long size, unsigned long crc);
unsigned char __fastcall__ exists(const char *p);
unsigned char __fastcall__ exists_o(const char *p);
void __fastcall__ del(const char *p), del_o(const char *p);
void __fastcall__ mkdirs(const char *p), mkdirs_o(const char *p);
unsigned char swap_run(void), swap_run_o(void);   /* SHOP.ON's moves: 1 if all done */
unsigned char resume(void), resume_o(void);       /* a swap cut short finished at the start: 1 if there was one */
unsigned char __fastcall__ remove(unsigned char i, unsigned char all);
unsigned char __fastcall__ remove_o(unsigned char i, unsigned char all);
unsigned char room(void), room_o(void);           /* room on the card for tfetch: 0 not (said) */
unsigned char __fastcall__ aside_has(unsigned char i), aside_has_o(unsigned char i);  /* program i put aside (Alt+Tab): 1 (said) */
void keep_cat(void), keep_cat_o(void);            /* SHOPDL/NEW.LST kept as /VERANDA/.SYSTEM/SHOP.LST */
unsigned char cat_same(void), cat_same_o(void);   /* (cat.c) SHOPDL/NEW.LST the list shown (its build, date, tag): 1 */
extern unsigned char quick;     /* (vrcard.inc's fcheck_o: the size only; main.c's) */
extern unsigned char jbank;     /* the journal's bank (SHOP.ON read whole; wipe's names) */

/*---------------------------------------------------------------- the window (ui.c, overlay 3) */
extern unsigned char view;      /* 0 the list, 1 a program's page */
extern unsigned char tab;       /* 0 All, 1 .. ncat the categories, ncat + 1 Installed */
extern unsigned char sel;       /* the page's program */
extern unsigned char top;       /* the list's first row */
extern unsigned char tick_all;  /* the page's box: also its settings and documents */
void ui_all(void), ui_all_o(void);
void ui_body(void), ui_body_o(void);
void __fastcall__ ui_progress(const char *name), ui_progress_o(const char *name);
void ui_tools(void), ui_tools_o(void);
unsigned char __fastcall__ ui_click(unsigned int x, unsigned int y), ui_click_o(unsigned int x, unsigned int y);
void __fastcall__ ui_row(unsigned char i), ui_row_o(unsigned char i);   /* program i's row (or the page) again */
unsigned char __fastcall__ shown(unsigned char i);  /* program i in the tab shown */
#define HOT_ROW    0            /* + the row */
#define HOT_PREV   40
#define HOT_NEXT   41
#define HOT_INST   42
#define HOT_REM    43
#define HOT_BACK   44
#define HOT_TICK   45

/*---------------------------------------------------------------- main.c */
#define IOBUF 256               /* (FRead's buffer, main RAM: 256 for the test build's room) */
extern unsigned char iobuf[IOBUF];
extern char line[128];
extern unsigned char bOv2, bOv3, bOv4;
char *__fastcall__ K(const char *s);
void __fastcall__ say(const char *s);
unsigned char __fastcall__ sh_confirm(const char *a, const char *b);
void __fastcall__ sh_message(const char *a, const char *b);
void __fastcall__ sh_log(const char *a, const char *b);
void act_install(void), act_remove(void), act_back(void), act_refresh(void);
extern unsigned long crcv;
extern unsigned char crcbank;
void crc_init(void);
void crc_start(void);
void __fastcall__ crc_add(const void *buf, unsigned int n);
unsigned long crc_end(void);
unsigned char __fastcall__ sink_dl(const unsigned char *b, unsigned int n);

#ifdef SHOP_TEST
#define SHLOG(a, b) sh_log(a, b)
void __fastcall__ t_cut(unsigned char k);
#define CUT(k) t_cut(k)
extern unsigned int t_free;
void sh_test_start(void), sh_test_tick(void), t_states(void);
#else
#define SHLOG(a, b)
#define CUT(k)
#endif

#endif

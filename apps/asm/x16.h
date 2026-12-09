/* Veranda Assembler on the X16: what the resident part (x16.c) gives the
   overlays (ui.c, pack.c, icons.c) (DECISIONS V750-V753).

   MIT licence (see LICENSE). */
#ifndef X16_H
#define X16_H

#define IOBUF 256
extern unsigned char iobuf[IOBUF];      /* below $A000: the kernel's file calls read and write it */

/* the overlays' banks (LoadOverlay at the start) */
extern unsigned char bank_ui, bank_dlg, bank_win, bank_pack, bank_icons, bank_mac;
extern unsigned char bank_errs;         /* the error list (kept between assemblies) */
#ifdef ASM_TEST
extern unsigned char bank_test;
void __fastcall__ call_test(void (*f)(void));
#endif
#define RAMB (*(volatile unsigned char *)0)

/* f in overlay 5 (pack.c) or 6 (icons.c); the caller's bank back after */
void __fastcall__ call_pack(void (*f)(void));
void __fastcall__ call_icons(void (*f)(void));

/* the hand-offs (hand.c, overlay 4): f's result */
unsigned char __fastcall__ call_hand(unsigned char (*f)(void));
extern char src_name[64], back_name[20], h_path[64];
unsigned char set_source(void);         /* h_path: the folder and the source's name */
unsigned char hand_req(void);           /* ASM.REQ: 0 none, 1 assemble, 2 and run */
unsigned char hand_run(void);           /* START.REQ, aside: 1 failed */
unsigned char hand_edit(void);          /* (returns only on a failure: 1 no Edit, 2 no start) */

/* the window (the SDK's vrwin, overlay 4) */
void __fastcall__ w_win(const char *title);
void __fastcall__ w_status(const char *left, const char *right);
/* the Open dialog (the SDK's vrchoose, overlay 3) */
unsigned char __fastcall__ file_dlg(unsigned char mode, const char *title, char *name);

/* a name with folders in CMDR-DOS's form (its own buffer) */
const char *__fastcall__ dos_path(const char *name);

/* the text files the header names, a line at a time (rline, 0-terminated,
   without its CR or LF; tabs as spaces): open 0 none; get the length, -1
   at the end */
#define RLINE 100
extern char rline[RLINE];
unsigned char __fastcall__ rl_open(const char *name);
int rl_get(void);
void rl_close(void);
/* n raw bytes after the line read (a P4 PBM's): the count read */
unsigned int __fastcall__ rl_raw(unsigned char *d, unsigned int n);

/* bytes written to an open file from any bank (address, bank: 0 main
   RAM; banks in a row are followed past $BFFF): 0 ok */
unsigned char __fastcall__ wr_from(unsigned char h, unsigned int addr, unsigned char bank, unsigned int n);

/* the work banks: taken by as_run, given back by work_free (after the
   program is written) */
extern unsigned char work_n;
void work_free(void);

/* the source (in the current folder) assembled: 0 no errors, 1 errors
   (the list in bank_errs, n_msgs of them), 2 no memory for it */
unsigned char __fastcall__ as_run(const char *name);
extern unsigned int n_msgs;
extern unsigned long as_secs;           /* its time, tenths of a second (the clock's seconds: whole ones) */
extern void (*as_progress_ui)(void);    /* the window's progress (overlay 2's: mapped for it) */

/* pack.c's: the output written (out_kind 0 .cvt, 1 .prg) into the
   current folder; pk_err 0, else why not; pk_name the file's name */
extern unsigned char out_kind;
extern char src_base[40];               /* the source's name without its extension */
extern const char *pk_err;            /* (it points at pk_msg, in main RAM) */
extern char pk_msg[80];
extern char pk_name[44];
extern char pk_hdr[44];                 /* the header used ("" none: the defaults) */
void pack_out(void);                    /* (overlay 5: call_pack) */
void icons_make(void);                  /* (overlay 6: call_icons) its icons to b_anon: icon3 at $A000, icon16 at $A300 */
extern char ic_name3[44], ic_name16[44];    /* icons_make's input; "" none */
extern unsigned char t_cmd, ui_busy, last_ok, ui_res, ui_erec[];
extern char ui_line[96];
#ifdef ASM_TEST
extern char t_path[64], t_log[140];
extern unsigned char t_kind;
#endif
extern unsigned char ic_ok;             /* bit 0 icon3 made, bit 1 icon16 */
extern const char *ic_err;

#endif

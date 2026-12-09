/* Veranda Assembler: what core.c (main RAM: the lines, the
   instructions) and dir.c (the directives: an overlay on the X16) share.
   MIT licence (see LICENSE). */
#ifndef CORE_H
#define CORE_H

#include "as.h"

/* the input stack: a file, a macro's expansion, a .repeat's body */
#define IN_FILE 0
#define IN_MACRO 1
#define IN_REPEAT 2
#define MAXIN 16
struct in {
    unsigned char kind, bank, file, ifd;
    unsigned int addr, line;
    unsigned char sbank, ebank;         /* .repeat: the body's start and end */
    unsigned int saddr, eaddr, slines;  /* (slines: the parent's line at the start) */
    unsigned int arg;                   /* macro: its params and args in the arena; .repeat: the counter's name, 0 none */
    unsigned int count, iter;           /* .repeat; macro: the args given */
    unsigned char np;                   /* macro: params */
};
extern struct in ins[MAXIN];
extern unsigned char nin;
extern struct in *top;
#define ARENA 640
extern char arena[ARENA];
extern unsigned int arena_top;

/* the conditionals: per level bit 0 this branch is on, bit 1 a branch
   was taken, bit 2 the level around it is on, bit 3 .else seen */
#define MAXIF 32
extern unsigned char ifs[MAXIF];
extern unsigned char ifn, active;

/* .include in pass 1: the files, in order, for the next passes */
#define MAXINC 64
extern unsigned char inc_file[MAXINC];
extern unsigned char ninc, inc_at;

extern unsigned char macdef;            /* reading a macro's body: 1 store it (pass 1), 2 skip it */
extern unsigned char macdef_bad;
extern unsigned char any_out, out_full;
extern unsigned int seg_fbase[NSEG + 1];
extern char raw[256];

void FASTCALL push_in(unsigned char kind);
void pop_in(void);
unsigned char FASTCALL get_raw(char *buf);
void FASTCALL emit_w(unsigned int w);
unsigned char range(s32 lo, s32 hi);
/* a macro's params' line (bank b, address a) into the arena at o (the
   commas as 0s); the address after it (its bank in pool_b) */
unsigned int FASTCALL pool_params(unsigned char b, unsigned int a, char *o);
extern unsigned char pool_b;
extern char *pool_o;

/* dir.c (overlay 1 on the X16: core.c calls them through dir_call) */
void FASTCALL directive(unsigned char t);
void FASTCALL cond(unsigned char d);
void FASTCALL mcall(unsigned char t);    /* a macro's call (s_* its symbol) */

#endif

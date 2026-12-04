/* Veranda Console: what bas.c (LOW) gives bas2.c (bank B_HELP).
   MIT licence (LICENSE). */
#ifndef BAS_H
#define BAS_H
extern unsigned char kind;              /* what runs: 1 a line, 2 the line alone (again), 3 RUN */
extern unsigned char pre;               /* source lines before the program's first */
extern unsigned char bad;               /* the program did not prepare (a line runs alone) */
extern unsigned int lnum_n, lnum_t;
unsigned char __fastcall__ pget(unsigned int o);
void __fastcall__ pput(unsigned int o, unsigned char c);
unsigned char __fastcall__ room(unsigned long need);
unsigned int __fastcall__ lnum(unsigned int o);
void __fastcall__ sput(unsigned char c);
void __fastcall__ sputs(const char *s);
unsigned char __fastcall__ sbegin(unsigned long len);
void sprog(void);
void __fastcall__ send(const char *name);
#endif

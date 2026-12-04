/* Veranda Console: a bank's kernel calls through LOW (util.c), their names
   copied below $A000 first (the kernel reads them with its own bank at
   $A000). Included by the banks' files only (cmd.c, dos.c).
   MIT licence (LICENSE). */
#ifndef KWRAP_H
#define KWRAP_H
unsigned char __fastcall__ k_open(const char *n, unsigned char m);
unsigned char __fastcall__ k_chdir(const char *n);
unsigned char __fastcall__ k_del(const char *n);
unsigned char __fastcall__ k_md(const char *n);
unsigned char __fastcall__ k_rd(const char *n);
unsigned char __fastcall__ k_dir(const char *n);
unsigned char __fastcall__ k_ren(const char *a, const char *b);
unsigned char __fastcall__ k_find(const char *n);
unsigned char __fastcall__ k_types(unsigned char t, unsigned char max, const char *cls);
unsigned char __fastcall__ k_getfile(const char *app, const char *doc);
unsigned char __fastcall__ k_write(unsigned char h, const char *s, unsigned int n);
unsigned int __fastcall__ k_bread(unsigned char h, unsigned char b);
void __fastcall__ k_bput(unsigned char b, unsigned int at, const void *s, unsigned int n);
unsigned char __fastcall__ l_put(unsigned char i, const char *s);
char *__fastcall__ l_get(unsigned char i);
#define FOpen(n, m)     k_open(n, m)
#define ChDir(n)        k_chdir(n)
#define FDelete(n)      k_del(n)
#define MkDir(n)        k_md(n)
#define RmDir(n)        k_rd(n)
#define DirOpen(n)      k_dir(n)
#define FRename(a, b)   k_ren(a, b)
#define FindFile(n)     k_find(n)
#endif

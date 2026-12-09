/* Veranda Console (DECISIONS V400, V405): LOW's shared parts: words and
   names, the current folder, the buffers every part shares, and the doors
   into the banks B_CMD (cmd.c) and B_DOS (dos.c).

   A bank's code runs at $A000 with its bank mapped, so what the kernel
   reads (a name, a box, a buffer) and what two banks share lives here, in
   main RAM: the banks' kernel calls go through kwrap.h's k_* (their names
   copied into kb1, kb2 first), a bank's own variables only its code uses.

   MIT licence (LICENSE). */
#include <string.h>
#include "con.h"

char cwd[PATHMAX + 1] = "/";
unsigned char lastst;
char t1[PATHMAX + 8], t2[PATHMAX + 8];
char dir[PATHMAX + 2], sdir[PATHMAX + 2];
char kb1[PATHMAX + 8], kb2[PATHMAX + 8];
char big[PATHMAX * 2 + 64];
unsigned char de[128];
unsigned char io[256];
char help_arg[16];
unsigned char job;                      /* busy's kind: 1 TYPE, 2 MORE (dos.c), 3 LIST (bas.c) */
char *xa;                               /* the doors' arguments */
unsigned char xb, xr;

char *skipb(char *s)
{
    while (*s == ' ')
        ++s;
    return s;
}

unsigned char __fastcall__ upc(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

static unsigned char is_wch(unsigned char c)
{
    c = upc(c);
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$' || c == '%';
}

/* s starts with the word w (capitals) as a whole word: its length, else 0
   ("." and "/" end a word: CD.., DIR/W) */
unsigned char __fastcall__ word_is(const char *s, const char *w)
{
    unsigned char i;
    for (i = 0; w[i]; ++i)
        if (upc(s[i]) != w[i])
            return 0;
    return is_wch(s[i]) ? 0 : i;
}

/* the next argument of s into out (quotes taken off; a name with blanks
   needs them): past it */
char *__fastcall__ arg(char *s, char *out)
{
    unsigned char n = 0;
    s = skipb(s);
    if (*s == '"') {
        ++s;
        while (*s && *s != '"' && n < PATHMAX)
            out[n++] = *s++;
        if (*s == '"')
            ++s;
    } else
        while (*s && *s != ' ' && n < PATHMAX)
            out[n++] = *s++;
    out[n] = 0;
    return s;
}

unsigned char __fastcall__ is_ext(const char *n, const char *e)
{
    unsigned char a = strlen(n), b = strlen(e), i;
    if (a <= b)
        return 0;
    n += a - b;
    for (i = 0; i < b; ++i)
        if (upc(n[i]) != upc(e[i]))
            return 0;
    return 1;
}

/* does name n match the pattern p? * any run, ? one character, case
   blind; "*.*" also takes a name without a dot (a loop with one
   backtrack point: the last *) */
unsigned char __fastcall__ wild(const char *p, const char *n)
{
    const char *sp = 0, *sn = 0;
    if (!strcmp(p, "*.*"))
        return 1;
    for (;;) {
        if (*p == '*') {
            while (*p == '*')
                ++p;
            if (!*p)
                return 1;
            sp = p;
            sn = n;
            continue;
        }
        if (!*n)
            return !*p;
        if (*p && (*p == '?' || upc(*p) == upc(*n))) {
            ++p;
            ++n;
            continue;
        }
        if (!sp)
            return 0;
        p = sp;
        n = ++sn;
    }
}

void cwd_set(void)
{
    strcpy((char *)curDirName, cwd);
}

/* the folder p (absolute, or from cwd; ".." a step up) made current:
   cwd and curDirName follow; 0, or the kernel's error (cwd as it was) */
unsigned char __fastcall__ cd_to(const char *p)
{
    static char np[PATHMAX + 2], part[PATHMAX + 1];
    unsigned char n, k, e;
    if (*p == '/' || *p == '\\') {
        np[0] = '/';
        np[1] = 0;
    } else
        strcpy(np, cwd);
    while (*p) {
        while (*p == '/' || *p == '\\')
            ++p;
        for (k = 0; *p && *p != '/' && *p != '\\' && k < PATHMAX; )
            part[k++] = *p++;
        part[k] = 0;
        if (!k || (k == 1 && part[0] == '.'))
            continue;
        n = strlen(np);
        if (k == 2 && part[0] == '.' && part[1] == '.') {
            while (n > 1 && np[n - 1] != '/')
                --n;
            if (n > 1)
                --n;
            np[n] = 0;
            continue;
        }
        if (n + k + 1 > PATHMAX)
            return DOS_ERROR;
        if (n > 1)
            np[n++] = '/';
        strcpy(np + n, part);
    }
    e = ChDir(np);
    lastst = dosStatus;
    if (e) {
        ChDir(cwd);
        return e;
    }
    strcpy(cwd, np);
    cwd_set();
    return 0;
}

void __fastcall__ say_err(unsigned char e)
{
    if (e == FILE_NOT_FOUND)
        scr_line("File not found.");
    else if (e == FILE_EXISTS)
        scr_line("A file of that name exists already.");
    else if (e == TOO_MANY_FILES)
        scr_line("Too many files open.");
    else {
        scr_puts("DOS error ");
        scr_putu(dosStatus, 0);
        scr_line(".");
    }
}

/*---------------------------------------------------------------
  the banks' kernel calls (kwrap.h): names copied below $A000 first
 ---------------------------------------------------------------*/
static char *k1(const char *s)
{
    strncpy(kb1, s, sizeof kb1 - 1);
    kb1[sizeof kb1 - 1] = 0;
    return kb1;
}

static char *k2(const char *s)
{
    strncpy(kb2, s, sizeof kb2 - 1);
    kb2[sizeof kb2 - 1] = 0;
    return kb2;
}

unsigned char __fastcall__ k_open(const char *n, unsigned char m) { return FOpen(k1(n), m); }
unsigned char __fastcall__ k_chdir(const char *n) { return ChDir(k1(n)); }
unsigned char __fastcall__ k_del(const char *n) { return FDelete(k1(n)); }
unsigned char __fastcall__ k_md(const char *n) { return MkDir(k1(n)); }
unsigned char __fastcall__ k_rd(const char *n) { return RmDir(k1(n)); }
unsigned char __fastcall__ k_dir(const char *n) { return DirOpen(k1(n)); }
unsigned char __fastcall__ k_ren(const char *a, const char *b) { return FRename(k1(a), k2(b)); }
unsigned char __fastcall__ k_find(const char *n) { return FindFile(k1(n)); }
unsigned char __fastcall__ k_types(unsigned char t, unsigned char max, const char *cls)
{
    return FindFTypes(io, t, max, cls ? k2(cls) : 0);
}
unsigned char __fastcall__ k_getfile(const char *app, const char *doc)
{
    return GetFile(k1(app), ST_LD_DATA, 0, k2(doc), 0);
}
unsigned char __fastcall__ k_write(unsigned char h, const char *s, unsigned int n)
{
    memcpy(big, s, n);
    return FWrite(h, big, n);
}
void __fastcall__ k_tobasic(const char *cmd)
{
    r1 = TOBASIC_KEEP;
    ToBASIC((void *)cmd);
}

/* bank b's $A000 from file h (8191 bytes at most): the bytes read */
unsigned int __fastcall__ k_bread(unsigned char h, unsigned char b)
{
    unsigned int n;
    RAMBANK = b;
    n = FRead(h, (void *)0xA000, 8191);
    RAMBANK = appBank;
    return n;
}

void __fastcall__ k_bput(unsigned char b, unsigned int at, const void *s, unsigned int n)
{
    memcpy(big, s, n);
    RAMBANK = b;
    memcpy((void *)at, big, n);
    RAMBANK = appBank;
}

/* the wildcards' names: list_b, 64 bytes each */
static unsigned char list_b;
unsigned char __fastcall__ l_put(unsigned char i, const char *s)
{
    if (!list_b)
        list_b = BankAlloc(1);
    if (!list_b || i >= 127)
        return 0;
    strcpy(t2, s);
    RAMBANK = list_b;
    strcpy((char *)0xA000 + i * 64, t2);
    RAMBANK = appBank;
    return 1;
}

char *__fastcall__ l_get(unsigned char i)
{
    RAMBANK = list_b;
    strcpy(t2, (char *)0xA000 + i * 64);
    RAMBANK = appBank;
    return t2;
}

/*---------------------------------------------------------------
  the doors: a bank's routine with its arguments in xa, xb (its answer
  in xr)
 ---------------------------------------------------------------*/
void x_run(void), d_dir(void), d_copy(void), d_del(void), d_ren(void), d_type(void), d_dos(void);
void d_status(void), d_step(void), d_stop(void), d_key(void), d_answer(void), d_try(void);

void __fastcall__ run_line(char *s) { xa = s; XCALL(B_CMD, x_run); }
void __fastcall__ c_dir(char *a, unsigned char x16) { xa = a; xb = x16; XCALL(B_DOS, d_dir); }
void __fastcall__ c_copy(char *a) { xa = a; XCALL(B_DOS, d_copy); }
void __fastcall__ c_del(char *a) { xa = a; XCALL(B_DOS, d_del); }
void __fastcall__ c_ren(char *a) { xa = a; XCALL(B_DOS, d_ren); }
void __fastcall__ c_type(char *a, unsigned char more) { xa = a; xb = more; XCALL(B_DOS, d_type); }
void __fastcall__ c_dos(char *a) { xa = a; XCALL(B_DOS, d_dos); }
void c_status(void) { XCALL(B_DOS, d_status); }
void __fastcall__ dos_answer(unsigned char yes) { xb = yes; XCALL(B_DOS, d_answer); }
unsigned char __fastcall__ try_file(char *s) { xa = s; XCALL(B_CMD, d_try); return xr; }   /* (run.c: B_CMD) */

void job_list(void)
{
    job = 3;
    busy = 1;
    scr_status(0);
}

void job_done(void)
{
    job = 0;
    busy = 0;
    scr_endl();
    scr_status(0);
}

void job_step(void)
{
    if (job == 3)
        list_step();
    else
        XCALL(B_DOS, d_step);
}

void job_stop(void)
{
    if (job == 3) {
        job_done();
        scr_line("(stopped)");
    } else
        XCALL(B_DOS, d_stop);
}

void job_key(void)
{
    if (job != 3)
        XCALL(B_DOS, d_key);
}

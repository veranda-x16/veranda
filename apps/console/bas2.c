/* Veranda Console (DECISIONS V402): the commands on the program in memory
   (bank B_HELP, beside HELP; bas.c's doors come here): a numbered line
   stored or deleted, RUN, LIST (a job), LOAD, SAVE. The program's bytes
   through bas.c's pget and pput (LOW maps its banks), the kernel's calls
   through kwrap.h.

   MIT licence (LICENSE). */
#include <string.h>
#include "con.h"
#include "bas.h"
#include "kwrap.h"

/* bytes [at, len) moved by d (d > 0: up, room made; d < 0: down) */
static void pshift(unsigned int at, int d)
{
    unsigned int i;
    if (d > 0) {
        for (i = prog_len; i > at; --i)
            pput(i - 1 + d, pget(i - 1));
    } else
        for (i = at; i < prog_len; ++i)
            pput(i + d, pget(i));
    prog_len += d;
}

/* "10 PRINT X" stored in its place (by number), or "10" alone deletes it */
void b_line(void)
{
    char *s = xa;
    unsigned long n = 0;
    unsigned int o = 0, e, m, k;
    unsigned char l, i;
    while (*s >= '0' && *s <= '9')
        n = n * 10 + (*s++ - '0');
    if (!n || n > 65535u) {
        scr_line("Line numbers are 1 to 65535.");
        return;
    }
    if (*s == ' ')
        ++s;
    l = strlen(s);
    while (l && s[l - 1] == ' ')
        --l;
    bad = 0;
    /* where: the line of that number, or the first with a bigger one */
    while (o < prog_len) {
        e = lnum(o);
        m = lnum_n;
        if (m && m >= n) {
            if (m == n)                 /* replaced: out first */
                pshift(e, -(int)(e - o));
            break;
        }
        o = e;
    }
    if (*skipb(s) == 0)
        return;
    /* "n " text LF */
    {
        char num[6];
        unsigned char d = 0;
        unsigned int v = (unsigned int)n;
        do {
            num[d++] = '0' + v % 10;
            v /= 10;
        } while (v);
        k = d + 1 + l + 1;
        if (!room((unsigned long)prog_len + k)) {
            scr_line("Out of memory: the program is too big.");
            return;
        }
        pshift(o, k);
        while (d)
            pput(o++, num[--d]);
        pput(o++, ' ');
        for (i = 0; i < l; ++i)
            pput(o++, s[i]);
        pput(o, 10);
    }
}

static void run_prog(unsigned int n)
{
    if (!prog_len) {
        scr_line("There is no program: type its numbered lines, or LOAD one.");
        return;
    }
    bas_clr();
    if (!sbegin((unsigned long)prog_len + 12))
        return;
    pre = 0;
    if (n) {
        char t[8];
        unsigned char d = 0;
        sputs("GOTO ");
        do {
            t[d++] = '0' + n % 10;
            n /= 10;
        } while (n);
        while (d)
            sput(t[--d]);
        sput(10);
        pre = 1;
    }
    sprog();
    kind = 3;
    send(prog_name[0] ? prog_name : "the program");
}

static void load(char *a, unsigned char run);
void b_run(void)
{
    char *a = skipb(xa);
    unsigned int n = 0;
    if (*a && (*a < '0' || *a > '9')) {         /* RUN "name": loaded first */
        load(a, 1);
        return;
    }
    while (*a >= '0' && *a <= '9')
        n = n * 10 + (*a++ - '0');
    run_prog(n);
}

/*---------------------------------------------------------------
  LIST: a job, some lines at each pass of the main loop
 ---------------------------------------------------------------*/
static unsigned int lo, hi, lat;
void b_list(void)
{
    char *a = skipb(xa);
    lo = 0;
    hi = 65535u;
    if (*a >= '0' && *a <= '9') {
        while (*a >= '0' && *a <= '9')
            lo = lo * 10 + (*a++ - '0');
        hi = lo;
    }
    a = skipb(a);
    if (*a == '-') {
        a = skipb(a + 1);
        hi = 65535u;
        if (*a >= '0' && *a <= '9') {
            hi = 0;
            while (*a >= '0' && *a <= '9')
                hi = hi * 10 + (*a++ - '0');
        }
    }
    lat = 0;
    job_list();
}

void b_step(void)
{
    unsigned int e, i;
    unsigned char k;
    for (k = 0; k < 16; ++k) {
        if (lat >= prog_len) {
            job_done();
            return;
        }
        e = lnum(lat);
        if (!lnum_n || (lnum_n >= lo && lnum_n <= hi)) {
            for (i = lat; i < e && pget(i) != 10; ++i)
                scr_put(pget(i));
            scr_nl();
        }
        lat = e;
    }
    scr_show();
}

/*---------------------------------------------------------------
  LOAD, SAVE: a .bas text file
 ---------------------------------------------------------------*/
static char nm[PATHMAX + 6];
static unsigned char fname(char *a)
{
    a = skipb(a);
    if (*a == '"')
        arg(a, nm);
    else {
        strcpy(nm, a);
        a = nm + strlen(nm);
        while (a > nm && a[-1] == ' ')
            *--a = 0;
    }
    return nm[0] != 0;
}

static unsigned char opened(unsigned char h)
{
    if (h >= 2 && h <= 9 && dosStatus < 20)
        return 1;
    if (h >= 2 && h <= 9)
        FClose(h);
    return 0;
}

static void load(char *a, unsigned char run)
{
    unsigned char h, c, cr = 0, first = 1;
    unsigned int n, i;
    if (!fname(a)) {
        scr_line("LOAD needs a program's name.");
        return;
    }
    h = FOpen(nm, 'r');
    if (!opened(h) && !strchr(nm, '.')) {
        strcat(nm, ".bas");
        h = FOpen(nm, 'r');
    }
    if (!opened(h)) {
        scr_line("File not found.");
        return;
    }
    bas_new();
    while ((n = FRead(h, io, sizeof io)) != 0) {
        if (first && n >= 2 && io[0] == 0x01 && io[1] == 0x08) {
            FClose(h);
            scr_line("That is an X16 program (a .PRG): type its name to run it.");
            return;
        }
        first = 0;
        for (i = 0; i < n; ++i) {
            c = io[i];
            if (c == 10 && cr) {
                cr = 0;
                continue;
            }
            cr = c == 13;
            if (c == 13)
                c = 10;
            if (!c)
                continue;
            if (!room((unsigned long)prog_len + 1)) {
                FClose(h);
                bas_new();
                scr_line("The program is too big (64 KB of text at most).");
                return;
            }
            pput(prog_len++, c);
        }
        if (n < sizeof io)
            break;
    }
    FClose(h);
    if (prog_len && pget(prog_len - 1) != 10 && room((unsigned long)prog_len + 1))
        pput(prog_len++, 10);
    strcpy(prog_name, nm);
    if (run) {
        run_prog(0);
        return;
    }
    scr_puts("Loaded ");
    scr_puts(nm);
    scr_puts(": ");
    scr_putu(bas_lines(), 0);
    scr_line(" lines.");
}

void b_load(void)
{
    load(xa, xb);
}

void b_save(void)
{
    unsigned char h;
    unsigned int o, n, k;
    if (!fname(xa)) {
        if (!prog_name[0]) {
            scr_line("SAVE needs the program's name.");
            return;
        }
        strcpy(nm, prog_name);
    }
    if (!strchr(nm, '.'))
        strcat(nm, ".bas");
    h = FOpen(nm, 'w');
    if (h < 2 || h > 9) {
        say_err(DOS_ERROR);
        return;
    }
    for (o = 0; o < prog_len; o += n) {
        n = prog_len - o > sizeof io ? sizeof io : prog_len - o;
        for (k = 0; k < n; ++k)
            io[k] = pget(o + k);
        if (FWrite(h, io, n))
            break;
    }
    FClose(h);
    lastst = dosStatus;
    strcpy(prog_name, nm);
    scr_puts("Saved ");
    scr_puts(nm);
    scr_puts(" (");
    scr_putu(prog_len, 1);
    scr_line(" bytes).");
}

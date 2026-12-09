/* Veranda Console (DECISIONS V405): what a line means (bank B_CMD; util.c's
   run_line comes here through its door).

     a number first            a program line (bas.c): stored, or deleted
     @ ...                     the X16's DOS shorthand (@$, @CD:name, @ alone)
     DOS"..." or DOS alone     the X16's DOS command
     a command's name          DIR, CD, MD, RD, COPY, DEL, REN, TYPE, MORE,
                               CLS, VER, MEM, DATE, TIME, ECHO, HELP, EXIT
                               (and CHDIR, MKDIR, RMDIR, ERASE, RENAME);
                               NEW, LIST, RUN, LOAD, SAVE, CLR
                               (not when "=" or "(" follows it: then it is
                               BASIC, a variable's name; nor COPY with a
                               number, VeraBASIC's COPY of the screen)
     a file's name             a program (.PRG), a BASIC program (.BAS), a
                               script (.BAT), a Veranda application or a
                               document: started (dos.c d_try)
     anything else             BASIC: VeraBASIC runs it at once (bas.c)

   MIT licence (LICENSE). */
#include <string.h>
#include "con.h"
#include "kwrap.h"

/* the rest of the line as one name (quotes, if any, taken off) */
static void rest(char *s, char *out)
{
    unsigned char n;
    s = skipb(s);
    if (*s == '"') {
        arg(s, out);
        return;
    }
    for (n = 0; *s && n < PATHMAX; )
        out[n++] = *s++;
    while (n && out[n - 1] == ' ')
        --n;
    out[n] = 0;
}

/* DATE, TIME: shown; with an argument set (SetClock) */
static void two(unsigned char n)
{
    scr_put('0' + n / 10);
    scr_put('0' + n % 10);
}

static unsigned int v[3];
static unsigned char nums(char *s)
{
    unsigned char n = 0;
    s = skipb(s);
    while (*s && n < 3) {
        if (*s < '0' || *s > '9')
            return 0;
        v[n] = 0;
        while (*s >= '0' && *s <= '9')
            v[n] = v[n] * 10 + (*s++ - '0');
        ++n;
        if (*s == '-' || *s == ':' || *s == '.' || *s == '/')
            ++s;
        else if (*s && *s != ' ')
            return 0;
        s = skipb(s);
    }
    return n;
}

static void c_date(char *a, unsigned char time)
{
    unsigned char n;
    a = skipb(a);
    if (*a) {
        n = nums(a);
        if (time) {
            if (n < 2 || v[0] > 23 || v[1] > 59 || (n == 3 && v[2] > 59)) {
                scr_line("The time is hh:mm or hh:mm:ss, as 14:05.");
                return;
            }
            SetClock(year + 100, month, day, v[0], v[1], n == 3 ? v[2] : 0, 1);
        } else {
            if (n != 3 || v[0] < 1980 || v[0] > 2099 || !v[1] || v[1] > 12 || !v[2] || v[2] > 31) {
                scr_line("The date is yyyy-mm-dd, as 2026-11-29.");
                return;
            }
            SetClock(v[0] - 1900, v[1], v[2], hour, minutes, seconds, 1);
        }
    }
    if (time) {
        scr_puts("The time is ");
        two(hour);
        scr_put(':');
        two(minutes);
        scr_put(':');
        two(seconds);
    } else {
        scr_puts("The date is ");
        scr_putu(2000u + year, 0);    /* year is 0-99 (V681) */
        scr_put('-');
        two(month);
        scr_put('-');
        two(day);
    }
    scr_line(".");
}

static void c_mem(void)
{
    unsigned int k;
    TaskCtl(TASK_INFO, 0xFF, io);
    scr_puts("RAM banks for programs: ");
    scr_putu(io[TS_BANKS], 0);
    scr_puts(", free now: ");
    scr_putu(io[TS_FREE], 0);
    scr_puts(" (");
    scr_putu((unsigned long)io[TS_FREE] * 8, 1);
    scr_line(" KB).");
    scr_puts("Veranda Console holds ");
    scr_putu(CON_RECS + 1 + (con_sb != 0) + (con_sv[0] != 0) + (con_sv[1] != 0) + 1 + prog_nb + (feed_b != 0), 0);
    scr_line(" banks (code, screen, scrollback, history, variables, program).");
    scr_puts("Main RAM for a BASIC program's names: ");
    scr_putu(0x8600 - dynbase, 1);
    scr_line(" bytes.");
    scr_puts("The program in memory: ");
    k = bas_lines();
    scr_putu(k, 0);
    scr_puts(k == 1 ? " line, " : " lines, ");
    scr_putu(prog_len, 1);
    scr_line(" bytes.");
}

static void c_ver(void)
{
    scr_line("Veranda Console 1.0, with VeraBASIC 1.0.");
    scr_puts("Veranda, API level ");
    scr_putu(GetVersion(), 0);
    scr_line(".");
}

static void c_echo(char *a)
{
    a = skipb(a);
    if (word_is(a, "OFF") && !a[3]) {
        echo_on = 0;
        return;
    }
    if (word_is(a, "ON") && !a[2]) {
        echo_on = 1;
        return;
    }
    if (!*a) {
        scr_line(echo_on ? "ECHO is on." : "ECHO is off.");
        return;
    }
    scr_line(a);
}

/* the commands: their names, then each one's number */
#define C_DIR 1
#define C_CD 2
#define C_MD 3
#define C_RD 4
#define C_COPY 5
#define C_DEL 6
#define C_REN 7
#define C_TYPE 8
#define C_MORE 9
#define C_CLS 10
#define C_VER 11
#define C_MEM 12
#define C_DATE 13
#define C_TIME 14
#define C_ECHO 15
#define C_HELP 16
#define C_EXIT 17
#define C_NEW 18
#define C_LIST 19
#define C_RUN 20
#define C_LOAD 21
#define C_SAVE 22
#define C_CLR 23
static const char *const cnames[] = {
    "DIR", "CD", "CHDIR", "MD", "MKDIR", "RD", "RMDIR", "COPY", "DEL", "ERASE", "REN", "RENAME",
    "TYPE", "MORE", "CLS", "VER", "MEM", "DATE", "TIME", "ECHO", "HELP", "EXIT",
    "NEW", "LIST", "RUN", "LOAD", "SAVE", "CLR", 0 };
static const unsigned char cnum[] = {
    C_DIR, C_CD, C_CD, C_MD, C_MD, C_RD, C_RD, C_COPY, C_DEL, C_DEL, C_REN, C_REN,
    C_TYPE, C_MORE, C_CLS, C_VER, C_MEM, C_DATE, C_TIME, C_ECHO, C_HELP, C_EXIT,
    C_NEW, C_LIST, C_RUN, C_LOAD, C_SAVE, C_CLR };

/* X16 BASIC's ",8" (",8,1") after a name: left out */
static void no_dev(char *a)
{
    char *q = strrchr(a, ',');
    if (q && q > a && *skipb(q + 1) >= '0' && *skipb(q + 1) <= '9') {
        *q = 0;
        no_dev(a);
    }
}

void x_run(void)
{
    unsigned char i, n, c;
    char *a, *s = skipb(xa);
    n = strlen(s);
    while (n && s[n - 1] == ' ')
        s[--n] = 0;
    if (!n)
        return;
    if (*s >= '0' && *s <= '9') {
        bas_line(s);
        return;
    }
    if (*s == '@') {
        c_dos(skipb(s + 1));
        return;
    }
    if ((n = word_is(s, "DOS")) != 0) {
        a = skipb(s + n);
        if (!*a || *a == '"') {
            if (*a == '"') {
                ++a;
                n = strlen(a);
                if (n && a[n - 1] == '"')
                    a[n - 1] = 0;
            }
            c_dos(a);
            return;
        }
    }
    for (i = 0; cnames[i]; ++i) {
        n = word_is(s, cnames[i]);
        if (!n)
            continue;
        a = skipb(s + n);
        if (*a == '=' || *a == '(')
            break;                      /* (a variable of that name: BASIC) */
        c = cnum[i];
        if (c == C_COPY && ((*a >= '0' && *a <= '9') || *a == '-'))
            break;                      /* (VeraBASIC's COPY of the screen) */
        switch (c) {
        case C_DIR: c_dir(a, 0); return;
        case C_CD:
            if (!*a) {
                scr_line(cwd);
                return;
            }
            rest(a, t1);
            if (cd_to(t1))
                scr_line("No such folder.");
            else
                scr_status(0);          /* (V685) the status bar's folder at once */
            return;
        case C_MD:
            rest(a, t1);
            if (!t1[0])
                scr_line("MD needs the new folder's name.");
            else if (MkDir(t1)) {
                lastst = dosStatus;
                scr_line(dosStatus == 63 ? "That name is taken already." : "The folder could not be made.");
            } else
                lastst = 0;
            return;
        case C_RD:
            rest(a, t1);
            if (!t1[0])
                scr_line("RD needs the folder's name.");
            else if (RmDir(t1) || !ChDir(t1)) {        /* (still there: not empty) */
                lastst = dosStatus;
                ChDir(cwd);
                scr_line("The folder could not be removed (it must be empty).");
            } else
                lastst = 0;
            return;
        case C_COPY: c_copy(a); return;
        case C_DEL: c_del(a); return;
        case C_REN: c_ren(a); return;
        case C_TYPE: c_type(a, 0); return;
        case C_MORE: c_type(a, 1); return;
        case C_CLS:
            scr_cls();
            return;
        case C_VER: c_ver(); return;
        case C_MEM: c_mem(); return;
        case C_DATE: c_date(a, 0); return;
        case C_TIME: c_date(a, 1); return;
        case C_ECHO: c_echo(a); return;
        case C_HELP:
            arg(a, t1);
            for (n = 0; n < 15 && t1[n]; ++n)
                help_arg[n] = upc(t1[n]);
            help_arg[n] = 0;
            XCALL(B_HELP, help_show);
            return;
        case C_EXIT:
            quit_req = 1;
            return;
        case C_NEW: bas_new(); return;
        case C_LIST: bas_list(a); return;
        case C_RUN:
            no_dev(a);
            bas_run(a);
            return;
        case C_LOAD:
            no_dev(a);
            bas_load(a, 0);
            return;
        case C_SAVE:
            no_dev(a);
            bas_save(a);
            return;
        case C_CLR: bas_clr(); return;
        }
    }
    if (try_file(s))
        return;
    bas_imm(s);
}

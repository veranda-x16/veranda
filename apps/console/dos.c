/* Veranda Console (DECISIONS V405, V406): the file commands, in both
   styles: MS-DOS's names (DIR, COPY, DEL, REN, TYPE, MORE) and the X16's
   DOS"..." forms (DOS"$", DOS"CD:", DOS"S:", DOS"R:new=old", DOS"C:new=old",
   DOS"MD:", DOS"RD:", DOS"I", the status), with Veranda's long names as the
   card has them (FAT names up to 63 characters; a Veranda program is its
   ".cvt" file). Wildcards: * and ? in the last part of a name, case blind.
   A program or document named by itself is started (d_try).

   Bank B_DOS: each d_* is a door of util.c (its arguments in xa, xb, its
   answer in xr); the kernel's calls go through kwrap.h.

   MIT licence (LICENSE). */
#include <string.h>
#include <vrcs.h>
#include "con.h"
#include "kwrap.h"

static unsigned char jh, jrow, jwait;   /* TYPE, MORE: the file, the rows since a pause, waiting for a key */
static unsigned char jcol;
static unsigned int jn, ji;

static unsigned char has_wild(const char *s)
{
    return strchr(s, '*') || strchr(s, '?');
}

/* path p: its folder (absolute: dir; "?" when there is none) and its
   last part (the returned pointer, in p) */
static char *split(char *p)
{
    static char keep[PATHMAX + 1];
    char *s = strrchr(p, '/');
    if (!s) {
        strcpy(dir, cwd);
        return p;
    }
    *s = 0;
    if (s == p)
        strcpy(dir, "/");
    else {
        strcpy(keep, cwd);
        if (cd_to(p)) {
            *s = '/';
            strcpy(dir, "?");
            return s + 1;
        }
        strcpy(dir, cwd);
        cd_to(keep);
    }
    *s = '/';
    return s + 1;
}

static unsigned char go(void)           /* into dir; 0 if it is there */
{
    if (dir[0] == '?')
        return 1;
    return ChDir(dir);
}

static void back(void)
{
    ChDir(cwd);
}

/* the files (dirs: the folders) of the current folder that match p, into
   l_put's list; their count */
static unsigned char collect(const char *p, unsigned char dirs)
{
    unsigned char n = 0;
    if (DirOpen("*"))
        return 0;
    while (!DirNext(de)) {
        char *nm = (char *)de + 3;
        if (nm[0] == '.' || (de[0] == 'D') != dirs || !wild(p, nm))
            continue;
        if (l_put(n, nm))
            ++n;
    }
    return n;
}

/*---------------------------------------------------------------
  DIR, and the X16's DOS"$"
 ---------------------------------------------------------------*/
static unsigned char hex(unsigned char c)
{
    return c <= '9' ? c - '0' : (c & 0x0F) + 9;
}

static char dp[PATHMAX + 2];
static void dir_list(char *a, unsigned char x16)
{
    unsigned char wide = 0, first = 1, nf = 0, nd = 0, l, i, k, isd, col = 0;
    unsigned long size, total = 0;
    char *pat = "*", *q, *n, *d;
    dp[0] = 0;
    for (;;) {                          /* the switches and the name */
        a = skipb(a);
        if (!*a)
            break;
        if (*a == '/' && (upc(a[1]) == 'W' || upc(a[1]) == 'P' || upc(a[1]) == 'A') && (!a[2] || a[2] == ' ')) {
            if (upc(a[1]) == 'W')
                wide = 1;
            a += 2;
            continue;
        }
        a = arg(a, dp);
    }
    strcpy(dir, cwd);
    if (dp[0]) {
        strcpy(sdir, cwd);
        if (!has_wild(dp) && !cd_to(dp)) {      /* a folder: its entries */
            strcpy(dir, cwd);
            cd_to(sdir);
        } else {
            pat = split(dp);
            if (!*pat)
                pat = "*";
        }
        if (go()) {
            scr_line("No such folder.");
            return;
        }
    }
    if (x16) {
        scr_puts("0 \"");
        scr_puts(dir);
        scr_line("\"");
    } else {
        scr_puts(" Folder of ");
        scr_line(dir);
        scr_nl();
    }
    if (DirOpen("=L")) {
        scr_line("The folder could not be read.");
        back();
        return;
    }
    de[125] = 0;
    while (!DirNext(de)) {
        char *t = (char *)de + 3;
        if (first) {                    /* the header: the card's name */
            first = 0;
            continue;
        }
        q = strchr(t, '"');
        if (!q) {                       /* the footer: the free space */
            if (col)
                scr_nl();
            col = 0;
            k = 0;
            if (x16) {
                scr_putu((unsigned int)(de[1] | de[2] << 8), 0);
                scr_puts(" ");
                scr_line(skipb(t));
            } else {
                scr_puts("     ");
                scr_putu(nf, 0);
                scr_puts(nf == 1 ? " file    " : " files   ");
                scr_putu(total, 1);
                scr_line(" bytes");
                scr_puts("     ");
                scr_putu(nd, 0);
                scr_puts(nd == 1 ? " folder  " : " folders ");
                scr_putu((unsigned int)(de[1] | de[2] << 8), 1);
                scr_put(' ');
                t = skipb(t);
                for (i = 0; t[i] > ' ' && t[i] != '.'; ++i)
                    ;
                for (k = 0; k < i; ++k)         /* (KB, MB, GB; blocks) */
                    scr_put(i > 2 && t[k] >= 'A' && t[k] <= 'Z' ? t[k] | 0x20 : t[k]);
                scr_line(" free");
            }
            continue;
        }
        n = ++q;
        q = strchr(q, '"');
        if (!q)
            continue;
        *q++ = 0;
        l = strlen(n);
        if (!l || n[0] == '.' || !wild(pat, n))
            continue;
        q = skipb(q);
        isd = q[0] == 'D' && q[1] == 'I' && q[2] == 'R';
        if (*q)
            q += 3;
        while (*q == ' ' || *q == '<')
            ++q;
        d = 0;
        if (q[0] >= '0' && q[0] <= '9' && q[4] == '-' && q[7] == '-' && q[13] == ':') {
            d = q;
            q += 19;
            q = skipb(q);
        }
        size = 0;
        if (q[0] && q[1] && q[2] == ' ') {
            q += 3;
            for (i = 0; i < 8 && q[i] > ' '; ++i)
                size = size << 4 | hex(q[i]);
        } else
            size = (unsigned long)(de[1] | de[2] << 8) << 10;
        if (isd)
            ++nd;
        else {
            ++nf;
            total += size;
        }
        if (x16) {
            scr_putu(isd ? 0 : (size + 1023) >> 10, 0);
            scr_puts("   \"");
            scr_puts(n);
            scr_puts("\" ");
            scr_line(isd ? "DIR" : "PRG");
        } else if (wide) {
            k = l + (isd ? 2 : 0);
            k = k < 18 ? 18 : k + 2;
            if (col + k > W) {
                scr_nl();
                col = 0;
            }
            if (isd)
                scr_put('[');
            scr_puts(n);
            if (isd)
                scr_put(']');
            for (i = l + (isd ? 2 : 0); i < k; ++i)
                scr_put(' ');
            col += k;
        } else {
            if (d) {
                d[10] = 0;
                d[16] = 0;
                scr_puts(d);
                scr_puts("  ");
                scr_puts(d + 11);
            } else
                scr_puts("                 ");
            if (isd)
                scr_puts("    <DIR>          ");
            else {
                unsigned long s = size;     /* (the size right-aligned) */
                k = 1;
                while (s >= 10) {
                    s /= 10;
                    ++k;
                }
                k += (k - 1) / 3;
                for (i = k; i < 18; ++i)
                    scr_put(' ');
                scr_putu(size, 1);
                scr_put(' ');
            }
            scr_line(n);
        }
    }
    if (col)
        scr_nl();
    back();
}

void d_dir(void)
{
    dir_list(xa, xb);
}

/*---------------------------------------------------------------
  COPY, DEL, REN
 ---------------------------------------------------------------*/
/* one file: from sdir/name to dir/to; 0 or the kernel's error */
static unsigned char copy1(const char *name, const char *to)
{
    unsigned char h1, h2, e = 0;
    unsigned int n;
    if (!strcmp(sdir, dir) && !strcmp(name, to))
        return FILE_EXISTS;
    if (ChDir(sdir))
        return FILE_NOT_FOUND;
    h1 = FOpen(name, 'r');
    if (h1 < 2 || h1 > 9 || dosStatus >= 20) {
        if (h1 >= 2 && h1 <= 9)
            FClose(h1);
        return FILE_NOT_FOUND;
    }
    if (ChDir(dir)) {
        FClose(h1);
        return FILE_NOT_FOUND;
    }
    h2 = FOpen(to, 'w');
    if (h2 < 2 || h2 > 9) {
        FClose(h1);
        return DOS_ERROR;
    }
    for (;;) {
        n = FRead(h1, io, sizeof io);
        if (!n)
            break;
        if (FWrite(h2, io, n)) {
            e = DOS_ERROR;
            break;
        }
        if (n < sizeof io)
            break;
    }
    FClose(h2);
    FClose(h1);
    return e;
}

static char src[PATHMAX + 2], dst[PATHMAX + 2];
void d_copy(void)
{
    char *sn, *dn, *a = xa;
    unsigned char n, i, e, todir = 0, done = 0;
    a = arg(a, src);
    arg(a, dst);
    if (!src[0]) {
        scr_line("COPY needs a file's name, and where it goes.");
        return;
    }
    if (!dst[0])
        strcpy(dst, ".");
    sn = split(src);
    strcpy(sdir, dir);
    /* the destination: a folder (the same names in it), or a name */
    strcpy(t2, cwd);
    if (!has_wild(dst) && !cd_to(dst)) {
        strcpy(dir, cwd);
        cd_to(t2);
        todir = 1;
        dn = 0;
    } else
        dn = split(dst);
    if (sdir[0] == '?' || dir[0] == '?') {
        scr_line("No such folder.");
        return;
    }
    if (has_wild(sn)) {
        if (!todir) {
            scr_line("Copy many files into a folder.");
            return;
        }
        ChDir(sdir);
        n = collect(sn, 0);
        for (i = 0; i < n; ++i) {
            strcpy(t1, l_get(i));
            e = copy1(t1, t1);
            if (e) {
                scr_puts(t1);
                scr_puts(": ");
                say_err(e);
            } else {
                scr_line(t1);
                ++done;
            }
        }
    } else {
        e = copy1(sn, todir ? sn : dn);
        if (e)
            say_err(e);
        else
            done = 1;
    }
    back();
    scr_puts("     ");
    scr_putu(done, 0);
    scr_line(done == 1 ? " file copied." : " files copied.");
}

static unsigned char del_n;
void d_del(void)
{
    char *nm;
    unsigned char n, i;
    arg(xa, src);
    if (!src[0]) {
        scr_line("DEL needs a file's name.");
        return;
    }
    nm = split(src);
    if (go()) {
        scr_line("No such folder.");
        return;
    }
    if (has_wild(nm)) {
        n = collect(nm, 0);
        if (!n) {
            scr_line("No file matches.");
            back();
            return;
        }
        if (!strcmp(nm, "*") || !strcmp(nm, "*.*")) {
            del_n = n;
            scr_puts("Delete all ");
            scr_putu(n, 0);
            scr_puts(" files in ");
            scr_puts(dir);
            scr_puts(" (Y/N)? ");
            ask = 1;
            back();
            return;
        }
        for (i = 0; i < n; ++i)
            FDelete(l_get(i));
        lastst = 1;
        scr_putu(n, 0);
        scr_line(n == 1 ? " file deleted." : " files deleted.");
    } else {
        if ((i = FDelete(nm)) != 0)
            say_err(i);
        lastst = dosStatus;
    }
    back();
}

void d_answer(void)
{
    unsigned char i;
    scr_line(xb ? "Y" : "N");
    if (!xb)
        return;
    go();
    for (i = 0; i < del_n; ++i)
        FDelete(l_get(i));
    back();
    scr_putu(del_n, 0);
    scr_line(del_n == 1 ? " file deleted." : " files deleted.");
}

void d_ren(void)
{
    char *nm, *a = xa;
    unsigned char e;
    a = arg(a, src);
    arg(a, dst);
    if (!src[0] || !dst[0] || strchr(dst, '/')) {
        scr_line("REN needs a name and the new name (in the same folder).");
        return;
    }
    nm = split(src);
    if (go()) {
        scr_line("No such folder.");
        return;
    }
    e = FRename(nm, dst);
    lastst = dosStatus;
    if (e)
        say_err(e);
    back();
}

/*---------------------------------------------------------------
  TYPE, MORE: a job, a piece at each pass of the main loop
 ---------------------------------------------------------------*/
void d_type(void)
{
    char *nm, *a = skipb(xa);
    unsigned char h, more = xb;
    if (*a == '"')
        arg(a, src);
    else {
        strcpy(src, a);
        if ((nm = strchr(src, '|')) != 0) {
            if (word_is(skipb(nm + 1), "MORE"))
                more = 1;
            *nm = 0;
        }
        h = strlen(src);
        while (h && src[h - 1] == ' ')
            src[--h] = 0;
    }
    if (!src[0]) {
        scr_line(more ? "MORE needs a file's name." : "TYPE needs a file's name.");
        return;
    }
    nm = split(src);
    if (go()) {
        scr_line("No such folder.");
        return;
    }
    h = FOpen(nm, 'r');
    back();
    if (h < 2 || h > 9 || dosStatus >= 20) {
        if (h >= 2 && h <= 9)
            FClose(h);
        scr_line("File not found.");
        return;
    }
    jh = h;
    job = more ? 2 : 1;
    jn = ji = 0;
    jrow = 0;
    jwait = 0;
    jcol = 0;
    busy = 1;
    cs_dec_reset();
    scr_status(0);
}

static void job_end(void)
{
    if (jh)
        FClose(jh);
    jh = 0;
    job_done();
}

void d_stop(void)
{
    if (job) {
        job_end();
        scr_line("(stopped)");
    }
}

void d_key(void)
{
    unsigned char i;
    if (jwait) {
        jwait = 0;
        jrow = keyData == CR ? H - 2 : 0;       /* (Return: a line more, else a page) */
        ccol = 0;                               /* ("-- More --" taken away) */
        for (i = 0; i < 12; ++i)
            scr_put(' ');
        ccol = 0;
    }
}

static void tnl(void)
{
    scr_nl();
    if (job == 2 && ++jrow >= H - 1) {
        scr_puts("-- More --");
        jwait = 1;
        scr_show();
    }
}

void d_step(void)
{
    unsigned char k, c;
    unsigned int u;
    if (jwait)
        return;
    for (k = 0; k < 24 && !jwait; ++k) {
        if (ji >= jn) {
            jn = FRead(jh, io, sizeof io);
            ji = 0;
            if (!jn) {
                job_end();
                return;
            }
        }
        while (ji < jn && !jwait) {
            c = io[ji++];
            if (c == 13 || c == 10) {
                if (c == 10 && jcol == 13) {
                    jcol = 0;
                    continue;
                }
                jcol = c;
                tnl();
                continue;
            }
            jcol = 0;
            if (c == 9) {
                do
                    scr_put(' ');
                while (ccol & 7);
                continue;
            }
            if (c >= 0x80) {            /* UTF-8 into Veranda's set */
                u = cs_dec(c);
                if (!u)
                    continue;
                c = cs_byte(u);
                if (!c)
                    c = '?';
            } else if (c < 32)
                continue;
            if (ccol >= W)
                tnl();
            if (jwait) {
                --ji;
                break;
            }
            scr_put(c);
        }
    }
    scr_show();
}

/*---------------------------------------------------------------
  the X16's DOS command: DOS"..." and @
 ---------------------------------------------------------------*/
static const unsigned char stc[] = { 0, 1, 26, 30, 31, 32, 33, 34, 39, 62, 63, 70, 71, 72, 74 };
static const char *const stt[] = { "OK", "FILES SCRATCHED", "WRITE PROTECT ON", "SYNTAX ERROR", "SYNTAX ERROR",
    "SYNTAX ERROR", "SYNTAX ERROR", "SYNTAX ERROR", "FILE NOT FOUND", "FILE NOT FOUND", "FILE EXISTS",
    "NO CHANNEL", "DIRECTORY ERROR", "DISK FULL", "DRIVE NOT READY" };

void d_status(void)
{
    unsigned char i;
    const char *t = "ERROR";
    for (i = 0; i < sizeof stc; ++i)
        if (stc[i] == lastst)
            t = stt[i];
    scr_put('0' + lastst / 10);
    scr_put('0' + lastst % 10);
    scr_puts(", ");
    scr_puts(t);
    scr_line(",00,00");
}

/* "new=old" into t1 (new), t2 (old) */
static unsigned char two_names(char *a)
{
    char *e = strchr(a, '=');
    if (!e)
        return 0;
    *e = 0;
    strcpy(t1, skipb(a));
    strcpy(t2, skipb(e + 1));
    return t1[0] && t2[0];
}

void d_dos(void)
{
    char *a = xa, *p;
    unsigned char c = upc(a[0]), c2 = upc(a[1]), e = 0;
    if (!c) {
        d_status();
        return;
    }
    if (c == '$') {
        p = a + 1;
        if (*p == ':')
            ++p;
        dir_list(p, 1);
        return;
    }
    p = strchr(a, ':');
    if (p)
        ++p;
    if (c == 'C' && c2 == 'D' && p) {
        e = cd_to(p) ? 39 : 0;
        if (!e)
            scr_status(0);              /* (V685) */
    } else if (c == 'M' && c2 == 'D' && p) {
        MkDir(p);
        e = dosStatus;
    } else if (c == 'R' && c2 == 'D' && p) {
        RmDir(p);
        e = dosStatus;
    } else if (c == 'S' && p) {         /* S:name[,name...], wildcards */
        char *q;
        unsigned char n = 0, i, k;
        do {
            q = strchr(p, ',');
            if (q)
                *q = 0;
            strcpy(t1, p);
            if (has_wild(t1)) {
                k = collect(t1, 0);
                for (i = 0; i < k; ++i)
                    if (!FDelete(l_get(i)))
                        ++n;
            } else if (!FDelete(t1))
                ++n;
            p = q ? q + 1 : 0;
        } while (p);
        lastst = 1;
        scr_puts("01, FILES SCRATCHED,");
        scr_put('0' + n / 10);
        scr_put('0' + n % 10);
        scr_line(",00");
        return;
    } else if (c == 'R' && p && two_names(p)) {
        FRename(t2, t1);
        e = dosStatus;
    } else if (c == 'C' && p && two_names(p)) {
        strcpy(sdir, cwd);
        strcpy(dir, cwd);
        e = copy1(t2, t1) ? (dosStatus >= 20 ? dosStatus : 62) : 0;
        back();
    } else if (c == 'I') {
        e = ChDir(cwd) ? dosStatus : 0;
    } else
        e = 30;
    lastst = e;
    d_status();
}

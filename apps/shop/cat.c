/* Veranda Shop: the catalogue, SHOP.LST (DECISIONS V482; the format:
   tools/mkshop.py, docs/SHOP.md), and the settings (overlay 2).

   Read line by line into the tables: the programs (struct prog, one RAM
   bank), their files (struct fent, two), their texts (two). What may be
   named is checked as it is read, as Veranda Update checks UPDATE.LST: a
   file's path under VERANDA/ or PC/ (DOCUMENTS/ for a doc-sample only),
   no dot folder, no "..", not a *.CFG, never a system file, Veranda
   Shop, Veranda Update or their lists; a data path under
   VERANDA/.SYSTEM/ or DOCUMENTS/; a base address http:// or https://. A
   list with anything else, or without its end line, is refused whole.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "shop.h"

#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")      /* (a string the kernel reads goes through K(): main RAM) */

/* (main RAM: the other overlays read them) */
char lbuild[16], ldate[11], ltag[48];
unsigned char lfrom;
char idate[11];
static char why[72];                    /* (returned to job.c: main RAM) */

#pragma bss-name ("OVL2BSS")
#define ib iobuf
static unsigned char ibn, ibp, ih;
static char ln[128];
static unsigned int tat;                /* the texts' end */
static char catid[NCAT][16];
static unsigned char lastk;             /* the kind of the last text: 'a' about, 'n' needs, 'd' data, 'b' base */
#pragma bss-name ("BSS")

/* the next line of the open file ih into ln (CR dropped): 0 at its end */
static unsigned char getline_(void)
{
    unsigned char n = 0, c, any = 0;
    for (;;) {
        if (ibp == ibn) {
            ibn = FRead(ih, ib, 128);
            ibp = 0;
            if (!ibn) {
                ln[n] = 0;
                return any;
            }
        }
        c = ib[ibp++];
        any = 1;
        if (c == '\n') {
            ln[n] = 0;
            return 1;
        }
        if (c == '\r')
            continue;
        if (n < sizeof ln - 1)
            ln[n++] = c;
        else
            ln[0] = 1;                  /* (too long: no valid line) */
    }
}

static unsigned char __fastcall__ up(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* a and b the same in any case (as the card's FAT reads names) */
static unsigned char __fastcall__ ieq(const char *a, const char *b)
{
    while (up(*a) == up(*b)) {
        if (!*a)
            return 1;
        ++a;
        ++b;
    }
    return 0;
}

/* s of letters, digits and "." (more: "-_+"), max at most, not "." first */
static unsigned char __fastcall__ okname(const char *s, unsigned char max, unsigned char more)
{
    unsigned char n = 0, c;
    if (*s == '.')
        return 0;
    while ((c = *s++) != 0) {
        if (++n > max)
            return 0;
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.')
            continue;
        if (more && (c == '-' || c == '_' || c == '+'))
            continue;
        return 0;
    }
    return n != 0;
}

/* printable ASCII only (a name, an author: commas and colons allowed) */
static unsigned char __fastcall__ text_ok(const char *p)
{
    for (; *p; ++p)
        if ((unsigned char)*p < 32 || (unsigned char)*p > 126)
            return 0;
    return 1;
}

/* plain characters only (a path's: none of CMDR-DOS's separators) */
static unsigned char __fastcall__ plain(const char *p)
{
    for (; *p; ++p)
        if ((unsigned char)*p < 32 || *p == '"' || *p == '*' || *p == '?' || *p == ':' || *p == '=' || *p == ',')
            return 0;
    return 1;
}

static unsigned char __fastcall__ safe(const char *p, unsigned char n)
{
    return n && n <= 63 && p[0] != '/' && !strstr(p, "//") && !strstr(p, "/.") && !strstr(p, "..") && plain(p);
}

/* a path the Shop may write for a file of kind */
static unsigned char __fastcall__ okpath(const char *p, unsigned char kind)
{
    unsigned char n = strlen(p);
    if (!safe(p, n) || p[n - 1] == '/')
        return 0;
    if (n > 4 && ieq(p + n - 4, ".CFG"))
        return 0;
    if (ieq(p, "VERANDA/UPDATE.LST") || ieq(p, "VERANDA/SHOP.LST") || ieq(p, "VERANDA/APPS/Tools/Veranda Shop.cvt") ||
        ieq(p, "VERANDA/APPS/Veranda Shop.cvt") || ieq(p, "VERANDA/APPS/Veranda Update.cvt"))     /* (V490: the Shop in Tools) */
        return 0;
    if (!memcmp(p, "DOCUMENTS/", 10))
        return kind == K_DOC;
    if (kind == K_DOC || kind == K_SYSTEM)
        return 0;
    return !memcmp(p, "VERANDA/", 8) || !memcmp(p, "PC/", 3);
}

/* a data path: a file or a folder ("/" at its end) in VERANDA/.SYSTEM/ (one
   level) or in DOCUMENTS/ */
static unsigned char __fastcall__ okdata(const char *p)
{
    unsigned char n = strlen(p);
    if (n > 63)
        return 0;
    if (!memcmp(p, "VERANDA/.SYSTEM/", 16)) {
        p += 16;                        /* (the rest: no "..", no dot folder, one name) */
        n -= 16;
        if (!safe(p, n))
            return 0;
        if (p[n - 1] == '/')
            --n;
        return n && *p != '.' && !memchr(p, '/', n);
    }
    return !memcmp(p, "DOCUMENTS/", 10) && n > 10 && safe(p, n);
}

/* a decimal number at *pp, then past one space: 0xFFFFFFFF if none */
static unsigned long __fastcall__ dnum(char **pp)
{
    char *p = *pp;
    unsigned long v = 0;
    if (*p < '0' || *p > '9')
        return 0xFFFFFFFFUL;
    while (*p >= '0' && *p <= '9')
        v = v * 10 + (*p++ - '0');
    if (*p == ' ')
        ++p;
    *pp = p;
    return v;
}

/* 8 lower-case hex digits at *pp, then past one space, into hv: 0 if not */
static unsigned long hv;
static unsigned char __fastcall__ hex8(char **pp)
{
    char *p = *pp;
    unsigned long v;
    unsigned char i, c;
    for (v = 0, i = 0; i < 8; ++i, ++p) {
        c = *p;
        if (c >= '0' && c <= '9')
            c -= '0';
        else if (c >= 'a' && c <= 'f')
            c -= 'a' - 10;
        else
            return 0;
        v = v << 4 | c;
    }
    if (*p++ != ' ')
        return 0;
    hv = v;
    *pp = p;
    return 1;
}

static const char *const kinds[] = { "system", "app", "font", "help", "wallpaper", "pc", "doc-sample" };

/* "<size> <crc> <kind> <min> <asset> <path>" into F: 0 if bad */
static unsigned char __fastcall__ file_line(char *p)
{
    unsigned char c;
    char *w;
    memset(&F, 0, sizeof F);
    F.size = dnum(&p);
    if (F.size == 0xFFFFFFFFUL || p[-1] != ' ' || !hex8(&p))
        return 0;
    F.crc = hv;
    w = strchr(p, ' ');
    if (!w)
        return 0;
    *w = 0;
    for (F.kind = 0; F.kind < sizeof kinds / sizeof kinds[0] && strcmp(p, kinds[F.kind]); ++F.kind)
        ;
    if (F.kind == sizeof kinds / sizeof kinds[0])
        F.kind = K_APP;                 /* (a kind of a later format: as an application's file) */
    p = w + 1;
    w = strchr(p, ' ');
    if (!w || w - p > 10)
        return 0;
    *w = 0;
    strcpy(F.min, p);
    if (strcmp(F.min, "-") && strlen(F.min) != 10)
        return 0;
    p = w + 1;
    w = strchr(p, ' ');
    if (!w)
        return 0;
    *w = 0;
    c = strlen(p);
    /* (the asset's name: never one the Shop gives its own files in SHOPDL) */
    if (!okname(p, 13, 0) || ieq(p, "NEW.LST") || ieq(p, "SHOP.ON") || (c > 4 && (ieq(p + c - 4, ".TMP") || ieq(p + c - 4, ".OLD"))))
        return 0;
    strcpy(F.asset, p);
    p = w + 1;
    if (!okpath(p, F.kind))
        return 0;
    strcpy(F.path, p);
    return 1;
}

/* a text line kept: its offset (a line of kind k after one of another
   kind: 0xFFFE, refused) */
static unsigned int __fastcall__ txt_put(const char *s, unsigned char k)
{
    unsigned int n = strlen(s) + 1, at;
    if (n == 1 || n > 121)
        return 0xFFFE;
    txt[0] = 0;                                 /* (txt: main RAM, where BankCopy reads) */
    if ((tat & 0x1FFF) + n > 0x2000) {          /* (not across two banks: the rest of this one marked unused) */
        if ((tat & 0x1FFF) != 0)
            BankCopy(txt, BANKMEM + (tat & 0x1FFF), 1, 0, tbank + (tat >> 13));
        tat = (tat + 0x2000) & 0xE000;
    }
    if (tat + n > 0x4000)
        return 0xFFFE;
    at = tat;
    strcpy(txt, s);
    BankCopy(txt, BANKMEM + (at & 0x1FFF), n, 0, tbank + (at >> 13));
    tat += n;
    txt[0] = 0;
    if (tat < 0x4000 && (tat & 0x1FFF))         /* (the end marked) */
        BankCopy(txt, BANKMEM + (tat & 0x1FFF), 1, 0, tbank + (tat >> 13));
    lastk = k;
    return at;
}

/* why not, in main RAM (returned to job.c through main.c's wrapper) */
static const char *__fastcall__ w_(const char *s)
{
    strncpy(why, s, sizeof why - 1);
    return why;
}

static const char *__fastcall__ bad(const char *s)
{
    FClose(ih);
    return w_(s);
}

/* the program being read (P, number nprog - 1) checked and kept */
static unsigned char prog_end(void)
{
    if (!nprog)
        return 1;
    if (!P.name[0] || !P.ver[0] || !P.nf || !P.nabout)
        return 0;
    prog_put(nprog - 1);
    return 1;
}

/* a text line of a program: its first of kind k sets *at, the others must follow it */
static unsigned char __fastcall__ text(unsigned int *at, unsigned char *n, unsigned char max, unsigned char k, const char *s)
{
    unsigned int a;
    if (*n == max || (*n && lastk != k))
        return 0;
    a = txt_put(s, k);
    if (a == 0xFFFE)
        return 0;
    if (!*n)
        *at = a;
    ++*n;
    return 1;
}

const char *__fastcall__ cat_load_o(const char *dir, const char *name)
{
    unsigned char ended = 0, i;
    char *p;
    unsigned long a, b;
    nprog = nfent = ncat = 0;
    lbuild[0] = ldate[0] = ltag[0] = 0;
    tat = 0;
    lastk = 0;
    if (ChDir((char *)dir))
        return w_("no catalogue");
    ih = FOpen((char *)name, 'r');
    if (ih < 2 || ih > 9 || dosStatus >= 20)
        return w_("no catalogue");
    ibn = ibp = 0;
    if (!getline_() || strcmp(ln, "VERANDA-SHOP 1"))
        return bad("not a catalogue of Veranda Shop (VERANDA-SHOP 1)");
    while (getline_()) {
        if (!ln[0])
            continue;
        if (ended)
            return bad("lines after its end");
        p = strchr(ln, ' ');
        if (!p)
            return bad("a line without a word");
        *p++ = 0;
        if (!strcmp(ln, "build")) {
            char *w = strchr(p, ' ');
            if (!w || w - p > 15 || strlen(w + 1) != 10)
                return bad("a bad build line");
            *w = 0;
            strcpy(lbuild, p);
            strcpy(ldate, w + 1);
        } else if (!strcmp(ln, "tag")) {
            if (!okname(p, sizeof ltag - 1, 1))
                return bad("a bad tag");
            strcpy(ltag, p);
        } else if (!strcmp(ln, "category") && !nprog) {
            char *w = strchr(p, ' ');
            if (ncat == NCAT || !w || w - p > 15 || strlen(w + 1) > 23 || !w[1])
                return bad("a bad category (6 at most)");
            *w = 0;
            strcpy(catid[ncat], p);
            strcpy(catname[ncat++], w + 1);
        } else if (!strcmp(ln, "program")) {
            if (!prog_end())
                return bad("a program without its name, version, about or files");
            if (nprog == PROG_MAX || !okname(p, 15, 1))
                return bad("a bad program id (40 programs at most)");
            memset(&P, 0, sizeof P);
            strcpy(P.id, p);
            P.about = P.needs = P.data = P.base = 0xFFFF;
            P.cat = 0xFF;
            P.f0 = nfent;
            ++nprog;
        } else if (!nprog) {
            /* (a word before the programs this Shop does not know: a later format's) */
        } else if (!strcmp(ln, "name")) {
            if (strlen(p) > 31 || !text_ok(p))
                return bad("a bad name");
            strcpy(P.name, p);
        } else if (!strcmp(ln, "version")) {
            if (!okname(p, 15, 1))
                return bad("a bad version");
            strcpy(P.ver, p);
        } else if (!strcmp(ln, "by")) {
            if (strlen(p) > 31 || !text_ok(p))
                return bad("a bad by line");
            strcpy(P.by, p);
        } else if (!strcmp(ln, "in")) {
            for (i = 0; i < ncat && strcmp(catid[i], p); ++i)
                ;
            P.cat = i < ncat ? i : 0xFF;        /* (a category not listed: under All only) */
        } else if (!strcmp(ln, "about")) {
            if (strlen(p) > 76 || !text(&P.about, &P.nabout, 4, 'a', p))
                return bad("a bad about line (4 of 76 at most, together)");
        } else if (!strcmp(ln, "needs")) {
            if (strlen(p) > 76 || !text(&P.needs, &P.nneeds, 3, 'n', p))
                return bad("a bad needs line (3 of 76 at most, together)");
        } else if (!strcmp(ln, "data")) {
            if (!okdata(p) || !text(&P.data, &P.ndata, 4, 'd', p))
                return bad("a data path outside VERANDA/.SYSTEM/ and DOCUMENTS/");
        } else if (!strcmp(ln, "base")) {
            i = strlen(p);
            if (i > 120 || !i || p[i - 1] != '/' || (memcmp(p, "https://", 8) && memcmp(p, "http://", 7)) || !plain(p + 7) ||
                P.nf || P.base != 0xFFFF || (P.base = txt_put(p, 'b')) == 0xFFFE)
                return bad("a bad base address (before its files)");
        } else if (!strcmp(ln, "file")) {
            if (nfent == FENT_MAX || P.nf == 255)
                return bad("too many files (160 at most)");
            strcpy(why, "a file it may not write: ");
            strncat(why, p + (strlen(p) > 40 ? strlen(p) - 40 : 0), 44);
            if (!file_line(p)) {
                FClose(ih);
                return why;
            }
            if (!P.nf && F.kind == K_DOC)
                return bad("a program's first file is the program");
            F.prog = nprog - 1;
            fent_put(nfent++);
            ++P.nf;
            P.size += F.size;
        } else if (!strcmp(ln, "shot")) {
            /* (V502) "<size> <crc32> <asset>": its picture; a bad one only
               not shown (the list is kept) */
            a = dnum(&p);
            if (a && a <= SHOT_MAX && p[-1] == ' ' && hex8(&p) && okname(p, 13, 0)) {
                P.ssize = (unsigned int)a;
                P.scrc = hv;
                strcpy(P.sasset, p);
            }
        } else if (!strcmp(ln, "end")) {
            a = dnum(&p);
            b = dnum(&p);
            if (a != nprog || b != nfent)
                return bad("its end line does not count its programs and files");
            if (!prog_end())
                return bad("a program without its name, version, about or files");
            ended = 1;
        }
        /* (other words: a later format's, skipped) */
    }
    FClose(ih);
    if (!ended)
        return w_("cut short (no end line)");
    if (!lbuild[0])
        return w_("no build line");
    return 0;
}

/* (job.c's until V487's room) the list fetched, SHOPDL/NEW.LST, the one
   shown: its build, date and tag the same (a list without a tag shown,
   the new one with one: not the same) */
unsigned char cat_same_o(void)
{
    unsigned char h, n;
    char *b = (char *)iobuf;
    if (!nprog || !lbuild[0] || ChDir(K(DL_DIR)))
        return 0;
    h = FOpen(K("NEW.LST"), 'r');
    if (h < 2 || h > 9 || dosStatus >= 20) {
        if (h >= 2 && h <= 9)
            FClose(h);
        return 0;
    }
    n = FRead(h, iobuf + 128, 120);
    FClose(h);
    strcpy(b, "VERANDA-SHOP 1\nbuild ");
    strcat(b, lbuild);
    strcat(b, " ");
    strcat(b, ldate);
    strcat(b, "\n");
    if (ltag[0]) {
        strcat(b, "tag ");
        strcat(b, ltag);
        strcat(b, "\n");
    }
    h = strlen(b);
    return n > h && !memcmp(b, iobuf + 128, h) && (ltag[0] || memcmp(iobuf + 128 + h, "tag ", 4));
}

/*---------------------------------------------------------------- the settings */
/* Veranda Update's UPDATE.CFG (its source: the Shop's too), read; the
   card's Veranda build date (VERANDA/UPDATE.LST's build line) */
#define DEF_REPO "veranda-x16/veranda"
static const char oldRepo[] = "sandlbn/veranda-x16";

void cfg_load_o(void)
{
    char *b = (char *)iobuf;
    unsigned char n, k, h;
    char *p, *e;
    C.src = SRC_GITHUB;
    strcpy(C.repo, DEF_REPO);
    C.pc[0] = 0;
    strcpy(C.gh, "github.com");
    C.test = 0;
    idate[0] = 0;
    if (!ChDir(K(VR_SYSDIR))) {
        h = FOpen(K("UPDATE.LST"), 'r');
        if (h >= 2 && h <= 9 && dosStatus < 20) {
            n = FRead(h, b, 64);
            b[n] = 0;
            /* "VERANDA-UPDATE 1\nbuild <id> <date>\n" */
            p = strchr(b, '\n');
            if (p && !memcmp(p + 1, "build ", 6) && (p = strchr(p + 7, ' ')) != 0 && p[11] == '\n') {
                memcpy(idate, p + 1, 10);
                idate[10] = 0;
            }
        }
        if (h >= 2 && h <= 9)
            FClose(h);
    }
    if (ChDir(K(VR_DATADIR)))
        return;
    h = FOpen(K("UPDATE.CFG"), 'r');
    if (h < 2 || h > 9 || dosStatus >= 20) {
        if (h >= 2 && h <= 9)
            FClose(h);
        return;
    }
    n = FRead(h, b, 200);
    FClose(h);
    b[n] = 0;
    for (p = b; *p; p = e) {
        for (e = p; *e && *e != '\n' && *e != '\r'; ++e)
            ;
        k = e - p;
        if (*e)
            *e++ = 0;
        if (!memcmp(p, "source=", 7))
            C.src = !strcmp(p + 7, "pc") ? SRC_PC : SRC_GITHUB;
        else if (!memcmp(p, "repo=", 5) && k - 5 < sizeof C.repo && k > 5 && strcmp(p + 5, oldRepo))
            strcpy(C.repo, p + 5);
        else if (!memcmp(p, "pc=", 3) && k - 3 < sizeof C.pc)
            strcpy(C.pc, p + 3);
        else if (!memcmp(p, "github=", 7) && k - 7 < sizeof C.gh && k > 7)
            strcpy(C.gh, p + 7);
        else if (!memcmp(p, "channel=", 8))
            C.test = !strcmp(p + 8, "test");
    }
}

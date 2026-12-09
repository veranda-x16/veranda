/* Veranda Shop: the card (overlay 4; DECISIONS V484, V486). The SDK's
   vrcard.inc (Veranda Update's file calls: V481) does the moves.

   The swap   when every file of a program has come whole into
              /VERANDA/.SYSTEM/SHOPDL (each named after its asset):
              SHOP.ON lists the moves (written as SHOP.NEW, renamed when
              whole), then each file: the card's version, if any, moved
              to SHOPDL/B<n>.OLD, and the new one moved into place (a
              rename, or for a long path a copy to UP.TMP read back
              against its CRC-32, then renamed: a file that is not whole
              never has its real name). Each step looks before it moves,
              so a swap cut short (the power) is finished when the Shop
              starts again (resume). A step that fails puts back every
              step before it: the card as it was. Then SHOPDL is emptied.
   Remove     the program's files (its file list's, nothing else): the
              examples in /DOCUMENTS and its data (its settings, its
              documents' folder) only when "Also remove its settings and
              documents" is ticked; (V501) its programs unpinned from the
              dock (the desktop's desk file).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "shop.h"

#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")      /* (a string the kernel reads goes through K(): main RAM) */
#pragma bss-name ("OVL4BSS")
#include "vrcard.inc"

static char src[72], dst[64], bak[40], pid[32];
static unsigned long jsize, jcrc;
static unsigned int jlen;               /* the journal's bytes in jbank */
static unsigned char jn;                /* its moves */

static const char ON[] = SYS_DL "SHOP.ON";

/*---------------------------------------------------------------- the journal */
/* SHOP.ON into the bank jbank (8000 bytes at most): 0 if none */
static unsigned char jload(void)
{
    unsigned char h;
    unsigned int n;
    jlen = 0;
    if (ChDir(K(DL_DIR)))
        return 0;
    h = FOpen(K("SHOP.ON"), 'r');
    if (h < 2 || h > 9 || dosStatus >= 20)
        return 0;
    while (jlen < 8000 && (n = FRead(h, iobuf, sizeof iobuf)) != 0) {
        BankCopy(iobuf, BANKMEM + jlen, n, 0, jbank);
        jlen += n;
    }
    FClose(h);
    return jlen != 0;
}

/* the journal's line k into line (0: the program's id; 1 ...: the moves): 0 if none */
static unsigned char __fastcall__ jline(unsigned char k)
{
    unsigned int at = 0, n;
    unsigned char i;
    for (;;) {
        if (at >= jlen)
            return 0;
        n = jlen - at > 127 ? 127 : jlen - at;
        BankCopy(BANKMEM + at, line, n, jbank, 0);
        for (i = 0; i < n && line[i] != '\n'; ++i)
            ;
        line[i] = 0;
        if (!k--)
            return 1;
        at += i + 1;
    }
}

/* a move's line ("<asset> <size> <crc> <path>") into src, jsize, jcrc, dst, bak */
static unsigned char __fastcall__ jmove(unsigned char k)
{
    char *p, *w;
    unsigned char i, c;
    if (!jline(k + 1))
        return 0;
    w = strchr(line, ' ');
    if (!w || w - line > 13)
        return 0;
    *w = 0;
    strcpy(src, SYS_DL);
    strcat(src, line);
    for (jsize = 0, p = w + 1; *p >= '0' && *p <= '9'; ++p)
        jsize = jsize * 10 + (*p - '0');
    if (*p++ != ' ')
        return 0;
    for (jcrc = 0, i = 0; i < 8; ++i) {
        c = *p++;
        jcrc = jcrc << 4 | (c <= '9' ? c - '0' : c - 'a' + 10);
    }
    if (*p++ != ' ' || strlen(p) > 63)
        return 0;
    strcpy(dst, p);
    strcpy(bak, SYS_DL "B");
    ui_num(bak + strlen(bak), k);
    strcat(bak, ".OLD");
    return 1;
}

/* a text of main RAM appended to the open file h: 0 if written */
static unsigned char __fastcall__ wr(unsigned char h, const char *s)
{
    strcpy(line, s);
    return FWrite(h, line, strlen(line));
}

/* the journal for program wprog (P): its files fetched (F.ready) */
static unsigned char jwrite(void)
{
    unsigned char h, k, e;
    char n[16];
    if (ChDir(K(DL_DIR)))
        return 0;
    h = FOpen(K("SHOP.NEW"), 'w');
    if (h < 2 || h > 9 || dosStatus >= 20)
        return 0;
    strcpy(src, P.name);                /* (line 0: the program, for the question after a cut) */
    strcat(src, "\n");
    e = wr(h, src);
    jn = 0;
    for (k = P.f0; k < P.f0 + P.nf && !e; ++k) {
        fent_get(k);
        if (!F.ready)
            continue;
        strcpy(src, F.asset);
        strcat(src, " ");
        ui_num(src + strlen(src), F.size);
        strcat(src, " ");
        ui_hex(n, F.crc, 8);            /* ("$" and 8 digits, upper case) */
        for (e = 1; n[e]; ++e)
            if (n[e] >= 'A')
                n[e] += 32;
        strcat(src, n + 1);
        strcat(src, " ");
        e = wr(h, src) | wr(h, F.path) | wr(h, "\n");
        ++jn;
    }
    if (FClose(h) | e)
        return 0;
    ChDir(K(DL_DIR));
    FDelete(K("SHOP.ON"));
    return !FRename(K("SHOP.NEW"), K("SHOP.ON")) && dosStatus < 20;
}

/* move k of the journal, done (each step looks before it moves): 1 if done */
static unsigned char __fastcall__ step(unsigned char k)
{
    if (!jmove(k))
        return 0;
    if (exists_o(src) != 1)
        return exists_o(dst) == 1;      /* (moved already) */
    if (fcheck_o(dst, jsize, jcrc) == 1) {
        del_o(src);                     /* (copied in already, its source not yet deleted) */
        return 1;
    }
    if (exists_o(dst) == 1) {
        if (exists_o(bak) == 1)
            del_o(dst);                 /* (a copy to the backup whose delete did not happen) */
        else if (!mv(dst, bak))
            return 0;
        CUT('b');
    }
    mkdirs_o(dst);
    if (!mv(src, dst))
        return 0;
    CUT('m');
    return 1;
}

/* moves k down to 0 put back: the card as before the swap */
static void __fastcall__ back(unsigned char k)
{
    do {
        if (!jmove(k))
            continue;
        if (exists_o(bak) == 1) {
            del_o(dst);
            mv(bak, dst);
        } else if (exists_o(src) != 1)
            del_o(dst);                 /* (a file the card did not have: the new one taken away) */
    } while (k--);
}

/* every file in folder name of parent deleted, and the folder: a few
   names at a time into jbank, no listing open while deleting (Veranda
   Update's wipe) */
static void __fastcall__ wipe(const char *parent, const char *name)
{
    unsigned char k, n, i;
    for (k = 0; k < 40; ++k) {
        n = 0;
        if (ChDir(K(parent)) || ChDir(K(name)) || DirOpen(K("*")))
            return;
        while (!DirNext(iobuf))
            if (iobuf[0] == 'F' && n < 8)
                BankCopy(iobuf + 3, BANKMEM + 0x1C00 + (unsigned int)n++ * 128, 125, 0, jbank);
        for (i = 0; i < n; ++i) {
            BankCopy(BANKMEM + 0x1C00 + (unsigned int)i * 128, line, 125, jbank, 0);
            line[124] = 0;
            FDelete(line);
        }
        if (n < 8)
            break;
    }
    ChDir(K(parent));
    RmDir(K(name));
}

/* the journal run forward; 1 done, 0 failed and put back */
static unsigned char run(void)
{
    unsigned char k;
    for (k = 0; jmove(k); ++k)
        if (!step(k)) {
            SHLOG("SHOP SWAP FAILED ", dst);
            back(k);
            break;
        }
    wipe(VR_DATADIR, "SHOPDL");         /* (the backups, the journal, what came: SHOPDL emptied) */
    return !jmove(k);
}

unsigned char swap_run_o(void)
{
    if (!jwrite()) {
        wipe(VR_DATADIR, "SHOPDL");
        return 0;
    }
    jload();
    SHLOG("SHOP SWAP ", P.id);
    return run();
}

/* a swap cut short (the power): finished at the start; 1 if there was one */
unsigned char resume_o(void)
{
    unsigned char r;
    if (!jload())
        return 0;
    jline(0);
    strncpy(pid, line, sizeof pid - 1);
    SHLOG("SHOP RESUME ", pid);
    r = run();
    strcpy(line, r ? "An install cut short was finished: " : "An install cut short was put back: ");
    strcat(line, pid);
    sh_message(line, r ? "Its files are in place." : "The card is as it was before it.");
    return 1;
}

/*---------------------------------------------------------------- the catalogue kept */
void keep_cat_o(void)
{
    del_o("VERANDA/.SYSTEM/SHOP.LST");
    mv(SYS_DL "NEW.LST", "VERANDA/.SYSTEM/SHOP.LST");
}

/*---------------------------------------------------------------- Remove */
/* program i put aside (Alt+Tab): one of its programs' GEOS names (16
   characters) in a task's record: 1, said */
unsigned char __fastcall__ aside_has_o(unsigned char i)
{
    unsigned char k, t, n;
    const char *b;
    prog_get(i);
    for (k = P.f0; k < P.f0 + P.nf; ++k) {
        fent_get(k);
        n = strlen(F.path);
        if (n < 5 || memcmp(F.path + n - 4, ".cvt", 4))
            continue;
        b = strrchr(F.path, '/') + 1;
        n = F.path + n - 4 - b;
        if (n > 16)
            n = 16;
        for (t = 0; t < TASK_MAX; ++t)
            if (!TaskCtl(TASK_INFO, t, iobuf) && iobuf[TR_STATE] && !memcmp(iobuf + TR_NAME, b, n) &&
                !iobuf[TR_NAME + n]) {
                strcpy(line, P.name);
                strcat(line, " is put aside (Alt+Tab):");
                SHLOG("SHOP ASIDE ", P.id);
                sh_message(line, "switch to it and quit it first.");
                return 1;
            }
    }
    return 0;
}

/* a data path (a file, or a folder ending in "/") deleted */
static void __fastcall__ del_data(char *p)
{
    unsigned char n = strlen(p);
    char *s;
    if (p[n - 1] != '/') {
        del_o(p);
        return;
    }
    p[n - 1] = 0;
    s = strrchr(p, '/');
    *s = 0;
    strcpy(bak, "/");
    strcat(bak, p);
    wipe(bak, s + 1);
}

/* (V501) a program removed unpinned from the dock: the desktop's desk
   file (VR_DATADIR/SHELL.DSK, shell/dir.c's format, versions 2-4: 79
   bytes whose last is the pins' number, then a pin's 130 bytes each, its
   file's name at 62) read into jbank, the pins named name taken out, and
   written again when one was; the desktop reads it when it starts again */
#define DSKHDR  79
#define PINSZ   130
#define PINNAME 62
static unsigned int dlen, dm;           /* (statics: smaller code than locals) */
static unsigned char dh, dn, di, dk;

/* a and b the same in any case (the card's FAT reads names so) */
static unsigned char __fastcall__ same(const char *a, const char *b)
{
    unsigned char c, d;
    do {
        c = *a++;
        d = *b++;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (d >= 'a' && d <= 'z')
            d -= 32;
        if (c != d)
            return 0;
    } while (c);
    return 1;
}

static void __fastcall__ unpin(const char *name)
{
    if (ChDir(K(VR_DATADIR)))
        return;
    dh = FOpen(K("SHELL.DSK"), 'r');
    if (dh < 2 || dh > 9 || dosStatus >= 20)
        return;
    dlen = 0;
    while (dlen < 2048 && (dm = FRead(dh, iobuf, sizeof iobuf)) != 0) {
        BankCopy(iobuf, BANKMEM + dlen, dm, 0, jbank);
        dlen += dm;
    }
    FClose(dh);
    BankCopy(BANKMEM, iobuf, DSKHDR, jbank, 0);
    dn = iobuf[DSKHDR - 1];
    if (dlen < DSKHDR || memcmp(iobuf, "VSD", 3) || iobuf[3] < 2 || iobuf[3] > 4 || dn > 10 ||
        dlen < DSKHDR + dn * PINSZ)
        return;
    for (di = dk = 0; di < dn; ++di) {
        BankCopy(BANKMEM + DSKHDR + di * PINSZ, iobuf, PINSZ, jbank, 0);
        iobuf[PINSZ - 1] = 0;
        if (same((char *)iobuf + PINNAME, name))
            continue;
        if (dk != di)
            BankCopy(iobuf, BANKMEM + DSKHDR + dk * PINSZ, PINSZ, 0, jbank);
        ++dk;
    }
    if (dk == dn)
        return;
    iobuf[0] = dk;                      /* (main RAM: dk is in this overlay's bank) */
    BankCopy(iobuf, BANKMEM + DSKHDR - 1, 1, 0, jbank);
    dlen = DSKHDR + dk * PINSZ;
    dh = FOpen(K("SHELL.DSK"), 'w');
    if (dh < 2 || dh > 9 || dosStatus >= 20)
        return;
    for (di = 0; dlen; ++di) {
        dm = dlen > sizeof iobuf ? sizeof iobuf : dlen;
        BankCopy(BANKMEM + di * sizeof iobuf, iobuf, dm, jbank, 0);
        FWrite(dh, iobuf, dm);
        dlen -= dm;
    }
    FClose(dh);
    SHLOG("SHOP UNPINNED ", name);
}

unsigned char __fastcall__ remove_o(unsigned char i, unsigned char all)
{
    unsigned char k, n = 0, m;
    if (aside_has_o(i))
        return 0;
    prog_get(i);
    strcpy(src, "Remove ");
    strcat(src, P.name);
    strcat(src, "?");
    if (!sh_confirm(src, all ? "Its files, its settings and its documents are deleted."
                    : "Its files are deleted; its settings and your documents stay."))
        return 0;
    for (k = P.f0; k < P.f0 + P.nf; ++k) {
        fent_get(k);
        if (F.kind != K_DOC || all) {
            if (exists_o(F.path) == 1) {
                del_o(F.path);
                ++n;
            }
            F.st = FS_NEW;
            fent_put(k);
            m = strlen(F.path);
            if (m > 4 && same(F.path + m - 4, ".cvt"))
                unpin(strrchr(F.path, '/') + 1);        /* (V501: its pins too) */
        }
    }
    if (all)
        for (k = 0; k < P.ndata; ++k) {
            strcpy(dst, txt_get(P.data, k));
            SHLOG("SHOP DATA ", dst);
            del_data(dst);
        }
    prog_get(i);
    P.st = PS_NONE;
    prog_put(i);
    strcpy(line, P.name);
    strcat(line, all ? " removed, with its settings and documents." : " removed; its settings and documents kept.");
    SHLOG("SHOP REMOVED ", P.id);
    say(line);
    return 1;
}

/*---------------------------------------------------------------- room */
/* room on the card for tfetch (in SHOPDL, then moved: the old versions
   go to SHOPDL too), with 64 KB to spare */
unsigned char room_o(void)
{
    unsigned long f = (unsigned long)CalcBlksFree() * 254;
#ifdef SHOP_TEST
    if (t_free)
        f = (unsigned long)t_free << 10;
#endif
    if (f >= tfetch + 65536UL)
        return 1;
    strcpy(line, "Not enough room on the card: ");
    ui_size(line + strlen(line), tfetch + 65536UL);
    strcat(line, " needed, ");
    ui_size(line + strlen(line), f);
    strcat(line, " free.");
    SHLOG("SHOP NOROOM ", line);
    sh_message(line, "Nothing was fetched; make room and try again.");
    return 0;
}

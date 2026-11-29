/* Veranda Update: the card's files (DECISIONS V130, V280), included by
   swap.c (overlay 3) and undo.c (overlay 5): each overlay has its own copy
   of these functions (an overlay cannot call into another one with its
   own strings), the folder and the name the calls work in (pa, pn) in
   main RAM, where the kernel reads them (main.c's). The includer sets the
   code, rodata and bss segments; undo.c names exists_o ... its own.

   The paths are from the card's top without the first "/"
   ("VERANDA/APPS/Paint.cvt"). The file calls change to the file's folder
   (pa) and take its name (pn); a string of an overlay handed to the
   kernel goes through K() (main.c).

   MIT licence (see LICENSE). */
extern char pa[72], pn[64];             /* the folder a file call works in, the file's name there (main.c's, main RAM) */
extern char oldb[16];                   /* the backup's folder (the build replaced; main.c's, main RAM) */
static char pb[96], po[96], ps[96];     /* paths: scratch, a backup's, a source's (OLD/<15>/<a name of 55>: 91) */
static char pt[96];                     /* (V280) a copy's UP.TMP */
static char p[64];                      /* the step's path (UNDO.LST's line) */
static char lt;                         /*   its kind: 'R' replaced, 'N' new */
static unsigned char sys_touched;
static char sw[40];                     /* SWAP.ON's text */

/* the system's files, in the order their renames go (V280: the loader
   first, so a cut leaves the new loader to find VERANDA.SYS older and
   say so; Undo: a restart after them) */
static const char *const sysfiles[] = {
    "VERANDA/AUTOBOOT.X16", "VERANDA/VERANDA.PRG", "VERANDA/VERANDA.SYS", "VERANDA/RBOOT", "VERANDA/SHELL.cvt"
};
#define NSYS 5
#define UP_SELF "VERANDA/APPS/Veranda Update.cvt"
#define MAN     "VERANDA/UPDATE.LST"
/*---------------------------------------------------------------- files */
static const char *__fastcall__ base_(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

/* "/" and p's first n characters less their "/" into pa */
static void __fastcall__ dir_n(const char *p, unsigned char n)
{
    pa[0] = '/';
    pa[1] = 0;
    if (n > 1) {
        memcpy(pa + 1, p, n - 1);
        pa[n] = 0;
    }
}

/* p's folder into pa ("/VERANDA/APPS"), its name into pn (returned) */
static const char *__fastcall__ cd_of(const char *p)
{
    const char *b = base_(p);
    dir_n(p, b - p);
    strncpy(pn, b, sizeof pn - 1);
    pn[sizeof pn - 1] = 0;
    return pn;
}

static unsigned char __fastcall__ h_ok(unsigned char h)
{
    return h >= 2 && h <= 9 && dosStatus < 20;
}

/* (V280) a file or folder the DOS did not find: 0; any other error: 2 */
static unsigned char nf(void)
{
    return dosStatus == 62 || dosStatus == 39 ? 0 : 2;
}

/* a file at p: 1; 0 not there; 2 the card did not say (an error) */
unsigned char __fastcall__ exists_o(const char *p)
{
    unsigned char h;
    const char *n = cd_of(p);
    if (ChDir(pa))
        return nf();
    h = FOpen((char *)n, 'r');
    if (!h_ok(h))
        return nf();
    FClose(h);
    return 1;
}

void __fastcall__ del_o(const char *p)
{
    const char *n = cd_of(p);
    if (!ChDir(pa))
        FDelete((char *)n);
}

/* p's folders made (they may be there) */
void __fastcall__ mkdirs_o(const char *p)
{
    unsigned char i;
    ChDir(K("/"));
    for (i = 0; p[i]; ++i)
        if (p[i] == '/') {
            memcpy(pa, p, i);
            pa[i] = 0;
            MkDir(pa);
        }
}

extern unsigned char quick;             /* (V280) 1: fcheck_o checks the size only (main.c's: an overlay's BSS is not cleared) */

/* file p, whose size must be size, against crc: 0 not there, 1 equal, 2 not
   (or the card did not say) */
unsigned char __fastcall__ fcheck_o(const char *p, unsigned long size, unsigned long crc)
{
    unsigned char h;
    unsigned int n;
    unsigned long got = 0;
    const char *nm = cd_of(p);
    if (ChDir(pa))
        return nf();
    h = FOpen((char *)nm, 'r');
    if (!h_ok(h))
        return nf();
    FSize(h);
    if (((unsigned long)r1 << 16 | r0) != size) {
        FClose(h);
        return 2;
    }
    if (quick) {
        FClose(h);
        return 1;
    }
    crc_start();
    while ((n = FRead(h, iobuf, sizeof iobuf)) != 0) {
        crc_add(iobuf, n);
        got += n;
    }
    FClose(h);
    return got == size && crc_end() == crc ? 1 : 2;
}

/* a copied to b, then b read back against the CRC-32 of what was read
   from a: 1 if b is whole (else b deleted) */
static unsigned char __fastcall__ cpv(const char *a, const char *b)
{
    unsigned char ha, hb, e = 0, q = quick;
    unsigned int n;
    unsigned long want, got = 0, c;
    const char *nm = cd_of(a);
    if (ChDir(pa))
        return 0;
    ha = FOpen((char *)nm, 'r');
    if (!h_ok(ha))
        return 0;
    FSize(ha);
    want = (unsigned long)r1 << 16 | r0;
    nm = cd_of(b);
    if (ChDir(pa)) {
        FClose(ha);
        return 0;
    }
    hb = FOpen((char *)nm, 'w');        /* (a stale one replaced) */
    if (!h_ok(hb)) {
        FClose(ha);
        return 0;
    }
    crc_start();
    while (!e && (n = FRead(ha, iobuf, sizeof iobuf)) != 0) {
        crc_add(iobuf, n);
        e = FWrite(hb, iobuf, n);
        got += n;
        CUT('t');
    }
    c = crc_end();
    FClose(ha);
    if (FClose(hb))
        e = 1;
    quick = 0;
    if (!e && got == want && fcheck_o(b, want, c) == 1)
        e = 2;
    quick = q;
    if (e == 2)
        return 1;
    del_o(b);
    return 0;
}

/* (V280) a's bytes into b by way of UP.TMP in b's folder (cpv), renamed b
   when whole: a file that is not whole never has b's name. 1 if done */
static unsigned char __fastcall__ cpto(const char *a, const char *b)
{
    unsigned char n = base_(b) - b;
    memcpy(pt, b, n);
    strcpy(pt + n, "UP.TMP");
    if (!cpv(a, pt))
        return 0;
    cd_of(b);
    return !ChDir(pa) && !FRename(K("UP.TMP"), pn) && dosStatus < 20;
}

/* a moved to b (b's folder there, b not there): a rename from their
   common folder, or (V280) when the command would be longer than
   CMDR-DOS's "R:new=old" takes (70 characters) cpto and a deleted: 1 if
   done */
static unsigned char __fastcall__ mv(const char *a, const char *b)
{
    unsigned char i, k = 0;
    for (i = 0; a[i] && a[i] == b[i]; ++i)
        if (a[i] == '/')
            k = i + 1;
    if (strlen(a + k) + strlen(b + k) + 3 <= 70) {
        dir_n(a, k);
        if (!ChDir(pa) && !FRename(K(a + k), K(b + k)) && dosStatus < 20)
            return exists_o(b) == 1;
    }
    if (!cpto(a, b))
        return 0;
    CUT('m');
    del_o(a);
    return 1;
}

/* text into file p: 1 if written whole */
static unsigned char __fastcall__ fput(const char *p, const char *text)
{
    unsigned char h, e;
    const char *nm = cd_of(p);
    if (ChDir(pa))
        return 0;
    h = FOpen((char *)nm, 'w');
    if (!h_ok(h))
        return 0;
    e = FWrite(h, K(text), strlen(text));
    if (FClose(h))
        e = 1;
    return !e;
}


/*---------------------------------------------------------------- texts, lists, folders */
/* (an error: the job ends, the window says why) */
static void __fastcall__ stop(const char *why)
{
    job = J_NONE;
    ui_all();
    say(why);
}
/* a text file into the RAM bank tbank + 2 (8000 bytes at most): its
   length; (V289) 0 for a longer one (not read cut short) */
static unsigned int __fastcall__ bload(const char *p)
{
    unsigned char h;
    unsigned int n, at = 0;
    const char *nm = cd_of(p);
    if (ChDir(pa))
        return 0;
    h = FOpen((char *)nm, 'r');
    if (!h_ok(h))
        return 0;
    while (at < 8000 && (n = FRead(h, iobuf, at + sizeof iobuf > 8000 ? 8000 - at : sizeof iobuf)) != 0) {
        BankCopy(iobuf, BANKMEM + at, n, 0, tbank + 2);
        at += n;
    }
    if (at == 8000 && FRead(h, iobuf, 1))
        at = 0;
    FClose(h);
    return at;
}

/* the line at *at of the text in the bank (len bytes) into line: 0 at the end */
static unsigned char __fastcall__ bline(unsigned int *at, unsigned int len)
{
    unsigned int k;
    unsigned char i;
    if (*at >= len)
        return 0;
    k = len - *at;
    if (k > 100)
        k = 100;
    BankCopy(BANKMEM + *at, iobuf, k, tbank + 2, 0);
    for (i = 0; i < k && iobuf[i] != '\n'; ++i)
        line[i] = iobuf[i];
    line[i] = 0;
    if (i && line[i - 1] == '\r')
        line[i - 1] = 0;
    *at += i + 1;
    return 1;
}

/* the backup of p in OLD/<b> into po */
static void __fastcall__ old_path(const char *b, const char *p)
{
    strcpy(po, SYS_OLD);
    strcat(po, b);
    strcat(po, "/");
    strcat(po, base_(p));
}

/* OLD/<b>/<name> into pb */
static void __fastcall__ old_file(const char *b, const char *name)
{
    strcpy(pb, SYS_OLD);
    strcat(pb, b);
    strcat(pb, "/");
    strcat(pb, name);
}

#ifndef FILES_UNDO
static unsigned char __fastcall__ find(const char *p)
{
    unsigned char i;
    for (i = 0; i < nents; ++i) {
        ent_get(i);
        if (!strcmp(E.path, p))
            return i;
    }
    return 0xFF;
}
#endif

static unsigned char __fastcall__ is_sys(const char *p)
{
    unsigned char i;
    for (i = 0; i < NSYS; ++i)
        if (!strcmp(p, sysfiles[i]))
            return 1;
    return 0;
}

/* (V280) the pass a path's step goes in: 0 the applications and the rest,
   1 the system set, 2 Veranda Update itself, 3 the list */
static unsigned char __fastcall__ cls(const char *p)
{
    return is_sys(p) ? 1 : !strcmp(p, UP_SELF) ? 2 : !strcmp(p, MAN) ? 3 : 0;
}

/* the first line of file p into oldb ("" none) */
static void __fastcall__ fline(const char *p)
{
    unsigned int at = 0, n = bload(p);
    oldb[0] = 0;
    if (n && bline(&at, n) && strlen(line) < sizeof oldb)
        strcpy(oldb, line);
}

/* (V283) the folder name in parent emptied, every file in it whatever its
   name (a long one, a UP.TMP or AS.TMP left by a cut), and removed: a few
   names at a time into the text bank (tbank + 2: no list is read then),
   no listing open while deleting */
static void __fastcall__ wipe(const char *parent, const char *name)
{
    unsigned char k, n, i;
    for (k = 0; k < 40; ++k) {
        n = 0;
        if (ChDir(K(parent)) || ChDir(K(name)) || DirOpen(K("*")))
            return;
        while (!DirNext(iobuf))
            if (iobuf[0] == 'F' && n < 8)
                BankCopy(iobuf + 3, BANKMEM + (unsigned int)n++ * 128, 125, 0, tbank + 2);
        for (i = 0; i < n; ++i) {
            BankCopy(BANKMEM + (unsigned int)i * 128, line, 125, tbank + 2, 0);
            line[124] = 0;
            FDelete(line);
        }
        if (n < 8)
            break;
    }
    ChDir(K(parent));
    RmDir(K(name));
}

/* a backup folder (OLD/<b>) emptied and removed */
static void __fastcall__ old_clear(const char *b)
{
    wipe(OLD_DIR, b);
}

/* UPD emptied and removed */
static void upd_clear(void)
{
    wipe(VR_DATADIR, "UPD");
}

/* (V280) a step's line ("R path", "N path") into p and lt: 0 if not one */
static unsigned char uline(void)
{
    if ((line[0] != 'R' && line[0] != 'N') || line[1] != ' ')
        return 0;
    lt = line[0];
    strncpy(p, line + 2, sizeof p - 1);
    p[sizeof p - 1] = 0;
    return 1;
}

/* (V280) SWAP.ON: the backup's folder, then the phase (apps, system, done) */
static unsigned char __fastcall__ phase(const char *ph)
{
    strcpy(sw, oldb);
    strcat(sw, "\n");
    strcat(sw, ph);
    strcat(sw, "\n");
    return fput(SYS_UPD "SWAP.ON", sw);
}

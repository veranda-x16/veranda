/* vrcard: the card's file calls a program that replaces files safely
   needs (DECISIONS V130, V280; in the SDK since V481, src/net/vrcard.inc:
   Veranda Update's files.inc's first part, shared with Veranda Shop).
   Included by a C file of an overlay (each overlay its own copy: an
   overlay cannot call into another one with its own strings); the
   includer sets the code, rodata and bss segments first, and gives:
     char pa[72], pn[64]     (main RAM) the folder a call works in, the
                             file's name there
     unsigned char quick     (main RAM) 1: fcheck_o checks the size only
     unsigned char iobuf[]   (main RAM) the file calls' buffer
     char *K(const char *)   a string copied below $A000 for the kernel
     crc_start, crc_add, crc_end (the SDK's src/pic/crc32.s)
     CUT(k)                  (optional) a test's power cut at a step
   The paths are from the card's top without the first "/"
   ("VERANDA/APPS/Paint.cvt"). A file call changes to the file's folder
   (pa) and takes its name (pn).

     exists_o(p)       1 there, 0 not, 2 the card did not say
     del_o(p), mkdirs_o(p) (p's folders), fcheck_o(p, size, crc)
                       (0 not there, 1 equal, 2 not)
     cpv(a, b)         a copied to b, read back against a's CRC-32
     cpto(a, b)        a's bytes into b by way of UP.TMP in b's folder:
                       a file that is not whole never has b's name
     mv(a, b)          a renamed b from their common folder, or (a
                       command longer than CMDR-DOS's 70 characters)
                       cpto and a deleted
     fput(p, text)     a short text file

   MIT licence (see LICENSE). */
#ifndef CUT
#define CUT(k)
#endif
extern char pa[72], pn[64];             /* the folder a file call works in, the file's name there (main RAM) */
static char pt[96];                     /* (V280) a copy's UP.TMP */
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



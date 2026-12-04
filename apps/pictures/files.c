/* Veranda Pictures (DECISIONS V455, V456): the folder's listing, the quick
   copies and Save as a Veranda picture, in overlay 11 (ui.c calls it
   through main.c's call11).

   The folder: CMDR-DOS's long listing ("=L", the shell's way): each
   picture file's name, and its size and date (its quick copy's key).

   A Veranda picture is a Colour Paint document (docs/APPFORMAT.md, "Colour
   Paint pictures"): a VLIR GEOS file of class "PaintColour V1.0" in CVT
   format, record 0 the version, 320 x 240, the colours and the palette,
   records 1-10 the picture in bands of 24 rows, each row PackBits on its
   own (qc.s). It is written here as a CVT file a stream at a time (the
   kernel's record files hold the whole file in RAM banks while open:
   the banks Veranda Pictures leaves free at 512 KB are too few): the
   first block (the directory entry, the signature), the info block, the
   record table (written again at the end, when the records' sizes are
   known), then each record in whole blocks of 254 bytes. The canvas is
   what is written, without the bars (the canvas kept under them).

   A quick copy is the same document in the folder's hidden .PICS folder,
   named after the picture ("Harbour.jpg.cvt"), with the picture's key in
   its info block after the description (the size and the date from the
   listing, the dithering) and what the info shows; and a record 11 (EXIF's
   strings). Colour Paint opens it as any other of its pictures.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#include "pictures.h"
#include <vrcanvas.h>
#include <vrsave.h>
#pragma code-name ("OVERLAY11")
#pragma rodata-name ("OVL11RO")
#pragma data-name ("OVL11DATA")
#pragma bss-name ("OVL11BSS")

extern unsigned char jprog, jsamp, ov5bank;
#ifdef PICS_TEST
void pt_clock0(void);
void __fastcall__ pt_clock(const char *what);
#endif
extern char jmake[24], jmodel[24], jdate[24];

/*---------------------------------------------------------------- the info */
/* (V452) I: a box over the picture (x 40-279, y 56-167: CHROME, an INK
   frame, the text in the 1 bpp screen's ink): the name, the kind, the size
   and the file's, the size shown and the colours, the time it took, and a
   JPEG's EXIF date and camera; the canvas under it kept in VRAM's
   save-under room ($17C00: no box or decode while it is open) */
#define IX 40
#define IY 56
#define IW 240
#define IH 112
#define VERA ((volatile unsigned char *)0x9F20)
static unsigned char ibuf[IW];

static void __fastcall__ vat(unsigned long a)
{
    VERA[5] = 0;
    VERA[0] = (unsigned char)a;
    VERA[1] = (unsigned char)(a >> 8);
    VERA[2] = 0x10 | (unsigned char)(a >> 16);
}

/* the canvas under the box to the save-under room (0) or back (1) */
static void __fastcall__ under(unsigned char back)
{
    unsigned long a = 0x2800UL + IY * 320UL + IX, u = 0x17C00UL;
    unsigned char y, x;
    for (y = 0; y < IH; ++y, a += 320, u += IW) {
        vat(back ? u : a);
        for (x = 0; x < IW; ++x)
            ibuf[x] = VERA[3];
        vat(back ? a : u);
        for (x = 0; x < IW; ++x)
            VERA[3] = ibuf[x];
    }
}

static char *__fastcall__ cat(char *p, const char *t)
{
    strcpy(p, t);
    return p + strlen(p);
}

static void __fastcall__ iline(unsigned char i, const char *t)
{
    kput(t, IX + 8, IY + 4 + i * 15 + ubase);
#ifdef PICS_TEST
    strcpy(kbuf, "PICS INFO ");
    strcat(kbuf, t);
    LogText(kbuf);
#endif
}

unsigned char info_close11(void)
{
    if (!info_on)
        return 0;
    info_on = 0;
    under(1);
    SetPattern(0);
    WRectangle(IX, IY, IX + IW - 1, IY + IH - 1);
    return 0;
}

unsigned char info11(void)
{
    static const char *const samp[3] = { "4:4:4", "4:2:2", "4:2:0" };
    static const char *const ctype[7] = { "grey", "", "RGB", "a palette", "grey and alpha", "", "RGBA" };
    char t[64], *p;
    unsigned char n = 1;
    info_on = 1;
    under(0);
    crect(IX, IY, IW, IH, C_CHROME);
    crect(IX, IY, IW, 1, C_INK);
    crect(IX, IY + IH - 1, IW, 1, C_INK);
    crect(IX, IY, 1, IH, C_INK);
    crect(IX + IW - 1, IY, 1, IH, C_INK);
    UseFont(FONT_UI);
    currentMode = SET_BOLD;
    iline(0, cur);
    currentMode = SET_PLAINTEXT;
    p = t;
    if (kind == K_JPG) {
        p = cat(p, jprog ? "JPEG, progressive (its first scan), " : "JPEG, ");
        cat(p, !jsamp ? "grey" : jsamp == 0x22 ? samp[2] : jsamp == 0x21 ? samp[1] : jsamp == 0x11 ? samp[0] : "4:4:0");
    } else if (kind == K_PNG) {
        p = cat(p, "PNG, ");
        p = cat(p, ctype[pctype < 7 ? pctype : 1]);
        p = cat(p, ", ");
        p = dec(p, pdepth);
        cat(p, pint ? " bits, interlaced" : " bits");
    } else if (kind == K_GIF) {
        p = cat(p, "GIF");
        if (nframes > 1) {
            p = cat(p, ", ");
            p = dec(p, nframes);
            cat(p, " frames");
        }
    } else {
        p = cat(p, "BMP, ");
        p = dec(p, pdepth);
        cat(p, pctype == 1 || pctype == 2 ? " bits, RLE" : " bits");
    }
    iline(n++, t);
    p = dec(t, pw);
    p = cat(p, " x ");
    p = dec(p, ph);
    p = cat(p, " pixels, ");
    if (fsize < 1024) {
        p = dec(p, (unsigned int)fsize);
        cat(p, " bytes");
    } else {
        p = dec(p, (unsigned int)((fsize + 1023) >> 10));
        cat(p, " KB");
    }
    iline(n++, t);
    p = cat(t, "Shown ");
    p = dec(p, dw);
    p = cat(p, " x ");
    p = dec(p, dh);
    p = cat(p, ", ");
    p = dec(p, qn);
    cat(p, " colours");
    iline(n++, t);
    p = cat(t, "Opened in ");
    p = dec(p, dtime / 60);
    p = cat(p, ".");
    p = dec(p, (dtime % 60) / 6);
    cat(p, " s");
    iline(n++, t);
    if (kind == K_JPG) {                /* (EXIF's: overlay 5's) */
        BankCopy(jdate, t + 6, 24, ov5bank, ov11bank);  /* ovl-ok: copied from its bank */
        if (t[6]) {
            memcpy(t, "Taken ", 6);
            iline(n++, t);
        }
        BankCopy(jmake, t, 24, ov5bank, ov11bank);      /* ovl-ok */
        p = t + strlen(t);
        if (p != t)
            *p++ = ' ';
        BankCopy(jmodel, p, 24, ov5bank, ov11bank);     /* ovl-ok */
        if (t[0])
            iline(n, t);
    }
    return 0;
}

/*---------------------------------------------------------------- the folder */
static unsigned char low(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* the kind of picture by its name's extension */
static unsigned char kind_of(const char *n)
{
    const char *d = strrchr(n, '.');
    char e[5];
    unsigned char i;
    if (!d || strlen(d + 1) > 4)
        return K_NONE;
    for (i = 0; d[1 + i]; ++i)
        e[i] = low(d[1 + i]);
    e[i] = 0;
    if (!strcmp(e, "gif"))
        return K_GIF;
    if (!strcmp(e, "bmp"))
        return K_BMP;
    if (!strcmp(e, "jpg") || !strcmp(e, "jpeg"))
        return K_JPG;
    if (!strcmp(e, "png"))
        return K_PNG;
    return K_NONE;
}

unsigned char kind11(void)
{
    kind = kind_of(cur);
    return kind;
}

static unsigned char d2(const char *p)
{
    return (p[0] - '0') * 10 + p[1] - '0';
}

static unsigned char hex(unsigned char c)
{
    return c <= '9' ? c - '0' : (c & 0x0F) + 9;
}

/* the folder's picture files, in name order, with their keys (ln[0-9]:
   the size, 4 bytes, and the date: year - 1900, month, day, hour, minute,
   second); idx the one named cur. A line of the listing (shell/dir.c's):
       n KB  "NAME"   PRG  2026-11-16 10:42:07 20 0000ABCD */
unsigned char scan11(void)
{
    char *q, *n;
    unsigned char first = 1, i;
    unsigned long sz;
    nnames = 0;
    idx = 0;
    strcpy(tmp, "=L");
    if (DirOpen(tmp) == 0)
        while (DirNext(dent) == 0) {
            dent[125] = 0;
            if (first) {
                first = 0;              /* (the header: the card's name) */
                continue;
            }
            q = strchr((char *)dent + 3, '"');
            if (!q)
                continue;
            n = ++q;
            q = strchr(q, '"');
            if (!q)
                continue;
            *q++ = 0;
            if (nnames >= MAXN || !n[0] || n[0] == '.' || !kind_of(n))
                continue;
            while (*q == ' ')
                ++q;
            if (q[0] == 'D' && q[1] == 'I' && q[2] == 'R')
                continue;
            memset(ln, 0, 10);
            if (*q)
                q += 3;
            while (*q == ' ' || *q == '<')
                ++q;
            if (q[0] >= '0' && q[0] <= '9' && q[4] == '-' && q[7] == '-' && q[13] == ':') {
                ln[4] = (unsigned char)(d2(q) * 100u + d2(q + 2) - 1900u);
                ln[5] = d2(q + 5);
                ln[6] = d2(q + 8);
                ln[7] = d2(q + 11);
                ln[8] = d2(q + 14);
                ln[9] = q[16] == ':' ? d2(q + 17) : 0;
                q += 19;
                while (*q == ' ')
                    ++q;
            }
            if (q[0] && q[1] && q[2] == ' ') {  /* (the attributes, the size in hex) */
                q += 3;
                for (sz = 0, i = 0; i < 8 && q[i] > ' '; ++i)
                    sz = sz << 4 | hex(q[i]);
                memcpy(ln, &sz, 4);
            }
            nb_add(n);
        }
    idx = nb_find(cur);
    return 0;
}

/*---------------------------------------------------------------- a Veranda picture */
static const char sig[] = "PRG formatted GEOS file V1.0";
static const char dclass[] = "PaintColour V1.0";
static const char pclass[] = "ColourPaint V1.0";
static const char ddesc[] = "A colour picture from Veranda Pictures.";
static const char qdesc[] = "A quick copy (Veranda Pictures).";

/* the key and the info in a quick copy's info block (after its description) */
#define KEYAT   0xC8                    /* (in the 256-byte info block) */
struct qkey {
    unsigned char meta[10];             /* the picture's size, date */
    unsigned char dmode, collide;
    unsigned char kind, jprog, jsamp, pctype, pdepth, pint, nframes, qn;
    unsigned int pw, ph, dw, dh, dtime, ow;
    unsigned long fsize;
    unsigned int oh;
    unsigned char orient;
};

static unsigned char tbl[254];          /* the record table: blocks, the last's bytes + 1 */
static unsigned char nrec;

static unsigned char put(const void *p, unsigned int n)
{
    memcpy(ln, p, n);
    return FWrite(qh, ln, n);
}

/* a record of n bytes from the files' bank: its blocks, in the table */
static unsigned char rec_out(unsigned int n)
{
    unsigned int e = bank_pad(n);
    tbl[nrec * 2] = (unsigned char)(e / 254);
    tbl[nrec * 2 + 1] = (unsigned char)(n - (e - 254) + 1);
    ++nrec;
    return bank_io(1, 0, e);
}

/* the CVT file kbuf (the current folder) from the canvas: 0, else an
   error; quick: a quick copy (its key, record 11) */
static unsigned char write_doc(unsigned char quick)
{
    unsigned char e, b, r, y;
    char *p;
    qh = FOpen(kbuf, 'w');
    if (qh < 2 || qh > 9)
        return 1;
    memset(tbl, 0, sizeof tbl);
    nrec = 0;
    /* the first block: the directory entry, the signature */
    memset(ln, 0, 254);
    ln[0] = 0x83;
    p = (char *)ln + 3;
    memset(p, 0xA0, 16);
    memcpy(p, cur, strlen(cur) < 16 ? strlen(cur) : 16);
    ln[21] = 1;                         /* (VLIR) */
    ln[22] = APPL_DATA;
    ln[23] = year;
    ln[24] = month;
    ln[25] = day;
    ln[26] = hour;
    ln[27] = minutes;
    memcpy(ln + 30, sig, sizeof sig - 1);
    e = FWrite(qh, ln, 254);
    /* the info block (its bytes 2-255) */
    memset(ln, 0, 256);
    ln[2] = 3;
    ln[3] = 21;
    ln[4] = 0xBF;
    for (y = 0; y < 21; ++y) {          /* the icon: a print, as Colour Paint's documents */
        p = (char *)ln + 5 + y * 3;
        if (y == 0 || y == 20) {
            p[0] = 0x7F; p[1] = 0xFF; p[2] = 0xFE;
        } else {
            p[0] = 0x40; p[1] = 0; p[2] = 0x02;
        }
        if (y >= 6 && y <= 14) {
            p[0] |= 0x01; p[1] |= 0xFF; p[2] |= 0x80;
        }
    }
    ln[O_GHCMDR_TYPE] = 0x83;
    ln[O_GHGEOS_TYPE] = APPL_DATA;
    ln[O_GHSTR_TYPE] = 1;
    memcpy(ln + O_GHFNAME, dclass, sizeof dclass);
    memcpy(ln + O_GH_AUTHOR, "Veranda", 8);
    memcpy(ln + O_GHP_FNAME, pclass, sizeof pclass);
    if (quick) {
        struct qkey *k = (struct qkey *)(ln + KEYAT);
        memcpy(ln + O_GHINFO_TXT, qdesc, sizeof qdesc);
        memcpy(k->meta, cmeta, 10);
        k->dmode = dmode;
        k->collide = collide;
        k->kind = kind;
        k->jprog = jprog;
        k->jsamp = jsamp;
        k->pctype = pctype;
        k->pdepth = pdepth;
        k->pint = pint;
        k->nframes = nframes;
        k->qn = qn;
        k->pw = pw;
        k->ph = ph;
        k->dw = dw;
        k->dh = dh;
        k->dtime = dtime;
        k->ow = pow_;
        k->oh = poh;
        k->orient = porient;
        k->fsize = fsize;
    } else
        memcpy(ln + O_GHINFO_TXT, ddesc, sizeof ddesc);
    e |= FWrite(qh, ln + 2, 254);
    e |= put(tbl, 254);                 /* (the table: again at the end) */
    /* record 0, then the bands */
    rec0(0);
    tbl[0] = 3;
    tbl[1] = 519 - 508 + 1;
    nrec = 1;
    e |= bank_io(1, 0, 762);
    for (b = 0; b < 10 && !e; ++b) {
        pk = (unsigned char *)0xA000;
        for (r = 0; r < 24; ++r) {
            row_get(b * 24 + r);
            pack_row();
        }
        e = rec_out(pk - (unsigned char *)0xA000);
    }
    if (quick && !e) {                  /* record 11: EXIF's strings (overlay 5's) */
        BankCopy(jmake, ln, 24, ov5bank, ov11bank);     /* ovl-ok: copied from its bank */
        BankCopy(jmodel, ln + 24, 24, ov5bank, ov11bank);       /* ovl-ok */
        BankCopy(jdate, ln + 48, 24, ov5bank, ov11bank);        /* ovl-ok */
        memset(ln + 72, 0, 254 - 72);
        e = FWrite(qh, ln, 254);
        tbl[nrec * 2] = 1;
        tbl[nrec * 2 + 1] = 72 + 1;
        ++nrec;
    }
    if (!e) {
        e = FSeek(qh, 508, 0);
        if (!e)
            e = put(tbl, 254);
    }
    r = FClose(qh);
    return e ? e : r;
}

/* back to the pictures' folder (curDirName; the top one when it is empty) */
static void home(void)
{
    if (curDirName[0])
        ChDir(curDirName);
    else {
        strcpy(kbuf, "/");
        ChDir(kbuf);
    }
}

/* the folder .PICS (made when there is none) the current one: 0 */
static unsigned char pics_dir(unsigned char make)
{
    strcpy(kbuf, ".PICS");
    if (!ChDir(kbuf))
        return 0;
    if (!make || MkDir(kbuf))
        return 1;
    return ChDir(kbuf);
}

/* the quick copy's name: the picture's and ".cvt" (0: too long) */
static unsigned char qname(void)
{
    if (strlen(cur) > LONG_MAX - 4)
        return 0;
    strcpy(kbuf, cur);
    strcat(kbuf, ".cvt");
    return 1;
}

/* (after a slow picture is shown) its quick copy written: 0 */
unsigned char qc_save(void)
{
    unsigned char e;
    if (!cmeta[0] && !cmeta[1] && !cmeta[2] && !cmeta[3])
        return 1;                       /* (no key: its size not known) */
    if (pics_dir(1))
        return 1;
#ifdef PICS_TEST
    pt_clock0();
#endif
    e = qname() ? write_doc(1) : 1;
#ifdef PICS_TEST
    pt_clock("quick save");
#endif
    home();
    if (!e) {
#ifdef PICS_TEST
        strcpy(kbuf, "PICS QUICK SAVED ");
        strcat(kbuf, cur);
        LogText(kbuf);
#endif
    }
    return e;
}

/* the map (pics.s's map_near) of the palette in pal12 again: the boxes'
   entries in quant.c's order (qn of them; 236 when the picture fills the
   canvas: 16, then 21 on; else 21 on) */
static void remap(void)
{
    unsigned char i, e;
    qfull = dw == 320 && dh == 240;
    for (i = 0; i < qn; ++i) {
        e = qfull ? (i ? 20 + i : 16) : 21 + i;
        seed_e[i] = e;
        seed_h[i] = pal12[e] >> 8;
        seed_l[i] = (unsigned char)pal12[e];
    }
    nseed = qn;
    map_near();
}

/* the quick copy of cur onto the canvas, if it is there and its key is
   the picture's: 1 (the canvas, its palette in pal12 and VERA, the info's
   numbers), else 0 (the canvas may be part drawn: a decode follows) */
unsigned char qc_load(void)
{
    struct qkey *k = (struct qkey *)(ln + KEYAT);
    unsigned char ok = 0, b, r;
    unsigned int n;
    if (!cmeta[0] && !cmeta[1] && !cmeta[2] && !cmeta[3])
        return 0;
    if (pics_dir(0))
        return 0;
    if (!qname())
        goto out;
#ifdef PICS_TEST
    pt_clock0();
#endif
    qh = FOpen(kbuf, 'r');
    if (qh < 2 || qh > 9)
        goto out;
    if (FRead(qh, ln, 254) != 254 || memcmp(ln + 30, sig, sizeof sig - 1)
        || FRead(qh, ln + 2, 254) != 254 || memcmp(ln + O_GHFNAME, dclass, sizeof dclass)
        || memcmp(k->meta, cmeta, 10) || (k->collide && k->dmode != dmode))
        goto shut;
    kind = k->kind;                     /* (the info's) */
    jprog = k->jprog;
    jsamp = k->jsamp;
    pctype = k->pctype;
    pdepth = k->pdepth;
    pint = k->pint;
    nframes = k->nframes;
    qn = k->qn;
    collide = k->collide;
    pw = k->pw;
    ph = k->ph;
    dw = k->dw;
    dh = k->dh;
    dtime = k->dtime;
    pow_ = k->ow;
    poh = k->oh;
    porient = k->orient;
    fsize = k->fsize;
    if (FRead(qh, tbl, 254) != 254 || tbl[0] != 3 || bank_io(0, 0, 762) != 762)
        goto shut;
    rec0(1);
    vr_canvas_palette(pal12 + 16, 16, 240);
    for (b = 0; b < 10; ++b) {
        n = tbl[2 + b * 2] * 254;
        if (!n || n > 8192 || bank_io(0, 0, n) != n)
            goto shut;
        up = (unsigned char *)0xA000;
        uend = up + n - 254 + tbl[3 + b * 2] - 1;
        for (r = 0; r < 24; ++r) {
            if (!unpack_row())
                goto shut;
            row_put(b * 24 + r);
        }
    }
    if (tbl[22] == 1 && FRead(qh, ln, 254) == 254) {   /* (record 11: EXIF's strings) */
        BankCopy(ln, jmake, 24, ov11bank, ov5bank);     /* ovl-ok: copied into its bank */
        BankCopy(ln + 24, jmodel, 24, ov11bank, ov5bank);       /* ovl-ok */
        BankCopy(ln + 48, jdate, 24, ov11bank, ov5bank);        /* ovl-ok */
    }
    ok = 1;
    remap();                            /* (the map: the filmstrip's thumbnails go through it) */
shut:
    FClose(qh);
out:
    home();
#ifdef PICS_TEST
    if (ok) {
        pt_clock("quick open");
        strcpy(kbuf, "PICS QUICK OPENED ");
        strcat(kbuf, cur);
        LogText(kbuf);
    }
#endif
    return ok;
}

/* S: the picture as a Colour Paint document, by the Save dialog (in the
   folder chosen; the pictures' folder kept). save_as: the dialog, then
   back in the pictures' folder (ui.c draws the canvas again under where
   the box was before it is written): 0 a name (in dent), 1 cancelled;
   save_doc: written there: 0, else an error */
static char keep[64], chosen[64];
unsigned char save_as(void)
{
    char *d;
    unsigned char h;
    strcpy(keep, (char *)curDirName);
    strcpy(tmp, cur);
    d = strrchr(tmp, '.');
    if (d)
        *d = 0;
    for (;;) {
        if (!choose_save())
            return 1;
        strcpy((char *)dent, tmp);
        if (strlen(tmp) < 4 || strcmp(tmp + strlen(tmp) - 4, ".cvt"))
            strcat((char *)dent, ".cvt");
        h = FOpen(dent, 'r');           /* (V645: onto a file that is there only when asked) */
        if (h < 2 || h > 9)
            break;
        FClose(h);
        LogText("PICS REPLACE?");
#ifdef PICS_TEST
        break;                          /* (the test build: Yes; the box's keys are gate paint's) */
#else
        if (vr_ask_replace((char *)dent) == YES)
            break;
#endif
    }
    strcpy(chosen, (char *)curDirName);
    strcpy((char *)curDirName, keep);
    home();
    return 0;
}

/* (V645) written whole to ~PICS.TMP first, then vr_commit gives it the
   name: the file there before (a Colour Paint picture, say) stays whole
   until then (before, it was opened with 'w' and written over) */
unsigned char save_doc(void)
{
    unsigned char e;
    strcpy(kbuf, chosen);
    if (kbuf[0])
        ChDir(kbuf);
    strcpy(kbuf, "~PICS.TMP");
    e = write_doc(0);
    if (e)
        FDelete(kbuf);
    else if ((e = vr_commit(kbuf, (char *)dent)) == VC_LONG)
        FDelete(kbuf);
#ifdef PICS_TEST
    if (!e) {
        strcpy(tmp, "PICS SAVED ");
        strcat(tmp, (char *)dent);
        LogText(tmp);
    }
#endif
    home();
    return e;
}

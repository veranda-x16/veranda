/* Veranda PDF: opening a document (overlay 10 on the X16; DECISIONS
   V551, stage 2 V580): the header, startxref, the cross-reference tables
   (classic, with their /Prev chain; stage 2: cross-reference streams,
   PDF 1.5, and a hybrid file's /XRefStm) and the trailers, the repair (a
   scan for every "n g obj" when the table is missing or wrong), the page
   tree (its leaves in order: a list in RAM banks).

   A cross-reference stream's entries (/W, /Index, its filters and
   predictor) are decoded into the area (obj.c's sc_load) and all put in
   the objects' table at once: an object in an object stream as fsize + 1
   + the stream's number (walk.c's obj_open sends it to obj.c's
   objstm_open).

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"

#ifndef PDF_HOST
#include <veranda.h>
#pragma code-name ("OVERLAY10")
#pragma rodata-name ("OVL10RO")
#pragma bss-name ("OVL10BSS")
#pragma static-locals (on)
#endif

void tok_reset(void);
u8 FASTCALL sc_load_x(u16 obj, u32 base);

struct sec { u16 first, count; u32 off; u8 esz; };
extern struct sec secs[MAXSEC];
extern u8 nsecs;
extern u8 pgl, nfc, nsc;
extern u16 scnext;

static s32 prev, xrstm, xsize;
static u16 ref1, encref;
static u8 idb[33];                      /* (V591) the first /ID string: its length, its bytes (31 at most) */
static u8 xw[3], nw, nidx;
#define MAXIDX 32
static u16 xidx[MAXIDX];

/*---------------------------------------------------------------
  the trailer
 ---------------------------------------------------------------*/
static void ev_trailer(void)
{
    if (wdep != 1)
        return;
    if (key(1, "W") && ttype == T_NUM && warr) {      /* (a cross-reference stream's) */
        if (nw < 3)
            xw[nw++] = tnum < 0 || tnum > 8 ? 9 : (u8)tnum;
    } else if (key(1, "Index") && ttype == T_NUM && warr) {
        if (nidx < MAXIDX)
            xidx[nidx++] = tnum < 0 ? 0 : tnum > 65535L ? 65535U : (u16)tnum;
    } else if (key(1, "Size") && ttype == T_NUM)
        xsize = tnum;
    else if (key(1, "Root") && wev == EV_REF && !root)
        root = tnum;
    else if (key(1, "Prev") && ttype == T_NUM)
        prev = tnum;
    else if (key(1, "Encrypt")) {
        encrypted = 1;
        if (wev == EV_REF && !encref)   /* (V591; inline: not read) */
            encref = tnum;
    } else if (key(1, "ID") && ttype == T_STR && !idb[0]) {
        idb[0] = tnum > 32 ? 32 : (u8)tnum;     /* (the first string: the newest trailer's) */
        memcpy(idb + 1, tname, idb[0]);
    } else if (key(1, "XRefStm") && ttype == T_NUM)
        xrstm = tnum;
}

/* the subsections of the table at the reader (after "xref"), then its
   trailer: 1 good */
static u8 xref_table(void)
{
    u16 first, count;
    u8 e[20];
    u8 k;
    u32 at;
    int c;
    for (;;) {
        if (tok() != T_NUM) {
            if (ttype == T_KW && !strcmp(tname, "trailer")) {
                evh = ev_trailer;
                return walk();
            }
            return 0;
        }
        first = tnum;
        if (tok() != T_NUM)
            return 0;
        count = tnum;
        /* the entries: after the line's end */
        at = rd_tell() - 1;
        rd_seek(at);
        do {
            c = rd_byte();
            ++at;
        } while (c == ' ' || c == '\r' || c == '\n');
        --at;
        if (count && nsecs < MAXSEC) {
            rd_seek(at);
            for (k = 0; k < 20; ++k) {
                c = rd_byte();
                e[k] = c < 0 ? 0 : c;
            }
            secs[nsecs].first = first;
            secs[nsecs].count = count;
            secs[nsecs].off = at;
            secs[nsecs].esz = e[18] == '\n' ? 19 : 20;
            if (e[10] != ' ' || (e[17] != 'n' && e[17] != 'f'))
                return 0;
            at += (u32)count * secs[nsecs].esz;
            ++nsecs;
        }
        rd_seek(at);
        tok_reset();
    }
}

/*---------------------------------------------------------------
  a cross-reference stream (V580): its dictionary at the reader (after
  "n g obj", at at); its entries into the objects' table (those not
  there yet: the newest first): 1 good
 ---------------------------------------------------------------*/
static u8 xref_stream(u32 at)
{
    u32 base = 0, f2;
    u16 n, left, cnt, j;
    u8 sub = 0, t, k, ws, e[24];
    int c;
    nw = nidx = 0;
    xsize = 0;
    rd_seek(at);
    tok_reset();
    evh = ev_trailer;
    if (!walk() || !sdata || nw != 3)
        return 0;
    ws = xw[0] + xw[1] + xw[2];
    if (!ws || ws > 24 || xw[0] > 1 || xw[1] > 4 || xw[1] == 0)
        return 0;
    if (nidx < 2) {
        xidx[0] = 0;
        xidx[1] = xsize < 0 ? 0 : xsize > 65535L ? 65535U : (u16)xsize;
        nidx = 2;
    }
    n = xidx[0];
    left = xidx[1];
    for (;;) {                          /* (a window of the area at a time) */
        nsc = 0;
        scnext = 0;
        rd_file();
        rd_seek(at);
        tok_reset();
        if (sc_load_x(0, base) == 0xFF)
            return 0;
        cnt = scw_len / ws;
        for (j = 0; j < cnt; ++j) {
            for (k = 0; k < ws; ++k) {
                c = rd_byte();
                e[k] = c < 0 ? 0 : (u8)c;
            }
            while (!left) {
                sub += 2;
                if (sub + 1 >= nidx)
                    goto done;
                n = xidx[sub];
                left = xidx[sub + 1];
            }
            t = xw[0] ? e[0] : 1;
            f2 = 0;
            for (k = xw[0]; k < xw[0] + xw[1]; ++k)
                f2 = f2 << 8 | e[k];
            if (n <= MAXOBJ && !ot_get(n)) {
                if (t == 1 && f2 && f2 < fsize)
                    ot_set(n, f2);
                else if (t == 2 && f2 && f2 <= MAXOBJ)
                    ot_set(n, fsize + 1 + f2);
            }
            ++n;
            --left;
        }
        if (!scw_full || !cnt)
            break;
        base += (u32)cnt * ws;
        busy();
    }
done:
    nsc = 0;
    scnext = 0;
    return 1;
}

/*---------------------------------------------------------------
  the repair: every "n g obj" of the file, and its trailers
 ---------------------------------------------------------------*/
void repair(void)
{
    u32 at = 0, rs = 0, n2pos = 0, n1pos = 0;
    s32 rv = 0, n1 = -1, n2 = -1;
    u8 inrun = 0, okrun = 0, n1ok = 0, n2ok = 0, wsince = 0, wbetween = 0, snap = 0, prevws = 1;
    u8 w[8], wi = 0;
    u16 left = 0;
    int c;
    repaired = 1;
    if (!xstream)
        ot_clear();                     /* (a file with object streams keeps theirs: a scan cannot find them) */
    rd_seek(0);
    memset(w, 0, sizeof w);
    for (;;) {
        c = rd_byte();
        if (c < 0)
            break;
        if (!--left) {
            busy();
            left = 4096;
        }
        if (c >= '0' && c <= '9') {
            if (!inrun) {
                inrun = 1;
                rv = 0;
                rs = at;
                okrun = prevws;
            }
            if (rv < 100000L)
                rv = rv * 10 + (c - '0');
        } else {
            if (inrun) {
                inrun = 0;
                n1 = n2;
                n1pos = n2pos;
                n1ok = n2ok;
                wbetween = wsince;
                n2 = rv;
                n2pos = rs;
                n2ok = okrun;
                wsince = 1;
            }
            if (c == 'o')
                snap = wsince && wbetween && n1ok && n1 >= 0;
            if (!(c == ' ' || c == '\r' || c == '\n' || c == '\t' || c == 12 || c == 0))
                wsince = 0;
        }
        prevws = c == ' ' || c == '\r' || c == '\n' || c == '\t' || c == 12 || c == 0;
        w[wi++ & 7] = c;
        if (c == 'j' && w[(wi - 2) & 7] == 'b' && w[(wi - 3) & 7] == 'o' && snap) {
            if (n1 > 0 && n1 <= MAXOBJ)
                ot_set((u16)n1, n1pos);
            snap = 0;
            n1 = n2 = -1;
        }
        if (c == 'r' && w[(wi - 2) & 7] == 'e' && w[(wi - 3) & 7] == 'l' && w[(wi - 4) & 7] == 'i'
            && w[(wi - 5) & 7] == 'a' && w[(wi - 6) & 7] == 'r' && w[(wi - 7) & 7] == 't') {
            at = rd_tell();             /* a trailer: its Root (the last one's wins below) */
            tok_reset();
            evh = ev_trailer;
            prev = 0;
            walk();
            rd_seek(at);
            n1 = n2 = -1;
            continue;
        }
        ++at;
    }
}

/*---------------------------------------------------------------
  the document
 ---------------------------------------------------------------*/
static void ev_catalog(void)
{
    if (wdep == 1 && key(1, "Pages") && wev == EV_REF)
        ref1 = tnum;
}

/* the page tree's node or page: its kids into list l */
static u16 nout, nkids;
static u8 lout, isnode, ispage;
static s32 cnt;
#define LEAF 0x8000U

static void ev_node(void)
{
    if (wdep != 1)
        return;
    if (key(1, "Type") && ttype == T_NAME) {
        if (!strcmp(tname, "Page"))
            ispage = 1;
        else if (!strcmp(tname, "Pages"))
            isnode = 1;
    } else if (key(1, "Kids") && wev == EV_REF && tnum > 0 && tnum < 0x8000L) {
        if (nout < MAXPAGES) {
            pl_set(lout, nout++, (u16)tnum);
            ++nkids;
        }
    } else if (key(1, "Count") && ttype == T_NUM)
        cnt = tnum;
}

static u8 tree(u16 top)
{
    u16 nin, i, e, k0;
    u8 lin = 0, pass, scans;
    pl_set(0, 0, top);
    nin = 1;
    for (pass = 0; pass < 24; ++pass) {
        lout = lin ^ 1;
        nout = 0;
        scans = 0;
        for (i = 0; i < nin; ++i) {
            e = pl_get(lin, i);
            if (e & LEAF) {
                if (nout < MAXPAGES)
                    pl_set(lout, nout++, e);
                continue;
            }
            scans = 1;
            if (!(i & 15))
                busy();
            isnode = ispage = 0;
            nkids = 0;
            cnt = -1;
            k0 = nout;
            evh = ev_node;
            if (!scan(e))
                continue;               /* (a page that is not there: left out) */
            if (!isnode && nkids == 0) {        /* a page (or a node without its Type) */
                if (nout < MAXPAGES)
                    pl_set(lout, nout++, e | LEAF);
            } else if (cnt == (s32)nkids) {     /* its kids are all pages */
                for (; k0 < nout; ++k0)
                    pl_set(lout, k0, pl_get(lout, k0) | LEAF);
            }
        }
        lin = lout;
        nin = nout;
        if (!scans)
            break;
    }
    pgl = lin;
    npages = nin;
    return nin != 0;
}

u8 doc_open(void)
{
    u8 b[32];
    u16 i, n;
    u8 hops, xok = 0;
    int c;
    u32 at, sx = 0;
    s32 p;
    root = npages = 0;
    encrypted = xstream = repaired = 0;
    cstm = cstr = 0;
    encref = 0;
    idb[0] = 0;
    nfc = 0;
    nsc = 0;                            /* (the area's streams) */
    scnext = 0;
    memset(ctobj, 0, sizeof ctobj);     /* (the codes' tables: their fonts are another file's) */
    rd_file();
    ot_clear();                         /* (the objects' offsets, as they are found: a cache) */
    nsecs = 0;
    /* the header in the first 1 KB */
    rd_seek(0);
    for (i = 0, n = 0; i < 1024; ++i) {
        c = rd_byte();
        if (c < 0)
            break;
        n = (n << 8 | (u8)c);
        if (c == '-' && i >= 4) {
            rd_seek(i - 4);
            for (n = 0; n < 4; ++n)
                b[n] = rd_byte();
            if (!memcmp(b, "%PDF", 4))
                break;
            rd_seek(i + 1);
        }
    }
    if (i >= 1024 || c < 0)
        return d_err = DE_NOTPDF;
    /* startxref in the last 1 KB (its last one) */
    at = fsize > 1024 ? fsize - 1024 : 0;
    rd_seek(at);
    memset(b, 0, sizeof b);
    for (;;) {
        c = rd_byte();
        if (c < 0)
            break;
        memmove(b, b + 1, 8);
        b[8] = c;
        if (!memcmp(b, "startxref", 9)) {
            tok_reset();
            if (tok() == T_NUM)
                sx = tnum;
        }
    }
    hops = 0;
    prev = sx;
    while (prev > 0 && (u32)prev < fsize && hops++ < 16) {
        rd_file();
        rd_seek(prev);
        tok_reset();
        prev = 0;
        xrstm = 0;
        if (tok() == T_KW && !strcmp(tname, "xref")) {
            if (!xref_table()) {
                nsecs = 0;
                xok = 0;
                break;
            }
            xok = 1;
            if (xrstm > 0 && (u32)xrstm < fsize) {      /* a hybrid file: its objects in streams too */
                xstream = 1;
                p = prev;
                rd_file();
                rd_seek(xrstm);
                tok_reset();
                if (tok() == T_NUM && tok() == T_NUM && tok() == T_KW && !strcmp(tname, "obj"))
                    xref_stream(rd_tell() - 1);
                prev = p;
            }
        } else if (ttype == T_NUM && tok() == T_NUM && tok() == T_KW && !strcmp(tname, "obj")) {
            xstream = 1;                /* a cross-reference stream: its dictionary is the trailer */
            if (!xref_stream(rd_tell() - 1)) {
                xok = 0;
                break;
            }
            xok = 1;
        } else {
            nsecs = 0;
            xok = 0;
            break;
        }
    }
    if (!xok)
        repair();
    if (!root && !repaired)
        repair();
    if (!root)
        return d_err = DE_BROKEN;
    if (encrypted) {                    /* (V591) the security handler, its key from the empty password */
        if (!encref)
            return d_err = DE_CRYPT;
#ifdef PDF_HOST
        memcpy(cfid, idb, sizeof idb);
#else
        BankCopy(idb, cfid, sizeof idb, *(volatile u8 *)0, bOv11);  /* ovl-ok: copied into overlay 11's bank */
#endif
        kobj = encref;
        dbank = bOv11;
        if ((d_err = door(c_open)) != 0)
            return d_err;
        kobj = 0;
    }
    ref1 = 0;
    evh = ev_catalog;
    if (!scan(root) || !ref1)
        return d_err = DE_BROKEN;
    if (!tree(ref1))
        return d_err = DE_NOPAGES;
    return d_err = 0;
}

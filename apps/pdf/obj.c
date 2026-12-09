/* Veranda PDF: a page (overlay 4 on the X16; DECISIONS V551, stage 2
   V581, V582): its content streams, its fonts and XObjects (inherited
   resources too), its text through lex.c, then the forms it drew; the
   streams' filters (flt_ev); the streams kept decoded in the area
   (sc_load: object streams, CMaps, cross-reference streams) and the
   objects in object streams (objstm_open).

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"

#ifndef PDF_HOST
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma static-locals (on)
#endif

void tok_reset(void);
void FASTCALL font_load_x(u8 slot);     /* (the X16: font_load in its overlay) */

/* (main RAM: the others' too. With a value, so DATA: cc65 puts a file's
   globals without one in the last BSS segment a pragma named, OVL4BSS) */
u8 pgl = 0;                             /* the list that holds the pages (pl_get) */
u8 nfc = 0;                             /* the fonts' tables used (doc.c: 0) */
u8 nsc = 0;                             /* the area's streams (doc.c: 0) */
u16 scnext = 0;                         /* the area's first free byte */
struct flt sf = { 0 };

#ifndef PDF_HOST
#pragma bss-name ("OVL4BSS")
#endif
static struct fnt fonts[MAXF];          /* the page's fonts, XObjects, forms (V587: here) */
static struct xob xos[MAXX];
static u8 nfonts, nxos;
static u16 forms[MAXFORM];
static u8 nforms;
static u16 fcobj[NFC];                  /* the fonts read: their objects, by slot */
static u8 fcflags[NFC], fccs[NFC];      /*   their flags, their codes' tables */
static u8 flag1;

/*---------------------------------------------------------------
  a stream's filters (V582): /Filter a name or an array, /DecodeParms
  a dictionary or an array of them (null too); the keys at depth d
 ---------------------------------------------------------------*/
static const char *const fnames[] = { "FlateDecode", "Fl", "LZWDecode", "LZW", "RunLengthDecode", "RL",
                                      "ASCII85Decode", "A85", "ASCIIHexDecode", "AHx" };

void flt_ev(u8 d)
{
    u8 f;
    if (wdep == d && key(d, "Filter") && ttype == T_NAME) {
        for (f = 0; f < 10 && strcmp(tname, fnames[f]); ++f)
            ;
        f = f < 10 ? (f >> 1) + 1 : 0;
        if (!f)
            sf.bad = 1;                 /* (DCT, JPX, CCITT, JBIG2, Crypt: pictures, or encrypted) */
        else if (f >= FL_A85) {
            if (sf.f1 || sf.f2)
                sf.bad = 1;
            sf.f1 = f;
        } else {
            if (sf.f2)
                sf.bad = 1;
            sf.f2 = f;
        }
    } else if (wdep == d + 1 && key(d, "DecodeParms") && ttype == T_NUM) {
        if (key(d + 1, "Predictor"))
            sf.pred = tnum > 15 ? 15 : (u8)tnum;
        else if (key(d + 1, "Colors"))
            sf.colors = tnum > 4 ? 4 : (u8)tnum;
        else if (key(d + 1, "BitsPerComponent"))
            sf.bpc = tnum > 16 ? 16 : (u8)tnum;
        else if (key(d + 1, "Columns"))
            sf.cols = tnum > 4096 ? 4096 : (u16)tnum;
        else if (key(d + 1, "EarlyChange"))
            sf.early = (u8)tnum + 1;
    }
}

/*---------------------------------------------------------------
  the area (V581): streams decoded, each from its base on (as much as
  the area's room takes); up to NSC of them, then the area is emptied
 ---------------------------------------------------------------*/
#define NSC 8
static u16 scobj[NSC], scat[NSC], sclen[NSC], scn[NSC];
static u32 scbase[NSC], scfirst[NSC];
static u8 scfull[NSC];
static s32 slen, xn, xfirst;
static u16 slenref;

static void ev_len(void)
{
    if (ttype == T_NUM && wdep == 0)
        slen = tnum;
}

static void ev_sc(void)
{
    if (key(1, "Filter") || key(1, "DecodeParms"))
        flt_ev(1);
    else if (wdep != 1 || ttype != T_NUM && wev != EV_REF)
        ;
    else if (key(1, "Length")) {
        if (wev == EV_REF)
            slenref = tnum;
        else
            slen = tnum;
    } else if (key(1, "N"))
        xn = tnum;
    else if (key(1, "First"))
        xfirst = tnum;
}

/* stream object obj (0: the one whose dictionary is at the reader)
   decoded from base on into the area: its entry, the reader at its start
   (0xFF: none) */
#ifndef PDF_HOST
#pragma static-locals (push, off)      /* (called again inside itself: a stream's length in an object stream) */
#endif
u8 FASTCALL sc_load(u16 obj, u32 base)
{
    void (*h)(void) = evh;
    struct flt f;
    u32 d;
    u16 kg;
    u8 i = 0xFF;
    memcpy(&f, &sf, sizeof sf);
    memset(&sf, 0, sizeof sf);
    slen = -1;
    slenref = 0;
    xn = xfirst = 0;
    evh = ev_sc;
    if (!(obj ? scan(obj) : walk()) || !sdata)
        goto out;
    d = sdata;
    kg = ogen;                          /* (V591: its key's generation; obj 0, a cross-reference stream: none) */
    if (slenref) {
        slen = -1;
        evh = ev_len;
        scan(slenref);
    }
    if (sf.bad)
        goto out;
    if (slen < 0 || d + slen > fsize)
        slen = fsize - d;
    if (nsc == NSC || scnext > SCSIZE / 2) {
        nsc = 0;
        scnext = 0;
    }
    scw_at = scnext;
    scw_cap = SCSIZE - scnext;
    scw_len = 0;
    scw_pos = 0;
    scw_base = base;
    scw_full = 0;
    sink = scw_sink;
    lx_stop = 0;
    kobj = obj;
    kgen = kg;
    run_stream(d, slen);
    kobj = 0;
    sink = lex_feed;
    lx_stop = 0;
    i = nsc++;
    scobj[i] = obj;
    scbase[i] = base;
    scat[i] = scw_at;
    sclen[i] = scw_len;
    scfull[i] = scw_full;
    scn[i] = xn < 0 ? 0 : xn > 4000 ? 4000 : (u16)xn;
    scfirst[i] = xfirst < 0 ? 0 : xfirst;
    scnext += scw_len;
    rd_area(scw_at, scw_len);
out:
    evh = h;
    memcpy(&sf, &f, sizeof sf);
    return i;
}
#ifndef PDF_HOST
#pragma static-locals (pop)
#endif

/* object n in object stream stm (V581): the reader at its value */
u8 FASTCALL objstm_open(u16 n, u16 stm)
{
    static u8 depth;
    u8 h, m;
    u16 k;
    s32 off = -1;
    u32 t;
    if (depth)
        return 0;                       /* (an object stream's own dictionary in one: no) */
    ++depth;
    for (h = 0; h < nsc && (scobj[h] != stm || scbase[h]); ++h)
        ;
    if (h == nsc && (h = sc_load(stm, 0)) == 0xFF)
        goto no;
    rd_area(scat[h], sclen[h]);
    tok_reset();
    for (k = 0; k < scn[h]; ++k) {      /* its header: the objects' numbers and offsets */
        if (tok() != T_NUM)
            break;
        m = tnum == (s32)n;
        if (tok() != T_NUM)
            break;
        if (m) {
            off = tnum;
            break;
        }
    }
    if (off < 0)
        goto no;
    t = scfirst[h] + off;
    for (h = 0; h < nsc; ++h)
        if (scobj[h] == stm && t >= scbase[h] && t < scbase[h] + sclen[h]
            && (!scfull[h] || t + 1024 <= scbase[h] + sclen[h]))
            break;
    if (h == nsc && (h = sc_load(stm, t)) == 0xFF)
        goto no;
    rd_area(scat[h], sclen[h]);
    rd_seek(t - scbase[h]);
    tok_reset();
    --depth;
    return 1;
no:
    --depth;
    return 0;
}

/*---------------------------------------------------------------
  a page
 ---------------------------------------------------------------*/
static u16 cobj[MAXCS];
static u8 ncs, nores, wantcs;
static u16 resref, fdref, xdref, parent;
static u8 resin;                        /* the resources inline in the object scanned */

static void addfont(const char *nm, u16 o)
{
    if (nfonts < MAXF) {
        memcpy(fonts[nfonts].name, nm, NAMEL - 1);
        fonts[nfonts].name[NAMEL - 1] = 0;
        fonts[nfonts].obj = o;
        fonts[nfonts].flags = 0;
        ++nfonts;
    }
}

static void addxo(const char *nm, u16 o)
{
    if (nxos < MAXX) {
        memcpy(xos[nxos].name, nm, NAMEL - 1);
        xos[nxos].name[NAMEL - 1] = 0;
        xos[nxos].obj = o;
        xos[nxos].type = 0;
        ++nxos;
    }
}

/* a resource dictionary's values, its keys at depth b + 1 */
static void res(u8 b)
{
    if (wdep == b + 1) {
        if (key(b + 1, "Font")) {
            if (wev == EV_REF)
                fdref = tnum;
        } else if (key(b + 1, "XObject")) {
            if (wev == EV_REF)
                xdref = tnum;
        }
    } else if (wdep == b + 2 && wev == EV_REF) {
        if (key(b + 1, "Font"))
            addfont(keys[b + 2], tnum);
        else if (key(b + 1, "XObject"))
            addxo(keys[b + 2], tnum);
    }
}

static void ev_res(void)
{
    res(0);
}

static u8 namekind;
static void ev_names(void)
{
    if (wdep == 1 && wev == EV_REF) {
        if (namekind)
            addxo(keys[1], tnum);
        else
            addfont(keys[1], tnum);
    }
}

static void ev_page(void)
{
    if (wdep == 1) {
        if (key(1, "Contents") && wev == EV_REF && wantcs) {
            if (ncs < MAXCS)
                cobj[ncs++] = tnum;
        } else if (key(1, "Resources")) {
            nores = 0;
            if (wev == EV_REF)
                resref = tnum;
            else if (wev == EV_DICT)
                resin = 1;
        } else if (key(1, "Parent") && wev == EV_REF)
            parent = tnum;
    } else if (wdep >= 2 && key(1, "Resources"))
        res(1);
}

/* the resources of the object scanned (resref, fdref, xdref): fonts and
   XObjects listed, the fonts made, the XObjects' kinds */
static void ev_xo(void)
{
    if (wdep == 1 && key(1, "Subtype") && ttype == T_NAME)
        flag1 = !strcmp(tname, "Image") ? XT_IMAGE : !strcmp(tname, "Form") ? XT_FORM : 0;
}

static void FASTCALL load_res(u8 f0, u8 x0)
{
    u8 i, k;
    if (resref) {
        evh = ev_res;
        scan(resref);
    }
    if (fdref) {
        namekind = 0;
        evh = ev_names;
        scan(fdref);
    }
    if (xdref) {
        namekind = 1;
        evh = ev_names;
        scan(xdref);
    }
    for (i = f0; i < nfonts; ++i) {     /* (a font read for a page before: its table kept) */
        for (k = 0; k < nfc && fcobj[k] != fonts[i].obj; ++k)
            ;
        if (k < nfc) {
            fonts[i].slot = k;
            fonts[i].flags = fcflags[k];
            fonts[i].cslot = fccs[k];
            if (!(fcflags[k] & FF_TAB) || ctobj[fccs[k]] == fonts[i].obj)
                continue;               /* (its codes' table given to another font since: read again) */
        } else {
            k = nfc < NFC ? nfc++ : NFC - 1;
            fonts[i].slot = k;
        }
        PON(1);
        memcpy(&cfnt, &fonts[i], sizeof cfnt);
        font_load_x(i);
        if (cfnt.flags & (FF_UNI | FF_CID))
            cmap_x(i);
        memcpy(&fonts[i], &cfnt, sizeof cfnt);
        POFF(1);
        fcobj[k] = fonts[i].obj;
        fcflags[k] = fonts[i].flags;
        fccs[k] = fonts[i].cslot;
    }
    for (i = x0; i < nxos; ++i) {
        flag1 = 0;
        evh = ev_xo;
        scan(xos[i].obj);
        xos[i].type = flag1;
    }
}

/* (lex.c, Tf) the font named nm: into cfnt, 1; 0 none */
u8 FASTCALL font_find(const char *nm)
{
    u8 i;
    for (i = nfonts; i-- > 0;)
        if (!strcmp(fonts[i].name, nm)) {
            memcpy(&cfnt, &fonts[i], sizeof cfnt);
            return 1;
        }
    return 0;
}

/* (lex.c, Do) the XObject named nm: its kind (a form put on the list of
   those the page drew, read after its streams); 0 none */
u8 FASTCALL xo_find(const char *nm)
{
    u8 i, k;
    for (i = nxos; i-- > 0;)
        if (!strcmp(xos[i].name, nm)) {
            if (xos[i].type == XT_FORM) {
                for (k = 0; k < nforms && forms[k] != xos[i].obj; ++k)
                    ;
                if (k == nforms) {
                    if (nforms < MAXFORM)
                        forms[nforms++] = xos[i].obj;
                    else
                        lx_note |= LN_FORMS;
                }
            }
            return xos[i].type;
        }
    return 0;
}

/* a stream's dictionary: its length, its filters */
static void ev_stream(void)
{
    if (key(1, "Filter") || key(1, "DecodeParms")) {
        flt_ev(1);
        return;
    }
    if (wdep != 1)
        return;
    if (key(1, "Length")) {
        if (wev == EV_REF)
            slenref = tnum;
        else if (ttype == T_NUM)
            slen = tnum;
    } else if (key(1, "Resources")) {   /* (a form's) */
        if (wev == EV_REF)
            resref = tnum;
        else if (wev == EV_DICT)
            resin = 1;
    } else if (key(1, "Subtype") && ttype == T_NAME && !strcmp(tname, "Image"))
        sf.bad = 2;
    else if (wdep >= 2)
        ;
}

static void ev_form(void)
{
    if (wdep == 1 || key(1, "DecodeParms"))
        ev_stream();
    else if (key(1, "Resources"))
        res(1);
}

/* stream object n through lex: 0 good; a form's resources (its own:
   after the page's, so that its names are found first) */
static u8 stream(u16 n, u8 form)
{
    u32 d;
    u16 kg;
    u8 f0 = nfonts, x0 = nxos;
    slen = -1;
    slenref = 0;
    memset(&sf, 0, sizeof sf);
    resref = fdref = xdref = 0;
    evh = form ? ev_form : ev_stream;
    if (!scan(n) || !sdata)
        return 1;
    d = sdata;
    kg = ogen;
    if (slenref) {
        slen = -1;
        evh = ev_len;
        scan(slenref);
    }
    if (sf.bad) {
        lx_note |= LN_FILTER;
        return 1;
    }
    if (slen < 0 || d + slen > fsize)
        slen = fsize - d;
    if (form)
        load_res(f0, x0);
    lex_stream_x();
    PON(2);
    kobj = n;
    kgen = kg;
    d = run_stream(d, slen);
    kobj = 0;
    POFF(2);
    return (u8)d;
}

u8 FASTCALL page_text(u16 k)
{
    u16 o;
    u8 i, up;
    if (k >= npages)
        return 1;
    o = pl_get(pgl, k) & 0x7FFF;
    ncs = nfonts = nxos = nforms = 0;
    if (nfc > NFC - MAXF)
        nfc = 0;
    resref = fdref = xdref = parent = 0;
    resin = 0;
    nores = 1;
    wantcs = 1;
    evh = ev_page;
    if (!scan(o))
        return 1;
    wantcs = 0;
    for (up = 0; nores && parent && up < 16; ++up) {    /* inherited resources */
        o = parent;
        parent = 0;
        evh = ev_page;
        scan(o);
    }
    load_res(0, 0);
    lex_start_x();
    for (i = 0; i < ncs; ++i) {
        busy();
        stream(cobj[i], 0);
    }
    for (i = 0; i < nforms; ++i) {      /* (nforms grows while they run) */
        busy();
        stream(forms[i], 1);
    }
    lex_end_x();
    return 0;
}

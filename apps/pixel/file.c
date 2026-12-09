/* Pixel Editor (DECISIONS V742, V744): the files, overlay 2. docs/PIXELFMT.md
   describes them:
     icon.txt, small.txt  tools/mkicons3.py's icon source: "icon <name>",
                          then 32 (16) rows of '.', 'K', 'a'-'o'
     icon.pbm             the GEOS icon, 24 x 21, PBM P1 (read: P1, P4)
     .spr, .til (any)     raw VERA data: the frames (tiles) one after
                          another, rows top first, a byte holding 8 / bpp
                          pixels, the left one in the high bits
     .pal                 VERA's palette: 256 entries of 2 bytes (GB, 0R)
     .map                 VERA's tile map: 2 bytes an entry
   each data file optionally after a 2-byte header (PRG style: two 0s).
   Every file is written as TMPNAME, then given its name (vr_commit).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"

char cname[72];
#include "fileio.h"
#pragma rodata-name ("OVL2RO")

static unsigned char row[64], packed[64];

/* the small icon's file beside the colour icon's: icon.txt's small.txt,
   else <name>-small.txt */
static void __fastcall__ small_name(const char *n)
{
    char *d;
    strcpy(cname, n);
    d = strrchr(cname, '/');
    d = d ? d + 1 : cname;
    if (lower(d[0]) == 'i' && lower(d[1]) == 'c' && lower(d[2]) == 'o' && lower(d[3]) == 'n' && d[4] == '.'
        && is_ext(d, "txt")) {
        strcpy(d, "small.txt");
        return;
    }
    companion(n, "-small.txt");
}

/*---------------------------------------------------------------
  the default palette: VERA's at power-on (entries 0-15 the X16's 16
  colours, 16-31 greys, then hue ramps)
 ---------------------------------------------------------------*/
static const unsigned int vpal[256] = {
    0x0000, 0x0FFF, 0x0800, 0x0AFE, 0x0C4C, 0x00C5, 0x000A, 0x0EE7,
    0x0D85, 0x0640, 0x0F77, 0x0333, 0x0777, 0x0AF6, 0x008F, 0x0BBB,
    0x0000, 0x0111, 0x0222, 0x0333, 0x0444, 0x0555, 0x0666, 0x0777,
    0x0888, 0x0999, 0x0AAA, 0x0BBB, 0x0CCC, 0x0DDD, 0x0EEE, 0x0FFF,
    0x0211, 0x0433, 0x0644, 0x0866, 0x0A88, 0x0C99, 0x0FBB, 0x0211,
    0x0422, 0x0633, 0x0844, 0x0A55, 0x0C66, 0x0F77, 0x0200, 0x0411,
    0x0611, 0x0822, 0x0A22, 0x0C33, 0x0F33, 0x0200, 0x0400, 0x0600,
    0x0800, 0x0A00, 0x0C00, 0x0F00, 0x0221, 0x0443, 0x0664, 0x0886,
    0x0AA8, 0x0CC9, 0x0FEB, 0x0211, 0x0432, 0x0653, 0x0874, 0x0A95,
    0x0CB6, 0x0FD7, 0x0210, 0x0431, 0x0651, 0x0862, 0x0A82, 0x0CA3,
    0x0FC3, 0x0210, 0x0430, 0x0640, 0x0860, 0x0A80, 0x0C90, 0x0FB0,
    0x0121, 0x0343, 0x0564, 0x0786, 0x09A8, 0x0BC9, 0x0DFB, 0x0121,
    0x0342, 0x0463, 0x0684, 0x08A5, 0x09C6, 0x0BF7, 0x0120, 0x0241,
    0x0461, 0x0582, 0x06A2, 0x08C3, 0x09F3, 0x0120, 0x0240, 0x0360,
    0x0480, 0x05A0, 0x06C0, 0x07F0, 0x0121, 0x0343, 0x0465, 0x0686,
    0x08A8, 0x09CA, 0x0BFC, 0x0121, 0x0242, 0x0364, 0x0485, 0x05A6,
    0x06C8, 0x07F9, 0x0020, 0x0141, 0x0162, 0x0283, 0x02A4, 0x03C5,
    0x03F6, 0x0020, 0x0041, 0x0061, 0x0082, 0x00A2, 0x00C3, 0x00F3,
    0x0122, 0x0344, 0x0466, 0x0688, 0x08AA, 0x09CC, 0x0BFF, 0x0122,
    0x0244, 0x0366, 0x0488, 0x05AA, 0x06CC, 0x07FF, 0x0022, 0x0144,
    0x0166, 0x0288, 0x02AA, 0x03CC, 0x03FF, 0x0022, 0x0044, 0x0066,
    0x0088, 0x00AA, 0x00CC, 0x00FF, 0x0112, 0x0334, 0x0456, 0x0668,
    0x088A, 0x09AC, 0x0BCF, 0x0112, 0x0224, 0x0346, 0x0458, 0x056A,
    0x068C, 0x079F, 0x0002, 0x0114, 0x0126, 0x0238, 0x024A, 0x035C,
    0x036F, 0x0002, 0x0014, 0x0016, 0x0028, 0x002A, 0x003C, 0x003F,
    0x0112, 0x0334, 0x0546, 0x0768, 0x098A, 0x0B9C, 0x0DBF, 0x0112,
    0x0324, 0x0436, 0x0648, 0x085A, 0x096C, 0x0B7F, 0x0102, 0x0214,
    0x0416, 0x0528, 0x062A, 0x083C, 0x093F, 0x0102, 0x0204, 0x0306,
    0x0408, 0x050A, 0x060C, 0x070F, 0x0212, 0x0434, 0x0646, 0x0868,
    0x0A8A, 0x0C9C, 0x0FBE, 0x0211, 0x0423, 0x0635, 0x0847, 0x0A59,
    0x0C6B, 0x0F7D, 0x0201, 0x0413, 0x0615, 0x0826, 0x0A28, 0x0C3A,
    0x0F3C, 0x0201, 0x0403, 0x0604, 0x0806, 0x0A08, 0x0C09, 0x0F0B,
};

unsigned char f_defpal(void)
{
    memcpy(pal, vpal, sizeof pal);
    return 0;
}

/*---------------------------------------------------------------
  icons
 ---------------------------------------------------------------*/
static const char ichars[] = ".abcdefghijklmnoK";

/* the icon's name in "icon <name>": the file's name without its folder
   and extension */
static void __fastcall__ w_icon(unsigned char k, const char *name, const char *what)
{
    unsigned char x, y, w = part_w(k);
    const char *b = strrchr(name, '/');
    w_str("# ");
    w_str(what);
    w_str(" (tools/mkicons3.py's icon source: '.' none, 'K' the ink,\n"
          "# 'a'-'o' entries 1-15 of the icons' palette row), from Pixel Editor.\n"
          "icon ");
    companion(b ? b + 1 : name, "");
    w_str(cname);
    w_byte('\n');
    for (y = 0; y < w; ++y) {
        fr_get(k, y * w, row, w);
        for (x = 0; x < w; ++x)
            w_byte(ichars[row[x] > IKC ? IKC : row[x]]);
        w_byte('\n');
    }
}

static unsigned char __fastcall__ save_icon(unsigned char k, const char *name, const char *what)
{
    unsigned char e = w_open();
    if (e)
        return e;
    w_icon(k, name, what);
    return w_end(name);
}

static unsigned char __fastcall__ save_pbm(const char *name)
{
    unsigned char x, y, e = w_open();
    if (e)
        return e;
    w_str("P1\n# 24x21: a GEOS icon, from Pixel Editor\n24 21\n");
    for (y = 0; y < 21; ++y) {
        fr_get(P_MONO, y * 24, row, 24);
        for (x = 0; x < 24; ++x)
            w_byte(row[x] ? '1' : '0');
        w_byte('\n');
    }
    return w_end(name);
}

/* an icon source: its rows into pix (n x n); n, 0 if none or wrong */
static unsigned char __fastcall__ read_icon(const char *name)
{
    int l;
    unsigned char n = 0, y = 0, x, c;
    const char *p;
    if (!r_open(name))
        return 0;
    while ((l = r_line()) >= 0) {
        p = line;
        while (*p == ' ' || *p == '\t')
            ++p;
        if (!*p || *p == '#' || !strncmp(p, "icon ", 5) || !strncmp(p, "for ", 4))
            continue;
        l = strlen(p);
        while (l && (p[l - 1] == ' ' || p[l - 1] == '\t'))
            --l;
        if (!n) {
            if (l != 32 && l != 16)
                break;
            n = l;
        }
        if (l != n || y >= n) {
            n = 0;
            break;
        }
        for (x = 0; x < n; ++x) {
            c = p[x];
            if (c == '.')
                c = 0;
            else if (c == 'K')
                c = IKC;
            else if (c >= 'a' && c <= 'o')
                c = c - 'a' + 1;
            else {
                FClose(rh);
                return 0;
            }
            pix[y * n + x] = c;
        }
        ++y;
    }
    FClose(rh);
    return n && y == n ? n : 0;
}

/* a PBM of 24 x 21 (P1 or P4) into part P_MONO: 1 if read */
static int __fastcall__ pbm_num(void)
{
    int c, v = 0;
    do {
        c = r_byte();
        if (c == '#')
            while (c >= 0 && c != '\n')
                c = r_byte();
    } while (c == ' ' || c == '\n' || c == '\r' || c == '\t');
    if (c < '0' || c > '9')
        return -1;
    while (c >= '0' && c <= '9') {
        v = v * 10 + c - '0';
        c = r_byte();
    }
    return v;
}

static unsigned char __fastcall__ read_pbm(const char *name)
{
    int c, m;
    unsigned char x, y, b;
    if (!r_open(name))
        return 0;
    c = r_byte();
    m = r_byte();
    if (c != 'P' || (m != '1' && m != '4') || pbm_num() != 24 || pbm_num() != 21) {
        FClose(rh);
        return 0;
    }
    for (y = 0; y < 21; ++y) {
        for (x = 0; x < 24; ++x) {
            if (m == '1') {
                do
                    c = r_byte();
                while (c >= 0 && c != '0' && c != '1');
                row[x] = c == '1' ? IKC : 0;
            } else {
                if (!(x & 7))
                    b = r_byte();
                row[x] = b & 0x80 ? IKC : 0;
                b <<= 1;
            }
            if (c < 0)
                break;
        }
        fr_put(P_MONO, y * 24, row, 24);
    }
    FClose(rh);
    return 1;
}

/*---------------------------------------------------------------
  sprites and tiles: raw VERA data
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ save_data(const char *name)
{
    unsigned char k, y, n, i, e = w_open();
    if (e)
        return e;
    w_hdr();
    n = fw * bpp / 8;
    for (k = 0; k < nfr; ++k)
        for (y = 0; y < fh; ++y) {
            fr_get(k, y * fw, row, fw);
            pack_row(row, packed);
            for (i = 0; i < n; ++i)
                w_byte(packed[i]);
        }
    return w_end(name);
}

static unsigned char __fastcall__ f_savepal(const char *name)
{
    unsigned int i;
    unsigned char e = w_open();
    if (e)
        return e;
    w_hdr();
    for (i = 0; i < 256; ++i) {
        w_byte(pal[i] & 255);
        w_byte(pal[i] >> 8);
    }
    return w_end(name);
}

static unsigned char __fastcall__ f_savepal(const char *name);

unsigned char f_savepal_nb(void)
{
    return f_savepal(namebuf);
}

/* the set's name kept for Try it (sbank: tiles $A000, a sprite $A040) */
static void game_name(void)
{
    BankCopy(docname, (void *)(mode == M_TILE ? 0xA000 : 0xA040), 64, 0, sbank);
}

unsigned char f_save(void)
{
    unsigned char e;
    fr_store(cur);
    if (mode == M_ICON) {
        e = save_icon(P_LARGE, docname, "A Veranda Look 3 colour icon, 32 x 32");
        if (!e) {
            small_name(docname);
            strcpy(namebuf, cname);
            e = save_icon(P_SMALL, namebuf, "A Veranda Look 3 small icon, 16 x 16");
        }
        if (!e && monoset) {
            companion(docname, ".pbm");
            strcpy(namebuf, cname);
            e = save_pbm(namebuf);
        }
        return e;
    }
    e = save_data(docname);
    if (!e) {
        companion(docname, ".pal");
        strcpy(namebuf, cname);
        e = f_savepal(namebuf);
    }
    strcpy(namebuf, docname);
    if (!e)
        e = ovc(ov11, mode == M_TILE ? f2_savemap : f2_saveani);
    if (!e)
        game_name();
    return e;
}

static unsigned char __fastcall__ open_pal(const char *name, unsigned char quiet)
{
    unsigned long n = fsize(name);
    unsigned int i, first = 0, cnt;
    int a, b;
    if (n == 512 || n == 514)
        cnt = 256;
    else if (n == 32 || n == 34) {
        cnt = 16;
        first = prow * 16;
    } else {
        if (!quiet)
            omsg("A palette file has 512 bytes", "(or 32 for one row; 2 more: a header).");
        return FE_SHOWN;
    }
    r_open(name);
    if (n & 2) {
        r_byte();
        r_byte();
    }
    for (i = 0; i < cnt; ++i) {
        a = r_byte();
        b = r_byte();
        if (b < 0)
            break;
        pal[first + i] = (b & 15) << 8 | a;
    }
    FClose(rh);
    return 0;
}

static unsigned char __fastcall__ open_data(const char *name)
{
    unsigned long n = fsize(name), all = n;
    unsigned int fb = fw * fh * bpp / 8, k, cnt, max;
    unsigned char y, x, b, nb = fw * bpp / 8, sh, mask = (1 << bpp) - 1;
    int c;
    if (bpp == 8)
        mask = 0xFF;
    if (n % fb == 2)
        n -= 2;
    else if (n % fb != 0 || !n) {
        omsg("The file's size is not frames of", "the format chosen (Image menu).");
        return FE_SHOWN;
    }
    cnt = n / fb;
    max = maxframes();
    if (cnt > max)
        cnt = max;
    r_open(name);
    if (all != n) {                     /* the header */
        r_byte();
        r_byte();
    }
    for (k = 0; k < cnt; ++k) {
        for (y = 0; y < fh; ++y) {
            x = 0;
            for (b = 0; b < nb; ++b) {
                c = r_byte();
                for (sh = 8; sh; ) {
                    sh -= bpp;
                    row[x++] = (c >> sh) & mask;
                }
            }
            fr_put(k, y * fw, row, fw);
        }
    }
    FClose(rh);
    nfr = cnt;
    return 0;
}

unsigned char f_open(void)
{
    unsigned char n, k, e = 0;
    if (is_ext(namebuf, "pal")) {
        e = open_pal(namebuf, 0);
        if (!e)
            changed();
        return e;
    }
    if (is_ext(namebuf, "map") || is_ext(namebuf, "att") || is_ext(namebuf, "mhd")) {
        if (mode != M_TILE) {
            omsg("A map goes with tiles:", "open the tiles first.");
            return FE_SHOWN;
        }
        e = ovc(ov11, f2_openmap);
        if (!e)
            changed();
        return e;
    }
    fr_store(cur);
    if (is_ext(namebuf, "pbm")) {
        if (mode != M_ICON) {
            mode = M_ICON;
            nfr = 3;
            cur = P_MONO;
            set_mode(M_ICON);
            for (k = 0; k < 3; ++k)
                fr_clear(k);
            docname[0] = 0;
        }
        if (!read_pbm(namebuf)) {
            omsg("Not a GEOS icon: a PBM picture", "of 24 x 21 is wanted.");
            fr_load(cur);
            return FE_SHOWN;
        }
        monoset = 1;
        cur = P_MONO;
        set_mode(M_ICON);
        fr_load(cur);
        changed();
        return 0;
    }
    if (is_ext(namebuf, "txt")) {
        n = read_icon(namebuf);
        if (!n) {
            omsg("Not an icon source: 32 rows of 32", "(or 16 of 16) '.', 'K', 'a'-'o'.");
            fr_load(cur);
            return FE_SHOWN;
        }
        nfr = 3;
        mode = M_ICON;
        cur = n == 32 ? P_LARGE : P_SMALL;
        set_mode(M_ICON);
        for (k = 0; k < 3; ++k)
            if (k != cur)
                fr_clear(k);
        fr_store(cur);
        monoset = 0;
        strcpy(docname, namebuf);
        if (n == 32) {
            small_name(namebuf);            /* its small icon and GEOS icon, if there */
            if (read_icon(cname) == 16)
                fr_put(P_SMALL, 0, pix, 256);
            companion(namebuf, ".pbm");
            if (read_pbm(cname))
                monoset = 1;
        }
        fr_load(cur);
        dirty = 0;
        return 0;
    }
    /* data: the mode by its extension (else the one shown; icons: sprites) */
    k = is_ext(namebuf, "til") ? M_TILE : is_ext(namebuf, "spr") ? M_SPRITE : mode == M_ICON ? M_SPRITE : mode;
    if (k != mode) {
        mode = k;
        fw = k == M_TILE ? ti_w : sp_w;
        fh = k == M_TILE ? ti_h : sp_h;
        bpp = k == M_TILE ? ti_b : sp_b;
    }
    mview = apaint = 0;
    prow = 0;                                   /* (V830) not the last document's row */
    if (k != M_ICON && ovc(ov11, f2_fmt)) {     /* (V811) the format its .mhd or .ani gives */
        fw = xw;
        fh = xh;
        bpp = xb;
        prow = xr;                              /* .ani's row; a .mhd's 4th number if there, else 0 */
        if (k == M_SPRITE) {
            sp_w = fw; sp_h = fh; sp_b = bpp;
        } else {
            ti_w = fw; ti_h = fh; ti_b = bpp;
        }
    }
    cur = 0;
    set_mode(k);
    e = open_data(namebuf);
    if (e) {
        nfr = 1;
        fr_clear(0);
        fr_load(0);
        return e;
    }
    fr_load(0);
    strcpy(docname, namebuf);
    companion(namebuf, ".pal");
    open_pal(cname, 1);
    if (mode == M_TILE)
        ovc(ov11, f2_openmap);
    else
        ovc(ov11, f2_openani);
    game_name();
    if (col >= (1 << bpp) && bpp < 8)
        col = 1;
    dirty = 0;
    return 0;
}

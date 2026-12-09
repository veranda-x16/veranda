/* Veranda Assembler: the program written (DECISIONS V752), overlay 5.

   A Veranda application as tools/vpack.py packs one (docs/APPFORMAT.md):
   the CVT's directory entry and signature block (the tile in its
   padding, "I3" and the colour icon's offset), the info block (the
   mono icon, the load, end and start addresses, the class, the author,
   "VRND", the API level, the video mode, the flags, the documents, the
   description), the program's bytes, the small icon and the colour icon
   at the end. The header is the source's <name>.hdr, else app.hdr, in
   vpack's "key = value" form (the same file packs the program on the
   PC); none: the source's name, 640 x 480, API 1, the default icon. Or
   a raw .prg: the load address and the bytes.

   It runs at $A000 in its own bank: the output image (the work banks)
   and the icons (icons.c, overlay 6, into the anonymous labels' bank,
   free after assembling) reach the file through x16.c's wr_from.

   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include "as.h"
#include "x16.h"

#define msg pk_msg

#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma bss-name ("OVL5BSS")
static unsigned char blk0[254];
static unsigned char info[256];
static char h_name[17], h_class[13], h_ver[7], h_auth[20], h_desc[96];
static char h_icon[44], h_tile[44];
static unsigned int h_start;
static unsigned char h_mode, h_api, h_type, h_flags, h_hasstart, h_ndocs;
static char h_docs[4][5];

static const char sig[] = "PRG formatted GEOS file V1.0";
static const char *const modes[4] = { "640x480", "640x240", "320x240", "keep" };
static const unsigned char modev[4] = { 0, 1, 2, 0xFF };
static const char *const tcols[16] = { "paper", "ink", "chrome", "sidebar", "select", "title", "yellow", "red",
                                       "green", "purple", "orange", "cyan", "sky", "sky2", "hill", "dusk" };
/* tools/vicon.py's default(): a frame and a "V" */
static const unsigned char def_icon[63] = {
#include "deficon.h"
};

static unsigned char __fastcall__ fail(const char *a, const char *b)
{
    strcpy(msg, a);
    if (b) {
        strncat(msg, b, 40);
    }
    pk_err = msg;
    return 0;
}

static char *__fastcall__ trim(char *s)
{
    char *e;
    while (*s == ' ')
        ++s;
    e = s + strlen(s);
    while (e > s && e[-1] == ' ')
        *--e = 0;
    return s;
}

static unsigned char __fastcall__ lower_is(const char *a, const char *b)
{
    while (*a && *b) {
        if ((*a | 0x20) != *b)
            return 0;
        ++a;
        ++b;
    }
    return *a == *b;
}

static unsigned char __fastcall__ yes(const char *v)
{
    return lower_is(v, "yes") || lower_is(v, "1") || lower_is(v, "true");
}

/* a number: $hex, 0xhex or decimal (vpack's num); nend after it */
static char *nend;
static unsigned int __fastcall__ num(char *s)
{
    unsigned int v = 0;
    unsigned char b = 10, d;
    if (*s == '$') {
        b = 16;
        ++s;
    } else if (s[0] == '0' && (s[1] | 0x20) == 'x') {
        b = 16;
        s += 2;
    }
    for (;; ++s) {
        d = *s;
        if (d >= '0' && d <= '9')
            d -= '0';
        else if ((d | 0x20) >= 'a' && (d | 0x20) <= 'f')
            d = (d | 0x20) - 'a' + 10;
        else
            break;
        if (d >= b)
            break;
        v = v * b + d;
    }
    nend = s;
    return v;
}

static unsigned char __fastcall__ put(char *d, const char *v, unsigned char max, const char *what)
{
    if (strlen(v) > max)
        return fail(what, " is too long in the header");
    strcpy(d, v);
    return 1;
}

static void defaults(void)
{
    unsigned char i;
    memset(h_name, 0, sizeof h_name);
    strncpy(h_name, src_base, 16);
    if (h_name[0] >= 'a' && h_name[0] <= 'z')
        h_name[0] -= 32;                /* ("hello" is "Hello") */
    strncpy(h_class, h_name, 12);
    h_class[12] = 0;
    for (i = 0; h_class[i]; ++i)
        if (h_class[i] == ' ')
            h_class[i] = '_';
    strcpy(h_ver, "1.0");
    h_auth[0] = h_desc[0] = h_icon[0] = h_tile[0] = 0;
    ic_name3[0] = ic_name16[0] = 0;
    h_mode = 0;
    h_api = 1;
    h_type = 6;
    h_flags = 0;
    h_hasstart = 0;
    h_ndocs = 0;
}

/* the header: 1 read, 0 none (the defaults), 255 an error */
static unsigned char read_hdr(void)
{
    char *k, *v, *e;
    unsigned char i, any = 0;
    int n;
    strcpy(pk_hdr, src_base);
    strcat(pk_hdr, ".hdr");
    if (!rl_open(pk_hdr)) {
        strcpy(pk_hdr, "app.hdr");
        if (!rl_open(pk_hdr)) {
            pk_hdr[0] = 0;
            return 0;
        }
    }
    h_name[0] = h_class[0] = 0;
    while ((n = rl_get()) >= 0) {
        e = strchr(rline, '#');
        if (e)
            *e = 0;
        k = trim(rline);
        if (!*k)
            continue;
        e = strchr(k, '=');
        if (!e) {
            rl_close();
            return fail("\"key = value\" expected in ", pk_hdr), 255;
        }
        *e = 0;
        v = trim(e + 1);
        k = trim(k);
        for (e = k; *e; ++e)
            *e |= 0x20;
        any = 1;
        if (!strcmp(k, "name"))
            any = put(h_name, v, 16, "The name");
        else if (!strcmp(k, "class"))
            any = put(h_class, v, 12, "The class");
        else if (!strcmp(k, "version"))
            any = put(h_ver, v, 6, "The version");
        else if (!strcmp(k, "author"))
            any = put(h_auth, v, 19, "The author");
        else if (!strcmp(k, "description"))
            any = put(h_desc, v, 95, "The description");
        else if (!strcmp(k, "icon"))
            any = put(h_icon, v, 43, "The icon's name");
        else if (!strcmp(k, "tile"))
            any = put(h_tile, v, 43, "The tile's name");
        else if (!strcmp(k, "icon3"))
            any = put(ic_name3, v, 43, "The icon's name");
        else if (!strcmp(k, "icon16"))
            any = put(ic_name16, v, 43, "The icon's name");
        else if (!strcmp(k, "api"))
            h_api = (unsigned char)num(v);
        else if (!strcmp(k, "start")) {
            h_start = num(v);
            h_hasstart = 1;
        } else if (!strcmp(k, "mode")) {
            for (i = 0; i < 4 && !lower_is(v, modes[i]); ++i)
                ;
            if (i == 4)
                any = fail("mode: 640x480, 640x240, 320x240 or keep", 0);
            else
                h_mode = modev[i];
        } else if (!strcmp(k, "type")) {
            if (lower_is(v, "application"))
                h_type = 6;
            else if (lower_is(v, "deskacc"))
                h_type = 5;
            else
                any = fail("type: application or deskacc", 0);
        } else if (!strcmp(k, "overlays")) {
            if (lower_is(v, "banked"))
                h_flags |= 1;
            else if (!lower_is(v, "packed"))
                any = fail("overlays: packed or banked", 0);
        } else if (!strcmp(k, "stay")) {
            if (yes(v))
                h_flags |= 4;
        } else if (!strcmp(k, "pure")) {
            if (yes(v))
                h_flags |= 0x10;
        } else if (!strcmp(k, "documents")) {
            h_ndocs = 0;
            for (e = v; *e;) {
                if (*e == ' ') {
                    ++e;
                    continue;
                }
                for (i = 0; e[i] && e[i] != ' '; ++i)
                    ;
                if (h_ndocs == 4 || i > 4) {
                    any = fail("documents: up to four extensions of 1-4 characters", 0);
                    break;
                }
                memcpy(h_docs[h_ndocs], e, i);
                h_docs[h_ndocs][i] = 0;
                for (i = 0; h_docs[h_ndocs][i]; ++i)
                    if (h_docs[h_ndocs][i] >= 'a' && h_docs[h_ndocs][i] <= 'z')
                        h_docs[h_ndocs][i] -= 32;
                e += i;
                ++h_ndocs;
            }
        }
        if (!any) {
            rl_close();
            return 255;
        }
    }
    rl_close();
    if (!h_name[0] || !h_class[0])
        return fail("The header has no name or no class: ", pk_hdr), 255;
    if (strpbrk(h_name, "/:*?=\""))
        return fail("The name may not have / : * ? = \"", 0), 255;
    if ((h_flags & 0x10) && !(h_flags & 1))
        return fail("pure = yes needs overlays = banked", 0), 255;
    if ((h_flags & 1) && h_api < 2)
        return fail("overlays = banked needs api = 2", 0), 255;
    if (h_type == 5 && h_mode != 0xFF)
        return fail("A desk accessory keeps the mode (mode = keep)", 0), 255;
    return 1;
}

/* the mono icon: a PBM (P1, P4) of 24 x 21 to info 5-67 */
static unsigned char read_icon(void)
{
    unsigned char w = 0, h = 0, p4, x, y, b, *d = info + 5;
    char *s;
    int n;
    if (!h_icon[0]) {
        memcpy(d, def_icon, 63);
        return 1;
    }
    if (!rl_open(h_icon))
        return fail("Icon not found: ", h_icon);
    n = rl_get();
    p4 = rline[1] == '4';
    if (n < 2 || rline[0] != 'P' || (rline[1] != '1' && rline[1] != '4')) {
        rl_close();
        return fail("Not a PBM (P1 or P4): ", h_icon);
    }
    /* the size (the magic's line may hold it too) */
    s = rline + 2;
    for (;;) {
        while (*s == ' ')
            ++s;
        if (!*s || *s == '#') {
            if (w && h)
                break;
            if (rl_get() < 0)
                break;
            s = rline;
            continue;
        }
        if (*s < '0' || *s > '9')
            break;
        if (!w)
            w = (unsigned char)num(s);
        else if (!h)
            h = (unsigned char)num(s);
        else
            break;
        s = nend;
    }
    if (w != 24 || h != 21) {
        rl_close();
        return fail("An icon is 24 x 21: ", h_icon);
    }
    if (p4) {
        if (rl_raw(d, 63) != 63) {
            rl_close();
            return fail("The icon is short: ", h_icon);
        }
    } else {
        memset(d, 0, 63);
        x = y = 0;
        while (y < 21 && rl_get() >= 0) {
            for (s = rline; *s && y < 21; ++s) {
                if (*s != '0' && *s != '1')
                    continue;
                b = y * 3 + (x >> 3);
                if (*s == '1')
                    d[b] |= 0x80 >> (x & 7);
                if (++x == 24) {
                    x = 0;
                    ++y;
                }
            }
        }
    }
    rl_close();
    return 1;
}

/* the tile: "colour <name>" and 32 rows of 32 ("#" ink) to block 0's 96-224 */
static unsigned char read_tile(void)
{
    unsigned char rows = 0, in = 1, c = 2, i, *d = blk0 + 97;
    char *s;
    int n;
    if (!rl_open(h_tile))
        return fail("Tile not found: ", h_tile);
    memset(d, 0, 128);
    while ((n = rl_get()) >= 0) {
        s = trim(rline);
        n = strlen(s);
        if (!n)
            continue;
        if (!strncmp(s, "tile ", 5)) {
            in = 1;
            continue;
        }
        if (!strncmp(s, "mini ", 5)) {
            in = 0;
            continue;
        }
        if (!strncmp(s, "colour ", 7) || !strncmp(s, "color ", 6)) {
            s = trim(strchr(s, ' '));
            for (i = 0; i < 16 && strcmp(s, tcols[i]); ++i)
                ;
            if (i == 16) {
                rl_close();
                return fail("Not a tile colour: ", s);
            }
            if (in)
                c = i;
            continue;
        }
        if (!strncmp(s, "for ", 4))
            continue;
        if (!in || n != 32 || strspn(s, "#.") != 32)
            continue;                   /* (a comment, a mini's row) */
        if (rows == 32) {
            rl_close();
            return fail("More than 32 rows in ", h_tile);
        }
        for (i = 0; i < 32; ++i)
            if (s[i] == '#')
                d[rows * 4 + (i >> 3)] |= 0x80 >> (i & 7);
        ++rows;
    }
    rl_close();
    if (rows != 32)
        return fail("A tile is 32 rows of 32: ", h_tile);
    blk0[96] = c;
    return 1;
}

static void w16(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)v;
    p[1] = v >> 8;
}

void pack_out(void)
{
    unsigned char h, r, i;
    unsigned int end, size, start, off;
    pk_err = 0;
    defaults();
    r = read_hdr();
    if (r == 255)
        return;
    if (out_kind == 1) {
        strcpy(pk_name, src_base);
        strcat(pk_name, ".prg");
        h = FOpen((char *)dos_path(pk_name), 'w');
        if (h < 2 || h > 9) {
            fail("Cannot write ", pk_name);
            return;
        }
        w16(info, load_addr);
        if (wr_from(h, (unsigned int)info, bank_pack, 2) || wr_from(h, 0xA000, b_out, out_len))
            fail("Cannot write ", pk_name);
        FClose(h);
        return;
    }
    end = load_addr + out_len;
    if (load_addr < 0x0801 || end > 0x8800 || end < load_addr) {
        fail("A program is at $0801-$87FF (.org): this one is not", 0);
        return;
    }
    if (!out_len) {
        fail("There is no code to write", 0);
        return;
    }
    start = h_hasstart ? h_start : load_addr;
    if (start < load_addr || start >= end) {
        fail("The start (header's start) is outside the program", 0);
        return;
    }
    memset(info, 0, sizeof info);
    memset(blk0, 0, sizeof blk0);
    if (!read_icon())
        return;
    if (h_tile[0]) {
        if (!read_tile())
            return;
        h_flags |= 2;
    }
    ic_ok = 0;
    if (ic_name3[0]) {
        call_icons(icons_make);
        if (ic_err) {
            pk_err = ic_err;
            return;
        }
        h_flags |= 8;
        if (ic_ok & 2)
            h_flags |= 0x20;
    } else if (ic_name16[0] && !lower_is(ic_name16, "none")) {
        fail("icon16 needs icon3", 0);
        return;
    }
    info[2] = 3;
    info[3] = 21;
    info[4] = 0xBF;
    info[68] = 0x83;
    info[69] = h_type;
    w16(info + 71, load_addr);
    w16(info + 73, end);
    w16(info + 75, start);
    memset(info + 77, ' ', 12);
    memcpy(info + 77, h_class, strlen(h_class));
    info[89] = 'V';
    memcpy(info + 90, h_ver, strlen(h_ver));
    memcpy(info + 97, h_auth, strlen(h_auth));
    memcpy(info + 137, "VRND", 4);
    info[141] = h_api;
    info[142] = h_mode;
    info[143] = h_flags;
    for (i = 0; i < h_ndocs; ++i) {
        memset(info + 144 + 4 * i, ' ', 4);
        memcpy(info + 144 + 4 * i, h_docs[i], strlen(h_docs[i]));
    }
    memcpy(info + 160, h_desc, strlen(h_desc));

    /* the directory entry and the signature block */
    size = 1 + (out_len + 253) / 254;
    blk0[0] = 0x83;
    memset(blk0 + 3, 0xA0, 16);
    memcpy(blk0 + 3, h_name, strlen(h_name));
    blk0[22] = h_type;
    blk0[23] = year < 70 ? year + 100 : year;
    blk0[24] = month;
    blk0[25] = day;
    blk0[26] = hour;
    blk0[27] = minutes;
    w16(blk0 + 28, size);
    memcpy(blk0 + 30, sig, sizeof sig - 1);
    if (ic_ok & 1) {
        off = 254 + 254 + out_len + ((ic_ok & 2) ? 165 : 0);
        blk0[225] = 'I';
        blk0[226] = '3';
        w16(blk0 + 227, off);
        blk0[229] = 0;
    }

    strcpy(pk_name, h_name);
    strcat(pk_name, ".cvt");
    h = FOpen((char *)dos_path(pk_name), 'w');
    if (h < 2 || h > 9) {
        fail("Cannot write ", pk_name);
        return;
    }
    if (wr_from(h, (unsigned int)blk0, bank_pack, 254) || wr_from(h, (unsigned int)info + 2, bank_pack, 254) ||
        wr_from(h, 0xA000, b_out, out_len) ||
        ((ic_ok & 2) && wr_from(h, 0xA300, b_anon, 165)) ||
        ((ic_ok & 1) && wr_from(h, 0xA000, b_anon, 658)))
        fail("Cannot write ", pk_name);
    FClose(h);
}

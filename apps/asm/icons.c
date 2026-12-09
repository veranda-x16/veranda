/* Veranda Assembler: a program's colour icon and small icon from their
   text files (DECISIONS V752), overlay 6.

   tools/mkicons3.py's pack() and reduce() in C, byte for byte: an icon
   source ("icon <name>", then 32 rows of 32 characters: "." none, "K"
   the ink, "a"-"o" the palette's colours; "#" lines are comments) packed
   into 658 bytes (the 8 x 8 tiles, the same tile flipped found again, a
   map of 16, the ink's bits); the small icon (16 x 16, 165 bytes) from
   its own source, or the colour icon reduced (2 x 2 blocks, then the
   outline in ink) as vpack.py does when there is none.

   The results go to the anonymous labels' bank (free after assembling):
   the colour icon at $A000, the small one at $A300.

   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include "as.h"
#include "x16.h"

#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma bss-name ("OVL6BSS")

#define K 16                            /* the ink in a grid */
static unsigned char g[32][32];         /* the icon read */
static unsigned char s[16][16];         /* the small one */
static unsigned char tiles[16][64];
static unsigned char t[4][64];          /* a tile and its flips */
static unsigned char out[658];
static unsigned char ntiles;

static void __fastcall__ fail(const char *a, const char *b)
{
    strcpy(pk_msg, a);
    strncat(pk_msg, b, 40);
    ic_err = pk_msg;
}

/* an icon source of n rows of n into g: 0 ok */
static unsigned char __fastcall__ read(const char *name, unsigned char n)
{
    unsigned char rows = 0, icons = 0, i, c;
    char *p;
    int l;
    if (!rl_open(name)) {
        fail("Icon not found: ", name);
        return 1;
    }
    while ((l = rl_get()) >= 0) {
        if (!l || rline[0] == '#')
            continue;
        if (!strncmp(rline, "icon ", 5)) {
            ++icons;
            continue;
        }
        if (!strncmp(rline, "for ", 4))
            continue;
        p = rline;
        while (*p == ' ')
            ++p;
        l = strlen(p);
        while (l && p[l - 1] == ' ')
            --l;
        if (l != n || rows == n || icons > 1)
            goto bad;
        for (i = 0; i < n; ++i) {
            c = p[i];
            if (c == '.')
                c = 0;
            else if (c == 'K')
                c = K;
            else if (c >= 'a' && c <= 'o')
                c -= 'a' - 1;
            else
                goto bad;
            g[rows][i] = c;
        }
        ++rows;
    }
    rl_close();
    if (rows == n && icons <= 1)
        return 0;
    fail("Not one icon of the right size: ", name);
    return 1;
bad:
    rl_close();
    fail("A bad row (32 of ., K, a-o; small: 16) in ", name);
    return 1;
}

/* mkicons3.reduce: g (32 x 32) to s (16 x 16) */
static void reduce(void)
{
    unsigned char x, y, i, nk, n0, c, best, bc, k, j;
    unsigned char px[4];
    static unsigned char r[16][16];
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x) {
            px[0] = g[2 * y][2 * x];
            px[1] = g[2 * y][2 * x + 1];
            px[2] = g[2 * y + 1][2 * x];
            px[3] = g[2 * y + 1][2 * x + 1];
            nk = n0 = 0;
            for (i = 0; i < 4; ++i) {
                if (px[i] == K)
                    ++nk;
                else if (!px[i])
                    ++n0;
            }
            if (nk >= 2)
                c = K;
            else if (n0 >= 3)
                c = 0;
            else {
                c = K;
                bc = 0;
                for (i = 0; i < 4; ++i) {
                    best = px[i];
                    if (!best || best == K)
                        continue;
                    for (k = j = 0; j < 4; ++j)
                        if (px[j] == best)
                            ++k;
                    if (k > bc) {
                        bc = k;
                        c = best;
                    }
                }
            }
            r[y][x] = c;
        }
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x) {
            c = r[y][x];
            if (c && c != K &&
                (x == 15 || !r[y][x + 1] || x == 0 || !r[y][x - 1] ||
                 y == 15 || !r[y + 1][x] || y == 0 || !r[y - 1][x]))
                c = K;
            s[y][x] = c;
        }
}

/* mkicons3.pack: the grid (n 32: g, 16: s) to out; 0 ok */
static unsigned char __fastcall__ pack(unsigned char n)
{
    unsigned char cx, cy, x, y, v, f, i, nt = n / 8, any, m = 0, b;
    unsigned char *mp, *ink, *td;
    unsigned int len = n == 32 ? 658 : 165;
    memset(out, 0, sizeof out);
    if (n == 32) {
        out[1] = 3;
        mp = out + 2;
    } else
        mp = out + 1;
    ink = mp + nt * nt;
    td = ink + n * nt;
    ntiles = 0;
    for (cy = 0; cy < nt; ++cy)
        for (cx = 0; cx < nt; ++cx) {
            any = 0;
            for (y = 0; y < 8; ++y)
                for (x = 0; x < 8; ++x) {
                    v = n == 32 ? g[cy * 8 + y][cx * 8 + x] : s[cy * 8 + y][cx * 8 + x];
                    if (v == K)
                        v = 0;
                    any |= v;
                    t[0][y * 8 + x] = v;
                    t[1][y * 8 + 7 - x] = v;
                    t[2][(7 - y) * 8 + x] = v;
                    t[3][(7 - y) * 8 + 7 - x] = v;
                }
            if (!any) {
                mp[m++] = 0x80;
                continue;
            }
            for (f = 0; f < 4; ++f) {
                for (i = 0; i < ntiles && memcmp(tiles[i], t[f], 64); ++i)
                    ;
                if (i < ntiles)
                    break;
            }
            if (f < 4) {
                mp[m++] = i | (f << 4);
                continue;
            }
            if (ntiles == nt * nt) {
                strcpy(pk_msg, "Too many tiles in an icon");
                ic_err = pk_msg;
                return 1;
            }
            memcpy(tiles[ntiles], t[0], 64);
            mp[m++] = ntiles++;
        }
    for (y = 0; y < n; ++y)
        for (b = 0; b < nt; ++b) {
            v = 0;
            for (i = 0; i < 8; ++i)
                if ((n == 32 ? g[y][b * 8 + i] : s[y][b * 8 + i]) == K)
                    v |= 0x80 >> i;
            *ink++ = v;
        }
    for (i = 0; i < ntiles; ++i)
        for (y = 0; y < 64; y += 2)
            *td++ = tiles[i][y] << 4 | tiles[i][y + 1];
    out[0] = ntiles;
    (void)len;
    return 0;
}

static unsigned char __fastcall__ lower_is(const char *a, const char *b)
{
    while (*a && (*a | 0x20) == *b) {
        ++a;
        ++b;
    }
    return !*a && !*b;
}

void icons_make(void)
{
    ic_err = 0;
    ic_ok = 0;
    if (read(ic_name3, 32) || pack(32))
        return;
    BankCopy(out, (void *)0xA000, 658, bank_icons, b_anon);
    ic_ok = 1;
    if (ic_name16[0]) {
        if (lower_is(ic_name16, "none"))
            return;
        /* (its own: 16 rows, or 32 reduced) */
        if (read(ic_name16, 16)) {
            ic_err = 0;
            if (read(ic_name16, 32))
                return;
            reduce();
        } else {
            unsigned char y;            /* (read put the 16 rows in g) */
            for (y = 0; y < 16; ++y)
                memcpy(s[y], g[y], 16);
        }
    } else
        reduce();
    if (pack(16))
        return;
    BankCopy(out, (void *)0xA300, 165, bank_icons, b_anon);
    ic_ok |= 2;
}

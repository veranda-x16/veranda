/* Veranda PDF: the tokenizer and the dictionary walker (main RAM on the
   X16: the fonts' overlay and the pages' both call it, with their own
   handlers; DECISIONS V551).

   tok() reads the next token from the file (rd_byte): numbers (their
   whole part), names (#xx decoded), strings (skipped: literal with its
   nesting and escapes, hex), [ ] << >> and keywords. walk() reads a value
   (a dictionary or an array, nested) and gives each leaf to evh with its
   keys; "n g R" is one leaf, EV_REF. obj_open(n) finds object n (the
   cross-reference table, or the repair's table) and checks "n g obj";
   an object in an object stream (stage 2, V581) through obj.c's
   objstm_open. scw_sink: a stream's decoded bytes into the area (V581).

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"

#ifndef PDF_HOST
#pragma static-locals (on)
#endif

u8 ttype;
s32 tnum;
static u16 tfr;                         /* (a number's fraction: its first 4 figures) */
static u8 tfd, tneg;                    /* (their count; the number's sign) */

/* the last number x 1000, 8.8 (a FontMatrix's 0.001: 256) */
s32 tfrac(void)
{
    u16 f = tfr;
    u8 d = tfd;
    s32 v;
    for (; d < 3; ++d)
        f *= 10;
    for (; d > 3; --d)
        f /= 10;
    v = tneg ? -tnum : tnum;
    if (v > 8000)
        v = 8000;
    v = (v * 1000 + f) * 256;
    return tneg ? -v : v;
}
char tname[32];
u8 *tsp = (u8 *)tname;                  /* (V591) where a string's bytes go, at most tsmax of them */
u8 tsmax = 31;
int tch = -1;                           /* the lookahead (-2: none read yet; tstr.s reads it too) */
#define ch tch
static u8 havech;

/* each byte's class: 1 white space, 2 a delimiter, 0 a regular character
   (walk.c's tokenizer and lex.c's) */
const u8 pdfcls[256] = {
    1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 0, 0, 0, 0, 2, 0, 0, 2, 2, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
#define cls(c) pdfcls[(u8)(c)]

#define GETC() (ch = rd_byte())

/* the pushed back tokens (walk's "n g R" test): up to two (their names
   copied only for the kinds that have one: V587) */
#define NM(t) ((t) == T_NAME || (t) == T_STR || (t) == T_KW)
static u8 nback;
static u8 bt[2];
static s32 bn[2];
static char bname[2][32];

static void push(void)
{
    bt[nback] = ttype;
    bn[nback] = tnum;
    if (NM(ttype))
        memcpy(bname[nback], tname, 32);
    ++nback;
}

static int hexv(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 0x20;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

void tok_reset(void)
{
    havech = 0;
    nback = 0;
}

/* (V591) a string's bytes at tsp (at most tsmax, a 0 after them) ->
   their count; hex: ch is the byte after '<', else '('; ch the byte
   after its end then. A literal string's escapes decoded: \n \r \t \b
   \f, \ddd, a backslash before a line's end (left out), any other byte
   itself. (The X16: tstr.s, in main RAM: this in cc65's C took 400
   bytes more) */
#ifdef PDF_HOST
static u8 tstr(u8 hex)
{
    u8 n = 0, depth = 1, c, k;
    int h1 = -1, h2;
    if (hex) {
        while (ch >= 0 && ch != '>') {
            h2 = hexv(ch);
            if (h2 >= 0) {
                if (h1 < 0)
                    h1 = h2;
                else {
                    if (n < tsmax)
                        tsp[n++] = h1 << 4 | h2;
                    h1 = -1;
                }
            }
            GETC();
        }
        if (h1 >= 0 && n < tsmax)
            tsp[n++] = h1 << 4;
        goto end;
    }
    GETC();
    while (ch >= 0) {
        c = ch;
        if (ch == '\\') {
            GETC();
            if (ch < 0)
                break;
            c = ch;
            if (ch == 'n')
                c = '\n';
            else if (ch == 'r')
                c = '\r';
            else if (ch == 't')
                c = '\t';
            else if (ch == 'b')
                c = 8;
            else if (ch == 'f')
                c = 12;
            else if (ch == '\r') {
                if (GETC() == '\n')
                    GETC();
                continue;
            } else if (ch == '\n') {
                GETC();
                continue;
            } else if (ch >= '0' && ch <= '7') {
                c = 0;
                for (k = 0; k < 3 && ch >= '0' && ch <= '7'; ++k) {
                    c = c << 3 | (ch - '0');
                    GETC();
                }
                if (n < tsmax)
                    tsp[n++] = c;
                continue;
            }
        } else if (ch == '(')
            ++depth;
        else if (ch == ')') {
            if (!--depth)
                break;
        }
        if (n < tsmax)
            tsp[n++] = c;
        GETC();
    }
end:
    tsp[n] = 0;
    GETC();
    return n;
}
#else
u8 FASTCALL tstr(u8 hex);
#endif

u8 tok(void)
{
    u8 n;
    int h1, h2;
    if (nback) {
        ttype = bt[0];
        tnum = bn[0];
        if (NM(bt[0]))
            memcpy(tname, bname[0], 32);
        if (--nback) {
            bt[0] = bt[1];
            bn[0] = bn[1];
            if (NM(bt[1]))
                memcpy(bname[0], bname[1], 32);
        }
        return ttype;
    }
    if (!havech) {
        GETC();
        havech = 1;
    }
    for (;;) {
        while (ch >= 0 && cls(ch) == 1)
            GETC();
        if (ch != '%')
            break;
        while (ch >= 0 && ch != '\n' && ch != '\r')
            GETC();
    }
    if (ch < 0)
        return ttype = T_EOF;
    switch (ch) {
    case '[':
        GETC();
        return ttype = T_LBR;
    case ']':
        GETC();
        return ttype = T_RBR;
    case '{':
    case '}':
        GETC();
        return tok();
    case '<':
        GETC();
        if (ch == '<') {
            GETC();
            return ttype = T_LDICT;
        }
        tnum = tstr(1);                 /* a hex string */
        return ttype = T_STR;
    case '>':
        GETC();
        if (ch == '>')
            GETC();
        return ttype = T_RDICT;
    case '(':
        tnum = tstr(0);
        return ttype = T_STR;
    case '/':
        n = 0;
        GETC();
        while (ch >= 0 && !cls(ch)) {
            if (ch == '#') {
                GETC();
                h1 = hexv(ch);
                GETC();
                h2 = hexv(ch);
                if (h1 >= 0 && h2 >= 0) {
                    if (n < 31)
                        tname[n++] = h1 << 4 | h2;
                    GETC();
                }
                continue;
            }
            if (n < 31)
                tname[n++] = ch;
            GETC();
        }
        tname[n] = 0;
        return ttype = T_NAME;
    }
    if ((ch >= '0' && ch <= '9') || ch == '-' || ch == '+' || ch == '.') {
        u16 a = 0;                      /* (16 bits while it fits: cc65's 32-bit multiply is slow, V587) */
        tneg = ch == '-';
        tnum = 0;
        tfr = 0;
        tfd = 0;
        if (ch == '-' || ch == '+')
            GETC();
        while (ch >= '0' && ch <= '9') {
            if (a < 6553)
                a = (a << 3) + (a << 1) + (ch - '0');
            else {
                if (a != 0xFFFF) {
                    tnum = a;
                    a = 0xFFFF;
                }
                if (tnum < 100000000L)
                    tnum = tnum * 10 + (ch - '0');
            }
            GETC();
        }
        if (a != 0xFFFF)
            tnum = a;
        if (ch == '.') {
            GETC();
            while (ch >= '0' && ch <= '9') {
                if (tfd < 4) {
                    tfr = (tfr << 3) + (tfr << 1) + (ch - '0');
                    ++tfd;
                }
                GETC();
            }
        }
        if (tneg)
            tnum = -tnum;
        return ttype = T_NUM;
    }
    n = 0;                              /* a keyword (true false null R obj ...) */
    while (ch >= 0 && !cls(ch)) {
        if (n < 31)
            tname[n++] = ch;
        GETC();
    }
    tname[n] = 0;
    if (!n) {                           /* a stray ')' and such */
        GETC();
        return tok();
    }
    return ttype = T_KW;
}

/* the stream's data after "stream" (the lookahead is the byte after it) */
static u32 data_start(void)
{
    if (ch == '\r')
        GETC();
    if (ch == '\n')
        return rd_tell();
    return rd_tell() - 1;
}

/*---------------------------------------------------------------
  the walker
 ---------------------------------------------------------------*/
u8 wdep, warr, wev;
char keys[6][16];
void (*evh)(void);
u32 sdata;
static u8 ctx[16];                      /* each level: 'D' a dictionary, 'A' an array */
u8 wlvl;                                /* the level (an array's numbers: cmap.c's /W) */
#define lvl wlvl
static u8 wantkey;

u8 FASTCALL key(u8 d, const char *k)
{
    return !strcmp(keys[d], k);
}

static void leaf(u8 ev)
{
    wev = ev;
    warr = ctx[lvl] == 'A';
    if (wdep < 6)
        evh();
    if (ctx[lvl] == 'D')
        wantkey = 1;
}

#ifdef PDF_PROF
static u8 walk_(void);
u8 walk(void)
{
    u8 r;
    PON(6);
    r = walk_();
    POFF(6);
    return r;
}
#define F_WALK walk_
#else
#define F_WALK walk
#endif
u8 F_WALK(void)
{
    u16 guard = 0;
    s32 first, second;
    sdata = 0;
    lvl = 0;
    wdep = 0;
    ctx[0] = 0;
    wantkey = 0;
    keys[0][0] = 0;
    do {
        if (++guard > 30000)
            return 0;
        tok();
        if (ttype == T_EOF)
            return 0;
        if (lvl && ctx[lvl] == 'D' && wantkey) {
            if (ttype == T_RDICT)
                goto close;
            if (ttype == T_NAME && wdep < 6) {
                memcpy(keys[wdep], tname, 15);
                keys[wdep][15] = 0;
                wantkey = 0;
            }
            continue;
        }
        switch (ttype) {
        case T_LDICT:
            if (lvl)
                leaf(EV_DICT);
            if (lvl < 15)
                ctx[++lvl] = 'D';
            ++wdep;
            if (wdep < 6)
                keys[wdep][0] = 0;
            wantkey = 1;
            break;
        case T_LBR:
            if (lvl < 15)
                ctx[++lvl] = 'A';
            break;
        case T_RBR:
        case T_RDICT:
        close:
            if (!lvl)
                return 0;
            if (ctx[lvl] == 'D')
                --wdep;
            --lvl;
            wantkey = ctx[lvl] == 'D';
            break;
        case T_NUM:
            first = tnum;
            if (tok() == T_NUM) {
                second = tnum;
                if (tok() == T_KW && tname[0] == 'R' && !tname[1]) {
                    tnum = first;
                    leaf(EV_REF);
                    break;
                }
                /* (not a reference: the two tokens read again, in order) */
                bt[1] = ttype;
                bn[1] = tnum;
                if (NM(ttype))
                    memcpy(bname[1], tname, 32);
                bt[0] = T_NUM;
                bn[0] = second;
                nback = 2;
            } else
                push();
            ttype = T_NUM;
            tnum = first;
            leaf(T_NUM);
            break;
        case T_KW:
            if (!strcmp(tname, "stream") || !strcmp(tname, "endobj"))
                return lvl == 0;
            /* fall through */
        default:
            if (!lvl) {                 /* a lone value: a number object, a name ... */
                leaf(ttype);
                return 1;
            }
            leaf(ttype);
        }
    } while (lvl);
    /* a stream after the dictionary? */
    if (tok() == T_KW && !strcmp(tname, "stream"))
        sdata = data_start();
    return 1;
}

/*---------------------------------------------------------------
  the objects
 ---------------------------------------------------------------*/
u16 root, npages;
u8 encrypted, xstream, repaired, d_err;

/* the cross-reference table: its subsections, newest first */
struct sec { u16 first, count; u32 off; u8 esz; };
struct sec secs[MAXSEC];
u8 nsecs;

/* an entry of the table: its offset, or 0 */
static u32 xr_find(u16 n)
{
    u8 i, k;
    u8 e[20];
    u32 o;
    for (i = 0; i < nsecs; ++i) {
        if (n < secs[i].first || n - secs[i].first >= secs[i].count)
            continue;
        rd_seek(secs[i].off + (u32)(n - secs[i].first) * secs[i].esz);
        for (k = 0; k < 18; ++k) {
            int c = rd_byte();
            if (c < 0)
                return 0;
            e[k] = c;
        }
        if (e[17] != 'n')
            return 0;                   /* free: deleted */
        o = 0;
        for (k = 0; k < 10; ++k)
            if (e[k] >= '0' && e[k] <= '9')
                o = o * 10 + (e[k] - '0');
        return o;
    }
    return 0;
}

/* (V591) the generation of the object opened last, for its key
   (0xFFFF: in an object stream) */
u16 ogen;

u8 FASTCALL obj_open(u16 n)
{
    u32 o;
    u8 again = 0;
    for (;;) {
        rd_file();
        o = n <= MAXOBJ ? ot_get(n) : 0;   /* (the repair's table, or a cache of the table's) */
        if (!o && !repaired) {
            o = xr_find(n);
            if (o && n <= MAXOBJ)
                ot_set(n, o);
        }
        if (o > fsize) {                /* (in an object stream: fsize + 1 + its number, V581) */
            o -= fsize + 1;
            again = o <= MAXOBJ && (u16)o != n ? objstm_x(n, (u16)o) : 0;
            ogen = 0xFFFF;              /* (V591: its strings are not encrypted on their own) */
            return again;
        }
        if (o && o < fsize) {
            rd_seek(o);
            tok_reset();
            if (tok() == T_NUM && tnum == (s32)n && tok() == T_NUM && (ogen = (u16)tnum, tok() == T_KW)
                && !strcmp(tname, "obj"))
                return 1;
        }
        if (repaired || again)
            return 0;
        repair_x();                     /* the table is wrong: every object found by a scan */
        again = 1;
    }
}

u8 FASTCALL scan(u16 n)
{
    if (!n || !obj_open(n))
        return 0;
    return walk();
}

/*---------------------------------------------------------------
  a stream decoded into the area (V581): from scw_base on, at most
  scw_cap bytes at scw_at; the rest stops the stream (scw_full)
 ---------------------------------------------------------------*/
u32 scw_pos, scw_base;
u16 scw_at, scw_cap, scw_len;
u8 scw_full;

void FASTCALL scw_sink(const u8 *b, u16 n)
{
    u16 k;
    if (scw_pos + n <= scw_base) {
        scw_pos += n;
        return;
    }
    if (scw_pos < scw_base) {
        k = (u16)(scw_base - scw_pos);
        b += k;
        n -= k;
        scw_pos = scw_base;
    }
    k = scw_cap - scw_len;
    if (n > k) {
        n = k;
        scw_full = 1;
        lx_stop = 1;
    }
    sc_write(scw_at + scw_len, b, n);
    scw_len += n;
    scw_pos += n;
}

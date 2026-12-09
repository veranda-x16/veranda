/* Veranda Assembler: the symbols, in RAM banks: a hash table of 1,024
   chains, the built-in symbols (veranda.inc, x16hw.inc: mkbuiltin.py's
   image) first; the anonymous labels (DECISIONS V750).

   The symbol banks grow down from b_sym0: bank index i is b_sym0 - i.
   Bank index 0: the chains' heads at $A000 (1,024 x 3 bytes: the
   record's address, its bank index), at $AC00 the image's banks and
   their ends (mkbuiltin.py), the records from $AC40. A record:
     0-1 the next one's address (0: none), 2 its bank index,
     3-6 the statement that defined it (pass 1), 7-10 the value,
     11 flags (SF_*), 12 the segment, 13 the name's length, 14.. the name.
   MIT licence (see LICENSE). */
#include <string.h>
#include "as.h"

#ifdef __CC65__
#define BPTR(a) ((unsigned char *)(a))
#else
#define BPTR(a) (&hmem[hcur][(unsigned int)(a) - 0xA000u])
#endif

#define REC0 0xAC40u
#define MAXSB 64

/* the record found (sym_find) and its fields, in the record's order */
struct sf { u32 def; s32 val; unsigned char flags, seg; };
static struct sf f;
unsigned char s_bank;
unsigned int s_addr;
s32 s_val;
unsigned char s_flags, s_seg;
u32 s_def;
char sname[72];
unsigned char snlen;
u16 shash;
unsigned int scope;
unsigned int nsyms;

static unsigned char sb_top;            /* the last bank index used */
static unsigned int sb_end[MAXSB];      /* each bank's end */
static unsigned int head;

void sym_reset(void)
{
    unsigned char i, n;
    for (i = 0; i < builtin_banks; ++i)
        builtin_copy(i, b_sym0 - i);
    MAPB(b_sym0);
    n = PK(0xAC00);
    for (i = 0; i < n; ++i)
        sb_end[i] = PK(0xAC01 + 2 * i) | PK(0xAC02 + 2 * i) << 8;
    sb_top = n - 1;
    b_low = b_sym0 - sb_top;
    nsyms = 0;
    scope = 0;
}

unsigned char sym_find(void)
{
    register unsigned int a;
    unsigned char bi, ob = CURB;
    head = 0xA000 + (shash & (NBUCKETS - 1)) * 3;
    MAPB(b_sym0);
    a = PK(head) | PK(head + 1) << 8;
    bi = PK(head + 2);
    while (a) {
        MAPB(b_sym0 - bi);
        if (PK(a + 13) == snlen && !memcmp(sname, BPTR(a + 14), snlen)) {
            s_bank = b_sym0 - bi;
            s_addr = a;
            memcpy(&f, BPTR(a + 3), 10);
            s_val = f.val;
            s_flags = f.flags;
            s_seg = f.seg;
            s_def = f.def;
            MAPB(ob);
            return 1;
        }
        bi = PK(a + 2);
        a = PK(a) | PK(a + 1) << 8;
    }
    s_bank = 0;
    MAPB(ob);
    return 0;
}

/* a new record for sname (after sym_find failed: head is its chain's),
   s_* 0; 0: no room */
unsigned char sym_new(void)
{
    unsigned int a = sb_end[sb_top], h0, h1;
    unsigned char hb, sz = 14 + snlen, ob = CURB;
    if (a + sz > BANKEND) {
        if (sb_top + 1 >= MAXSB || b_sym0 - sb_top - 1 <= tp_bank)
            return 0;
        ++sb_top;
        b_low = b_sym0 - sb_top;
        a = 0xA000;
    }
    sb_end[sb_top] = a + sz;
    MAPB(b_sym0);
    h0 = PK(head) | PK(head + 1) << 8;
    hb = PK(head + 2);
    POKE(head, a & 255);
    POKE(head + 1, a >> 8);
    POKE(head + 2, sb_top);
    s_bank = b_sym0 - sb_top;
    s_addr = a;
    MAPB(s_bank);
    POKE(a, h0 & 255);
    POKE(a + 1, h0 >> 8);
    POKE(a + 2, hb);
    memset(BPTR(a + 3), 0, 10);
    POKE(a + 13, snlen);
    memcpy(BPTR(a + 14), sname, snlen);
    s_val = 0;
    s_flags = s_seg = 0;
    s_def = 0;
    ++nsyms;
    (void)h1;
    MAPB(ob);
    return 1;
}

void sym_write(void)
{
    unsigned char ob = CURB;
    f.val = s_val;
    f.flags = s_flags;
    f.seg = s_seg;
    f.def = s_def;
    MAPB(s_bank);
    memcpy(BPTR(s_addr + 3), &f, 10);
    MAPB(ob);
}

/* token t's name to sname, snlen, shash; a cheap local's (@name) with
   its scope before it ("@", two bytes, the name) */
void FASTCALL sym_name(unsigned char t)
{
    const char *p = line + tb[t];
    unsigned char n = tn[t];
    if (n > 64)
        n = 64;
    if (tt[t] == T_LOCAL) {
        u16 h = 0;
        unsigned char i;
        sname[0] = '@';
        sname[1] = (unsigned char)scope | 0x80;
        sname[2] = (unsigned char)(scope >> 7) | 0x80;
        memcpy(sname + 3, p + 1, n - 1);
        snlen = n + 2;
        for (i = 0; i < snlen; ++i)
            HASH_STEP(h, sname[i]);
        shash = h;
        return;
    }
    memcpy(sname, p, n);
    snlen = n;
    shash = th[t];
}

/* after pass 1: each segment's base added to the labels and the values
   relative to a segment; the anonymous labels too */
void sym_fix(void)
{
    unsigned char i, s;
    unsigned int a, e;
    for (i = 0; i <= sb_top; ++i) {
        MAPB(b_sym0 - i);
        a = i ? 0xA000 : REC0;
        e = sb_end[i];
        while (a < e) {
            s = PK(a + 12);
            if (s >= 1 && s <= NSEG && !(PK(a + 11) & SF_MACRO)) {
                memcpy(&f, BPTR(a + 3), 10);
                f.val += seg_base[s];
                memcpy(BPTR(a + 3), &f, 10);
            }
            a += 14 + PK(a + 13);
        }
    }
    MAPB(b_anon);
    for (a = 0; a < nanon; ++a) {
        e = 0xA000 + a * 4;
        s = PK(e + 2);
        if (s >= 1 && s <= NSEG) {
            unsigned int v = (PK(e) | PK(e + 1) << 8) + seg_base[s];
            POKE(e, v & 255);
            POKE(e + 1, v >> 8);
        }
    }
}

/* ---- the anonymous labels: 4 bytes each in b_anon (the value, its
   segment) */
unsigned int nanon, anon_at;

void anon_def(void)
{
    unsigned int e, v;
    if (anon_at >= ANON_MAX) {
        err1("Too many anonymous labels");
        return;
    }
    if (pass == 1) {
        unsigned char ob = CURB;
        e = 0xA000 + anon_at * 4;
        v = cur_pc();
        MAPB(b_anon);
        POKE(e, v & 255);
        POKE(e + 1, v >> 8);
        POKE(e + 2, seg_org[seg] ? 0 : seg);
        MAPB(ob);
        nanon = anon_at + 1;
    }
    ++anon_at;
}

/* :+ (rel 0), :++ (1), :- (-1) ... -> ev, es, ef */
unsigned char FASTCALL anon_get(int rel)
{
    int i = (int)anon_at + rel;
    unsigned int e;
    ef = 0;
    ev = 0;
    es = 0;
    if (i < 0 || (pass > 1 && (unsigned int)i >= nanon)) {
        err("No such anonymous label");
        ef = EF_UNDEF;
        return 0;
    }
    if (pass == 1 && rel >= 0) {
        ef = EF_UNK;
        return 1;
    }
    e = 0xA000 + i * 4;
    {
        unsigned char ob = CURB;
        MAPB(b_anon);
        ev = PK(e) | PK(e + 1) << 8;
        es = PK(e + 2);
        MAPB(ob);
    }
    if (rel >= 0)
        ef = EF_UNK;                    /* (a forward reference: absolute, as ca65) */
    return 1;
}

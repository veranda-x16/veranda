/* Veranda Assembler: a line into tokens; the directives' and mnemonics'
   tables (DECISIONS V750). MIT licence (see LICENSE). */
#include <string.h>
#include "as.h"

#ifdef __CC65__
/* (the X16: overlay 7, with expr.c; core.c's tokenize and mnem_find map
   it; its variables stay in main RAM) */
#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#define tokenize tokenize_o
#define mnem_find mnem_find_o
void tokenize_o(void);
unsigned char FASTCALL mnem_find_o(unsigned char t);
#endif

char line[256];
unsigned char ntok;
unsigned char tt[MAXTOK];
s32 tv[MAXTOK];
unsigned char tb[MAXTOK];
unsigned char tn[MAXTOK];
u16 th[MAXTOK];

/* the binary operators' precedence (ca65's, higher binds tighter); 0: not one */
const unsigned char prec[T_BAD + 1] = {
    0, 0, 0, 0, 0, 0, 0, 0,             /* T_END .. T_FUNC */
    0, 0, 0, 0, 0, 0, 0, 0,             /* T_COMMA .. T_RBRACE */
    4, 4, 5, 5, 5, 5, 4, 5, 5, 5,       /* + - * / mod & | ^ << >> */
    3, 3, 3, 3, 3, 3, 2, 1, 1, 0, 0,    /* = <> < > <= >= && || .xor ! ~ */
    0
};

/* the directives (lower case, sorted only for reading) and their ids;
   functions and operators too */
struct dir { const char *name; unsigned char tok, id; };
static const struct dir dirs[] = {
    { "addr", T_DIR, D_WORD }, { "align", T_DIR, D_ALIGN }, { "and", T_LAND, 0 }, { "asciiz", T_DIR, D_ASCIIZ },
    { "assert", T_DIR, D_ASSERT }, { "asize", T_FUNC, F_ASIZE },
    { "bankbyte", T_FUNC, F_BANKBYTE }, { "bitand", T_AND, 0 }, { "bitnot", T_TILDE, 0 }, { "bitor", T_OR, 0 },
    { "bitxor", T_XOR, 0 }, { "blank", T_FUNC, F_BLANK }, { "bss", T_DIR, D_BSS }, { "byt", T_DIR, D_BYTE },
    { "byte", T_DIR, D_BYTE }, { "code", T_DIR, D_CODE }, { "const", T_FUNC, F_CONST },
    { "data", T_DIR, D_DATA }, { "dbyt", T_DIR, D_DBYT }, { "debuginfo", T_DIR, D_IGNORE },
    { "def", T_FUNC, F_DEFINED }, { "define", T_DIR, D_DEFINE }, { "defined", T_FUNC, F_DEFINED },
    { "dword", T_DIR, D_DWORD }, { "else", T_DIR, D_ELSE }, { "elseif", T_DIR, D_ELSEIF },
    { "endif", T_DIR, D_ENDIF }, { "endmac", T_DIR, D_ENDMACRO }, { "endmacro", T_DIR, D_ENDMACRO },
    { "endproc", T_DIR, D_ENDPROC }, { "endrep", T_DIR, D_ENDREP }, { "endrepeat", T_DIR, D_ENDREP },
    { "error", T_DIR, D_ERROR }, { "exitmac", T_DIR, D_EXITMACRO }, { "exitmacro", T_DIR, D_EXITMACRO },
    { "export", T_DIR, D_IGNORE }, { "exportzp", T_DIR, D_IGNORE }, { "fatal", T_DIR, D_FATAL },
    { "feature", T_DIR, D_IGNORE }, { "global", T_DIR, D_IGNORE }, { "globalzp", T_DIR, D_IGNORE },
    { "hibyte", T_FUNC, F_HIBYTE }, { "hibytes", T_DIR, D_HIBYTES }, { "hiword", T_FUNC, F_HIWORD },
    { "if", T_DIR, D_IF }, { "ifblank", T_DIR, D_IFBLANK }, { "ifconst", T_DIR, D_IFCONST },
    { "ifdef", T_DIR, D_IFDEF }, { "ifnblank", T_DIR, D_IFNBLANK }, { "ifndef", T_DIR, D_IFNDEF },
    { "import", T_DIR, D_IGNORE }, { "importzp", T_DIR, D_IGNORE }, { "incbin", T_DIR, D_INCBIN },
    { "include", T_DIR, D_INCLUDE }, { "list", T_DIR, D_IGNORE }, { "listbytes", T_DIR, D_IGNORE },
    { "lobyte", T_FUNC, F_LOBYTE }, { "lobytes", T_DIR, D_LOBYTES }, { "local", T_DIR, D_LOCAL },
    { "loword", T_FUNC, F_LOWORD }, { "mac", T_DIR, D_MACRO }, { "macro", T_DIR, D_MACRO },
    { "max", T_FUNC, F_MAX }, { "min", T_FUNC, F_MIN }, { "mod", T_MOD, 0 }, { "not", T_NOT, 0 },
    { "or", T_LOR, 0 }, { "org", T_DIR, D_ORG }, { "out", T_DIR, D_OUT }, { "p02", T_DIR, D_IGNORE },
    { "paramcount", T_FUNC, F_PARAMCOUNT }, { "pc02", T_DIR, D_IGNORE }, { "proc", T_DIR, D_PROC },
    { "psc02", T_DIR, D_IGNORE }, { "reloc", T_DIR, D_RELOC }, { "repeat", T_DIR, D_REPEAT },
    { "res", T_DIR, D_RES }, { "rodata", T_DIR, D_RODATA }, { "segment", T_DIR, D_SEGMENT },
    { "set", T_DIR, D_SET }, { "setcpu", T_DIR, D_IGNORE }, { "shl", T_SHL, 0 }, { "shr", T_SHR, 0 },
    { "smart", T_DIR, D_IGNORE }, { "strlen", T_FUNC, F_STRLEN }, { "warning", T_DIR, D_WARNING },
    { "word", T_DIR, D_WORD }, { "xor", T_LXOR, 0 }, { "zeropage", T_DIR, D_ZEROPAGE },
    { 0, 0, 0 }
};

static char lc[16];

/* a directive's name (p, n characters after the dot) -> its entry */
static void dir_find(unsigned char i, const char *p, unsigned char n)
{
    const struct dir *d;
    unsigned char k;
    tt[i] = T_DIR;
    tv[i] = 255;                        /* unknown */
    if (n >= sizeof lc)
        return;
    for (k = 0; k < n; ++k)
        lc[k] = p[k] | 0x20;
    lc[n] = 0;
    for (d = dirs; d->name; ++d)
        if (d->name[0] == lc[0] && !strcmp(d->name, lc)) {
            tt[i] = d->tok;
            tv[i] = d->id;
            return;
        }
}

/* the characters' classes: 1 an identifier's (a-z A-Z 0-9 _), 2 a space or tab */
static const unsigned char ccls[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0,
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1,
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
#define ISID(c) (ccls[(unsigned char)(c)] & 1)

/* line (0-terminated) -> tt, tv, tb, tn, th; a comment ends it. An
   unknown character gives T_BAD. */
void tokenize(void)
{
    register const char *p = line;
    unsigned char c, i = 0, d;
    u16 h;
    s32 v;
    const char *s;
    for (;;) {
        c = *p;
        if (ccls[c] & 2) {
            ++p;
            continue;
        }
        if (i == MAXTOK - 1 || c == 0 || c == ';')
            break;
        s = p;
        tb[i] = (unsigned char)(p - line);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '@') {
            h = 0;
            tt[i] = c == '@' ? T_LOCAL : T_ID;
            if (c == '@')
                ++p;
            while (c = *p, ISID(c)) {
                HASH_STEP(h, c);
                ++p;
            }
            th[i] = h;
        } else if (c >= '0' && c <= '9') {
            v = 0;
            while (c = *p, c >= '0' && c <= '9') {
                v = v * 10 + (c - '0');
                ++p;
            }
            tt[i] = T_NUM;
            tv[i] = v;
            if (ISID(c))
                tt[i] = T_BAD;
        } else if (c == '$') {
            v = 0;
            ++p;
            for (;;) {
                c = *p;
                if (c >= '0' && c <= '9')
                    d = c - '0';
                else if ((c | 0x20) >= 'a' && (c | 0x20) <= 'f')
                    d = (c | 0x20) - 'a' + 10;
                else
                    break;
                v = (v << 4) | d;
                ++p;
            }
            tt[i] = p == s + 1 || ISID(c) ? T_BAD : T_NUM;
            tv[i] = v;
        } else if (c == '%' && (p[1] == '0' || p[1] == '1')) {
            v = 0;
            ++p;
            while (c = *p, c == '0' || c == '1') {
                v = (v << 1) | (c - '0');
                ++p;
            }
            tt[i] = ISID(c) ? T_BAD : T_NUM;
            tv[i] = v;
        } else if (c == '.') {
            ++p;
            while (c = *p, ISID(c))
                ++p;
            dir_find(i, s + 1, (unsigned char)(p - s - 1));
        } else if (c == '"') {
            ++p;
            while (*p && *p != '"')
                ++p;
            tt[i] = T_STR;
            if (*p)
                ++p;
            else
                tt[i] = T_BAD;
        } else if (c == '\'') {
            tt[i] = T_NUM;
            tv[i] = (unsigned char)p[1];
            if (p[1] && p[2] == '\'')
                p += 3;
            else {
                tt[i] = T_BAD;
                p += p[1] ? 2 : 1;
            }
        } else {
            ++p;
            d = *p;
            switch (c) {
            case ',': tt[i] = T_COMMA; break;
            case '#': tt[i] = T_HASH; break;
            case '(': tt[i] = T_LP; break;
            case ')': tt[i] = T_RP; break;
            case '{': tt[i] = T_LBRACE; break;
            case '}': tt[i] = T_RBRACE; break;
            case '+': tt[i] = T_PLUS; break;
            case '-': tt[i] = T_MINUS; break;
            case '*': tt[i] = T_STAR; break;
            case '/': tt[i] = T_SLASH; break;
            case '^': tt[i] = T_XOR; break;
            case '~': tt[i] = T_TILDE; break;
            case '=': tt[i] = T_EQ; break;
            case '%': tt[i] = T_MOD; break;
            case '&':
                tt[i] = T_AND;
                if (d == '&') { tt[i] = T_LAND; ++p; }
                break;
            case '|':
                tt[i] = T_OR;
                if (d == '|') { tt[i] = T_LOR; ++p; }
                break;
            case '!': tt[i] = T_NOT; break;
            case '<':
                tt[i] = T_LT;
                if (d == '=') { tt[i] = T_LE; ++p; }
                else if (d == '>') { tt[i] = T_NE; ++p; }
                else if (d == '<') { tt[i] = T_SHL; ++p; }
                break;
            case '>':
                tt[i] = T_GT;
                if (d == '=') { tt[i] = T_GE; ++p; }
                else if (d == '>') { tt[i] = T_SHR; ++p; }
                break;
            case ':':
                tt[i] = T_COLON;
                if (d == '=') { tt[i] = T_ASSIGN; ++p; }
                else if (d == '+' || d == '-') {
                    /* an anonymous label's reference: :+ :++ :- :-- */
                    tt[i] = T_ANON;
                    v = 0;
                    while (*p == d) {
                        ++p;
                        ++v;
                    }
                    tv[i] = d == '+' ? v - 1 : -v;
                }
                break;
            default: tt[i] = T_BAD; break;
            }
        }
        tn[i] = (unsigned char)(p - s);
        ++i;
    }
    tt[i] = T_END;
    tb[i] = (unsigned char)(p - line);
    tn[i] = 0;
    ntok = i;
}

/* ---- the mnemonics: name, the modes (bit n: mode n), the opcodes of the
   modes it has, in the modes' order (core.c: M_*) */
#define K(a, b, c) (((a) - 'a') * 1024 + ((b) - 'a') * 32 + ((c) - 'a'))
struct mn { unsigned int key; };
const unsigned int mn_key[] = {
    K('a','d','c'), K('a','n','d'), K('a','s','l'), K('b','b','r'), K('b','b','s'), K('b','c','c'), K('b','c','s'),
    K('b','e','q'), K('b','i','t'), K('b','m','i'), K('b','n','e'), K('b','p','l'), K('b','r','a'), K('b','r','k'),
    K('b','v','c'), K('b','v','s'), K('c','l','c'), K('c','l','d'), K('c','l','i'), K('c','l','v'), K('c','m','p'),
    K('c','p','x'), K('c','p','y'), K('d','e','c'), K('d','e','x'), K('d','e','y'), K('e','o','r'), K('i','n','c'),
    K('i','n','x'), K('i','n','y'), K('j','m','p'), K('j','s','r'), K('l','d','a'), K('l','d','x'), K('l','d','y'),
    K('l','s','r'), K('n','o','p'), K('o','r','a'), K('p','h','a'), K('p','h','p'), K('p','h','x'), K('p','h','y'),
    K('p','l','a'), K('p','l','p'), K('p','l','x'), K('p','l','y'), K('r','m','b'), K('r','o','l'), K('r','o','r'),
    K('r','t','i'), K('r','t','s'), K('s','b','c'), K('s','e','c'), K('s','e','d'), K('s','e','i'), K('s','m','b'),
    K('s','t','a'), K('s','t','p'), K('s','t','x'), K('s','t','y'), K('s','t','z'), K('t','a','x'), K('t','a','y'),
    K('t','r','b'), K('t','s','b'), K('t','s','x'), K('t','x','a'), K('t','x','s'), K('t','y','a'), K('w','a','i')
};
#define NMN (sizeof mn_key / sizeof mn_key[0])
unsigned char mn_digit;

/* the token t (an identifier) -> its mnemonic + 1 (0: not one); bbr0-7,
   bbs0-7, rmb0-7, smb0-7 with the digit in mn_digit */
unsigned char FASTCALL mnem_find(unsigned char t)
{
    const char *p = line + tb[t];
    unsigned char lo, hi, mid, n = tn[t];
    unsigned int k;
    char a, b, c;
    if (n != 3 && n != 4)
        return 0;
    a = p[0] | 0x20;
    b = p[1] | 0x20;
    c = p[2] | 0x20;
    if (a < 'a' || a > 'z' || b < 'a' || b > 'z' || c < 'a' || c > 'z')
        return 0;
    if (n == 4) {
        mn_digit = p[3] - '0';
        if (mn_digit > 7 || !((b == 'b' && (c == 'r' || c == 's') && a == 'b') || (b == 'm' && c == 'b' && (a == 'r' || a == 's'))))
            return 0;
    } else if ((a == 'b' && b == 'b') || ((a == 'r' || a == 's') && b == 'm' && c == 'b'))
        return 0;                       /* bbr without its digit */
    k = K(a, b, c);
    lo = 0;
    hi = NMN;
    while (lo < hi) {
        mid = (lo + hi) >> 1;
        if (mn_key[mid] == k)
            return mid + 1;
        if (mn_key[mid] < k)
            lo = mid + 1;
        else
            hi = mid;
    }
    return 0;
}

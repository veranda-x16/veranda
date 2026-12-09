/* Veranda Assembler: expressions, with ca65's operators and precedence
   (DECISIONS V750). The value in ev (32 bits, as ca65's), its segment
   in es (0 a constant; 1-4 relative to a segment: a label, or a label
   plus or minus a constant; $FF any other value from a label) and flags
   in ef (EF_UNK: not known at this point of the source, as ca65's
   forward references; EF_ZP: zero page address size, from < > ^).

   MIT licence (see LICENSE). */
#include <string.h>
#include "as.h"

#ifdef __CC65__
/* (the X16: overlay 7; core.c's expr and const_expr map it) */
#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#define expr expr_o
#define const_expr const_expr_o
unsigned char expr_o(void);
unsigned char const_expr_o(void);
#endif

s32 ev;
unsigned char es, ef;
unsigned char tp;

static void FASTCALL ex(unsigned char minp);

static void bad(void)
{
    err(tt[tp] == T_END ? "Expression expected" : "Syntax error in the expression");
    ef |= EF_UNDEF | EF_BAD;
}

/* a symbol's value (token tp) */
static void symref(void)
{
    sym_name(tp);
    ++tp;
    ev = 0;
    es = 0;
    ef = 0;
    if (!sym_find() || !(s_flags & SF_DEF) || (s_flags & SF_MACRO)) {
        if (!s_bank) {
            if (!sym_new()) {
                err("Too many symbols");
                return;
            }
        }
        /* used before any definition: (this pass) a forward reference */
        s_flags |= SF_FWD;
        sym_write();
        ef = EF_UNK;
        if (final) {
            errs("Undefined symbol:", sname[0] == '@' ? sname + 3 : sname,
                 sname[0] == '@' ? snlen - 3 : snlen);
            ef = EF_UNK | EF_UNDEF;
        }
        return;
    }
    ev = s_val;
    es = s_seg;
    if (s_flags & SF_ZP)
        ef = EF_ZP;
    if (s_flags & SF_UNKV)
        ef |= EF_UNK;
    if (!(s_flags & SF_BUILT) && s_def >= stmt) {
        /* defined later in the source: as a forward reference */
        ef = EF_UNK;
        if (!(s_flags & SF_FWD)) {
            s_flags |= SF_FWD;
            sym_write();
        }
    }
}

/* a function: .lobyte(x) ... */
static void func(void)
{
    unsigned char id = (unsigned char)tv[tp];
    s32 a;
    unsigned char as, af;
    ++tp;
    if (tt[tp] != T_LP) {
        bad();
        return;
    }
    ++tp;
    if (id == F_DEFINED || id == F_CONST) {
        if (tt[tp] != T_ID && tt[tp] != T_LOCAL) {
            if (id == F_CONST) {
                ex(1);
                ev = !(ef & EF_UNK) && es == 0;
                es = ef = 0;
                goto close;
            }
            bad();
            return;
        }
        sym_name(tp);
        ++tp;
        ev = sym_find() && (s_flags & SF_DEF) && !(s_flags & SF_MACRO) && ((s_flags & SF_BUILT) || s_def < stmt);
        if (id == F_CONST && ev)
            ev = s_seg == 0;
        es = ef = 0;
    } else if (id == F_STRLEN) {
        if (tt[tp] != T_STR) {
            bad();
            return;
        }
        ev = tn[tp] - 2;
        es = ef = 0;
        ++tp;
    } else if (id == F_PARAMCOUNT || id == F_BLANK) {
        bad();
        return;
    } else {
        ex(1);
        if (id == F_MIN || id == F_MAX) {
            if (tt[tp] != T_COMMA) {
                bad();
                return;
            }
            ++tp;
            a = ev;
            as = es;
            af = ef;
            ex(1);
            if ((id == F_MIN) == (a < ev))
                ev = a;
            ef |= af;
            es |= as;
            if (es)
                es = 0xFF;
        } else {
            switch (id) {
            case F_LOBYTE: ev &= 255; break;
            case F_HIBYTE: ev = (ev >> 8) & 255; break;
            case F_BANKBYTE: ev = (ev >> 16) & 255; break;
            case F_LOWORD: ev &= 0xFFFF; break;
            case F_HIWORD: ev = (ev >> 16) & 0xFFFF; break;
            case F_ASIZE: ev = zp_size() ? 8 : 16; es = 0; break;
            }
            if (id <= F_BANKBYTE) {
                ef |= EF_ZP;
                if (es)
                    es = 0xFF;
            } else if (es)
                es = 0xFF;
        }
    }
close:
    if (tt[tp] != T_RP) {
        bad();
        return;
    }
    ++tp;
}

static void primary(void)
{
    unsigned char t = tt[tp];
    switch (t) {
    case T_NUM:
        ev = tv[tp];
        es = ef = 0;
        ++tp;
        return;
    case T_ID:
    case T_LOCAL:
        symref();
        return;
    case T_STAR:
        ++tp;
        ev = cur_pc();
        es = seg_org[seg] ? 0 : seg;
        ef = 0;
        return;
    case T_ANON:
        anon_get((int)tv[tp]);
        ++tp;
        return;
    case T_FUNC:
        func();
        return;
    case T_LP:
        ++tp;
        ex(1);
        if (tt[tp] != T_RP) {
            bad();
            return;
        }
        ++tp;
        return;
    case T_LBRACE:
        ++tp;
        ex(1);
        if (tt[tp] != T_RBRACE) {
            bad();
            return;
        }
        ++tp;
        return;
    case T_MINUS:
    case T_PLUS:
    case T_TILDE:
    case T_LT:
    case T_GT:
    case T_XOR:
        ++tp;
        primary();
        switch (t) {
        case T_MINUS: ev = -ev; break;
        case T_TILDE: ev = ~ev; break;
        case T_LT: ev &= 255; ef |= EF_ZP; break;
        case T_GT: ev = (ev >> 8) & 255; ef |= EF_ZP; break;
        case T_XOR: ev = (ev >> 16) & 255; ef |= EF_ZP; break;
        }
        if (es && t != T_PLUS)
            es = 0xFF;
        return;
    case T_NOT:
        ++tp;
        ex(1);
        ev = !ev;
        if (es)
            es = 0xFF;
        ef &= ~EF_ZP;
        return;
    }
    ev = 0;
    es = 0;
    ef = 0;
    bad();
}

static void FASTCALL ex(unsigned char minp)
{
    s32 a;
    unsigned char as, af, op, p;
    primary();
    for (;;) {
        op = tt[tp];
        p = prec[op];
        if (p < minp || !p)
            return;
        ++tp;
        a = ev;
        as = es;
        af = ef;
        ex(p + 1);
        /* the address size (stable between the passes: a forward
           reference's value and segment are not looked at): both sides
           known constants, by the value (zp_size); else zero page when
           each side is (< > ^, or a known constant below 256) */
        if (!((af | ef) & EF_UNK) && !as && !es)
            p = 0;
        else
            p = ((af & EF_ZP) || (!(af & EF_UNK) && !as && (u32)a < 256)) &&
                ((ef & EF_ZP) || (!(ef & EF_UNK) && !es && (u32)ev < 256));
        switch (op) {
        case T_PLUS:
            ev = a + ev;
            if (as && es)
                es = 0xFF;
            else
                es |= as;
            break;
        case T_MINUS:
            ev = a - ev;
            if (!es)
                es = as;
            else if (as == es && as != 0xFF)
                es = 0;
            else
                es = 0xFF;
            break;
        default:
            switch (op) {
            case T_STAR: ev = a * ev; break;
            case T_SLASH:
            case T_MOD:
                if (ev == 0) {
                    if (!(ef & EF_UNK) && !(af & EF_UNK))
                        err("Division by zero");
                    ev = 0;
                } else
                    ev = op == T_SLASH ? a / ev : a % ev;
                break;
            case T_AND: ev = a & ev; break;
            case T_OR: ev = a | ev; break;
            case T_XOR: ev = a ^ ev; break;
            case T_SHL: ev = a << (ev & 31); break;
            case T_SHR: ev = a >> (ev & 31); break;
            case T_EQ: ev = a == ev; break;
            case T_NE: ev = a != ev; break;
            case T_LT: ev = a < ev; break;
            case T_GT: ev = a > ev; break;
            case T_LE: ev = a <= ev; break;
            case T_GE: ev = a >= ev; break;
            case T_LAND: ev = a && ev; break;
            case T_LOR: ev = a || ev; break;
            case T_LXOR: ev = (a != 0) ^ (ev != 0); break;
            }
            if (as | es)
                es = 0xFF;
        }
        ef = (ef | af) & (EF_UNK | EF_UNDEF | EF_BAD);
        if (p)
            ef |= EF_ZP;
    }
}

/* an expression from token tp; 0 if it had an error (reported) */
unsigned char expr(void)
{
    ex(1);
    return !(ef & EF_BAD);
}

/* a constant known at this point (for .res, .if, .org ...) */
unsigned char const_expr(void)
{
    ex(1);
    if (ef & EF_UNDEF)
        return 0;
    if ((ef & EF_UNK) || es) {
        if (pass == 1)
            err1("Constant expression expected");
        return 0;
    }
    return 1;
}

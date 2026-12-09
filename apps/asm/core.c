/* Veranda Assembler: the passes, the lines, the instructions and the
   directives (DECISIONS V750-V752).

   Two passes over the source (a third or fourth only when a value read
   before its definition changed after pass 1): pass 1 sizes everything
   and gives each label its offset in its segment; then the segments are
   placed as the SDK's cfg/app.cfg places them (CODE, RODATA, DATA from
   the load address, BSS after them) and the labels moved there; pass 2
   writes the bytes into the output image and reports the errors. The
   address size of an operand follows ca65: a symbol not defined yet at
   that point of the source is absolute (so both passes decide alike).

   The source comes from the text pool (files, macro bodies) through an
   input stack: a file, a macro's expansion, a .repeat's body. The
   directives are dir.c's (an overlay on the X16: dir_call maps it).
   Every routine here that maps a bank puts the caller's back (the
   overlay calls them).

   MIT licence (see LICENSE). */
#include <string.h>
#include "core.h"
#include "optab.h"

unsigned char pass, final, again;
u32 stmt;
unsigned char seg;
unsigned int seg_off[NSEG + 1], seg_base[NSEG + 1];
unsigned int seg_fbase[NSEG + 1];
unsigned char seg_org[NSEG + 1];
unsigned int seg_orgv[NSEG + 1], seg_orgat[NSEG + 1];
unsigned int load_addr, out_len, bss_len;
unsigned int lines_done;
unsigned char cur_file;
unsigned int cur_line;
void (*as_progress)(void);
unsigned char any_out;           /* a byte (or .res) so far in this pass */
unsigned char out_full;

/* the addressing modes (mkoptab.py's order) */
enum { M_IMP, M_IMM, M_ZP, M_ZPX, M_ZPY, M_ABS, M_ABSX, M_ABSY, M_IND, M_INDX, M_INDY, M_AIND, M_AINDX, M_REL, M_ZPREL };

struct in ins[MAXIN];
unsigned char nin;                      /* the inputs open */
struct in *top;
char arena[ARENA];
unsigned int arena_top;
unsigned char ifs[MAXIF];
unsigned char ifn, active;
unsigned char inc_file[MAXINC];
unsigned char ninc, inc_at;
unsigned char macdef, macdef_bad;
unsigned char pool_b;

void FASTCALL push_in(unsigned char kind)
{
    if (nin == MAXIN) {
        err("Too deeply nested (.include, macros, .repeat)");
        return;
    }
    top = &ins[nin++];
    memset(top, 0, sizeof *top);
    top->kind = kind;
    top->ifd = ifn;
    if (nin > 1) {
        top->file = ins[nin - 2].file;
        top->line = ins[nin - 2].line;
    }
}

void pop_in(void)
{
    struct in *p = top;
    --nin;
    top = nin ? &ins[nin - 1] : 0;
    if (p->kind == IN_MACRO || (p->kind == IN_REPEAT && p->arg))
        arena_top = p->arg;
}

/* the raw line at the top input's position to buf (at most 255
   characters); 0 at the input's end */
char raw[256];
#ifndef __CC65__
/* (the X16: getraw.s) */
unsigned char FASTCALL get_raw(char *buf)
{
    register unsigned int a = top->addr;
    unsigned char b = top->bank, n = 0, c, ob = CURB;
    MAPB(b);
    for (;;) {
        if (a == BANKEND) {
            MAPB(++b);
            a = 0xA000;
        }
        c = PK(a);
        if (c == 0) {
            if (n == 0) {
                top->addr = a;
                top->bank = b;
                MAPB(ob);
                return 0;
            }
            break;
        }
        ++a;
        if (c == '\n')
            break;
        if (c == '\r') {
            if (a == BANKEND) {
                MAPB(++b);
                a = 0xA000;
            }
            if (PK(a) == '\n')
                ++a;
            break;
        }
        if (n < 255)
            buf[n++] = c;
    }
    buf[n] = 0;
    top->addr = a;
    top->bank = b;
    ++top->line;
    MAPB(ob);
    return 1;
}
#endif

/* a macro's params' line (core.h) */
char *pool_o;
unsigned int FASTCALL pool_params(unsigned char b, unsigned int a, char *o)
{
    unsigned char c, ob = CURB;
    MAPB(b);
    for (;;) {
        if (a == BANKEND) {
            MAPB(++b);
            a = 0xA000;
        }
        c = PK(a++);
        if (c == '\n')
            break;
        *o++ = c == ',' ? 0 : c;
    }
    MAPB(ob);
    pool_b = b;
    pool_o = o;
    return a;
}

/* the directives (dir.c: overlay 1 on the X16) */
/* the value just read (ev, es, ef): zero page addressing? (ca65's rules:
   a forward reference is absolute; < > ^ make it zero page; a constant
   by its value; a label absolute) */
unsigned char zp_size(void)
{
    if (ef & EF_ZP)
        return 1;
    if (ef & EF_UNK)
        return 0;
    if (es)
        return 0;
    return (u32)ev < 256;
}

#ifdef __CC65__
/* expr.c and lex.c are overlay 7 on the X16 */
unsigned char expr_o(void);
unsigned char const_expr_o(void);
void tokenize_o(void);
unsigned char FASTCALL mnem_find_o(unsigned char t);

void tokenize(void)
{
    unsigned char ob = CURB;
    MAPB(bank_expr);
    tokenize_o();
    MAPB(ob);
}

unsigned char FASTCALL mnem_find(unsigned char t)
{
    unsigned char ob = CURB, r;
    MAPB(bank_expr);
    r = mnem_find_o(t);
    MAPB(ob);
    return r;
}

unsigned char expr(void)
{
    unsigned char ob = CURB, r;
    MAPB(bank_expr);
    r = expr_o();
    MAPB(ob);
    return r;
}

unsigned char const_expr(void)
{
    unsigned char ob = CURB, r;
    MAPB(bank_expr);
    r = const_expr_o();
    MAPB(ob);
    return r;
}
#endif

static void FASTCALL dir_call(unsigned char t)
{
    unsigned char ob = CURB;
    MAPB(bank_dir);
    directive(t);
    MAPB(ob);
}

static void FASTCALL mac_call(unsigned char t)
{
    unsigned char ob = CURB;
    MAPB(bank_dir);
    mcall(t);
    MAPB(ob);
}

static void FASTCALL cond_call(unsigned char d)
{
    unsigned char ob = CURB;
    MAPB(bank_dir);
    cond(d);
    MAPB(ob);
}

/* substitution: a macro's params by its args, a .repeat's counter by its
   number; .paramcount by the args' count. From raw to line. */
static struct in *mac;                  /* the macro whose params apply */
static struct in *rep[MAXIN];
static unsigned char nrep;

static const char *FASTCALL param(const char *p, unsigned char n)
{
    const char *a;
    unsigned char i;
    static char num[7];
    for (i = 0; i < nrep; ++i) {
        a = arena + rep[i]->arg;
        if (strlen(a) == n && !memcmp(a, p, n)) {
            unsigned int v = rep[i]->iter, d = 10000;
            char *q = num;
            while (d > 1 && v < d)
                d /= 10;
            for (; d; d /= 10) {
                *q++ = '0' + v / d;
                v %= d;
            }
            *q = 0;
            return num;
        }
    }
    if (!mac)
        return 0;
    a = arena + mac->arg;
    for (i = 0; i < mac->np; ++i) {
        if (strlen(a) == n && !memcmp(a, p, n)) {
            /* its arg: the i-th after the params */
            const char *v = arena + mac->arg;
            unsigned char k;
            for (k = 0; k < mac->np + i; ++k)
                v += strlen(v) + 1;
            return v;
        }
        a += strlen(a) + 1;
    }
    return 0;
}

static void subst(void)
{
    const char *p = raw, *s, *r;
    char *o = line, *e = line + 254;
    char c, q;
    unsigned char n;
    while ((c = *p) != 0 && o < e) {
        if (c == ';') {
            break;
        }
        if (c == '"' || c == '\'') {
            q = c;
            *o++ = *p++;
            while (*p && *p != q && o < e)
                *o++ = *p++;
            if (*p && o < e)
                *o++ = *p++;
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '.' || c == '@' ||
            (c >= '0' && c <= '9') || c == '$' || c == '%') {
            s = p++;
            while (c = *p, (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9'))
                ++p;
            n = (unsigned char)(p - s);
            r = 0;
            if (*s == '.') {
                if (mac && n == 11 && !memcmp(s, ".paramcount", 11)) {
                    static char pc[4];
                    pc[0] = '0' + (char)(mac->count / 10);
                    pc[1] = '0' + (char)(mac->count % 10);
                    pc[2] = 0;
                    r = mac->count < 10 ? pc + 1 : pc;
                }
            } else if (*s != '@' && *s != '$' && *s != '%' && (*s < '0' || *s > '9'))
                r = param(s, n);
            if (r) {
                while (*r && o < e)
                    *o++ = *r++;
            } else {
                while (s < p && o < e)
                    *o++ = *s++;
            }
            continue;
        }
        *o++ = *p++;
    }
    *o = 0;
}

/* the next line of the source to line[]; 0 at the end */
static unsigned char read_line(void)
{
    unsigned char i;
    for (;;) {
        if (!nin)
            return 0;
        if (top->kind == IN_REPEAT && top->bank == top->ebank && top->addr == top->eaddr) {
            /* the body's end (the .endrep line) */
            if (++top->iter < top->count) {
                top->bank = top->sbank;
                top->addr = top->saddr;
                top->line = top->slines;
                continue;
            }
            pop_in();                   /* (the parent is after .endrep already) */
            continue;
        }
        if (get_raw(line))
            break;
        if (top->kind == IN_MACRO && ifn > top->ifd) {
            err("Missing .endif in the macro");
            ifn = top->ifd;
            active = ifn ? (ifs[ifn - 1] & 1) : 1;
        }
        pop_in();
    }
    /* the inputs whose substitutions apply: down to the first file */
    mac = 0;
    nrep = 0;
    for (i = nin; i-- > 0;) {
        struct in *p = &ins[i];
        if (p->kind == IN_FILE)
            break;
        if (p->kind == IN_MACRO) {
            mac = p;
            break;
        }
        if (p->arg)
            rep[nrep++] = p;
    }
    if (mac || nrep) {
        strcpy(raw, line);
        subst();
    }
    /* the line errors report: the file's */
    for (i = nin; i-- > 0;)
        if (ins[i].kind == IN_FILE) {
            cur_file = ins[i].file;
            cur_line = ins[i].line;
            break;
        }
    return 1;
}

/* ---------------------------------------------------------------- output */
unsigned int cur_pc(void)
{
    if (seg_org[seg])
        return seg_orgv[seg] + (seg_off[seg] - seg_orgat[seg]);
    return seg_base[seg] + seg_off[seg];
}

void FASTCALL emit(unsigned char b)
{
    any_out = 1;
    if (pass > 1) {
        if (seg == 4) {
            if (!out_full)
                err("Data in the BSS segment (use .res)");
            out_full = 1;
        } else {
            unsigned int o = seg_fbase[seg] + seg_off[seg];
            if (o < seg_fbase[seg] || o >= (unsigned int)OUT_BANKS * 8192u) {
                if (!out_full)
                    err("The program is too long");
                out_full = 1;
            } else {
                unsigned char ob = CURB;
                MAPB(b_out + (o >> 13));
                POKE(0xA000 + (o & 0x1FFF), b);
                MAPB(ob);
            }
        }
    }
    ++seg_off[seg];
}

void FASTCALL emit_w(unsigned int w)
{
    emit((unsigned char)w);
    emit((unsigned char)(w >> 8));
}

unsigned char range(s32 lo, s32 hi)
{
    if (final && !(ef & EF_UNDEF) && (ev < lo || ev > hi)) {
        err(hi == 255 ? "Range error (not 0-255)" : "Range error (not 0-65535)");
        return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- symbols */
static void FASTCALL define(unsigned char t, unsigned char label)
{
    unsigned char fl;
    sym_name(t);
    if (!sym_find()) {
        if (!sym_new()) {
            err("Too many symbols");
            return;
        }
    }
    if (s_flags & SF_MACRO) {
        err("A macro has that name");
        return;
    }
    if (label == 1) {
        ev = cur_pc();
        es = seg_org[seg] ? 0 : seg;
        ef = 0;
        fl = SF_DEF | SF_LABEL;
    } else
        fl = SF_DEF | (ef & EF_ZP ? SF_ZP : 0) | (ef & EF_UNK ? SF_UNKV : 0) | (label == 2 ? SF_SET : 0);
    if (!(s_flags & SF_DEF) || (s_flags & SF_BUILT)) {
        /* its first definition (or a built-in one's own) */
        s_def = stmt;
    } else if (label == 2 && (s_flags & SF_SET)) {
        /* .set again: s_def stays the first's */
    } else {
        if (pass == 1)
            return;                     /* (reported in the final pass) */
        if (s_def != stmt) {
            if (final)
                errs("Symbol defined twice:", sname[0] == '@' ? sname + 3 : sname,
                     sname[0] == '@' ? snlen - 3 : snlen);
            return;
        }
        /* the same definition in a later pass: a value read before it changed? */
        if ((s_val != ev || s_seg != es) && (s_flags & SF_FWD))
            again = 1;
    }
    s_val = ev;
    s_seg = es;
    s_flags = fl;
    sym_write();
}

/* ---------------------------------------------------------------- instructions */
static unsigned char is_reg(unsigned char t, char r)
{
    return tt[t] == T_ID && tn[t] == 1 && (line[tb[t]] | 0x20) == r;
}

static void instr(unsigned char t, unsigned char m)
{
    unsigned int modes = mn_modes[m];
    unsigned char mode, op, i, zp, force = 0, j;
    s32 v, v2;
    unsigned char e2;
    tp = t + 1;
    /* bbr0-7, bbs0-7 (zp, target), rmb0-7, smb0-7 (zp) */
    if (modes & (1u << M_ZPREL)) {
        if (!expr())
            return;
        range(0, 255);
        v = ev;
        if (tt[tp] != T_COMMA) {
            err("Comma expected (bbr, bbs: zero page, target)");
            return;
        }
        ++tp;
        /* (ca65's order: the target read after the opcode and the zero
           page byte, so * is the instruction's address + 2) */
        emit(mn_ops[mn_first[m]] + (mn_digit << 4));
        emit((unsigned char)v);
        expr();
        v2 = ev - (s32)(cur_pc() + 1);
        if (final && !(ef & EF_UNDEF) && (v2 < -128 || v2 > 127))
            err("Branch out of range");
        emit((unsigned char)v2);
        goto end;
    }
    if (tt[tp] == T_END || (is_reg(tp, 'a') && tt[tp + 1] == T_END)) {
        if (tt[tp] != T_END)
            ++tp;
        mode = M_IMP;
        goto encode;
    }
    if (tt[tp] == T_HASH) {
        ++tp;
        if (!expr())
            return;
        mode = M_IMM;
        goto encode;
    }
    if (tt[tp] == T_LP) {
        /* (zp) (zp,x) (zp),y (abs) (abs,x): the ")" that closes the first "(" */
        unsigned char d = 0;
        for (j = tp; tt[j] != T_END; ++j) {
            if (tt[j] == T_LP)
                ++d;
            else if (tt[j] == T_RP && --d == 0)
                break;
        }
        if (tt[j] == T_RP && (tt[j + 1] == T_END || (tt[j + 1] == T_COMMA && is_reg(j + 2, 'y') && tt[j + 3] == T_END))) {
            ++tp;
            if (!expr())
                return;
            if (tt[tp] == T_COMMA && is_reg(tp + 1, 'x') && tp + 2 == j) {
                mode = (modes & (1u << M_AINDX)) ? M_AINDX : M_INDX;
            } else if (tp == j) {
                if (tt[j + 1] == T_COMMA)
                    mode = M_INDY;
                else
                    mode = (modes & (1u << M_AIND)) ? M_AIND : M_IND;
            } else {
                err("Syntax error in the operand");
                return;
            }
            tp = tt[j + 1] == T_END ? j + 1 : j + 3;
            goto encode;
        }
    }
    /* a: z: (address size) */
    if (tt[tp] == T_ID && tn[tp] == 1 && tt[tp + 1] == T_COLON) {
        char c = line[tb[tp]] | 0x20;
        if (c == 'a')
            force = 2;
        else if (c == 'z')
            force = 1;
        else {
            err("Unknown address size (a: or z:)");
            return;
        }
        tp += 2;
    }
    if (!expr())
        return;
    zp = force ? force == 1 : zp_size();
    if (modes & (1u << M_REL)) {
        if (tt[tp] != T_END) {
            err("Syntax error after the operand");
            return;
        }
        v2 = ev - (s32)(cur_pc() + 2);
        emit(mn_ops[mn_first[m]]);
        if (final && !(ef & EF_UNDEF) && (v2 < -128 || v2 > 127))
            err("Branch out of range");
        emit((unsigned char)v2);
        goto end;
    }
    if (tt[tp] == T_COMMA) {
        if (is_reg(tp + 1, 'x') && tt[tp + 2] == T_END)
            mode = zp && (modes & (1u << M_ZPX)) ? M_ZPX : (modes & (1u << M_ABSX)) ? M_ABSX : M_ZPX;
        else if (is_reg(tp + 1, 'y') && tt[tp + 2] == T_END)
            mode = zp && (modes & (1u << M_ZPY)) ? M_ZPY : (modes & (1u << M_ABSY)) ? M_ABSY : M_ZPY;
        else {
            err("Syntax error in the operand (,x or ,y)");
            return;
        }
        tp += 2;
    } else if (tt[tp] != T_END) {
        err("Syntax error after the operand");
        return;
    } else
        mode = zp && (modes & (1u << M_ZP)) ? M_ZP : (modes & (1u << M_ABS)) ? M_ABS : M_ZP;
    if (force == 2 && mode != M_ABS && mode != M_ABSX && mode != M_ABSY) {
        err("Illegal addressing mode");
        return;
    }
encode:
    if (!(modes & (1u << mode))) {
        err("Illegal addressing mode");
        return;
    }
    /* the opcode: the mode's place among the mnemonic's modes */
    i = mn_first[m];
    for (j = 0; j < mode; ++j)
        if (modes & (1u << j))
            ++i;
    op = mn_ops[i];
    if (modes == (1u << M_ZP))
        op += mn_digit << 4;            /* rmb, smb */
    emit(op);
    switch (mode) {
    case M_IMP:
        break;
    case M_IMM:
    case M_ZP:
    case M_ZPX:
    case M_ZPY:
    case M_IND:
    case M_INDX:
    case M_INDY:
        if (final && !(ef & EF_UNDEF) && (ev < 0 || ev > 255))
            err(mode == M_IMM ? "Range error (not 0-255)" : "Illegal addressing mode (not zero page)");
        emit((unsigned char)ev);
        break;
    default:
        range(0, 65535);
        emit_w((u16)ev);
    }
end:
    (void)e2;
    if (tt[tp] != T_END && final)
        err("Syntax error after the operand");
}

/* ---------------------------------------------------------------- a statement */
static void statement(void)
{
    unsigned char i = 0, m, t0;
    ++stmt;
    tokenize();
    t0 = tt[0];
    if (macdef) {
        /* a macro's body: up to .endmacro */
        if (t0 == T_DIR && tv[0] == D_ENDMACRO) {
            if (macdef == 1 && (macdef_bad || !tp_put(0)))
                err1("Out of memory for the source");
            macdef = 0;
            return;
        }
        if (macdef == 1) {
            const char *p = line;
            while (*p)
                if (!tp_put(*p++))
                    macdef_bad = 1;
            if (!tp_put('\n'))
                macdef_bad = 1;
        }
        return;
    }
    if (!active) {
        if (t0 == T_DIR) {
            m = (unsigned char)tv[0];
            if (m >= D_IF && m <= D_ENDIF) {
                tp = 1;
                cond_call(m);
            }
        }
        return;
    }
    if (t0 == T_END)
        return;
    if (t0 == T_BAD || tt[1] == T_BAD) {
        err("Syntax error");
        return;
    }
    if (t0 == T_ID || t0 == T_LOCAL) {
        unsigned char t1 = tt[1];
        if (t1 == T_COLON) {
            define(0, 1);
            if (t0 == T_ID)
                ++scope;
            i = 2;
        } else if (t1 == T_EQ || t1 == T_ASSIGN) {
            tp = 2;
            expr();
            if (tt[tp] != T_END) {
                err("Syntax error after the expression");
                return;
            }
            define(0, 0);
            return;
        } else if (t1 == T_DIR && tv[1] == D_SET) {
            tp = 2;
            expr();
            define(0, 2);
            return;
        }
    } else if (t0 == T_COLON) {
        anon_def();
        i = 1;
    }
    switch (tt[i]) {
    case T_END:
        return;
    case T_DIR:
        dir_call(i);
        return;
    case T_ID:
        if ((m = mnem_find(i)) != 0) {
            instr(i, m - 1);
            return;
        }
        sym_name(i);
        if (sym_find() && (s_flags & SF_MACRO)) {
            mac_call(i);
            return;
        }
        if (tt[i + 1] == T_END && i == 0)
            err("Unknown instruction (a label needs a colon)");
        else
            err("Unknown instruction or macro");
        return;
    }
    err("Syntax error");
}

/* ---------------------------------------------------------------- the passes */

unsigned char assemble(const char *name)
{
    unsigned char f, s;
    unsigned int n;
    nerr = nwarn = 0;
    nerr1 = 0;
    msg_reset();
    tp_bank = b_text0;
    tp_addr = 0xA000;
    nfiles = 0;
    ninc = 0;
    nanon = 0;
    load_addr = 0x0801;
    /* (pass 1's labels are relative to their segment: no base from an
       assembly before) */
    memset(seg_base, 0, sizeof seg_base);
    memset(seg_fbase, 0, sizeof seg_fbase);
    sym_reset();
    f = file_load(name);
    if (f == 255) {
        cur_file = 255;
        cur_line = 0;
        pass = 1;
        err1(io_msg);
        return 1;
    }
    for (pass = 1; pass <= 4; ++pass) {
        final = pass > 1;
        again = 0;
        stmt = 0;
        seg = 1;
        memset(seg_off, 0, sizeof seg_off);
        memset(seg_org, 0, sizeof seg_org);
        anon_at = 0;
        scope = 0;
        ifn = 0;
        active = 1;
        inc_at = 0;
        arena_top = 1;                  /* (0: no .repeat counter) */
        macdef = 0;
        any_out = 0;
        out_full = 0;
        lines_done = 0;
        if (pass > 1) {
            nerr = nerr1;
            msg_reset();
            nwarn = 0;
        }
        nin = 0;
        push_in(IN_FILE);
        top->file = f;
        top->bank = fbank[f];
        top->addr = faddr[f];
        while (read_line()) {
            ++lines_done;
            if (as_progress && !(lines_done & 63))
                as_progress();
            statement();
        }
        if (macdef && pass == 1)
            err1("Missing .endmacro");
        if (ifn && final)
            err("Missing .endif");
        if (pass == 1) {
            /* place the segments: CODE, RODATA, DATA from the load address, BSS after */
            n = 0;
            for (s = 1; s <= NSEG; ++s) {
                seg_fbase[s] = n;
                seg_base[s] = load_addr + n;
                n += seg_off[s];
            }
            sym_fix();
        } else if (!again)
            break;
    }
    msg_sort();
    out_len = seg_fbase[4];
    bss_len = seg_off[4];
    if (!nerr && (u32)load_addr + out_len + bss_len > 0x10000ul) {
        cur_file = 255;
        err("The program runs past $FFFF");
    }
    return nerr != 0;
}

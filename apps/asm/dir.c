/* Veranda Assembler: the directives (DECISIONS V750-V752): data,
   .include, .incbin, segments, .org, macros, .repeat, the conditionals.
   On the X16 this is overlay 1, mapped by core.c's dir_call: it maps no
   bank itself (the resident routines it calls put its bank back).
   MIT licence (see LICENSE). */
#include <string.h>
#include "core.h"

#ifdef __CC65__
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")
#endif

/* ---------------------------------------------------------------- directives */
/* a string token's characters (without its quotes) */
static void FASTCALL str_bytes(unsigned char t)
{
    const char *p = line + tb[t] + 1;
    unsigned char n = tn[t] - 2;
    while (n--)
        emit(*p++);
}

static void data(unsigned char kind)
{
    for (;;) {
        if (tt[tp] == T_STR && (kind == D_BYTE || kind == D_ASCIIZ) && (tt[tp + 1] == T_COMMA || tt[tp + 1] == T_END)) {
            str_bytes(tp);
            ++tp;
        } else {
            if (!expr()) {
                /* the size kept (an undefined symbol) */
            }
            switch (kind) {
            case D_BYTE:
            case D_ASCIIZ:
                range(0, 255);
                emit((unsigned char)ev);
                break;
            case D_LOBYTES:
                emit((unsigned char)ev);
                break;
            case D_HIBYTES:
                emit((unsigned char)(ev >> 8));
                break;
            case D_WORD:
                range(0, 65535);
                emit_w((u16)ev);
                break;
            case D_DBYT:
                range(0, 65535);
                emit((unsigned char)(ev >> 8));
                emit((unsigned char)ev);
                break;
            case D_DWORD:
                emit_w((u16)ev);
                emit_w((unsigned int)(ev >> 16));
                break;
            }
        }
        if (tt[tp] == T_COMMA) {
            ++tp;
            continue;
        }
        if (tt[tp] != T_END)
            err("Comma expected");
        break;
    }
    if (kind == D_ASCIIZ)
        emit(0);
}

/* a string token's text into buf (a file name) */
static char nbuf[NAMELEN];
static unsigned char str_name(void)
{
    unsigned char n;
    if (tt[tp] != T_STR) {
        err("A name in quotes expected");
        return 0;
    }
    n = tn[tp] - 2;
    if (n >= NAMELEN)
        n = NAMELEN - 1;
    memcpy(nbuf, line + tb[tp] + 1, n);
    nbuf[n] = 0;
    ++tp;
    return 1;
}

static unsigned char FASTCALL name_is(const char *s)
{
    const char *p = strrchr(nbuf, '/');
    p = p ? p + 1 : nbuf;
    while (*s && (*p | 0x20) == *s) {
        ++p;
        ++s;
    }
    return !*s && !*p;
}

static void include(void)
{
    unsigned char f;
    if (!str_name())
        return;
    if (name_is("veranda.inc") || name_is("x16hw.inc"))
        return;                         /* built in */
    if (pass == 1) {
        f = file_load(nbuf);
        if (f == 255 && name_is("macros.inc"))
            f = builtin_text("macros.inc");
        if (ninc < MAXINC)
            inc_file[ninc++] = f;
        if (f == 255) {
            err1(io_msg);
            return;
        }
    } else {
        if (inc_at >= ninc)
            return;
        f = inc_file[inc_at++];
        if (f == 255)
            return;
    }
    push_in(IN_FILE);
    top->file = f;
    top->line = 0;
    top->bank = fbank[f];
    top->addr = faddr[f];
}

static void incbin(void)
{
    s32 start = 0, size = -1, i;
    int c;
    if (!str_name())
        return;
    if (tt[tp] == T_COMMA) {
        ++tp;
        if (!const_expr())
            return;
        start = ev;
        if (tt[tp] == T_COMMA) {
            ++tp;
            if (!const_expr())
                return;
            size = ev;
        }
    }
    if (!incbin_open(nbuf)) {
        err1(io_msg);
        return;
    }
    for (i = 0; i < start; ++i)
        if (incbin_byte() < 0)
            break;
    for (i = 0; size < 0 || i < size; ++i) {
        if ((c = incbin_byte()) < 0)
            break;
        emit((unsigned char)c);
    }
    incbin_close();
}

static void segment(unsigned char d)
{
    static const char *const names[] = { "CODE", "RODATA", "DATA", "BSS" };
    unsigned char i;
    if (d == D_SEGMENT) {
        if (tt[tp] != T_STR) {
            err("A segment's name in quotes expected");
            return;
        }
        for (i = 0; i < 4; ++i)
            if (tn[tp] == strlen(names[i]) + 2 && !memcmp(line + tb[tp] + 1, names[i], tn[tp] - 2))
                break;
        ++tp;
        if (i == 4) {
            err("Unknown segment (CODE, RODATA, DATA, BSS)");
            return;
        }
        seg = i + 1;
    } else if (d == D_ZEROPAGE) {
        err("No ZEROPAGE segment: use constants (foo = $50) for the zero page");
    } else
        seg = d - D_CODE + 1;
}

/* .macro name [param, ...] */
static void macro(void)
{
    unsigned char t = tp, i;
    if (tt[t] != T_ID) {
        err("A macro's name expected");
        macdef = 2;
        return;
    }
    if (pass > 1) {
        macdef = 2;
        return;
    }
    sym_name(t);
    if (sym_find() && (s_flags & (SF_DEF | SF_MACRO))) {
        err1("Symbol already defined (the macro's name)");
        macdef = 2;
        return;
    }
    if (!s_bank && !sym_new()) {
        err1("Too many symbols");
        macdef = 2;
        return;
    }
    /* the body in the text pool: the params' line ("a,b"), then the lines */
    s_val = (s32)tp_bank << 16 | tp_addr;
    s_flags = SF_MACRO;
    s_seg = 0;
    for (i = t + 1; tt[i] != T_END; ++i) {
        if (tt[i] == T_ID) {
            const char *p = line + tb[i];
            unsigned char n = tn[i];
            if (s_seg)
                tp_put(',');
            while (n--)
                tp_put(*p++);
            ++s_seg;
        } else if (tt[i] != T_COMMA) {
            err1("A macro's parameters: names separated by commas");
            break;
        }
    }
    sym_write();
    macdef_bad = !tp_put('\n');
    macdef = 1;
}

/* a macro's call: its args (separated by commas, {} around one with
   commas) into the arena after its params */
void FASTCALL mcall(unsigned char t)
{
    unsigned char b, np = (unsigned char)s_seg, i, c, n;
    unsigned int a, at = arena_top;
    char *o;
    if (nin == MAXIN) {
        err("Too deeply nested (.include, macros, .repeat)");
        return;
    }
    if (arena_top + 300 > ARENA) {
        err("Macro calls too deeply nested");
        return;
    }
    /* the params */
    a = pool_params((unsigned char)(s_val >> 16), (u16)s_val, arena + arena_top);
    b = pool_b;
    o = pool_o;
    if (np)
        *o++ = 0;
    /* the args */
    tp = t + 1;
    i = 0;
    while (tt[tp] != T_END) {
        unsigned char s = tp, d = 0, e;
        if (tt[tp] == T_LBRACE) {
            for (e = tp; tt[e] != T_END && tt[e] != T_RBRACE; ++e)
                ;
            s = tp + 1;
            tp = tt[e] == T_RBRACE ? e + 1 : e;
        } else {
            for (e = tp; tt[e] != T_END; ++e) {
                if (tt[e] == T_LP)
                    ++d;
                else if (tt[e] == T_RP && d)
                    --d;
                else if (tt[e] == T_COMMA && !d)
                    break;
            }
            tp = e;
        }
        if (i < np && e > s) {
            n = tb[e - 1] + tn[e - 1] - tb[s];
            if (o + n + 1 > arena + ARENA - 8) {
                err("Macro arguments too long");
                return;
            }
            memcpy(o, line + tb[s], n);
            o += n;
        }
        if (i < np)
            *o++ = 0;
        ++i;
        if (tt[tp] == T_COMMA)
            ++tp;
        else if (tt[tp] != T_END) {
            err("Comma expected between the arguments");
            break;
        }
    }
    if (i > np)
        err("Too many arguments for the macro");
    c = i > np ? np : i;               /* (.paramcount: the args given) */
    for (; i < np; ++i)
        *o++ = 0;
    arena_top = (unsigned int)(o - arena);
    push_in(IN_MACRO);
    top->arg = at;
    top->np = np;
    top->count = c;
    top->bank = b;
    top->addr = a;
}

/* .repeat count [, name]: the body is replayed from where it is */
static void repeat(void)
{
    unsigned char d = 0, b;
    unsigned int a, ln, at = 0, cnt = 0;
    if (const_expr())
        cnt = ev < 0 ? 0 : (u16)ev;
    if (tt[tp] == T_COMMA && tt[tp + 1] == T_ID) {
        at = arena_top;
        if (arena_top + tn[tp + 1] + 1 > ARENA) {
            err("Macro calls too deeply nested");
            return;
        }
        memcpy(arena + arena_top, line + tb[tp + 1], tn[tp + 1]);
        arena[arena_top + tn[tp + 1]] = 0;
        arena_top += tn[tp + 1] + 1;
        tp += 2;
    }
    /* find the body's end (its .endrep) */
    b = top->bank;
    a = top->addr;
    ln = top->line;
    for (;;) {
        unsigned char eb = top->bank;
        unsigned int ea = top->addr;
        if (!get_raw(raw)) {
            err("Missing .endrep");
            top->bank = b;
            top->addr = a;
            top->line = ln;
            if (at)
                arena_top = at;
            return;
        }
        memcpy(line, raw, 256);
        tokenize();
        if (tt[0] == T_DIR && tv[0] == D_REPEAT)
            ++d;
        else if (tt[0] == T_DIR && tv[0] == D_ENDREP && d-- == 0) {
            /* the body is b:a .. eb:ea; the parent stays after this line */
            if (cnt == 0 || nin == MAXIN) {
                if (cnt)
                    err("Too deeply nested (.include, macros, .repeat)");
                if (at)
                    arena_top = at;
                return;
            }
            push_in(IN_REPEAT);
            top->sbank = top->bank = b;
            top->saddr = top->addr = a;
            top->ebank = eb;
            top->eaddr = ea;
            top->slines = ln;
            top->line = ln;
            top->count = cnt;
            top->arg = at;
            return;
        }
    }
}

void FASTCALL cond(unsigned char d)
{
    unsigned char on = 0, s;
    if (d == D_ELSE || d == D_ELSEIF || d == D_ENDIF) {
        if (!ifn) {
            err(d == D_ENDIF ? ".endif without .if" : ".else without .if");
            return;
        }
        s = ifs[ifn - 1];
        if (d == D_ENDIF) {
            --ifn;
            active = ifn ? (ifs[ifn - 1] & 1) : 1;
            return;
        }
        if (s & 8) {
            err(".else after .else");
            return;
        }
        if (d == D_ELSE) {
            s |= 8;
            on = !(s & 2);
        } else {
            on = 0;
            if (!(s & 2) && (s & 4)) {
                tp = 1;
                if (const_expr())
                    on = ev != 0;
            }
        }
        s &= ~1;
        if (on && (s & 4) && !(s & 2))
            s |= 3;
        ifs[ifn - 1] = s;
        active = s & 1;
        return;
    }
    if (ifn == MAXIF) {
        err(".if nested too deeply");
        return;
    }
    if (active) {
        switch (d) {
        case D_IF:
            if (const_expr())
                on = ev != 0;
            break;
        case D_IFDEF:
        case D_IFNDEF:
            if (tt[tp] != T_ID && tt[tp] != T_LOCAL) {
                err("A symbol's name expected");
                break;
            }
            sym_name(tp);
            ++tp;
            on = sym_find() && (s_flags & SF_DEF) && !(s_flags & SF_MACRO) && ((s_flags & SF_BUILT) || s_def < stmt);
            if (d == D_IFNDEF)
                on = !on;
            break;
        case D_IFBLANK:
            on = tt[tp] == T_END;
            break;
        case D_IFNBLANK:
            on = tt[tp] != T_END;
            break;
        case D_IFCONST:
            expr();
            on = !(ef & EF_UNK) && !es;
            break;
        }
        tp = ntok;
    }
    ifs[ifn++] = active ? (on ? 7 : 4) : 0;
    active = active && on;
}

static void message(unsigned char d)
{
    if (tt[tp] != T_STR) {
        err("A message in quotes expected");
        return;
    }
    if (final || d == D_FATAL) {
        static char m[56];
        unsigned char n = tn[tp] - 2;
        if (n > 50)
            n = 50;
        memcpy(m, line + tb[tp] + 1, n);
        m[n] = 0;
        if (d == D_WARNING || d == D_OUT)
            warn(m);
        else
            err(m);
    }
    ++tp;
}

void FASTCALL directive(unsigned char t)
{
    unsigned char d = (unsigned char)tv[t];
    tp = t + 1;
    switch (d) {
    case D_BYTE: case D_WORD: case D_DBYT: case D_DWORD: case D_LOBYTES: case D_HIBYTES: case D_ASCIIZ:
        data(d);
        return;
    case D_RES:
        if (!const_expr())
            return;
        {
            s32 n = ev;
            unsigned char fill = 0, f = 0;
            if (n < 0 || n > 65535) {
                err("Range error (.res)");
                return;
            }
            if (tt[tp] == T_COMMA) {
                ++tp;
                expr();
                range(0, 255);
                fill = (unsigned char)ev;
                f = 1;
            }
            any_out = 1;
            if (seg == 4 || pass == 1) {
                if (seg == 4 && f && final)
                    err("Data in the BSS segment (use .res)");
                seg_off[seg] += (unsigned int)n;
            } else
                while (n--)
                    emit(fill);
        }
        break;
    case D_INCLUDE:
        include();
        break;
    case D_INCBIN:
        incbin();
        break;
    case D_ORG:
        if (!const_expr())
            return;
        if (seg == 1 && !any_out && seg_off[1] == 0) {
            load_addr = (u16)ev;   /* the program's load address */
            seg_org[1] = 0;
        } else {
            seg_org[seg] = 1;
            seg_orgv[seg] = (u16)ev;
            seg_orgat[seg] = seg_off[seg];
        }
        break;
    case D_RELOC:
        seg_org[seg] = 0;
        break;
    case D_SEGMENT: case D_CODE: case D_RODATA: case D_DATA: case D_BSS: case D_ZEROPAGE:
        segment(d);
        if (d != D_SEGMENT)
            return;
        break;
    case D_MACRO:
        macro();
        return;
    case D_ENDMACRO:
        err(".endmacro without .macro");
        return;
    case D_EXITMACRO: {
        unsigned char i;
        for (i = nin; i-- > 0;)
            if (ins[i].kind == IN_MACRO)
                break;
        if (i == 255) {
            err(".exitmacro outside a macro");
            return;
        }
        ifn = ins[i].ifd;
        active = ifn ? (ifs[ifn - 1] & 1) : 1;
        while (nin > i)
            pop_in();
        return;
    }
    case D_IF: case D_IFDEF: case D_IFNDEF: case D_IFBLANK: case D_IFNBLANK: case D_IFCONST:
    case D_ELSE: case D_ELSEIF: case D_ENDIF:
        cond(d);
        return;
    case D_ERROR: case D_WARNING: case D_OUT: case D_FATAL:
        message(d);
        break;
    case D_IGNORE:
        return;
    case D_REPEAT:
        repeat();
        return;
    case D_ENDREP:
        err(".endrep without .repeat");
        return;
    case D_SET:
        err(".set needs a name before it");
        return;
    case D_ASSERT:
        return;
    case D_PROC: case D_ENDPROC: case D_ALIGN: case D_DEFINE: case D_LOCAL:
        err("Not supported by Veranda Assembler (.proc, .align, .define, .local)");
        return;
    default:
        err("Unknown directive");
        return;
    }
    if (tt[tp] != T_END)
        err("Syntax error after the directive");
}

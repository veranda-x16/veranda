#!/usr/bin/env python3
"""VeraBASIC's compiler (DECISIONS V760-V769, docs/vbasic/COMPILE.md): a
prepared program's native 6502 code, record 4 of a compiled program
document or application, which VeraBASIC Run (apps/vbasic/vbnat.s) loads
into RAM banks of its own and runs in place of the interpreter where it
can.

usage (through tools/vbasic.py):
       vbasic.py compile FILE.bas -o OUT.cvt [--report]
       vbasic.py app FILE.bas --compiled ...

The model: every statement of the program has a place, the offset of its
first token in record 1. The code of a place does what the interpreter
does from that place: natively (integer assignments and expressions, IF,
ELSEIF, ELSE, the loops' tests, GOTO), or by handing that one statement to
the interpreter (Run's c_interp), which runs it as it always does and then
goes on at its "next", whose first look at a statement (the hook) finds
that statement's native code again. Everything the interpreter keeps is
kept as ever (the BASIC stack's frames hold token places, the cells are
the cells), so FOR, GOSUB, procedures, errors, TRY, ON ERROR, RESUME,
events and the rest work unchanged: they are interpreted, and the code
after them native again.

Native code has no side effects before its one store: on anything
unusual (an integer overflow, a division by zero, a loop's exit) it hands
the statement to the interpreter from its start ("bail"), which gets the
float result or the error exactly as it always did.

Record 4 is the code's banks, 8192 bytes each (the last shorter); each
bank: a jump table and fields at $A000, the shared routines (its
relocations, its map's lookup, multiply, divide), its code, its map (the
places whose code it holds, sorted: offset, address) and its
relocations. Bank 0 holds the header at $A050.

Python 3 only; run with -I as the other tools. MIT licence (LICENSE).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vbtokens as T  # noqa: E402

FORM = 1                    # record 4's form (Run refuses a later one)
# the runtime's entries (apps/vbasic/vbnat.s c_rtab): their order is the ABI
RT_INTERP, RT_PRO, RT_FAR, RT_GOTO, RT_LLD, RT_LST, RT_SCOUNT, RT_NEXT = range(8)
NRT = 8                     # entries a program may use (header byte 5)
NJT = 8                     # the jump table's (RT_SCOUNT's entry is a variable's address)
BANK = 0xA000
BANK_END = 0xC000
NB_JT = 0xA006              # the jump table: jmp, 3 bytes an entry
NB_MAP = 0xA030             # .word the map, its entries; the relocations, their number
NB_REL = 0xA034
NB_TMP = 0xA038             # temporaries (24 bytes)
NTMP = 24
NB_HDR = 0xA050             # bank 0: the header (48 bytes)
NB_CODE = 0xA080            # the shared routines, then the code
PSTRIDE = 7936              # record 1's bytes a program bank (vb.inc PSTRIDE * 256)
MAXBANKS = 8

K = T.KW
TK_IF, TK_THEN, TK_ELSE, TK_ELSEIF, TK_ENDIF = K['IF'], K['THEN'], K['ELSE'], K['ELSEIF'], K['END IF']
TK_GOTO, TK_WHILE, TK_WEND, TK_REPEAT, TK_UNTIL = K['GOTO'], K['WHILE'], K['WEND'], K['REPEAT'], K['UNTIL']
TK_DO, TK_LOOP, TK_LET, TK_NOT, TK_TRON = K['DO'], K['LOOP'], K['LET'], K['NOT'], K['TRON']
TK_FOR, TK_NEXT, TK_GOSUB, TK_CALL = K['FOR'], K['NEXT'], K['GOSUB'], K['CALL']
TK_SUB, TK_FUNCTION, TK_ENDSUB, TK_ENDFUNCTION = K['SUB'], K['FUNCTION'], K['END SUB'], K['END FUNCTION']
NOCODE = {K['REM'], K['DATA'], K['LOCAL'], K['SHARED'], K['DEFINT'], K['END IF'], K['REPEAT']}
# the binary operators (tools/vbasic.py BINPREC, vbexpr.s opprec)
BINPREC = {K['OR']: 1, K['XOR']: 1, K['AND']: 2, ord('='): 4, K['<>']: 4, ord('<'): 4, ord('>'): 4,
           K['<=']: 4, K['>=']: 4, K['SHL']: 5, K['SHR']: 5, ord('+'): 6, ord('-'): 6,
           ord('*'): 7, ord('/'): 7, ord('\\'): 7, K['MOD']: 7, ord('^'): 9}
OPNAME = {K['OR']: 'OR', K['XOR']: 'XOR', K['AND']: 'AND', ord('='): '=', K['<>']: '<>', ord('<'): '<',
          ord('>'): '>', K['<=']: '<=', K['>=']: '>=', K['SHL']: 'SHL', K['SHR']: 'SHR', ord('+'): '+',
          ord('-'): '-', ord('*'): '*', ord('/'): '/', ord('\\'): '\\', K['MOD']: 'MOD', ord('^'): '^'}
CMPS = ('=', '<>', '<', '>', '<=', '>=')
END = -1                    # the place after the program's last line


class NotNative(Exception):
    """this statement is handed to the interpreter"""


# ----------------------------------------------------------------------
# a small 6502 assembler (65C02: what the code and the shared routines use)

OPS = {
    'adc': {'imm': 0x69, 'zp': 0x65, 'abs': 0x6D, 'absx': 0x7D, 'absy': 0x79, 'indy': 0x71, 'zpi': 0x72},
    'and': {'imm': 0x29, 'zp': 0x25, 'abs': 0x2D, 'absx': 0x3D, 'absy': 0x39, 'indy': 0x31, 'zpi': 0x32},
    'asl': {'acc': 0x0A, 'zp': 0x06, 'abs': 0x0E},
    'bit': {'imm': 0x89, 'zp': 0x24, 'abs': 0x2C},
    'cmp': {'imm': 0xC9, 'zp': 0xC5, 'abs': 0xCD, 'absx': 0xDD, 'absy': 0xD9, 'indy': 0xD1, 'zpi': 0xD2},
    'cpx': {'imm': 0xE0, 'zp': 0xE4, 'abs': 0xEC},
    'cpy': {'imm': 0xC0, 'zp': 0xC4, 'abs': 0xCC},
    'dec': {'acc': 0x3A, 'zp': 0xC6, 'abs': 0xCE},
    'eor': {'imm': 0x49, 'zp': 0x45, 'abs': 0x4D, 'absx': 0x5D, 'absy': 0x59, 'indy': 0x51, 'zpi': 0x52},
    'inc': {'acc': 0x1A, 'zp': 0xE6, 'abs': 0xEE},
    'jmp': {'abs': 0x4C, 'ind': 0x6C},
    'jsr': {'abs': 0x20},
    'lda': {'imm': 0xA9, 'zp': 0xA5, 'abs': 0xAD, 'absx': 0xBD, 'absy': 0xB9, 'indy': 0xB1, 'zpi': 0xB2},
    'ldx': {'imm': 0xA2, 'zp': 0xA6, 'abs': 0xAE, 'absy': 0xBE},
    'ldy': {'imm': 0xA0, 'zp': 0xA4, 'abs': 0xAC, 'absx': 0xBC},
    'lsr': {'acc': 0x4A, 'zp': 0x46, 'abs': 0x4E},
    'ora': {'imm': 0x09, 'zp': 0x05, 'abs': 0x0D, 'absx': 0x1D, 'absy': 0x19, 'indy': 0x11, 'zpi': 0x12},
    'rol': {'acc': 0x2A, 'zp': 0x26, 'abs': 0x2E},
    'ror': {'acc': 0x6A, 'zp': 0x66, 'abs': 0x6E},
    'sbc': {'imm': 0xE9, 'zp': 0xE5, 'abs': 0xED, 'absx': 0xFD, 'absy': 0xF9, 'indy': 0xF1, 'zpi': 0xF2},
    'sta': {'zp': 0x85, 'abs': 0x8D, 'absx': 0x9D, 'absy': 0x99, 'indy': 0x91, 'zpi': 0x92},
    'stx': {'zp': 0x86, 'abs': 0x8E},
    'sty': {'zp': 0x84, 'abs': 0x8C},
    'stz': {'zp': 0x64, 'abs': 0x9C},
}
IMPLIED = {'clc': 0x18, 'sec': 0x38, 'rts': 0x60, 'tax': 0xAA, 'txa': 0x8A, 'tay': 0xA8, 'tya': 0x98,
           'inx': 0xE8, 'iny': 0xC8, 'dex': 0xCA, 'dey': 0x88, 'pha': 0x48, 'pla': 0x68,
           'phx': 0xDA, 'plx': 0xFA, 'phy': 0x5A, 'ply': 0x7A, 'nop': 0xEA, 'clv': 0xB8}
BRANCH = {'bcc': 0x90, 'bcs': 0xB0, 'beq': 0xF0, 'bne': 0xD0, 'bmi': 0x30, 'bpl': 0x10,
          'bvc': 0x50, 'bvs': 0x70, 'bra': 0x80}
INVERT = {'bcc': 'bcs', 'bcs': 'bcc', 'beq': 'bne', 'bne': 'beq', 'bmi': 'bpl', 'bpl': 'bmi',
          'bvc': 'bvs', 'bvs': 'bvc'}
SIZE = {'imp': 1, 'acc': 1, 'imm': 2, 'zp': 2, 'indy': 2, 'zpi': 2, 'abs': 3, 'absx': 3, 'absy': 3, 'ind': 3}

# items of a chunk:
#   ('lab', name)                     a label
#   ('op', mnem, mode, value, rel)    value: an int, or ('<' | '>' | '=', label) for an
#                                     immediate's low/high byte or an address; rel: None,
#                                     ('cell', 0) a kind-0 relocation, ('rt', 0) a kind-1
#   ('br', mnem, label)               a branch (long: the inverse over a jmp)
#   ('jmpl', label)                   jmp, or across banks lda/ldx/jmp RT_FAR
#   ('byte', [..]) ('word', v)        data
#   ('nat', label)                    a label's code as RT_FAR takes it (bank << 13 | address - $A000)


def assemble_routines(src, org):
    """the shared routines: text in a ca65-like subset -> bytes at org"""
    lines = []
    for raw in src.split('\n'):
        t = raw.split(';')[0].rstrip()
        if not t.strip():
            continue
        lab = None
        if not t[0].isspace():
            lab, _, t = t.partition(':')
            lab = lab.strip()
        lines.append((lab, t.strip()))
    syms = {'r0': 2, 'r1': 4, 'r2': 6, 'r3': 8, 'r4': 10, 'r5': 12, 'r6': 14, 'r7': 16}
    for k, v in (('NB_MAP', NB_MAP), ('NB_REL', NB_REL), ('NB_TMP', NB_TMP)):
        syms[k] = v

    def val(e, labels, final):
        e = e.strip()
        for op in ('+', '-'):
            if op in e[1:]:
                i = e.rindex(op)
                a, b = val(e[:i], labels, final), val(e[i + 1:], labels, final)
                return a + b if op == '+' else a - b
        if e.startswith('$'):
            return int(e[1:], 16)
        if e[0].isdigit():
            return int(e)
        if e in syms:
            return syms[e]
        if e in labels:
            return labels[e]
        if final:
            raise ValueError('unknown symbol %s' % e)
        return 0

    def parse(t, labels, final):
        if not t:
            return b''
        m, _, arg = t.partition(' ')
        m, arg = m.lower(), arg.strip()
        if m in IMPLIED:
            return bytes([IMPLIED[m]])
        if m in BRANCH:
            return ('br', m, arg)
        if not arg or arg == 'a':
            return bytes([OPS[m]['acc']])
        if arg.startswith('#'):
            e = arg[1:]
            if e.startswith('<'):
                v = val(e[1:], labels, final) & 0xFF
            elif e.startswith('>'):
                v = val(e[1:], labels, final) >> 8 & 0xFF
            else:
                v = val(e, labels, final) & 0xFF
            return bytes([OPS[m]['imm'], v])
        if arg.startswith('('):
            inner = arg[1:].split(')')[0]
            v = val(inner, labels, final)
            if arg.endswith(',y'):
                return bytes([OPS[m]['indy'], v])
            if m == 'jmp':
                return bytes([OPS[m]['ind'], v & 0xFF, v >> 8])
            return bytes([OPS[m]['zpi'], v])
        idx = None
        if arg.endswith(',x') or arg.endswith(',y'):
            idx, arg = arg[-1], arg[:-2]
        v = val(arg, labels, final)
        if v < 0x100 and m not in ('jmp', 'jsr') and ('zp' in OPS[m]) and idx is None:
            return bytes([OPS[m]['zp'], v])
        mode = 'abs' if idx is None else 'abs' + idx
        return bytes([OPS[m][mode], v & 0xFF, v >> 8])

    labels = {}
    for final in (False, True, True):
        pc = org
        out = bytearray()
        for lab, t in lines:
            if lab:
                labels[lab] = pc
            if t.startswith('.word'):
                for e in t[5:].split(','):
                    v = val(e, labels, final)
                    out += bytes([v & 0xFF, v >> 8])
                pc = org + len(out)
                continue
            r = parse(t, labels, final)
            if isinstance(r, tuple):
                tgt = val(r[2], labels, final)
                d = tgt - (pc + 2)
                if final and not -128 <= d <= 127:
                    raise ValueError('branch out of range: %s' % t)
                r = bytes([BRANCH[r[1]], d & 0xFF])
            out += r
            pc = org + len(out)
    return bytes(out), labels


# the shared routines of every bank: patch (its relocations: r0 the cells'
# base, r1 the runtime's entries), look (r0 an offset -> carry set, a/x its
# code), mul (T0 = T0 * T1, carry set if it does not fit), div (T0 = T0 \ T1,
# T2 = T0 MOD T1; carry set: division by zero or 32768)
ROUTINES = """
patch:  lda NB_REL
        sta r2
        lda NB_REL+1
        sta r2+1
        lda NB_REL+2
        sta r3
        lda NB_REL+3
        sta r3+1
pl:     lda r3
        ora r3+1
        beq pd
        lda (r2)
        sta r4
        ldy #1
        lda (r2),y
        tax
        and #$1F
        ora #$A0
        sta r4+1
        txa
        and #$E0
        bne pk1
        clc
        lda (r4)
        adc r0
        sta (r4)
        ldy #1
        lda (r4),y
        adc r0+1
        sta (r4),y
        bra pn
pk1:    lda (r4)
        asl a
        tay
        lda (r1),y
        sta (r4)
        iny
        lda (r1),y
        ldy #1
        sta (r4),y
pn:     lda r2
        clc
        adc #2
        sta r2
        bcc pn1
        inc r2+1
pn1:    lda r3
        bne pn2
        dec r3+1
pn2:    dec r3
        bra pl
pd:     rts

look:   stz r2
        stz r2+1
        lda NB_MAP+2
        sta r3
        lda NB_MAP+3
        sta r3+1
ll:     lda r2
        cmp r3
        lda r2+1
        sbc r3+1
        bcs lnf
        lda r2
        clc
        adc r3
        sta r4
        lda r2+1
        adc r3+1
        ror a
        sta r4+1
        ror r4
        lda r4
        sta r5
        lda r4+1
        asl r5
        rol a
        asl r5
        rol a
        sta r5+1
        lda r5
        clc
        adc NB_MAP
        sta r5
        lda r5+1
        adc NB_MAP+1
        sta r5+1
        ldy #1
        lda (r5)
        cmp r0
        lda (r5),y
        sbc r0+1
        bcc lup
        lda (r5)
        cmp r0
        bne ldn
        lda (r5),y
        cmp r0+1
        bne ldn
        ldy #3
        lda (r5),y
        tax
        dey
        lda (r5),y
        sec
        rts
ldn:    lda r4
        sta r3
        lda r4+1
        sta r3+1
        bra ll
lup:    lda r4
        clc
        adc #1
        sta r2
        lda r4+1
        adc #0
        sta r2+1
        bra ll
lnf:    clc
        rts

mul:    lda NB_TMP+1
        eor NB_TMP+3
        sta NB_TMP+8
        lda NB_TMP+1
        bpl m1
        lda #0
        sec
        sbc NB_TMP
        sta NB_TMP
        lda #0
        sbc NB_TMP+1
        sta NB_TMP+1
m1:     lda NB_TMP+3
        bpl m2
        lda #0
        sec
        sbc NB_TMP+2
        sta NB_TMP+2
        lda #0
        sbc NB_TMP+3
        sta NB_TMP+3
m2:     stz NB_TMP+4
        stz NB_TMP+5
        ldx #16
m3:     lsr NB_TMP+1
        ror NB_TMP
        bcc m4
        lda NB_TMP+4
        clc
        adc NB_TMP+2
        sta NB_TMP+4
        lda NB_TMP+5
        adc NB_TMP+3
        sta NB_TMP+5
        bcs mov
m4:     asl NB_TMP+2
        rol NB_TMP+3
        bcc m5
        lda NB_TMP
        ora NB_TMP+1
        bne mov
m5:     dex
        bne m3
        lda NB_TMP+8
        bmi mneg
        lda NB_TMP+5
        bmi mov
        sta NB_TMP+1
        lda NB_TMP+4
        sta NB_TMP
        clc
        rts
mneg:   lda NB_TMP+5
        cmp #$80
        bcc mn1
        bne mov
        lda NB_TMP+4
        bne mov
mn1:    lda #0
        sec
        sbc NB_TMP+4
        sta NB_TMP
        lda #0
        sbc NB_TMP+5
        sta NB_TMP+1
        clc
        rts
mov:    sec
        rts

div:    lda NB_TMP+2
        ora NB_TMP+3
        bne d0
        sec
        rts
d0:     lda NB_TMP+1
        sta NB_TMP+9
        eor NB_TMP+3
        sta NB_TMP+8
        lda NB_TMP+1
        bpl d1
        lda #0
        sec
        sbc NB_TMP
        sta NB_TMP
        lda #0
        sbc NB_TMP+1
        sta NB_TMP+1
d1:     lda NB_TMP+3
        bpl d2
        lda #0
        sec
        sbc NB_TMP+2
        sta NB_TMP+2
        lda #0
        sbc NB_TMP+3
        sta NB_TMP+3
d2:     stz NB_TMP+4
        stz NB_TMP+5
        ldx #16
d3:     asl NB_TMP
        rol NB_TMP+1
        rol NB_TMP+4
        rol NB_TMP+5
        lda NB_TMP+4
        sec
        sbc NB_TMP+2
        tay
        lda NB_TMP+5
        sbc NB_TMP+3
        bcc d4
        sta NB_TMP+5
        sty NB_TMP+4
        inc NB_TMP
d4:     dex
        bne d3
        lda NB_TMP+9
        bpl d5
        lda #0
        sec
        sbc NB_TMP+4
        sta NB_TMP+4
        lda #0
        sbc NB_TMP+5
        sta NB_TMP+5
d5:     lda NB_TMP+8
        bpl d6
        lda #0
        sec
        sbc NB_TMP
        sta NB_TMP
        lda #0
        sbc NB_TMP+1
        sta NB_TMP+1
        clc
        rts
d6:     lda NB_TMP+1
        bmi dov
        clc
        rts
dov:    sec
        rts
"""
RT_CODE, RT_LABELS = assemble_routines(ROUTINES, NB_CODE)
L_PATCH, L_LOOK, L_MUL, L_DIV = (RT_LABELS[n] for n in ('patch', 'look', 'mul', 'div'))
CODE0 = NB_CODE + len(RT_CODE)
# the temporaries the code uses (mul and div use T0-T9 themselves)
T_A, T_B, T_DIVR = NB_TMP, NB_TMP + 2, NB_TMP + 4
T_FREE = NB_TMP + 10        # expression temporaries from here (2 bytes each)


# ----------------------------------------------------------------------
# the program's statements

class Stmt:
    def __init__(self, start, end, rec):
        self.start, self.end, self.rec = start, end, rec
        self.native = False
        self.why = ''


class Compiler:
    def __init__(self, recs, prog):
        self.r0, self.code = recs[0], bytes(recs[1])
        self.r1size = len(recs[1])
        self.prog = prog
        self.syms = prog.syms
        self.line_index = dict(prog.line_index)
        self.stmts = []
        self.places = {}
        self.rec_starts = []
        self.uid = 0
        self.temp_top = T_FREE

    # --- the report (V785) ---
    def src_line(self, off):
        """the source line of the statement at off (record 1's offset)"""
        return next((ln.src for ln in self.prog.lines if ln.off <= off < ln.off + 7 + len(ln.toks)), 0)

    def what(self, s):
        """the statement's keyword (an assignment, a call)"""
        c = self.code[s.start]
        if c == T.T_VAR:
            return 'an assignment'
        if c == T.T_NAMEREF:
            return 'a call'
        if c == 0xFF:
            c = 0xFF00 | self.code[s.start + 1]
        k = T.KWINFO.get(c)
        return k['name'] if k else 'the statement'

    def reason(self, s):
        if s.why == 'interpreted':
            return 'not a statement the compiler takes'
        if s.why.startswith('operator '):
            return 'the operator %s (interpreted)' % s.why[9:]
        return WHY.get(s.why, s.why)

    # --- the token stream ---
    def b(self, at):
        return self.code[at]

    def w(self, at):
        return self.code[at] | self.code[at + 1] << 8

    def sw(self, at):
        v = self.w(at)
        return v - 0x10000 if v & 0x8000 else v

    def skip_tok(self, at):
        c = self.code[at]
        if c in (T.T_INTDEC, T.T_INTHEX, T.T_INTBIN, T.T_VAR, T.T_BLOCK):
            return at + 3
        if c == T.T_FLOAT:
            return at + 7 + self.code[at + 6]
        if c in (T.T_STRING, T.T_COMMENT, T.T_DATA):
            return at + 2 + self.code[at + 1]
        if c in (T.T_LINEREF, T.T_NAMEREF):
            return at + 6
        if c == 0xFF:
            return at + 2
        return at + 1

    def at_end(self, at):
        c = self.code[at]
        return c == 0 or c == ord(':') or c == TK_ELSE or c == 0x27

    def norm(self, o):
        """the place the interpreter's next comes to from offset o"""
        while True:
            c = self.code[o]
            if c == ord(':'):
                o += 1
                continue
            if c == 0:
                if self.code[o + 1] == 0:
                    return END
                o += 7
                continue
            return o

    def split(self):
        """the statements, in order (vbasic.py step's places)"""
        rec = 0
        while self.code[rec]:
            end_rec = rec + self.code[rec] - 1     # its $00
            o = rec + 6
            while True:
                while self.code[o] == ord(':'):
                    o += 1
                if o >= end_rec:
                    break
                start = o
                c = self.code[o]
                if c in (0x27, T.T_COMMENT):
                    o = end_rec
                elif c == TK_IF:
                    o = self.skip_tok(o)
                    if self.code[o] == T.T_BLOCK:
                        o += 3
                    depth = 0
                    while o < end_rec:
                        c = self.code[o]
                        if depth == 0 and c in (TK_THEN, TK_GOTO):
                            break
                        if c == ord('('):
                            depth += 1
                        elif c == ord(')'):
                            depth -= 1
                        o = self.skip_tok(o)
                    if o < end_rec:
                        thengo = self.code[o]
                        o += 1
                        if thengo == TK_GOTO or self.code[o] in (T.T_LINEREF,):
                            if self.code[o] in (T.T_LINEREF, T.T_NAMEREF):
                                o += 6
                elif c == TK_ELSE:
                    o = self.skip_tok(o)
                    if self.code[o] == T.T_BLOCK:
                        o += 3
                    if self.code[o] == T.T_LINEREF:
                        o += 6
                else:
                    depth = 0
                    while o < end_rec:
                        c = self.code[o]
                        if depth == 0 and (c in (ord(':'), TK_ELSE, 0x27)) and o != start:
                            break
                        if c == ord('('):
                            depth += 1
                        elif c == ord(')'):
                            depth -= 1
                        o = self.skip_tok(o)
                self.stmts.append(Stmt(start, o, rec))
            self.rec_starts.append(rec)
            rec = end_rec + 1
        for i, s in enumerate(self.stmts):
            self.places[s.start] = i

    # --- names ---
    def proc_at(self, off):
        for pr in self.prog.procs:
            if pr.start <= off <= pr.end:
                return pr
        return None

    def var(self, at, stmt):
        """the TAG_VAR at at: ('g', cell offset) a global integer, ('l', frame
        offset) a local one, ('c', value) a built-in constant; else NotNative"""
        slot = self.w(at + 1)
        if self.code[at + 3] == ord('('):
            raise NotNative('array or call')
        if slot & 0x8000:
            pr = self.proc_at(stmt.start)
            n = slot & 0x7FFF
            if pr is None or n >= len(pr.frame) or n >= 32:
                raise NotNative('local')
            sym, fl = pr.frame[n]
            if fl & (T.F_BYREF | T.F_ARRAY) or self.syms[sym].type != T.TY_INT:
                raise NotNative('local not an integer')
            return ('l', n * 8)
        s = self.syms[slot]
        if s.kind & T.K_BUILTIN:
            v = s.value
            return ('c', v - 0x10000 if v & 0x8000 else v)
        if s.kind & (T.K_ARRAY | T.K_SUB | T.K_FUNCTION | T.K_LABEL) or s.type != T.TY_INT:
            raise NotNative('not an integer variable')
        return ('g', slot * 8)

    # --- expressions (vbexpr.s eval: precedence climbing), integers only ---
    def expr(self, at, stmt, minp=1):
        left, at = self.unary(at, stmt)
        while True:
            c = self.code[at]
            p = BINPREC.get(c) if c != 0xFF else None
            if p is None or p < minp:
                return left, at
            op = OPNAME[c]
            if op in ('/', '^', 'SHL', 'SHR'):
                raise NotNative('operator ' + op)
            right, at = self.expr(at + 1, stmt, p + 1)
            left = ('bin', op, left, right)

    def unary(self, at, stmt):
        c = self.code[at]
        if c == ord('-'):
            e, at = self.expr(at + 1, stmt, 8)
            if e[0] == 'c' and e[1] != -32768:
                return ('c', -e[1]), at
            return ('neg', e), at
        if c == ord('+'):
            return self.expr(at + 1, stmt, 8)
        if c == TK_NOT:
            e, at = self.expr(at + 1, stmt, 4)
            return ('not', e), at
        return self.primary(at, stmt)

    def primary(self, at, stmt):
        c = self.code[at]
        if c in (T.T_INTDEC, T.T_INTHEX, T.T_INTBIN):
            return ('c', self.sw(at + 1)), at + 3
        if c == T.T_VAR:
            return self.var(at, stmt), at + 3
        if c == ord('('):
            e, at = self.expr(at + 1, stmt)
            if self.code[at] != ord(')'):
                raise NotNative('syntax')
            return e, at + 1
        raise NotNative('not an integer expression')

    # --- code ---
    def new(self, what='L'):
        self.uid += 1
        return '%s%d' % (what, self.uid)

    def op(self, m, mode=None, v=None, rel=None):
        if mode is None:
            self.out.append(('byte', [IMPLIED[m]]))
        else:
            self.out.append(('op', m, mode, v, rel))

    def br(self, m, lab):
        self.out.append(('br', m, lab))

    def lab(self, name):
        self.out.append(('lab', name))

    def temp(self):
        t = self.temp_top
        if t + 2 > NB_TMP + NTMP:
            raise NotNative('expression too complex')
        self.temp_top += 2
        return ('t', t)

    def lo(self, m, opnd):
        """m (lda, adc, ...) with an operand's low byte"""
        k, v = opnd
        if k == 'c':
            self.op(m, 'imm', v & 0xFF)
        elif k == 'g':
            self.op(m, 'abs', v, ('cell', 0))
        else:
            self.op(m, 'abs', v)

    def hi(self, m, opnd):
        k, v = opnd
        if k == 'c':
            self.op(m, 'imm', v >> 8 & 0xFF)
        elif k == 'g':
            self.op(m, 'abs', v + 1, ('cell', 0))
        else:
            self.op(m, 'abs', v + 1)

    def operand(self, e):
        """an expression as an operand: a constant, a global's cell, or a
        temporary it was worked out into"""
        if e[0] in ('c', 'g'):
            return e
        t = self.temp()
        self.gen(e, t)
        return t

    def gen(self, e, dst):
        """e into dst (a temporary, or ('g', cell) / ('l', offset): the
        statement's store, made only after every check)"""
        k = e[0]
        if k in ('c', 'g'):
            self.lo('lda', e)
            self.op('tax')
            self.hi('lda', e)
            return self.put(dst)
        if k == 'l':
            self.op('ldy', 'imm', e[1])
            self.op('jsr', 'abs', NB_JT + 3 * RT_LLD)
            self.op('stx', 'abs', T_A + 1)     # (a/x -> x low, a high)
            self.op('tax')
            self.op('lda', 'abs', T_A + 1)
            return self.put(dst)
        if k == 'neg':
            a = self.operand(e[1])
            self.op('lda', 'imm', 0)
            self.op('sec')
            self.lo('sbc', a)
            self.op('tax')
            self.op('lda', 'imm', 0)
            self.hi('sbc', a)
            self.br('bvs', self.bail)          # -(-32768): a float
            return self.put(dst)
        if k == 'not':
            a = self.operand(e[1])
            self.lo('lda', a)
            self.op('eor', 'imm', 0xFF)
            self.op('tax')
            self.hi('lda', a)
            self.op('eor', 'imm', 0xFF)
            return self.put(dst)
        op = e[1]
        if op in CMPS:
            t, f = self.new(), self.new()
            self.branch(e, True, t)
            self.op('ldx', 'imm', 0)
            self.op('txa')
            self.out.append(('jmpl', f))
            self.lab(t)
            self.op('ldx', 'imm', 0xFF)
            self.op('txa')
            self.lab(f)
            return self.put(dst)
        a = self.operand(e[2])
        if op == '*' and e[3] == ('c', 2):
            b = a
            op = '+'
        else:
            b = self.operand(e[3])
        if op in ('+', '-'):
            self.lo('lda', a)
            self.op('clc' if op == '+' else 'sec')
            self.lo('adc' if op == '+' else 'sbc', b)
            self.op('tax')
            self.hi('lda', a)
            self.hi('adc' if op == '+' else 'sbc', b)
            self.br('bvs', self.bail)
            return self.put(dst)
        if op in ('AND', 'OR', 'XOR'):
            m = {'AND': 'and', 'OR': 'ora', 'XOR': 'eor'}[op]
            self.lo('lda', a)
            self.lo(m, b)
            self.op('tax')
            self.hi('lda', a)
            self.hi(m, b)
            return self.put(dst)
        if op in ('*', '\\', 'MOD'):
            for src, to in ((a, T_A), (b, T_B)):
                self.lo('lda', src)
                self.op('sta', 'abs', to)
                self.hi('lda', src)
                self.op('sta', 'abs', to + 1)
            self.op('jsr', 'abs', L_MUL if op == '*' else L_DIV)
            self.br('bcs', self.bail)
            r = T_DIVR if op == 'MOD' else T_A
            self.op('ldx', 'abs', r)
            self.op('lda', 'abs', r + 1)
            return self.put(dst)
        raise NotNative('operator ' + op)

    def put(self, dst):
        """x low, a high -> dst"""
        k, v = dst
        if k == 'l':
            self.op('stx', 'abs', T_A)
            self.op('tax')
            self.op('lda', 'abs', T_A)
            self.op('ldy', 'imm', v)
            self.op('jsr', 'abs', NB_JT + 3 * RT_LST)
            return
        self.hi('sta', dst)
        self.lo('stx', dst)

    def boolean(self, e):
        if e[0] == 'bin' and e[1] in CMPS:
            return True
        if e[0] == 'bin' and e[1] in ('AND', 'OR'):
            return self.boolean(e[2]) and self.boolean(e[3])
        if e[0] == 'not':
            return self.boolean(e[1])
        return False

    def branch(self, e, sense, lab):
        """to lab when e's truth is sense, else on"""
        if e[0] == 'bin' and e[1] in CMPS:
            op = e[1]
            a = self.operand(e[2])
            b = self.operand(e[3])
            if op in ('=', '<>'):
                ne = self.new()
                eq_go = (op == '=') == sense
                self.lo('lda', a)
                self.lo('cmp', b)
                self.br('bne', lab if not eq_go else ne)
                self.hi('lda', a)
                self.hi('cmp', b)
                if eq_go:
                    self.br('beq', lab)
                    self.lab(ne)
                else:
                    self.br('bne', lab)
                return
            if op in ('>', '<='):           # b < a
                a, b = b, a
                op = '<' if op == '>' else '>='
            self.lo('lda', a)
            self.lo('cmp', b)
            self.hi('lda', a)
            self.hi('sbc', b)
            skip = self.new()
            self.br('bvc', skip)
            self.op('eor', 'imm', 0x80)
            self.lab(skip)
            lt_go = (op == '<') == sense
            self.br('bmi' if lt_go else 'bpl', lab)
            return
        if e[0] == 'bin' and e[1] in ('AND', 'OR') and self.boolean(e):
            if (e[1] == 'AND') != sense:
                # AND false / OR true: either side
                self.branch(e[2], sense, lab)
                self.branch(e[3], sense, lab)
            else:
                skip = self.new()
                self.branch(e[2], not sense, skip)
                self.branch(e[3], sense, lab)
                self.lab(skip)
            return
        if e[0] == 'not' and self.boolean(e[1]):
            self.branch(e[1], not sense, lab)
            return
        a = self.operand(e)
        self.lo('lda', a)
        self.hi('ora', a)
        self.br('bne' if sense else 'beq', lab)

    # --- statements ---
    def place_of(self, off):
        """(the address in its bank, the bank's number from the program's
        first) of an offset, as the interpreter's next comes to it: in the
        bank of its line record's start (a record crossing into the next
        bank's first 256 bytes is read there, vb.inc PSTRIDE)"""
        import bisect
        rec = self.rec_starts[bisect.bisect_right(self.rec_starts, off) - 1]
        k = rec // PSTRIDE
        return BANK + off - k * PSTRIDE, k

    def place_bytes(self, off):
        a, k = self.place_of(off)
        return [a & 0xFF, a >> 8, k]

    def prologue(self, s):
        addr, k = self.place_of(s.start)
        skip = self.new()
        self.op('dec', 'abs', RT_SCOUNT, ('rt', 0))
        self.br('bne', skip)
        self.op('ldx', 'imm', addr & 0xFF)
        self.op('ldy', 'imm', addr >> 8)
        self.op('lda', 'imm', k)
        self.op('jsr', 'abs', NB_JT + 3 * RT_PRO)
        self.lab(skip)

    def goto(self, p):
        """on at place p (normalized)"""
        if p == END:
            raw = self.r1size - 2
            self.op('lda', 'imm', raw & 0xFF)
            self.op('ldx', 'imm', raw >> 8)
            self.op('jmp', 'abs', NB_JT + 3 * RT_GOTO)
        elif p in self.places:
            self.out.append(('jmpl', 'P%d' % p))
        else:
            self.op('lda', 'imm', p & 0xFF)
            self.op('ldx', 'imm', p >> 8)
            self.op('jmp', 'abs', NB_JT + 3 * RT_GOTO)

    def stmt_end(self, off):
        """the place after the statement at off"""
        return self.norm(self.stmts[self.places[off]].end) if off in self.places else None

    def hint(self, s):
        """where the interpreter is likely to go after s, but for the place
        after it (c_interp's other place: the hook finds its code at once)"""
        at = s.start
        c = self.code[at]
        try:
            if c == TK_NEXT and self.code[at + 1] == T.T_BLOCK and self.w(at + 2):
                return self.stmt_end(self.w(at + 2))
            if c == TK_FOR:
                nx = self.w(at + 2)
                return self.stmt_end(nx) if nx else None
            if c == TK_WHILE:
                return self.norm(self.w(at + 2) + 4)
            if c in (TK_WEND, TK_LOOP):
                return self.w(at + 2)
            if c == TK_UNTIL:
                return self.norm(self.w(at + 2) + 4)
            if c == TK_DO:
                return self.stmt_end(self.w(at + 2))
            if c in (TK_GOSUB, TK_GOTO):
                return self.line_target(at + 1)
            if c == TK_IF:
                t = self.w(at + 2)
                k = self.code[t]
                if k == TK_ELSE:
                    return self.line_target(t + 4) if self.code[t + 4] == T.T_LINEREF else self.norm(t + 4)
                if k == TK_ENDIF:
                    return self.norm(t + 1)
                if k == 0:
                    # IF ... THEN 300 / GOTO 300 (a loop's test): the target
                    # (only a hint: a wrong one costs the slow look)
                    if self.code[t - 6] == T.T_LINEREF and self.code[t - 7] in (TK_THEN, TK_GOTO):
                        return self.line_target(t - 6)
                    return self.norm(t)
                return None
            if c in (TK_CALL, T.T_NAMEREF):
                if c == TK_CALL:
                    at += 1
                sym = self.w(at + 1)
                for pr in self.prog.procs:
                    if pr.sym == sym:
                        return self.stmt_end(pr.start)
                return None
            if c in (TK_SUB, TK_FUNCTION):
                for pr in self.prog.procs:
                    if pr.start == at:
                        return self.stmt_end(pr.end)
        except NotNative:
            return None
        return None

    def stub(self, s, alt=None):
        """the statement handed to the interpreter; after it, on at the place
        after it (its code follows), or alt"""
        nxt = self.norm(s.end)
        if alt is None:
            alt = self.hint(s)
        self.op('jsr', 'abs', NB_JT + 3 * RT_INTERP)
        self.out.append(('byte', self.place_bytes(s.start)))
        known = nxt != END and nxt in self.places
        self.out.append(('byte', self.place_bytes(nxt) if known else [0, 0, 0]))
        if alt is not None and alt != END and alt in self.places:
            self.out.append(('byte', self.place_bytes(alt)))
            self.out.append(('nat', 'P%d' % alt))
        else:
            self.out.append(('byte', [0, 0, 0, 0, 0]))
        if known:
            self.out.append(('fall', 'P%d' % nxt))

    def line_target(self, at):
        """the place a TAG_LINEREF / TAG_NAMEREF at at goes to"""
        c = self.code[at]
        if c == T.T_LINEREF:
            n = self.w(at + 1)
            if n not in self.line_index:
                raise NotNative('undefined line')
            return self.norm(self.line_index[n] + 6)
        if c == T.T_NAMEREF:
            s = self.syms[self.w(at + 1)]
            if not s.kind & T.K_LABEL:
                raise NotNative('not a label')
            return self.norm(s.target + 6)
        raise NotNative('syntax')

    def if_false(self, target, chain):
        """the IF or ELSEIF was false: on at its partner (vbasic.py if_false)"""
        c = self.code[target]
        if c == TK_ELSEIF:
            if target in chain:
                raise NotNative('loop')
            chain.add(target)
            nxt = self.w(target + 2)
            e, at = self.expr(target + 4, self.cur)
            if self.code[at] != TK_THEN:
                raise NotNative('syntax')
            f = self.new()
            self.branch(e, False, f)
            self.goto(self.norm(at + 1))
            self.lab(f)
            self.if_false(nxt, chain)
        elif c == TK_ELSE:
            at = target + 4
            if self.code[at] == T.T_LINEREF:
                self.goto(self.line_target(at))
            else:
                self.goto(self.norm(at))
        elif c == TK_ENDIF:
            self.goto(self.norm(target + 1))
        else:
            self.goto(self.norm(target))

    def to_end_if(self, target):
        while self.code[target] in (TK_ELSEIF, TK_ELSE):
            target = self.w(target + 2)
        if self.code[target] == TK_ENDIF:
            return self.norm(target + 1)
        return self.norm(target)

    def cond(self, at, s, endok=True):
        e, at = self.expr(at, s)
        if endok and not self.at_end(at):
            raise NotNative('syntax')
        return e, at

    def statement(self, s):
        """s's native code into self.out (NotNative: none)"""
        at = s.start
        c = self.code[at]
        nxt = self.norm(s.end)
        if c in (0x27, T.T_COMMENT) or c in NOCODE:
            if c == TK_ENDIF and not self.at_end(at + 1):
                raise NotNative('syntax')
            if c == TK_REPEAT and (self.code[at + 1] != T.T_BLOCK or not self.at_end(at + 4)):
                raise NotNative('syntax')
            return 'none'
        if c == T.T_NAMEREF:
            sym = self.syms[self.w(at + 1)]
            if sym.kind & T.K_LABEL and self.code[at + 6] == ord(':'):
                return 'none'
            raise NotNative('call')
        if c == TK_LET:
            at += 1
            c = self.code[at]
            if c != T.T_VAR:
                raise NotNative('syntax')
        if c == T.T_VAR:
            dst = self.var(at, s)
            if dst[0] == 'c' or self.code[at + 3] != ord('='):
                raise NotNative('not an assignment')
            e, at = self.cond(at + 4, s)
            self.prologue(s)
            self.gen(e, dst)
            self.goto(nxt)
            return 'bail'
        if c == TK_IF:
            target = self.w(at + 2)
            e, at = self.expr(at + 4, s)
            how = self.code[at]
            if how not in (TK_THEN, TK_GOTO):
                raise NotNative('syntax')
            self.prologue(s)
            f = self.new()
            self.branch(e, False, f)
            at += 1
            if how == TK_GOTO or self.code[at] == T.T_LINEREF:
                self.goto(self.line_target(at))
            else:
                self.goto(self.norm(at))
            self.lab(f)
            self.if_false(target, set())
            return 'bail'
        if c in (TK_ELSE, TK_ELSEIF):
            self.goto(self.to_end_if(self.w(at + 2)))
            return 'none2'
        if c == TK_GOTO:
            if self.code[at + 1] not in (T.T_LINEREF, T.T_NAMEREF) or not self.at_end(at + 7):
                raise NotNative('syntax')
            p = self.line_target(at + 1)
            self.prologue(s)
            self.goto(p)
            return 'ok'
        if c == TK_WHILE:
            wend = self.w(at + 2)
            e, at = self.cond(at + 4, s)
            self.prologue(s)
            self.branch(e, False, self.bail)
            self.goto(nxt)
            s.alt = self.norm(wend + 4)
            return 'bail'
        if c == TK_WEND:
            if not self.at_end(at + 4):
                raise NotNative('syntax')
            w = self.w(at + 2)
            if w not in self.places:
                raise NotNative('WHILE')
            self.goto(w)
            return 'none2'
        if c == TK_UNTIL:
            rep = self.w(at + 2)
            e, at = self.cond(at + 4, s)
            self.prologue(s)
            done = self.new()
            self.branch(e, True, done)
            self.goto(self.norm(rep + 4))
            self.lab(done)
            self.goto(nxt)
            return 'bail'
        if c == TK_NEXT:
            # NEXT [v] of a FOR whose loop the NEXT cache holds (vbnat.s c_next)
            if self.code[at + 1] != T.T_BLOCK:
                raise NotNative('syntax')
            fo = self.w(at + 2)
            at += 4
            if not fo or fo not in self.places or self.code[fo + 4] != T.T_VAR:
                raise NotNative('NEXT')
            if self.var(fo + 4, self.stmts[self.places[fo]])[0] == 'c':
                raise NotNative('NEXT')     # (a float loop: c_next would hand it over every time)
            if self.code[at] == T.T_VAR:
                if self.code[at + 1:at + 3] != self.code[fo + 5:fo + 7]:
                    raise NotNative('NEXT of another variable')
                at += 3
            if not self.at_end(at):
                raise NotNative('NEXT of more variables')
            body = self.stmt_end(fo)
            self.prologue(s)
            self.op('lda', 'imm', fo & 0xFF)
            self.op('ldx', 'imm', fo >> 8)
            self.op('jsr', 'abs', NB_JT + 3 * RT_NEXT)
            done = self.new()
            self.op('cmp', 'imm', 1)
            self.br('beq', done)
            self.br('bcs', self.bail)
            self.goto(body)
            self.lab(done)
            self.goto(nxt)
            return 'bail'
        if c in (TK_DO, TK_LOOP):
            target = self.w(at + 2)
            at += 4
            kind = self.code[at]
            e = None
            if kind in (TK_WHILE, TK_UNTIL):
                e, at = self.cond(at + 1, s)
            elif not self.at_end(at):
                raise NotNative('syntax')
            if c == TK_DO:
                self.prologue(s)
                if e is not None:
                    self.branch(e, kind == TK_UNTIL, self.bail)
                    if target in self.places:     # (not on: past the LOOP statement)
                        s.alt = self.norm(self.stmts[self.places[target]].end)
                self.goto(nxt)
                return 'bail' if e is not None else 'ok'
            if target not in self.places:
                raise NotNative('DO')
            self.prologue(s)
            if e is None:
                self.goto(target)
                return 'ok'
            skip = self.new()
            self.branch(e, kind != TK_WHILE, skip)
            self.goto(target)
            self.lab(skip)
            self.goto(nxt)
            return 'bail'
        raise NotNative('interpreted')

    def compile(self):
        if TK_TRON in self.code_tokens():
            return None
        self.split()
        chunks = []
        for i, s in enumerate(self.stmts):
            self.cur = s
            s.alt = None
            self.out = []
            self.temp_top = T_FREE
            self.bail = self.new('B')
            try:
                how = self.statement(s)
                s.native = True
            except NotNative as e:
                s.why = str(e)
                self.out = []
                how = 'stub'
            s.how = how
            body = self.out
            self.out = [('lab', 'P%d' % s.start)]
            if how == 'stub':
                self.stub(s)
            elif how == 'none':
                self.goto(self.norm(s.end))
                if self.out[-1][0] == 'jmpl':
                    self.out[-1] = ('fall', self.out[-1][1])
            else:
                self.out += body
            if how == 'bail':
                self.lab(self.bail)
                self.stub(s, s.alt)
            chunks.append(self.out)
        end = [('lab', 'END')]
        self.out = end
        self.goto(END)
        chunks.append(end)
        return chunks

    def code_tokens(self):
        """the first bytes of the tokens (TRON's check)"""
        toks = set()
        rec = 0
        while self.code[rec]:
            o, e = rec + 6, rec + self.code[rec] - 1
            while o < e:
                toks.add(self.code[o])
                o = self.skip_tok(o)
            rec = e + 1
        return toks


# ----------------------------------------------------------------------
# layout: the chunks into banks

def item_size(it, far, longbr, key):
    k = it[0]
    if k == 'lab' or k == 'fall':
        return 0
    if k == 'op':
        return SIZE[it[2]]
    if k == 'br':
        return 5 if key in longbr else 2
    if k == 'jmpl':
        return 7 if key in far else 3
    if k == 'byte':
        return len(it[1])
    return 2          # word, nat


def layout(chunks):
    """chunks -> (each item's (bank, address), labels, banks' ends)"""
    far, longbr, drop = set(), set(), set()
    while True:
        labels, where = {}, {}
        bank, pc = 0, CODE0
        nmap, nrel = 0, NJT
        bank_end = []
        for ci, ch in enumerate(chunks):
            size = sum(item_size(it, far, longbr, (ci, ii)) for ii, it in enumerate(ch)
                       if (ci, ii) not in drop)
            places = sum(1 for it in ch if it[0] == 'lab' and it[1].startswith('P'))
            rels = sum(1 for it in ch if it[0] == 'op' and it[4])
            if pc + size + 7 + 4 * (nmap + places) + 2 * (nrel + rels) > BANK_END:
                bank_end.append(pc)
                bank += 1
                pc = CODE0
                nmap, nrel = 0, NJT
                if pc + size + 7 + 4 * places + 2 * (NJT + rels) > BANK_END:
                    raise T.VBError('a statement too big for a bank')
            nmap += places
            nrel += rels
            for ii, it in enumerate(ch):
                where[(ci, ii)] = (bank, pc)
                if (ci, ii) in drop:
                    continue
                if it[0] == 'lab':
                    labels[it[1]] = (bank, pc)
                pc += item_size(it, far, longbr, (ci, ii))
        bank_end.append(pc)
        changed = False
        for ci, ch in enumerate(chunks):
            for ii, it in enumerate(ch):
                key = (ci, ii)
                if it[0] == 'jmpl' and key not in far:
                    if labels[it[1]][0] != where[key][0]:
                        far.add(key)
                        changed = True
                elif it[0] == 'br' and key not in longbr:
                    tb, ta = labels[it[2]]
                    b, a = where[key]
                    assert tb == b, 'a branch out of its chunk'
                    if not -128 <= ta - (a + 2) <= 127:
                        longbr.add(key)
                        changed = True
                elif it[0] == 'fall' and key not in drop:
                    # a fall into the next chunk: nothing if it starts with that label
                    pass
        if not changed:
            return labels, where, bank_end, far, longbr
        if len(bank_end) > MAXBANKS:
            raise T.VBError('the compiled program is too big (%d banks)' % len(bank_end))


def empty(ch):
    return all(it[0] in ('lab', 'fall') for it in ch)


def resolve_falls(chunks):
    """a 'fall' (on at a place) is nothing when the code after it starts
    with that place's label (the chunks after it with no code merge into
    the next one's head), else a jmpl; a chunk of labels whose fall is not
    the next becomes a jump of its own"""
    changed = True
    while changed:
        changed = False
        for ci in range(len(chunks) - 1, -1, -1):
            ch = chunks[ci]
            for ii, it in enumerate(ch):
                if it[0] != 'fall':
                    continue
                heads = set()
                for nxt in chunks[ci + 1:]:
                    lead = True
                    for x in nxt:
                        if x[0] == 'lab' and lead:
                            heads.add(x[1])
                        elif x[0] != 'fall':
                            lead = False
                    if not empty(nxt):
                        break
                if it[1] not in heads:
                    ch[ii] = ('jmpl', it[1])
                    changed = True


def merge_empty(chunks):
    """chunks with nothing but labels go into the next one's head"""
    out, pend = [], []
    for ch in chunks:
        if empty(ch):
            pend += [it for it in ch if it[0] == 'lab']
            continue
        out.append(pend + ch)
        pend = []
    if pend:
        out[-1:] = [pend + out[-1]] if out else [pend]
    return out


def emit(chunks, r0size, r1size, sizes):
    resolve_falls(chunks)
    chunks = merge_empty(chunks)
    labels, where, bank_end, far, longbr = layout(chunks)
    nb = len(bank_end)
    images = [bytearray(BANK_END - BANK) for _ in range(nb)]
    rels = [[] for _ in range(nb)]
    maps = [[] for _ in range(nb)]

    def put(b, a, data):
        images[b][a - BANK:a - BANK + len(data)] = bytes(data)

    def natword(lab):
        b, a = labels[lab]
        return b << 13 | (a - BANK)

    for ci, ch in enumerate(chunks):
        for ii, it in enumerate(ch):
            key = (ci, ii)
            b, a = where[key]
            k = it[0]
            if k == 'lab':
                if it[1].startswith('P'):
                    maps[b].append((int(it[1][1:]), a))
            elif k == 'op':
                m, mode, v, rel = it[1], it[2], it[3], it[4]
                if isinstance(v, tuple):
                    t = labels[v[1]][1]
                    v = t & 0xFF if v[0] == '<' else t >> 8 if v[0] == '>' else t
                opc = OPS[m][mode]
                if SIZE[mode] == 2:
                    put(b, a, [opc, v & 0xFF])
                else:
                    put(b, a, [opc, v & 0xFF, v >> 8 & 0xFF])
                if rel:
                    rels[b].append(((0 if rel[0] == 'cell' else 1) << 13) | (a + 1 - BANK))
            elif k == 'br':
                tb, ta = labels[it[2]]
                if key in longbr:
                    put(b, a, [BRANCH[INVERT[it[1]]], 3, 0x4C, ta & 0xFF, ta >> 8])
                else:
                    put(b, a, [BRANCH[it[1]], (ta - (a + 2)) & 0xFF])
            elif k == 'jmpl':
                tb, ta = labels[it[1]]
                if key in far:
                    w = natword(it[1])
                    j = NB_JT + 3 * RT_FAR
                    put(b, a, [0xA9, w & 0xFF, 0xA2, w >> 8, 0x4C, j & 0xFF, j >> 8])
                else:
                    put(b, a, [0x4C, ta & 0xFF, ta >> 8])
            elif k == 'byte':
                put(b, a, it[1])
            elif k == 'word':
                put(b, a, [it[1] & 0xFF, it[1] >> 8])
            elif k == 'nat':
                w = natword(it[1])
                put(b, a, [w & 0xFF, w >> 8])
    # each bank's end: on into the next bank's first chunk
    firsts = {}
    for ci, ch in enumerate(chunks):
        b = where[(ci, 0)][0]
        firsts.setdefault(b, ci)
    out = bytearray()
    first_place = []
    for b in range(nb):
        img = images[b]
        pc = bank_end[b]
        if b + 1 < nb:
            ci = firsts[b + 1]
            nb_, na = where[(ci, 0)]
            w = (b + 1) << 13 | (na - BANK)
            j = NB_JT + 3 * RT_FAR
            img[pc - BANK:pc - BANK + 7] = bytes([0xA9, w & 0xFF, 0xA2, w >> 8, 0x4C, j & 0xFF, j >> 8])
            pc += 7
        # the jump table, the fields, the routines
        img[0:3] = bytes([0x4C, L_PATCH & 0xFF, L_PATCH >> 8])
        img[3:6] = bytes([0x4C, L_LOOK & 0xFF, L_LOOK >> 8])
        for k in range(NJT):
            at = NB_JT + 3 * k - BANK
            img[at:at + 3] = bytes([0x4C, k, 0])
            rels[b].append(1 << 13 | (at + 1))
        img[NB_CODE - BANK:NB_CODE - BANK + len(RT_CODE)] = RT_CODE
        m = sorted(maps[b])
        mp = pc
        for off, a in m:
            img[pc - BANK:pc - BANK + 4] = bytes([off & 0xFF, off >> 8, a & 0xFF, a >> 8])
            pc += 4
        rp = pc
        for r in sorted(rels[b]):
            img[pc - BANK:pc - BANK + 2] = bytes([r & 0xFF, r >> 8])
            pc += 2
        assert pc <= BANK_END, 'bank %d overflows' % b
        for at, v in ((NB_MAP, mp), (NB_MAP + 2, len(m)), (NB_REL, rp), (NB_REL + 2, len(rels[b]))):
            img[at - BANK:at - BANK + 2] = bytes([v & 0xFF, v >> 8])
        first_place.append(m[0][0] if m else 0xFFFF)
        used = pc - BANK
        if b + 1 < nb:
            out += img
        else:
            out += img[:used]
    hdr = bytearray(48)
    hdr[0:4] = b'VBNC'
    hdr[4] = FORM
    hdr[5] = NRT
    hdr[6] = nb
    hdr[8:10] = r1size.to_bytes(2, 'little')
    hdr[10:12] = r0size.to_bytes(2, 'little')
    for i, f in enumerate(first_place):
        hdr[16 + 2 * i:18 + 2 * i] = f.to_bytes(2, 'little')
    for i in range(len(first_place), 8):
        hdr[16 + 2 * i:18 + 2 * i] = b'\xff\xff'
    out[NB_HDR - BANK:NB_HDR - BANK + 48] = hdr
    if len(out) > 0xFFFF:
        raise T.VBError('the compiled program is too big (%d bytes of code)' % len(out))
    return bytes(out)


def compile_program(recs, prog=None, report=None):
    """record 4 for a program's four records (b'' when it cannot be
    compiled: TRON, or nothing in it would run natively); report: a list the statements' fates go to"""
    if prog is None:
        prog = T.decode_records(recs)
    c = Compiler(recs, prog)
    chunks = c.compile()
    if chunks is None:
        if report is not None:
            report.append('not compiled: the program uses TRON (it runs interpreted)')
        return b''
    if not any(getattr(s, 'how', '') == 'bail' for s in c.stmts):
        # nothing worked out natively (no assignment, test or NEXT; jumps alone):
        # the hook's look at every statement would cost time for nothing
        if report is not None:
            report.append('not compiled: no statement would run natively (it runs interpreted)')
        return b''
    data = emit(chunks, len(recs[0]), len(recs[1]), [len(r) for r in recs])
    if report is not None:
        n = len(c.stmts)
        nat = sum(1 for s in c.stmts if s.native)
        nb = data[NB_HDR - BANK + 6]
        report.append('%d statements: %d native, %d interpreted; %d bytes of code in %d bank%s'
                      % (n, nat, n - nat, len(data), nb, '' if nb == 1 else 's'))
        report.append('(compiled: integer assignments, IF, GOTO, WHILE, REPEAT, DO and NEXT; the rest is interpreted)')
        for s in c.stmts:
            if not s.native:
                report.append((c.src_line(s.start), '%s interpreted: %s' % (c.what(s), c.reason(s))))
    return data


# (V785) the report's reasons: NotNative's words for a person
WHY = {
    'array or call': 'an array or a function call in it',
    'local': 'a local variable the compiler cannot place',
    'local not an integer': 'a local variable that is not an integer (only integers are compiled)',
    'not an integer variable': 'a float or string variable (only integers are compiled)',
    'not an integer expression': 'a float or string value (only integer expressions are compiled)',
    'expression too complex': 'the expression is too complex for the compiler',
    'syntax': 'a form of the statement the compiler does not take',
    'undefined line': 'a jump to a line number that is not there',
    'not a label': 'a jump to a name that is not a label',
    'loop': 'an ELSEIF chain that comes back to itself',
    'call': 'a SUB call (calls are interpreted)',
    'not an assignment': 'not an assignment to an integer variable',
    'WHILE': 'its WHILE is interpreted',
    'NEXT': 'its FOR is interpreted (a float loop, or one the compiler did not take)',
    'DO': 'its DO is interpreted',
    'NEXT of another variable': 'NEXT names another variable than its FOR',
    'NEXT of more variables': 'NEXT of more than one variable',
}


def main(rest, opts):
    """vbasic.py compile FILE.bas -o OUT.cvt [--report]"""
    if '-o' not in opts or len(rest) != 1:
        print('compile: FILE.bas -o OUT.cvt [--report]', file=sys.stderr)
        return 2
    src = rest[0]
    prog = T.check_text(open(src, 'rb').read())
    if prog.errors:
        for s, m in prog.errors:
            print('%s:%d: %s' % (src, s, m), file=sys.stderr)
        return 1
    recs = T.encode(prog)
    rep = []
    try:
        recs.append(compile_program(recs, prog, rep))
    except T.VBError as e:
        print('%s: %s' % (src, e), file=sys.stderr)
        return 1
    name = os.path.basename(opts['-o'])
    if name.lower().endswith('.cvt'):
        name = name[:-4]
    name = name[:16]
    open(opts['-o'], 'wb').write(T.write_document(name, recs))
    if opts.get('--report'):
        for r in rep:                   # (V785: file:line as check gives them)
            print('%s:%d: %s' % ((src,) + r) if isinstance(r, tuple) else r)
    return 0


if __name__ == '__main__':
    print(__doc__, file=sys.stderr)
    sys.exit(2)

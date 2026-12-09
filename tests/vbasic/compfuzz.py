#!/usr/bin/env python3
"""Random VeraBASIC programs for the compiler's gate (tools/gate_vb_compile.sh,
DECISIONS V760-V769): integer work the compiler makes native (assignments,
the operators, IF/ELSEIF/ELSE, WHILE, REPEAT, DO, FOR/NEXT, a SUB's integer
locals and parameters) mixed with what it hands to the interpreter (/, ^,
floats, TRY, PRINT, CALL), values near the integers' ends (overflow,
division by zero). Every loop is bounded by a counter nothing else assigns,
so each program ends.

usage: compfuzz.py SEED [-o FILE]

MIT licence (LICENSE).
"""
import random
import sys

GLOBALS = ['ga%', 'gb%', 'gc%', 'gd%', 'kx', 'ky']       # kx, ky: DEFINT K
LOCALS = ['p%', 'q%', 't%', 'u%']
BIG = [32767, -32768, 32766, -32767, 16384, 255, 256, 181, 182, 0, 1, -1, 2, 3, 7, 100, 1000]
BIN = ['+', '-', '*', '\\', 'MOD', 'AND', 'OR', 'XOR', '+', '-', '*']
CMP = ['=', '<>', '<', '>', '<=', '>=']


class Gen:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []
        self.loopvar = 0

    def const(self):
        r = self.r
        return str(r.choice(BIG) if r.random() < 0.4 else r.randint(-50, 50))

    def atom(self, vs):
        r = self.r
        k = r.random()
        if k < 0.55:
            return r.choice(vs)
        if k < 0.9:
            c = self.const()
            return '(%s)' % c if c.startswith('-') else c
        return r.choice(['TRUE', 'FALSE'])

    def expr(self, vs, d=0):
        r = self.r
        if d > 2 or r.random() < 0.3:
            return self.atom(vs)
        k = r.random()
        if k < 0.6:
            return '%s %s %s' % (self.expr(vs, d + 1), r.choice(BIN), self.expr(vs, d + 1))
        if k < 0.7:
            return '-' + self.atom(vs)
        if k < 0.78:
            return 'NOT ' + self.atom(vs)
        if k < 0.84:          # handed to the interpreter: a float in the middle
            return 'INT(%s / %s)' % (self.atom(vs), r.choice(['3', '2.5', '7']))
        if k < 0.88:
            return '%s ^ 2' % self.atom(vs)
        return '(%s)' % self.expr(vs, d + 1)

    def cond(self, vs):
        r = self.r
        c = '%s %s %s' % (self.expr(vs, 2), r.choice(CMP), self.expr(vs, 2))
        if r.random() < 0.3:
            c = '(%s) %s (%s %s %s)' % (c, r.choice(['AND', 'OR']), self.atom(vs), r.choice(CMP), self.atom(vs))
        elif r.random() < 0.1:
            c = self.expr(vs, 1)
        return c

    def out(self, ind, s):
        self.lines.append('  ' * ind + s)

    def assign(self, ind, vs, targets):
        v = self.r.choice(targets)
        s = '%s = %s' % (v, self.expr(vs))
        if self.r.random() < 0.7:
            self.out(ind, 'TRY')
            self.out(ind + 1, s)
            self.out(ind, 'CATCH')
            self.out(ind + 1, 'PRINT "E"; ERR; %s' % v)
            self.out(ind, 'END TRY')
        else:
            self.out(ind, s)

    def block(self, ind, vs, targets, d, n=None):
        for _ in range(n or self.r.randint(1, 3)):
            self.stmt(ind, vs, targets, d)

    def counter(self):
        self.loopvar += 1
        return 'w%d%%' % self.loopvar

    def stmt(self, ind, vs, targets, d):
        r = self.r
        k = r.random()
        if d >= 3 or k < 0.35:
            self.assign(ind, vs, targets)
            return
        if k < 0.42:
            self.out(ind, 'PRINT %s' % '; '.join(r.sample(vs, 2)))
        elif k < 0.52:
            self.out(ind, 'IF %s THEN %s = %s' % (self.cond(vs), r.choice(targets), self.expr(vs, 1)))
        elif k < 0.64:
            self.out(ind, 'IF %s THEN' % self.cond(vs))
            self.block(ind + 1, vs, targets, d + 1)
            for _ in range(r.randint(0, 2)):
                self.out(ind, 'ELSEIF %s THEN' % self.cond(vs))
                self.block(ind + 1, vs, targets, d + 1)
            if r.random() < 0.5:
                self.out(ind, 'ELSE')
                self.block(ind + 1, vs, targets, d + 1)
            self.out(ind, 'END IF')
        elif k < 0.72:
            c = self.counter()
            self.out(ind, '%s = 0' % c)
            self.out(ind, 'WHILE %s < %d AND (%s)' % (c, r.randint(1, 5), self.cond(vs)))
            self.block(ind + 1, vs, targets, d + 1)
            self.out(ind + 1, '%s = %s + 1' % (c, c))
            self.out(ind, 'WEND')
        elif k < 0.79:
            c = self.counter()
            self.out(ind, '%s = 0' % c)
            self.out(ind, 'REPEAT')
            self.block(ind + 1, vs, targets, d + 1)
            self.out(ind + 1, '%s = %s + 1' % (c, c))
            self.out(ind, 'UNTIL %s >= %d OR (%s)' % (c, r.randint(1, 5), self.cond(vs)))
        elif k < 0.86:
            c = self.counter()
            self.out(ind, '%s = 0' % c)
            if r.random() < 0.5:
                self.out(ind, 'DO WHILE %s < %d' % (c, r.randint(0, 4)))
                self.block(ind + 1, vs, targets, d + 1)
                self.out(ind + 1, '%s = %s + 1' % (c, c))
                self.out(ind, 'LOOP')
            else:
                self.out(ind, 'DO')
                self.block(ind + 1, vs, targets, d + 1)
                self.out(ind + 1, '%s = %s + 1' % (c, c))
                self.out(ind, 'LOOP UNTIL %s >= %d' % (c, r.randint(1, 4)))
        elif k < 0.94:
            c = self.counter()
            a, b = r.randint(-3, 3), r.randint(-3, 3)
            step = r.choice(['', '', ' STEP 2', ' STEP -1'])
            if step == ' STEP -1':
                a, b = max(a, b), min(a, b)
            elif b < a:
                a, b = b, a
            self.out(ind, 'FOR %s = %d TO %d%s' % (c, a, b, step))
            self.block(ind + 1, vs + [c], targets, d + 1)
            self.out(ind, 'NEXT' if r.random() < 0.5 else 'NEXT %s' % c)
        elif targets is GLOBALS:
            self.out(ind, 'Work %s, %s' % (self.expr(vs, 2), self.expr(vs, 2)))
        else:
            self.assign(ind, vs, targets)

    def program(self):
        r = self.r
        self.out(0, "' compfuzz")
        self.out(0, 'DEFINT K')
        for v in GLOBALS:
            self.out(0, '%s = %s' % (v, self.const()))
        self.out(0, 'x = 1.5')
        for _ in range(r.randint(4, 8)):
            self.stmt(0, GLOBALS + ['x'] if r.random() < 0.1 else GLOBALS, GLOBALS, 0)
            self.out(0, 'PRINT %s' % '; '.join(GLOBALS))
        self.out(0, 'END')
        self.out(0, 'SUB Work(p%, q%)')
        self.out(1, 'LOCAL t%, u%')
        self.out(1, 't% = p% \\ 3: u% = q%')
        save = self.lines
        self.lines = []
        self.block(1, LOCALS + ['ga%', 'kx'], LOCALS + ['gb%'], 1, r.randint(2, 4))
        body, self.lines = self.lines, save
        self.lines += body
        self.out(1, 'PRINT "W"; p%; q%; t%; u%')
        self.out(0, 'END SUB')
        return '\n'.join(self.lines) + '\n'


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__, file=sys.stderr)
        return 2
    text = Gen(int(a[0])).program()
    if '-o' in a:
        with open(a[a.index('-o') + 1], 'w') as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == '__main__':
    sys.exit(main())

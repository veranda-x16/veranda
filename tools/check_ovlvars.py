#!/usr/bin/env python3
"""Overlays that use another overlay's variables (DECISIONS V260).

    check_ovlvars.py [--sdk DIR] [--out DIR] [app ...]   build and check
    check_ovlvars.py --dbg FILE [--src DIR]               check a link's debug file
                                                          (its names relative to DIR)

A program with banked overlays (sdk/cfg/app-c-ovl.cfg) has each overlay n
at $A000 of a RAM bank of its own: its code in OVERLAYn, its variables
and constants in OVLnBSS, OVLnDATA and OVLnRO. Only that bank holds them,
so code running in another overlay m (its own bank at $A000) that reads
or writes one of them reaches overlay m's bytes at that address instead:
MIDI Player's vis_x (overlay 6's, set by overlay 1: a byte of overlay
1's code changed at each click), Veranda Composer's f_ok (overlay 6's,
read by overlay 1) found this way. And a pointer to overlay n's
constants (a string literal there) stored in a variable that another
overlay's code reads points at that overlay's bytes when it is read
(Composer's dlg_title = "..." in overlay 6, read by the file box in
overlay 5).

The check: each program built (its Makefile, against the SDK, into
--out) with cl65's debug information (a cl65 in front of the real one
adds -g and, to the link, --dbgfile); then, from the debug file, every
symbol defined in an OVLnBSS, OVLnDATA or OVLnRO segment (C's globals and
statics, assembly's labels) and every line that refers to it (in its own
module, or through an import elsewhere): a reference from a segment of
another overlay m (OVERLAYm, OVLm...) is reported. Main RAM's code may
use them (it runs with whichever overlay mapped that called it). And in
the C sources, the pragmas followed: a store "g = "literal";" or
"g = name;" (name in OVLnRO) in overlay n's code whose literals go to
OVLnRO, of a variable g (or a member, an element of it) that code of
another overlay refers to.

A line that does so on purpose (it maps the right bank around the access,
or copies with BankCopy from that bank) carries "ovl-ok" in a comment.
Exit 1 when anything is reported.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
OVSEG = re.compile(r'^(?:OVERLAY(\d+)|OVL(\d+)(?:RO|DATA|BSS))$')
DATASEG = re.compile(r'^OVL(\d+)(RO|DATA|BSS)$')
KV = re.compile(r'(\w+)=("(?:[^"\\]|\\.)*"|[^,]*)')


def ovl_of(seg):
    """the overlay a segment belongs to, or None (main RAM)"""
    m = OVSEG.match(seg or '')
    return int(m.group(1) or m.group(2)) if m else None


def parse_dbg(path):
    t = {}
    for ln in open(path, errors='replace'):
        k, _, rest = ln.rstrip('\n').partition('\t')
        if not rest:
            continue
        d = {}
        for a, v in KV.findall(rest):
            d[a] = v[1:-1] if v.startswith('"') else v
        if 'id' in d:
            t.setdefault(k, {})[int(d['id'])] = d
    return t


def ids(v):
    return [int(x) for x in v.split('+')] if v else []


class Dbg:
    def __init__(self, path, base):
        t = parse_dbg(path)
        self.seg = {i: d['name'] for i, d in t.get('seg', {}).items()}
        self.span = {i: (int(d['seg']), int(d['start']), int(d['size'])) for i, d in t.get('span', {}).items()}
        self.file = {i: os.path.normpath(os.path.join(base, d['name'])) for i, d in t.get('file', {}).items()}
        self.line = t.get('line', {})
        self.sym = t.get('sym', {})
        # the C lines (type 1) by their spans: where an assembly line of
        # cc65's output came from
        self.cline = {}
        for i, d in self.line.items():
            if d.get('type') == '1':
                for s in ids(d.get('span')):
                    self.cline.setdefault(self.span[s][0], []).append((self.span[s][1], self.span[s][2], i))

    def segs_of_line(self, lid):
        d = self.line.get(lid)
        return set(self.seg[self.span[s][0]] for s in ids(d.get('span'))) if d else set()

    def where(self, lid):
        """file:line of a reference (the C line for cc65's output)"""
        d = self.line[lid]
        fn = self.file[int(d['file'])]
        if re.search(r'\.c\.\d+\.\d+\.s$', fn):           # (cl65's temporary assembly)
            for s in ids(d.get('span')):
                sg, st, sz = self.span[s]
                for a, n, c in self.cline.get(sg, []):
                    if a <= st < a + max(n, 1):
                        cd = self.line[c]
                        return self.file[int(cd['file'])], int(cd['line'])
            return fn, None
        return fn, int(d['line'])

    def refs(self):
        """symbol id (a definition) -> the lines that refer to it"""
        r = {}
        for i, d in self.sym.items():
            if d.get('type') == 'imp' and d.get('exp'):
                r.setdefault(int(d['exp']), []).extend(ids(d.get('ref')))
            elif d.get('type') in ('lab', 'equ'):
                r.setdefault(i, []).extend(ids(d.get('ref')))
        return r


def src_line(fn, n, cache={}):
    if n is None:
        return ''
    if fn not in cache:
        try:
            cache[fn] = open(fn, errors='replace').read().split('\n')
        except OSError:
            cache[fn] = []
    lines = cache[fn]
    return lines[n - 1] if 0 < n <= len(lines) else ''


def rel(fn):
    return os.path.relpath(fn, ROOT) if os.path.isabs(fn) else fn


PRAGMA = re.compile(r'#\s*pragma\s+(code|rodata|data|bss)-name\s*\(\s*(push\s*,\s*)?"?([^")]*)"?\s*\)')
POP = re.compile(r'#\s*pragma\s+(code|rodata|data|bss)-name\s*\(\s*pop\s*\)')
STORE = re.compile(r'(?<![\w.>])([A-Za-z_]\w*)((?:\s*(?:\.|->)\s*\w+|\s*\[[^\]=]*\])*)\s*=(?!=)\s*'
                   r'("(?:[^"\\]|\\.)*"|[A-Za-z_]\w*)\s*[;,)]')


def c_stores(fn):
    """(line, variable, value) for each store of a literal or a name in a
    C file, with the code and rodata segments in force there"""
    st = {'code': ['CODE'], 'rodata': ['RODATA']}
    out = []
    try:
        text = open(fn, errors='replace').read()
    except OSError:
        return out
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    for n, ln in enumerate(text.split('\n'), 1):
        ln = re.sub(r'//.*', '', ln)
        m = POP.search(ln)
        if m:
            if m.group(1) in st and len(st[m.group(1)]) > 1:
                st[m.group(1)].pop()
            continue
        m = PRAGMA.search(ln)
        if m:
            k = m.group(1)
            if k in st:
                if m.group(2):
                    st[k].append(m.group(3))
                else:
                    st[k][-1] = m.group(3)
            continue
        for v in STORE.finditer(ln):
            out.append((n, v.group(1), v.group(3), st['code'][-1], st['rodata'][-1]))
    return out


def check(dbgpath, label, base):
    """the reports for a link's debug file (base: the folder its file names
    are relative to)"""
    d = Dbg(dbgpath, base)
    refs = d.refs()
    bad = []
    # the C file scope's names of each module (for the stores): name ->
    # its definition's symbol (an import followed to its export)
    t = parse_dbg(dbgpath)
    top = {}
    for i, sc in t.get('scope', {}).items():
        if 'parent' not in sc:
            top[i] = int(sc['mod'])
    cname = {}
    for c in t.get('csym', {}).values():
        if int(c['scope']) in top and c.get('sc') in ('ext', 'static') and 'sym' in c:
            j = int(c['sym'])
            sy = d.sym.get(j, {})
            if sy.get('type') == 'imp' and sy.get('exp'):
                j = int(sy['exp'])
            cname.setdefault(top[int(c['scope'])], {})[c['name']] = j
    fmods = {}
    for i, f in t.get('file', {}).items():
        fmods.setdefault(d.file[i], set()).update(ids(f.get('mod')))

    def glob(fn, name):
        """the definitions name stands for at fn's file scope"""
        return set(cname.get(m, {})[name] for m in fmods.get(fn, ()) if name in cname.get(m, {}))

    def users(i):
        """the overlays whose segments refer to symbol i, with a place"""
        u = {}
        for lid in refs.get(i, []):
            for sg in d.segs_of_line(lid):
                o = ovl_of(sg)
                if o is not None:
                    u.setdefault(o, (lid, sg))
        return u

    # 1. an overlay's variables and constants used by another overlay
    for i, s in d.sym.items():
        if s.get('type') not in ('lab', 'equ') or 'seg' not in s:
            continue
        m = DATASEG.match(d.seg[int(s['seg'])])
        if not m:
            continue
        n = int(m.group(1))
        for lid in refs.get(i, []):
            for sg in d.segs_of_line(lid):
                o = ovl_of(sg)
                if o is None or o == n:
                    continue
                fn, ln = d.where(lid)
                if 'ovl-ok' in src_line(fn, ln):
                    continue
                b = ('%s: %s (%s) used in overlay %d\'s %s at %s:%s'
                     % (label, s['name'], d.seg[int(s['seg'])], o, sg, rel(fn), ln))
                if b not in bad:
                    bad.append(b)
    # 2. a pointer to overlay n's constants stored where another overlay reads it
    cfiles = sorted(set(fn for fn in d.file.values() if fn.endswith('.c') and os.path.exists(fn)))
    for fn in cfiles:
        for ln, var, val, code, rodata in c_stores(fn):
            n = ovl_of(code)
            if n is None:
                continue
            if val.startswith('"'):
                if ovl_of(rodata) != n:
                    continue
                what = 'a string literal (%s)' % rodata
            else:
                ro = [j for j in glob(fn, val) if 'seg' in d.sym[j]
                      and d.seg[int(d.sym[j]['seg'])] == 'OVL%dRO' % n]
                if not ro:
                    continue
                what = '%s (%s)' % (val, d.seg[int(d.sym[ro[0]]['seg'])])
            if 'ovl-ok' in src_line(fn, ln):
                continue
            for j in sorted(glob(fn, var)):
                others = {o: p for o, p in users(j).items() if o != n}
                if others:
                    o, (lid, sg) = sorted(others.items())[0]
                    f2, l2 = d.where(lid)
                    bad.append('%s: %s:%d stores %s in %s, which overlay %d reads (%s:%s)'
                               % (label, rel(fn), ln, what, var, o, rel(f2), l2))
                    break
    return bad


SHIM = r'''#!/bin/sh
# (check_ovlvars.py) cl65 with debug information; the link writes a .dbg
out=""
link=0
prev=""
for a in "$@"; do
	[ "$prev" = "-o" ] && out=$a
	[ "$a" = "-C" ] && link=1
	[ "$a" = "-c" ] || [ "$a" = "-S" ] && link=0
	prev=$a
done
if [ $link = 1 ] && [ -n "$out" ]; then
	exec "%s" -g "$@" -Wl --dbgfile,"$out.dbg"
fi
exec "%s" -g "$@"
'''


def banked_apps():
    a = []
    for d in sorted(os.listdir(os.path.join(ROOT, 'apps'))):
        mk = os.path.join(ROOT, 'apps', d, 'Makefile')
        if os.path.exists(mk) and 'app-c-ovl' in open(mk).read():
            a.append(d)
    return a


def build(app, sdk, out):
    real = shutil.which('cl65')
    if not real:
        sys.exit('check_ovlvars: no cl65')
    shim = os.path.join(out, '.shim')
    os.makedirs(shim, exist_ok=True)
    p = os.path.join(shim, 'cl65')
    open(p, 'w').write(SHIM % (real, real))
    os.chmod(p, 0o755)
    o = os.path.join(out, app)
    shutil.rmtree(o, ignore_errors=True)
    os.makedirs(o)
    env = dict(os.environ, PATH=shim + os.pathsep + os.environ['PATH'])
    r = subprocess.run(['make', '-s', '-C', os.path.join(ROOT, 'apps', app), 'SDK=' + sdk, 'OUT=' + o],
                       env=env, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout[-2000:] + r.stderr[-2000:])
        return None
    dbg = [os.path.join(o, f) for f in os.listdir(o) if f.endswith('.dbg')]
    return dbg


def main():
    a = sys.argv[1:]
    if '--dbg' in a:
        f = a[a.index('--dbg') + 1]
        base = a[a.index('--src') + 1] if '--src' in a else os.getcwd()
        bad = check(f, os.path.basename(f), base)
        for b in bad:
            print('FAIL  ' + b)
        sys.exit(1 if bad else 0)
    sdk = os.path.abspath(a[a.index('--sdk') + 1]) if '--sdk' in a else os.path.join(ROOT, 'build', 'sdk')
    out = os.path.abspath(a[a.index('--out') + 1]) if '--out' in a else tempfile.mkdtemp(prefix='ovlvars')
    apps = [x for i, x in enumerate(a) if not x.startswith('--') and (i == 0 or a[i - 1] not in ('--sdk', '--out'))]
    apps = apps or banked_apps()
    allbad = []
    for app in apps:
        dbg = build(app, sdk, out)
        if dbg is None:
            print('FAIL  %s: does not build' % app)
            allbad.append(app)
            continue
        if not dbg:
            print('FAIL  %s: no debug file (its link is not cl65 -C ...)' % app)
            allbad.append(app)
            continue
        bad = []
        for f in dbg:
            bad += check(f, app, os.path.join(ROOT, 'apps', app))
        for b in bad:
            print('FAIL  ' + b)
        allbad += bad
        if not bad:
            print('ok    %s: no overlay uses another\'s variables or keeps a pointer to its constants (%s)'
                  % (app, ', '.join(os.path.basename(f) for f in dbg)))
    sys.exit(1 if allbad else 0)


if __name__ == '__main__':
    main()

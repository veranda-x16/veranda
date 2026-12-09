#!/usr/bin/env python3
"""gate pdf (DECISIONS V588): pdfhost (apps/pdf/host.c, the model the
X16's text is compared with) and Poppler's pdftotext find the same words
on each page of the files named.

usage: check_pdfwords.py <pdfhost> <file.pdf> ...

Both texts are made comparable: pdftotext's characters as Veranda's set
has them (ISO-8859-16; else the letter without its mark, a typographic
quote or dash as ASCII, ligatures as their letters, bullets as the middle
dot; the rest '?', as Veranda PDF shows a character the set lacks), then
split into words at white space, each word's punctuation at its ends
taken off (pdftotext keeps a dot leader as one word, Veranda PDF as dots
and spaces: words of dots alone are left out). The words of a page must
be the same, as many times each, in any order (the reader's line breaks
and paragraphs differ from pdftotext's layout).

Without pdftotext the check is skipped (it says so).

MIT licence (see LICENSE)."""
import collections
import re
import shutil
import subprocess
import sys
import unicodedata

BULLETS = '•‣⁃∙▪▫■□●○◦◆◇'


def to_set(ch):
    """a character as Veranda PDF shows it (cmap.c's umap, vrcs's cs_near)"""
    o = ord(ch)
    if ch in BULLETS:
        return '·'
    if ch in '‘’‚‛':
        return "'"
    if ch in '“‟':
        return '"'
    if 0x2010 <= o <= 0x2015 or ch == '−':
        return '-'
    if ch == '…':
        return '...'
    if ch in '  　' or 0x2000 <= o <= 0x200a:
        return ' '
    if ch in 'ﬀﬁﬂﬃﬄ':
        return unicodedata.normalize('NFKC', ch)
    try:
        ch.encode('iso8859_16')
        return ch
    except UnicodeEncodeError:
        pass
    base = unicodedata.normalize('NFKD', ch)[0]
    if 0xC0 <= o < 0x180 and base.isascii():
        return base
    return '?'


def words(text):
    t = ''.join(to_set(c) for c in text)
    out = collections.Counter()
    for w in t.split():
        w = w.strip('.,;:()[]"\'')
        if not w or re.fullmatch(r'[.·]+', w):
            continue
        out[w] += 1
    return out


def host_pages(pdfhost, path):
    out = subprocess.run([pdfhost, path], capture_output=True, check=True).stdout.decode('utf-8')
    if out.startswith('ERROR'):
        return None
    return [p.replace('[picture]', '') for p in re.split(r'=== page \d+ of \d+\n', out)[1:]]


def poppler_pages(path):
    out = subprocess.run(['pdftotext', '-enc', 'UTF-8', path, '-'], capture_output=True, check=True).stdout
    return out.decode('utf-8').split('\f')


def main():
    if not shutil.which('pdftotext'):
        print('check_pdfwords: no pdftotext here: not checked')
        return
    pdfhost = sys.argv[1]
    total = 0
    for path in sys.argv[2:]:
        hp = host_pages(pdfhost, path)
        if hp is None:
            print('check_pdfwords: %s: pdfhost refuses it' % path)
            sys.exit(1)
        pp = poppler_pages(path)
        for k, h in enumerate(hp):
            a, b = words(h), words(pp[k] if k < len(pp) else '')
            if a != b:
                print('check_pdfwords: %s page %d: pdfhost has %s more, pdftotext %s more'
                      % (path, k + 1, dict(a - b), dict(b - a)))
                sys.exit(1)
            total += sum(a.values())
    print('check_pdfwords: %d files, %d words: pdfhost\'s and pdftotext\'s the same, page by page'
          % (len(sys.argv) - 2, total))


if __name__ == '__main__':
    main()

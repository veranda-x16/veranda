#!/usr/bin/env python3
"""Gate web (DECISIONS V341): the model of Veranda Web's HTML tokenizer and
page model (apps/web/html.c), byte for byte: what the program stores for a
page, from the bytes of its body. It is the reference tests/check_web.py
compares the program's dumps with (web-design/mock.py's tokenizer, made
exact: a byte at a time, as the program reads, so a page's packets and
their sizes change nothing).

  python3 -I -B tests/web_model.py <page.html> [charset]   the model, readable

The page as stored (the stream, 64,000 bytes at most; more is cut):
  $01 K F M     a block: K its kind ('P' paragraph, 'H' heading (M its
                level 1-3), 'L' list item (M 0 a bullet, else its number),
                'R' preformatted, 'T' a rule, 'I' a picture), F its flags
                (bits 0-1 quotes deep, bit 2 centred, bits 4-6 lists deep)
  $02 S         the style from here (bit 0 bold, 1 italic, 2 small, 3 code,
                4 underlined)
  $04 lo hi     a link starts (its number in the links)
  $05           the link ends
  $06 K A ..$07 a form's field: K 'T' a text field (A its size), 'S' a
                button, 'R' a radio button, 'C' a check box (A 1 checked);
                its text between
  $08 lo hi     a picture's address (its number in the links)
  $0A           a line break
  else          text in Veranda's set (ISO-8859-16)

The links' kinds: 0 a link, 1 a picture, and a form's records (V370), never
shown: 2 a form (its method 'G' or 'P', then its action as written), 3 its
end (</form>), 4 a field (its kind 'T' 'S' 'B' 'R' 'C' 'H', '1' checked or
'0', its name (64 bytes at most), $01, its value in Veranda's set); a
shown field's record follows its $06's place in the links.

MIT licence (see LICENSE)."""
import importlib.util
import os
import sys

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('mktab', os.path.join(_here, '..', 'apps', 'web', 'mktab.py'))
T = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(T)

LIMIT = 64000           # the stream's bytes, at most
LINKMAX = 2048          # links and pictures
URLMAX = 1023           # an address's bytes (longer: no link)
TITLEMAX = 79
ALTMAX = 80
VALMAX = 64
RAWCAP = {'type': 16, 'size': 8, 'checked': 0, 'charset': 32, 'http-equiv': 16, 'align': 8, 'method': 4}
NAMEMAX = 10            # a tag's or an attribute's name (longer: not one known)
LISTMAX = 8
DIVMAX = 16

WS = (0x20, 0x09, 0x0A, 0x0C, 0x0D)
RAWTEXT = ('script', 'style', 'textarea', 'iframe', 'noscript', 'title')
SUPPRESS = ('svg', 'select', 'math')
FLUSHERS = ('tr', 'table', 'dl', 'dt', 'dd', 'form', 'header', 'footer', 'main', 'nav', 'article', 'section',
            'aside', 'figure', 'figcaption', 'address', 'fieldset', 'legend', 'details', 'summary', 'caption',
            'thead', 'tbody', 'tfoot', 'hgroup')
HEADS = ('h1', 'h2', 'h3', 'h4', 'h5', 'h6')
STYLES = {'b': 0, 'strong': 0, 'i': 1, 'em': 1, 'cite': 1, 'var': 1, 'dfn': 1, 'small': 2,
          'code': 3, 'tt': 3, 'kbd': 3, 'samp': 3, 'u': 4, 'ins': 4}
A_URL, A_TEXT, A_RAW = 1, 2, 3
ATTRS = {'href': A_URL, 'src': A_URL, 'name': A_URL, 'action': A_URL, 'method': A_RAW, 'alt': A_TEXT, 'value': A_TEXT, 'type': A_RAW, 'size': A_RAW,
         'checked': A_RAW, 'charset': A_RAW, 'http-equiv': A_RAW, 'content': A_URL, 'align': A_RAW}
# (V463: a <meta>'s content is read as an address: its refresh's, its case kept)
TEXTFIELDS = ('text', 'search', 'email', 'url', 'password', 'tel', 'number')

ENT = dict(T.ENT)
LEGACY = T.LEGACY
CSN = dict(T.CSNAMES)
TABLES = {cs: T.table(cs) for cs in T.CODECS}
W1252 = TABLES[T.CS_W1252]

(S_TEXT, S_LT, S_TAG, S_END0, S_END, S_ENDSKIP, S_ATTRS, S_ANAME, S_AAFTER, S_AVAL0, S_AVALQ, S_AVALU,
 S_BANG, S_BANG1, S_COMM, S_CD1, S_CD2, S_DECL, S_RDATA, S_RLT, S_RSL) = range(21)
E_NONE, E_AMP, E_HASH, E_DEC, E_HEX0, E_HEX, E_NAME = range(7)


def lower(c):
    return c + 32 if 0x41 <= c <= 0x5A else c


def isalpha(c):
    return 0x41 <= c <= 0x5A or 0x61 <= c <= 0x7A


def isalnum(c):
    return isalpha(c) or 0x30 <= c <= 0x39


def hexv(c):
    if 0x30 <= c <= 0x39:
        return c - 0x30
    c = lower(c)
    if 0x61 <= c <= 0x66:
        return c - 0x61 + 10
    return None


def utf8(u):
    return chr(u).encode('utf-8', 'replace') if u < 0x110000 else b'?'


class Link:
    def __init__(self, url):
        self.url = url
        self.idx = None         # its number once shown; -1 the table full


class Model:
    def __init__(self, cs=None, plain=False):
        self.out = bytearray()
        self.full = False
        self.links = []         # (kind 0 a link, 1 a picture; its address)
        self.title = bytearray()
        self.tpend = False
        self.tdone = False
        self.base = None
        self.cs = T.CS_W1252 if cs is None else cs
        self.csfixed = cs is not None
        self.plain = plain
        self.st = S_TEXT
        # the decoder
        self.u8n = 0
        self.u = 0
        self.big = False
        # the entity
        self.es = E_NONE
        self.ev = 0
        self.en = bytearray()
        self.ectx = None
        # the tag
        self.name = bytearray()
        self.endtag = False
        self.sc = False
        self.an = bytearray()
        self.amode = 0
        self.av = bytearray()
        self.avlong = False
        self.avpend = False
        self.q = 0
        self.at = {}
        self.rname = b''
        self.rk = 0
        self.rcap = False
        self.rend = False
        # the page's context
        self.sup = 0
        self.cnt = [0] * 5
        self.center = 0
        self.divs = []
        self.dov = 0
        self.lists = []
        self.lov = 0
        self.quote = 0
        self.pre = 0
        self.prefirst = False
        self.pcenter = False
        self.wlink = None
        # the block
        self.blk = False
        self.has = False
        self.last = None
        self.est = 0
        self.elink = None
        self.pend = 0
        self.pnl = 0
        self.col = 0
        self.nkind = ord('P')
        self.nmark = 0
        self.tcell = 0          # (V460) the table row's cells so far
        self.thb = False        # a <th>'s bold on
        self.refresh = None     # (V463) a refresh's link, its seconds
        if plain:
            self.pre = 1

    # ------------------------------------------------------------ the stream
    def item(self, b):
        if self.full:
            return False
        if len(self.out) + len(b) > LIMIT:
            self.full = True
            return False
        self.out += b
        return True

    def flags(self):
        c = self.center > 0 or any(self.divs) or self.pcenter
        return min(self.quote, 3) | (4 if c else 0) | (min(len(self.lists) + self.lov, 7) << 4)

    def open_block(self):
        k = ord('R') if self.pre else self.nkind
        m = 0 if self.pre else self.nmark
        self.item(bytes([1, k, self.flags(), m]))
        self.blk = True
        self.has = False
        self.last = None
        self.est = 0
        self.elink = None
        self.col = 0
        self.nkind = ord('P')
        self.nmark = 0

    def flush(self, kind=ord('P'), mark=0):
        if self.blk and self.elink is not None:
            self.item(b'\x05')
            self.elink = None
        self.blk = False
        self.pend = 0
        self.pnl = 0
        self.pcenter = False
        self.nkind = kind
        self.nmark = mark

    def want_link(self):
        w = self.wlink
        if w is None or w.idx == -1:
            return None
        if w.idx is None:
            if len(self.links) >= LINKMAX:
                w.idx = -1
                return None
            w.idx = len(self.links)
            self.links.append((0, bytes(w.url)))
        return w.idx

    def wstyle(self):
        s = 0
        for i, n in enumerate(self.cnt):
            if n:
                s |= 1 << i
        return s

    def ready(self):
        """before a character or a field: the block, a link that ends, what is
        pending, the style, a link that starts"""
        if not self.blk:
            self.open_block()
        w = self.want_link()
        if self.elink is not None and w != self.elink:
            self.item(b'\x05')
            self.elink = None
        if self.pnl:
            self.item(b'\x0a' * self.pnl)
        elif self.pend == 1:
            self.item(b' ')
        elif self.pend >= 2:
            self.item(b'\x09' * (self.pend - 1))        # (V460: a table's cells, a tab each)
        self.pnl = 0
        self.pend = 0
        s = self.wstyle()
        if s != self.est:
            self.item(bytes([2, s]))
            self.est = s
        if w != self.elink:
            self.item(bytes([4, w & 255, w >> 8]))
            self.elink = w

    def char(self, b):
        self.ready()
        self.item(bytes([b]))
        self.has = True
        self.last = b
        self.col += 1

    def ws(self):
        if self.blk and self.has and not self.pnl and not self.pend and self.last != 0x20:
            self.pend = 1

    def br(self):
        if self.blk and self.has:
            self.pnl = min(self.pnl + 1, 2)
            self.pend = 0

    def text_cp(self, u):
        """a character of the page's text"""
        if self.rcap:
            self.title_cp(u)
            return
        if self.sup:
            return
        if self.pre:
            if u == 0x0D:
                return
            if u == 0x0A:
                if self.prefirst:
                    self.prefirst = False
                    return
                self.prefirst = False
                if not self.blk:
                    self.open_block()
                self.ready()
                self.item(b'\x0a')
                self.has = True
                self.last = 0x0A
                self.col = 0
                return
            self.prefirst = False
            if u == 0x09:
                for _ in range(8 - self.col % 8):
                    self.char(0x20)
                return
            if u == 0x0C:
                u = 0x20
            if u == 0x20:
                self.char(0x20)
                return
            for b in T.cp_out(u):
                self.char(b)
            return
        if u in WS:
            self.ws()
            return
        for b in T.cp_out(u):
            self.char(b)

    def title_cp(self, u):
        if u in WS:
            if self.title:
                self.tpend = True
            return
        r = T.cp_out(u)
        if not r:
            return
        if self.tpend:
            self.tpend = False
            if len(self.title) < TITLEMAX:
                self.title.append(0x20)
        for b in r:
            if len(self.title) < TITLEMAX:
                self.title.append(b)

    # ------------------------------------------------------------ the decoder
    def dec(self, c, sink):
        """a byte of text in the page's charset to sink (code points)"""
        if self.cs == T.CS_UTF8:
            if self.u8n:
                if 0x80 <= c <= 0xBF:
                    self.u = (self.u << 6 | (c & 0x3F)) & 0xFFFF
                    self.u8n -= 1
                    if not self.u8n:
                        sink(0xFFFD if self.big else self.u)
                    return
                self.u8n = 0
                sink(0xFFFD)
            if c < 0x80:
                sink(c)
            elif 0xC2 <= c <= 0xDF:
                self.u8n, self.u, self.big = 1, c & 0x1F, False
            elif 0xE0 <= c <= 0xEF:
                self.u8n, self.u, self.big = 2, c & 0x0F, False
            elif 0xF0 <= c <= 0xF4:
                self.u8n, self.u, self.big = 3, 0, True
            else:
                sink(0xFFFD)
            return
        if c < 0x80:
            sink(c)
        elif self.cs == T.CS_L16:
            sink(c if c >= 0xA0 else 0x80)
        else:
            sink(TABLES[self.cs][c - 0x80])

    def dflush(self, sink):
        if self.u8n:
            self.u8n = 0
            sink(0xFFFD)

    # ------------------------------------------------------------ entities
    def ent_cp(self, u):
        if self.ectx == 'text':
            self.text_cp(u)
        else:
            self.value_cp(u)

    def ent_lit(self, s):
        for c in s:
            if self.ectx == 'text':
                self.text_cp(c)
            else:
                self.value_byte(c)

    def numeric(self, v):
        if v == 0 or v > 0x10FFFF or 0xD800 <= v <= 0xDFFF:
            return 0xFFFD
        if 0x80 <= v <= 0x9F:
            w = W1252[v - 0x80]
            return v if w == 0xFFFD else w
        return 0xFFFD if v > 0xFFFF else v

    def ent(self, c):
        """a byte in an entity: True when it was taken (else it is read again)"""
        es = self.es
        if es == E_AMP:
            if c == 0x23:
                self.es = E_HASH
                return True
            if c is not None and isalnum(c):
                self.en = bytearray([c])
                self.es = E_NAME
                return True
            self.es = E_NONE
            self.ent_lit(b'&')
            return False
        if es == E_HASH:
            if c in (0x78, 0x58):
                self.es = E_HEX0
                self.en = bytearray([c])
                return True
            if c is not None and 0x30 <= c <= 0x39:
                self.ev = c - 0x30
                self.es = E_DEC
                return True
            self.es = E_NONE
            self.ent_lit(b'&#')
            return False
        if es in (E_DEC, E_HEX):
            d = None
            if c is not None:
                d = (c - 0x30 if 0x30 <= c <= 0x39 else None) if es == E_DEC else hexv(c)
            if d is not None:
                self.ev = min(self.ev * (10 if es == E_DEC else 16) + d, 0x110000)
                return True
            self.es = E_NONE
            self.ent_cp(self.numeric(self.ev))
            return c == 0x3B
        if es == E_HEX0:
            d = hexv(c) if c is not None else None
            if d is not None:
                self.ev = d
                self.es = E_HEX
                return True
            self.es = E_NONE
            self.ent_lit(b'&#' + self.en)
            return False
        if es == E_NAME:
            if c is not None and isalnum(c):
                if len(self.en) == NAMEMAX:
                    self.es = E_NONE
                    self.ent_lit(b'&' + self.en)
                    return False
                self.en.append(c)
                return True
            self.es = E_NONE
            n = self.en.decode()
            if c == 0x3B:
                if n in ENT:
                    self.ent_cp(ENT[n])
                else:
                    self.ent_lit(b'&' + self.en + b';')
                return True
            if n in LEGACY and not (self.ectx != 'text' and c == 0x3D):
                self.ent_cp(ENT[n])
            else:
                self.ent_lit(b'&' + self.en)
            return False
        return False

    # ------------------------------------------------------------ attribute values
    def value_start(self, name):
        n = bytes(name).decode('latin-1')
        self.aname = n if len(name) <= NAMEMAX else ''
        self.amode = ATTRS.get(self.aname, 0)
        self.av = bytearray()
        self.avlong = False
        self.avpend = False

    def value_cp(self, u):
        m = self.amode
        if m == A_URL:
            self.value_bytes(utf8(u))
        elif m == A_TEXT:
            if u in WS:
                if self.av:
                    self.avpend = True
                return
            r = T.cp_out(u)
            if not r:
                return
            cap = ALTMAX if self.aname == 'alt' else VALMAX
            if self.avpend:
                self.avpend = False
                if len(self.av) < cap:
                    self.av.append(0x20)
            for b in r:
                if len(self.av) < cap:
                    self.av.append(b)
        elif m == A_RAW:
            if u < 0x80 and len(self.av) < RAWCAP[self.aname]:
                self.av.append(lower(u))

    def value_bytes(self, bs):
        for b in bs:
            if len(self.av) >= URLMAX:
                self.avlong = True
                return
            self.av.append(b)

    def value_byte(self, c):
        m = self.amode
        if m == A_URL:
            if c in (0x09, 0x0A, 0x0D) or (c == 0x20 and not self.av):
                return
            self.value_bytes(bytes([c]))
        elif m == A_TEXT:
            self.dec(c, self.value_cp)
        elif m == A_RAW:
            if len(self.av) < RAWCAP[self.aname]:
                self.av.append(lower(c))

    def value_end(self):
        if self.amode == A_TEXT:
            self.dflush(self.value_cp)
        if self.amode == A_URL:
            while self.av and self.av[-1] == 0x20:
                self.av.pop()
        if self.amode and self.aname not in self.at:
            self.at[self.aname] = (bytes(self.av), self.avlong)
        self.amode = 0

    def attr_novalue(self):
        self.value_start(self.an)
        self.value_end()

    # ------------------------------------------------------------ tags
    def start_tag(self):
        n = bytes(self.name).decode('latin-1') if len(self.name) <= NAMEMAX else ''
        a = self.at
        sc = self.sc
        if n in RAWTEXT:
            self.rname = n.encode()
            self.rk = 0
            self.rcap = n == 'title' and not self.tdone and not self.sup
            self.st = S_RDATA
            return
        self.st = S_TEXT
        if self.sup:
            if n in SUPPRESS and not sc:
                self.sup = min(self.sup + 1, 255)
            return
        if n in SUPPRESS:
            if not sc:
                self.sup = min(self.sup + 1, 255)
            return
        al = a.get('align', (b'', 0))[0] == b'center'
        if n == 'p':
            self.flush()
            self.pcenter = al
        elif n == 'div':
            self.flush()
            if len(self.divs) < DIVMAX:
                self.divs.append(al)
            else:
                self.dov += 1
        elif n in HEADS:
            self.flush(ord('H'), min(int(n[1]), 3))
            self.pcenter = al
        elif n in ('ul', 'ol'):
            self.flush()
            if len(self.lists) < LISTMAX:
                self.lists.append([n, 0])
            else:
                self.lov += 1
        elif n == 'li':
            m = 0
            if self.lists and not self.lov and self.lists[-1][0] == 'ol':
                self.lists[-1][1] = min(self.lists[-1][1] + 1, 255)
                m = self.lists[-1][1]
            self.flush(ord('L'), m)
        elif n == 'blockquote':
            self.flush()
            self.quote = min(self.quote + 1, 255)
        elif n == 'pre':
            self.flush(ord('R'))
            self.pre = min(self.pre + 1, 255)
            self.prefirst = True
        elif n == 'hr':
            self.flush()
            self.item(bytes([1, ord('T'), self.flags(), 0]))
        elif n == 'br':
            self.br()
        elif n == 'center':
            self.flush()
            self.center = min(self.center + 1, 255)
        elif n == 'img':
            self.img(a)
        elif n == 'a':
            h = a.get('href')
            if h is not None:
                self.wlink = None if h[1] else Link(h[0])
        elif n in STYLES:
            i = STYLES[n]
            self.cnt[i] = min(self.cnt[i] + 1, 255)
        elif n == 'input':
            self.field(a)
        elif n in ('td', 'th'):
            self.thoff()
            if self.tcell:
                self.pnl = 0
                if self.pend < 2:
                    self.pend = 2
                elif self.pend < 99:
                    self.pend += 1
            self.tcell = min(self.tcell + 1, 255)
            if n == 'th' and self.cnt[0] < 255:
                self.thb = True
                self.cnt[0] += 1
        elif n == 'base':
            h = a.get('href')
            if h is not None and not h[1] and self.base is None:
                self.base = h[0]
        elif n == 'meta':
            self.meta(a)
        elif n == 'form':
            self.flush()
            h = a.get('action')
            act = h[0] if h is not None and not h[1] else b''
            self.record(2, (b'P' if a.get('method', (b'', 0))[0] == b'post' else b'G') + act)
        elif n in FLUSHERS:
            self.flush()
            if n in ('tr', 'table'):
                self.thoff()
                self.tcell = 0

    def thoff(self):
        if self.thb:
            self.thb = False
            self.cnt[0] = max(self.cnt[0] - 1, 0)

    def end_tag(self):
        n = bytes(self.name).decode('latin-1') if len(self.name) <= NAMEMAX else ''
        self.st = S_TEXT
        if self.sup:
            if n in SUPPRESS:
                self.sup -= 1
            return
        if n == 'form':
            self.flush()
            self.record(3, b'')
        elif n in ('p', 'li') or n in HEADS or n in FLUSHERS:
            self.flush()
            if n in ('tr', 'table'):
                self.thoff()
        elif n == 'th':
            self.thoff()
        elif n == 'div':
            self.flush()
            if self.dov:
                self.dov -= 1
            elif self.divs:
                self.divs.pop()
        elif n in ('ul', 'ol'):
            self.flush()
            if self.lov:
                self.lov -= 1
            elif self.lists:
                self.lists.pop()
        elif n == 'blockquote':
            self.flush()
            self.quote = max(self.quote - 1, 0)
        elif n == 'pre':
            self.flush()
            self.pre = max(self.pre - 1, 0)
        elif n == 'center':
            self.flush()
            self.center = max(self.center - 1, 0)
        elif n == 'a':
            self.wlink = None
        elif n in STYLES:
            i = STYLES[n]
            self.cnt[i] = max(self.cnt[i] - 1, 0)

    def do_refresh(self, c):
        """(V463) "N", "N; url=X", "N, X": with an address, a block of its own,
        "This page moves on to: " and the address its link (60 bytes shown)"""
        i, d = 0, 0
        while i < len(c) and 0x30 <= c[i] <= 0x39:
            if d < 10:
                d = d * 10 + c[i] - 0x30
            i += 1
        while i < len(c) and (c[i] == 0x2E or 0x30 <= c[i] <= 0x39):
            i += 1
        while i < len(c) and c[i] in b' ;,':
            i += 1
        e = len(c)
        if e - i >= 3 and bytes(x | 32 for x in c[i:i + 3]) == b'url':
            q = i + 3
            while q < e and c[q] == 0x20:
                q += 1
            if q < e and c[q] == 0x3D:
                i = q + 1
                while i < e and c[i] == 0x20:
                    i += 1
        if i < e and c[i] in b'"\'':
            qc = c[i]
            i += 1
            q = i
            while q < e and c[q] != qc:
                q += 1
            e = q
        if i == e or len(self.links) >= LINKMAX:
            return
        u = c[i:e]
        self.flush()
        self.wlink = None
        for b in b'This page moves on to: ':
            self.char(b)
        self.refresh = (len(self.links), min(d, 99))
        self.wlink = Link(u)
        for b in u[:60]:
            self.char(b if 0x20 <= b < 127 else 0x3F)
        self.wlink = None
        self.flush()

    def raw_end(self):
        """a raw text's end tag"""
        if self.rname == b'title' and self.rcap:
            self.rcap = False
            if self.title:
                self.tdone = True
        self.st = S_TEXT

    def img(self, a):
        self.flush()
        self.item(bytes([1, ord('I'), self.flags(), 0]))
        s = a.get('src')
        if s is not None and not s[1] and len(self.links) < LINKMAX:
            i = len(self.links)
            self.links.append((1, s[0]))
            self.item(bytes([8, i & 255, i >> 8]))
        w = self.want_link()
        if w is not None:
            self.item(bytes([4, w & 255, w >> 8]))
        for b in a.get('alt', (b'', 0))[0]:
            self.item(bytes([b]))
        if w is not None:
            self.item(b'\x05')
        self.blk = False
        self.nkind = ord('P')
        self.nmark = 0

    def record(self, kind, b):
        if len(self.links) < LINKMAX:
            self.links.append((kind, bytes(b)))

    def field(self, a):
        ty = a.get('type', (b'text', 0))[0].decode('latin-1')
        v = a.get('value', (b'', 0))[0]
        h = a.get('name')
        name = h[0][:64] if h is not None and not h[1] else b''
        if ty == 'hidden':
            self.record(4, b'H0' + name + b'\x01' + v)
            return
        if ty in TEXTFIELDS:
            k = ord('T')
            s = a.get('size', (b'', 0))[0]
            d = 0
            for c in s:
                if not 0x30 <= c <= 0x39:
                    break
                d = min(d * 10 + c - 0x30, 255)
            arg = d if d else 20
        elif ty in ('submit', 'button'):
            k, arg = ord('S'), 0
            if 'value' not in a and ty == 'submit':
                v = b'Submit'
        elif ty in ('radio', 'checkbox'):
            k, arg, v = ord('R') if ty == 'radio' else ord('C'), 1 if 'checked' in a else 0, b''
        else:
            return
        self.ready()
        self.item(bytes([6, k, arg]))
        for b in v:
            self.item(bytes([b]))
        self.item(b'\x07')
        self.has = True
        self.last = 7
        rk = k
        if k in (ord('R'), ord('C')):
            v = a['value'][0] if 'value' in a else b'on'
        elif k == ord('S') and ty == 'button':
            rk = ord('B')
        self.record(4, bytes([rk, 0x30 + arg if k in (ord('R'), ord('C')) else 0x30]) + name + b'\x01' + v)

    def meta(self, a):
        he = a.get('http-equiv', (b'', 0))[0]
        if he == b'refresh' and 'content' in a and not a['content'][1] and self.refresh is None:
            self.do_refresh(a['content'][0])
            return
        if self.csfixed:
            return
        cs = None
        if 'charset' in a:
            cs = csname(a['charset'][0])
        elif he == b'content-type' and 'content' in a and not a['content'][1]:
            c = a['content'][0][:200]
            i = bytes(lower(x) for x in c).find(b'charset=')
            if i >= 0:
                c = c[i + 8:].lstrip(b' "\'')
                for j, x in enumerate(c):
                    if x in b' ;"\'':
                        c = c[:j]
                        break
                if len(c) < 24:
                    cs = csname(bytes(lower(x) for x in c))
        if cs is not None:
            self.cs = cs
            self.csfixed = True

    # ------------------------------------------------------------ the bytes
    def feed(self, data):
        for c in data:
            if self.full:
                break                   # (the page was cut: nothing more)
            self.byte(c)

    def byte(self, c):
        while not self.step(c):
            pass

    def step(self, c):
        """c in the state: True when it was taken (else it is read again)"""
        if self.es != E_NONE:
            return self.ent(c)
        st = self.st
        if st == S_TEXT:
            if self.plain:
                self.dec(c, self.text_cp)
                return True
            if c == 0x3C:
                self.dflush(self.text_cp)
                self.st = S_LT
            elif c == 0x26:
                self.dflush(self.text_cp)
                self.es = E_AMP
                self.ectx = 'text'
            else:
                self.dec(c, self.text_cp)
            return True
        if st == S_LT:
            if c == 0x2F:
                self.st = S_END0
            elif isalpha(c):
                self.name = bytearray([lower(c)])
                self.sc = False
                self.at = {}
                self.st = S_TAG
            elif c == 0x21:
                self.st = S_BANG
            elif c == 0x3F:
                self.st = S_DECL
            else:
                self.st = S_TEXT
                self.text_cp(0x3C)
                return False
            return True
        if st == S_TAG:
            if c in WS:
                self.st = S_ATTRS
            elif c == 0x2F:
                self.sc = True
                self.st = S_ATTRS
            elif c == 0x3E:
                self.start_tag()
            else:
                self.grow(self.name, c)
            return True
        if st == S_END0:
            if isalpha(c):
                self.name = bytearray([lower(c)])
                self.st = S_END
            elif c == 0x3E:
                self.st = S_TEXT
            else:
                self.st = S_DECL
            return True
        if st == S_END:
            if c in WS or c == 0x2F:
                self.st = S_ENDSKIP
            elif c == 0x3E:
                self.end_tag()
            else:
                self.grow(self.name, c)
            return True
        if st == S_ENDSKIP:
            if c == 0x3E:
                if self.rend:
                    self.rend = False
                    self.raw_end()
                else:
                    self.end_tag()
            return True
        if st == S_ATTRS:
            if c in WS:
                pass
            elif c == 0x2F:
                self.sc = True
            elif c == 0x3E:
                self.start_tag()
            else:
                self.sc = False
                self.an = bytearray([lower(c)])
                self.st = S_ANAME
            return True
        if st == S_ANAME:
            if c in WS:
                self.st = S_AAFTER
            elif c == 0x2F:
                self.attr_novalue()
                self.sc = True
                self.st = S_ATTRS
            elif c == 0x3D:
                self.value_start(self.an)
                self.st = S_AVAL0
            elif c == 0x3E:
                self.attr_novalue()
                self.start_tag()
            else:
                self.grow(self.an, c)
            return True
        if st == S_AAFTER:
            if c in WS:
                pass
            elif c == 0x3D:
                self.value_start(self.an)
                self.st = S_AVAL0
            elif c == 0x3E:
                self.attr_novalue()
                self.start_tag()
            elif c == 0x2F:
                self.attr_novalue()
                self.sc = True
                self.st = S_ATTRS
            else:
                self.attr_novalue()
                self.an = bytearray([lower(c)])
                self.st = S_ANAME
            return True
        if st == S_AVAL0:
            if c in WS:
                pass
            elif c in (0x22, 0x27):
                self.q = c
                self.st = S_AVALQ
            elif c == 0x3E:
                self.value_end()
                self.start_tag()
            else:
                self.st = S_AVALU
                return False
            return True
        if st == S_AVALQ:
            if c == self.q:
                self.value_end()
                self.sc = False
                self.st = S_ATTRS
            elif c == 0x26:
                self.es = E_AMP
                self.ectx = 'attr'
            else:
                self.value_byte(c)
            return True
        if st == S_AVALU:
            if c in WS:
                self.value_end()
                self.sc = False
                self.st = S_ATTRS
            elif c == 0x3E:
                self.value_end()
                self.start_tag()
            elif c == 0x26:
                self.es = E_AMP
                self.ectx = 'attr='
            else:
                self.value_byte(c)
            return True
        if st == S_BANG:
            self.st = S_BANG1 if c == 0x2D else S_TEXT if c == 0x3E else S_DECL
            return True
        if st == S_BANG1:
            self.st = S_COMM if c == 0x2D else S_TEXT if c == 0x3E else S_DECL
            return True
        if st == S_COMM:
            if c == 0x2D:
                self.st = S_CD1
            return True
        if st == S_CD1:
            self.st = S_CD2 if c == 0x2D else S_COMM
            return True
        if st == S_CD2:
            self.st = S_TEXT if c == 0x3E else S_CD2 if c == 0x2D else S_COMM
            return True
        if st == S_DECL:
            if c == 0x3E:
                self.st = S_TEXT
            return True
        if st == S_RDATA:
            if c == 0x3C:
                if self.rcap:
                    self.dflush(self.text_cp)
                self.st = S_RLT
            elif self.rcap:
                if c == 0x26:
                    self.es = E_AMP
                    self.ectx = 'text'
                else:
                    self.dec(c, self.text_cp)
            return True
        if st == S_RLT:
            if c == 0x2F:
                self.rk = 0
                self.st = S_RSL
                return True
            if self.rcap:
                self.text_cp(0x3C)
            self.st = S_RDATA
            return False
        if st == S_RSL:
            r = self.rname
            if self.rk < len(r) and lower(c) == r[self.rk]:
                self.rk += 1
                return True
            if self.rk == len(r) and (c in WS or c in (0x2F, 0x3E)):
                if c == 0x3E:
                    self.raw_end()
                else:
                    self.rend = True
                    self.st = S_ENDSKIP
                return True
            if self.rcap:
                self.text_cp(0x3C)
                self.text_cp(0x2F)
                for b in r[:self.rk]:
                    self.text_cp(b)
            self.st = S_RDATA
            return False
        raise AssertionError(st)

    def grow(self, b, c):
        if len(b) <= NAMEMAX:
            b.append(lower(c))

    def end(self):
        if self.full:
            return
        if self.es != E_NONE:
            self.ent(None)
        if self.st == S_TEXT or self.plain:
            self.dflush(self.text_cp)
        self.flush()

    # ------------------------------------------------------------ the dump
    def dump(self):
        o = bytearray(b'VWM1')
        o += bytes([self.cs, 1 if self.full else 0, len(self.title)]) + self.title
        if self.base is None:
            o += b'\xff\xff'
        else:
            o += len(self.base).to_bytes(2, 'little') + self.base
        o += len(self.links).to_bytes(2, 'little')
        for k, u in self.links:
            o += bytes([k]) + len(u).to_bytes(2, 'little') + u
        o += len(self.out).to_bytes(2, 'little') + self.out
        return bytes(o)


def csname(b):
    """a charset's name (lower case) -> its number; None if not known"""
    s = bytes(b).strip(b' "\'')
    for i, c in enumerate(s):
        if c in b' ;"\'':
            s = s[:i]
            break
    return CSN.get(T.cs_norm(s.decode('latin-1')))


def model(data, cs=None, plain=False):
    m = Model(cs, plain)
    m.feed(data)
    m.end()
    return m


def readable(d):
    """a dump as lines"""
    assert d[:4] == b'VWM1'
    i = 4
    cs, full, tl = d[i], d[i + 1], d[i + 2]
    i += 3
    lines = ['charset %d full %d title %r' % (cs, full, d[i:i + tl].decode('iso8859_16'))]
    i += tl
    bl = int.from_bytes(d[i:i + 2], 'little')
    i += 2
    if bl != 0xFFFF:
        lines.append('base %r' % d[i:i + bl])
        i += bl
    n = int.from_bytes(d[i:i + 2], 'little')
    i += 2
    for k in range(n):
        ln = int.from_bytes(d[i + 1:i + 3], 'little')
        lines.append('link %d %s %s' % (k, ('a', 'img', 'form', '/form', 'field')[d[i]], d[i + 3:i + 3 + ln].decode('latin-1')))
        i += 3 + ln
    sl = int.from_bytes(d[i:i + 2], 'little')
    s = d[i + 2:i + 2 + sl]
    lines.append('stream %d bytes' % sl)
    cur = ''
    j = 0
    while j < len(s):
        c = s[j]
        if c == 1:
            if cur:
                lines.append(cur)
            cur = '[%s f%02x m%d] ' % (chr(s[j + 1]), s[j + 2], s[j + 3])
            j += 4
        elif c == 2:
            cur += '{s%d}' % s[j + 1]
            j += 2
        elif c in (4, 8):
            cur += '{%s%d}' % ('a' if c == 4 else 'img', s[j + 1] | s[j + 2] << 8)
            j += 3
        elif c == 5:
            cur += '{/a}'
            j += 1
        elif c == 6:
            cur += '{%s%d:' % (chr(s[j + 1]), s[j + 2])
            j += 3
        elif c == 7:
            cur += '}'
            j += 1
        elif c == 10:
            cur += '{br}'
            j += 1
        else:
            cur += bytes([c]).decode('iso8859_16')
            j += 1
    if cur:
        lines.append(cur)
    return lines


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    data = open(sys.argv[1], 'rb').read()
    cs = csname(sys.argv[2].encode()) if len(sys.argv) > 2 else None
    m = model(data, cs)
    print('\n'.join(readable(m.dump())))

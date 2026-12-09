#!/usr/bin/env python3
"""Gate web (DECISIONS V341): the pages of the gate's own, besides
veranda-dist/web-samples' saved ones: each a (name, body bytes, the
charset its header names or None, its content type). tests/web_server.py
serves them, tests/check_web.py models them.

  polish.html      Polish in UTF-8: letters, entities (&Aogon; ... &zdot;),
                   numeric ones, the set's own and folded characters
  polish1250.html  the same text in windows-1250 (no charset in the header:
                   its <meta charset>)
  polish88592.html the same in ISO-8859-2 (the header's charset)
  edge.html        the tokenizer's corners: comments, a declaration, raw text
                   with "</" in it, a title with "<" and an entity, attributes
                   quoted and not, with entities and without values, broken
                   UTF-8, C1 entities, a legacy entity without ";", unknown
                   ones, long names, nested lists and quotes, pre with tabs,
                   tables, fields, svg and select left out, a centred div, an
                   empty link, a link round a picture, an address too long
  plain.txt        text/plain
  long.html        more than 64,000 bytes of text: cut
  links.html       2,100 links (the table holds 2,048)
  look.html        (V365) veranda-dist/web-design/mock.py's typography page:
                   h1 at double size, Polish, h2 and its rule, bullets, an
                   ordered list, a quote, pre, the rule, a table, a link
  pics.html        (V395) pictures in a page: an interlaced GIF of a few
                   colours (each its own), a PNG sky of many (diffused), a JPEG too large
                   for the column's tiles (a placeholder: the full view), a
                   progressive JPEG, one that is not there (404); captions
                   from alt, and made
  slowpics.html    a picture that comes slowly (stopped with Esc)
(V460-V467, stage W5's session, tests/web_play.c's w5)
  polish1252.html  Polish in windows-1252 (no charset named: HTML 5's
                   default): its own letters (ó, Ó) as bytes, the others as
                   entities, named and numeric; every byte $80-$FF
  (polish1250.html and polish88592.html have every byte $80-$FF too)
  entities.html    every named entity Veranda Web knows (mktab.py's ENT, a
                   list item each: "name: &name;"), HTML 5's Greek capitals,
                   a few without their ";"
  table.html       tables: a header row (th: bold), 2, 3 and 4 columns, an
                   empty cell, a long cell, a row of 5 (a gap between cells)
  refresh.html     <meta http-equiv=refresh content="2; url=/p/table.html">:
                   followed after 2 s
  refresh30.html   a refresh of 30 s: shown, not followed
  tall.html        (V468) a picture 700 pixels high: made smaller to 512 (64
                   tile rows), not refused
  badpics.html     (V468, the modem's session) the tall picture, a damaged
                   GIF, a GIF 20,000 pixels wide, an RLE BMP: the modem's
                   statuses 0, 6, 9 and 5 in their placeholders
The pictures (PICS: their paths and bytes): made by tests/gif_ref.py,
png_ref.py and jpeg_ref.py (Pillow's JPEG), nothing downloaded.

MIT licence (see LICENSE)."""

PL = 'Zażółć gęślą jaźń. ZAŻÓŁĆ GĘŚLĄ JAŹŃ.'
import html.entities as _he
ENTNAMES = {k[:-1]: ord(v) for k, v in _he.html5.items() if k.endswith(';') and len(v) == 1 and k[0].isalpha()
            and k[:-1] in ('Aogon', 'aogon', 'Cacute', 'cacute', 'Eogon', 'eogon', 'Lstrok', 'lstrok', 'Nacute',
                           'nacute', 'Oacute', 'oacute', 'Sacute', 'sacute', 'Zacute', 'zacute', 'Zdot', 'zdot')}


def polish_body(enc):
    t = ('<!DOCTYPE html><html><head>%s<title>Polski: %s</title></head><body>\n'
         '<h1>Pchnąć w tę łódź jeża</h1>\n<p>%s</p>\n'
         '<p>Encje: &Aogon;&aogon; &Cacute;&cacute; &Eogon;&eogon; &Lstrok;&lstrok; &Nacute;&nacute; '
         '&Oacute;&oacute; &Sacute;&sacute; &Zacute;&zacute; &Zdot;&zdot;.</p>\n'
         '<p>Liczby: &#260;&#261; &#x141;&#x142; &#8222;cudzysłów&#8221; &#8211; myślnik &#8230; '
         '&#8364; 100 z&#322;</p>\n'
         '<ul><li>Łódź</li><li>Kraków</li><li>Gdańsk</li></ul>\n'
         '<p><a href="/strona?miasto=%%C5%%81%%C3%%B3d%%C5%%BA">Łódź (link)</a></p>\n'
         '</body></html>\n')
    meta = '<meta charset="%s">' % enc if enc != 'utf-8' else '<meta charset="utf-8">'
    return (t % (meta, PL, PL)).encode(enc)


def charset_page(enc, label, how):
    """(V462) Polish in enc: the letters enc has as bytes, the others as
    entities (named and numeric, alternately); every byte $80-$FF after;
    the charset named by how: 'meta', 'http' (the <meta http-equiv>) or
    None (the header's, or none)"""
    t = []
    for i, c in enumerate(PL):
        try:
            t.append(c.encode(enc))
        except UnicodeEncodeError:
            n = [k for k, v in ENTNAMES.items() if v == ord(c)]
            t.append(('&%s;' % n[0] if n and i % 2 else '&#%d;' % ord(c)).encode())
    pl = b''.join(t)
    head = b''
    if how == 'meta':
        head = b'<meta charset="' + label.encode() + b'">'
    elif how == 'http':
        head = b'<meta http-equiv="Content-Type" content="text/html; Charset=' + label.encode() + b'">'
    return (b'<html><head>' + head + b'<title>Polski (' + label.encode() + b'): ' + pl + b'</title></head><body>\n<h1>'
            + pl + b'</h1>\n<p>' + pl + b'</p>\n<p>Bytes: ' + bytes(range(0x80, 0x100)) + b'</p>\n</body></html>\n')


def entities():
    """(V461) every named entity known: a list item each"""
    import importlib.util
    import os
    sp = importlib.util.spec_from_file_location('mktab', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                                                                      'apps', 'web', 'mktab.py'))
    T = importlib.util.module_from_spec(sp)
    sp.loader.exec_module(T)
    out = ['<html><head><title>Entities</title></head><body><h1>Entities</h1><ul>']
    for n, _ in T.ENT:
        out.append('<li>%s: &%s;</li>' % (n, n))
    out.append('</ul><p>Without their ";": &amp &lt &gt &quot &nbsp &copy &reg &trade &aogon;</p></body></html>')
    return '\n'.join(out).encode()


TABLE = '''<html><head><title>Tables</title></head><body>
<h1>Tables</h1>
<p>Two columns, a header:</p>
<table><tr><th>City</th><th>Weather</th></tr><tr><td>Krak&oacute;w</td><td>Snow</td></tr>
<tr><td>Gda&#324;sk</td><td>Wind</td></tr></table>
<p>Three columns, an empty cell, a long one:</p>
<table border=1>
<tr><th>Day</th><th>Temp</th><th>Sky</th></tr>
<tr><td>Mon</td><td>8 C</td><td>Showers</td></tr>
<tr><td>Tue</td><td></td><td>Sun</td></tr>
<tr><td>Wed</td><td>11 C</td><td>Cloud early, then sun all afternoon and a clear evening</td></tr>
</table>
<p>Four columns:</p>
<table><tr><td>a</td><td>bb</td><td>ccc</td><td>dddd</td></tr><tr><td>1</td><td>22</td><td>333</td><td>4444</td></tr></table>
<p>Five columns read across:</p>
<table><tr><td>one</td><td>two</td><td>three</td><td>four</td><td>five</td></tr></table>
<p>After the tables.</p>
</body></html>
'''

REFRESH = '''<html><head><meta http-equiv="Refresh" content="2; URL='/p/table.html'"><title>Moving</title></head>
<body><h1>Moving</h1><p>This page moves on to the tables in 2 seconds.</p></body></html>
'''

REFRESH30 = '''<html><head><title>Later</title><meta http-equiv="refresh" content="30;url=/p/look.html"></head>
<body><h1>Later</h1><p>This one moves on after 30 seconds: Veranda Web shows where, and stays.</p></body></html>
'''


def edge():
    s = b"""<!DOCTYPE html PUBLIC "-//W3C//DTD HTML 4.01//EN">
<html><head><TITLE>Edge &amp; corners: a &lt; b <b>not bold</b></title>
<script>if (a < b && c > d) { document.write("</p><b>"); } // </scrip t> </script>
<style type="text/css">p { color: red } /* <p>not a tag</p> */</style>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8">
<title>A second title</title>
</head><BODY bgcolor=white>
<!-- a comment with <tags> and -- dashes --><!---->
<? a processing instruction ?>
<P ALIGN=CENTER>Centred paragraph,   with    spaces
and a line feed.</P>
<p>Entities: &amp; &lt;&gt; &quot;q&quot; &apos;s &nbsp;nbsp &copy 2025 &reg &unknown; &amp5 &#; &#x; &#65;&#x42;&#X43;
&#150; &#128; &#0; &#1114112; &#55296; &bogusbogusbogus; &trade; &hellip; &mdash; &bull; &pound;10</p>
<p>UTF-8: caf\xc3\xa9 na\xc3\xafve \xe2\x80\x9cquoted\xe2\x80\x9d \xe2\x80\x98single\xe2\x80\x99 broken:\xc3( \xe2\x82 \xff\xfe
 emoji:\xf0\x9f\x98\x80 cut\xc3</p>
<div align="center"><div>centred div's child</div></div><div>not centred</div>
<ul><li>one<li>two<ul><li>two-a</li><li>two-b<ol><li>i</li><li>ii</li><li>iii</li></ol></li></ul></li><li>three</li></ul>
<ol><li>first</li><li>second<p>a paragraph in it</p>more of it</li></ol>
<blockquote>A quote<blockquote>within a quote</blockquote>back</blockquote>
<pre>
	tab	stops
  two  spaces &amp; <b>bold</b>
</pre>
<table><tr><td>a</td><td> b </td><th>c</th></tr><tr><td>d</td><td></td><td>f</td></tr></table>
<form action=/search><input type=text name=q size=40 value="caf&eacute;"> <input type="submit"> <input type=submit value='Go &amp; see'>
<input type=radio checked name=r> <input type="checkbox"> <input type=hidden value=x> <input type=password size=0>
<input type=button> <input type="text" size="999"></form>
<p>svg: <svg width=10><text>hidden</text><svg><g/></svg></svg>after <select><option>no</option></select>select
<math><mi>x</mi></math>.</p>
<p><a href="/empty"></a><a name=anchor>no href</a> <a href='/q?a=1&amp;b=2&copy=3&amp'>amp link</a>
<a href = "  /spaced  ">spaced</a> <A HREF=/unquoted?x=1>unquoted</A> <a href="/one" href="/two">first wins</a></p>
<p><a href="/pic"><img src="/img.gif" alt="A  picture &amp; more" width=10 height=10></a> after the picture</p>
<p><img src=/noalt.png></p><img alt="no src">
<p>Bold <b>b <i>bi</i></b> <strong>s</strong> <em>e</em> <u>u</u> <small>sm</small> <code>c</code> <tt>t</tt> x</p>
<p>a<br>b<br><br><br>c<br></p><br><br>
<h2>H2</h2><h4>H4</h4><h6 align=center>H6</h6>
<hr>
<center>Centre<p>in</p></center>
<p><abcdefghijklmnop>long tag</abcdefghijklmnop> <x-y attr=1>custom</x-y> a < b > c &lt;</p>
<textarea name=t><p>not parsed</p></textarea><iframe src=/f>no</iframe><noscript><p>no</p></noscript>
<dl><dt>term</dt><dd>definition</dd></dl>
<p>A long address: <a href="/""" + b'x' * 1100 + b"""">too long</a> and <a href=/ok>ok</a></p>
<base href="/base/"><base href="/second/">
<p>The end &amp</p>
</body></html>
"""
    return s


def long_page():
    out = ['<html><head><title>Long</title></head><body>']
    i = 0
    while sum(len(x) for x in out) < 90000:
        out.append('<p>Paragraph %d: the quick brown fox jumps over the lazy dog, again and again.</p>\n' % i)
        i += 1
    out.append('</body></html>')
    return ''.join(out).encode()


def links_page():
    out = ['<html><head><title>Links</title></head><body><p>']
    for i in range(2100):
        out.append('<a href="/l%d">%d</a> ' % (i, i))
    out.append('</p></body></html>')
    return ''.join(out).encode()


def plain():
    return 'Plain text.\n\tA tab, <b>no tags</b> &amp; no entities.\nZażółć gęślą jaźń.\r\nEnd.\n'.encode('utf-8')


LOOK = '''<html><head><title>Veranda Web: how pages look</title></head><body>
<h1>How pages look</h1>
<p>Veranda Web reads simple pages: text, headings, lists, quotes, links and small pictures. It reads <b>Polish</b> too:
Zażółć gęślą jaźń. ZAŻÓŁĆ GĘŚLĄ JAŹŃ.</p>
<h2>Lists</h2>
<ul><li>A bullet item, wrapped like a paragraph when it is long enough to need a second line.</li>
<li><a href="/x">A link in a list</a></li></ul>
<ol><li>First step</li><li>Second step</li></ol>
<blockquote><p>A quotation has a coloured bar beside it, a card wide, on every line it takes.</p></blockquote>
<h3>Preformatted text</h3>
<pre>10 PRINT "HELLO, X16"
20 GOTO 10
  columns   are   kept</pre>
<hr>
<table><tr><td>Mon</td><td>8 C</td><td>Showers</td></tr><tr><td>Tue</td><td>11 C</td><td>Sun</td></tr></table>
</body></html>
'''


PICS_PAGE = '''<html><head><title>Pictures</title></head><body>
<h1>Pictures</h1>
<p>A drawing in a few colours, each its own:</p>
<p><img src="/pics/kite.gif" alt="A kite, a GIF"></p>
<p>A sky in many colours, diffused:</p>
<img src="/pics/sky.png">
<p>A photograph too large for the page: a click shows it.</p>
<img src="/pics/photo.jpg" alt="Harbour photograph">
<p>A progressive JPEG, then a picture that is not there:</p>
<img src="/pics/prog.jpg">
<img src="/pics/missing.png" alt="Missing">
<p>The end of the pictures.</p>
</body></html>
'''

SLOW_PAGE = '''<html><head><title>A slow picture</title></head><body>
<h1>A slow picture</h1>
<p>This one comes slowly; Esc stops it.</p>
<img src="/slowpic/sky.png" alt="Slow sky">
<p>After it.</p>
</body></html>
'''


def sky():
    """a PNG of a sky, a sun and hills in many colours (RGB, 200 x 90)"""
    import png_ref
    w, h = 200, 90
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            hill = 60 + int(12 * __import__('math').sin(x / 23.0)) + (x * 7 % 5)
            if (x - 150) ** 2 + (y - 22) ** 2 < 150:
                c = (255, 220 - (y % 7) * 3, 90)
            elif y > hill:
                c = (40 + (x * 3 + y) % 60, 120 + (y - hill) * 2, 50 + (x % 30))
            else:
                c = (90 + y, 150 + y // 2, 235 - (x // 8))
            row += list(c)
        rows.append(bytes(row))
    return png_ref.png(w, h, 8, 2, rows, choose=lambda y: y % 5)


def kite():
    """an interlaced GIF of 7 colours (120 x 64): a kite on a sky over a field"""
    import gif_ref
    w, h = 120, 64
    ix = []
    for y in range(h):
        row = []
        for x in range(w):
            c = 0                                       # sky
            if (x - 30) ** 2 // 4 + (y - 14) ** 2 < 60:
                c = 1                                   # a cloud
            if abs(x - 84) + abs(y - 20) * 2 < 22:
                c = 2 if x < 84 else 3                  # the kite's halves
            if y > 30 and abs((x - 84) - (y - 30) * 0.6) < 0.8 and y < 52:
                c = 4                                   # its string
            if y >= 52:
                c = 5 if (x + y) % 9 else 6             # the field
            row.append(c)
        ix.append(row)
    pal = [(140, 200, 250), (255, 255, 255), (230, 40, 40), (250, 210, 30), (60, 60, 60), (70, 160, 60), (40, 120, 40),
           (0, 0, 0)]
    return gif_ref.gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=3, inter=1)], pal)


TALL_PAGE = '''<html><head><title>A tall picture</title></head><body>
<h1>A tall picture</h1>
<p>700 pixels high: made smaller to 512.</p>
<img src="/pics/tall.gif" alt="Tall stripes">
<p>After it.</p>
</body></html>
'''

BAD_PAGE = '''<html><head><title>Pictures the modem refuses</title></head><body>
<p>Tall, damaged, too wide, an RLE BMP:</p>
<img src="/pics/tall.gif">
<img src="/pics/bad.gif">
<img src="/pics/huge.gif">
<img src="/pics/rle.bmp">
<p>The end.</p>
</body></html>
'''


def bad_pictures():
    """(V468) a tall GIF (40 x 700), a damaged GIF, one 20,000 pixels wide,
    an RLE8 BMP (the modem's firmware: statuses 0, 6, 9, 5)"""
    import struct
    import gif_ref
    pal = [(200, 40, 40), (40, 160, 60), (40, 80, 200), (240, 220, 60)]
    w, h = 40, 700
    tall = gif_ref.gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=[[(y // 50 + x // 10) % 4 for x in range(w)] for y in range(h)],
                                   m=2)], pal)
    good = gif_ref.gif(64, 32, [dict(x=0, y=0, w=64, h=32, ix=[[(x ^ y) & 3 for x in range(64)] for y in range(32)], m=2)],
                       pal)
    bad = good[:13] + b'\x2c' + bytes(9) + bytes([2, 200]) + bytes((i * 37) & 255 for i in range(200))
    huge = gif_ref.gif(20000, 2, [dict(x=0, y=0, w=20000, h=2, ix=[[x & 3 for x in range(20000)] for y in range(2)], m=2)],
                       pal)
    data = bytes([8, 1, 0, 0, 8, 2, 0, 1])
    pal8 = b''.join(bytes([b, g, r, 0]) for r, g, b in pal) + b'\0' * (256 - 4) * 4
    hdr = struct.pack('<IiiHHIIiiII', 40, 8, 2, 1, 8, 1, len(data), 2835, 2835, 256, 0)
    off = 14 + 40 + len(pal8)
    rle = b'BM' + struct.pack('<IHHI', off + len(data), 0, 0, off) + hdr + pal8 + data
    return {'/pics/tall.gif': tall, '/pics/bad.gif': bad, '/pics/huge.gif': huge, '/pics/rle.bmp': rle}


def pictures():
    """the gate's pictures: path -> bytes"""
    import jpeg_ref
    d = {'/pics/kite.gif': kite(), '/pics/sky.png': sky(),
         '/pics/photo.jpg': jpeg_ref.make('photo'), '/pics/prog.jpg': jpeg_ref.make('progressive')}
    d.update(bad_pictures())
    return d


_PICS = {}


def picture(path, samples):
    """a picture's bytes by its path (the stand-in's): the saved samples'
    and the gate's own; None for none"""
    import os
    if path.startswith('/slowpic/'):
        path = '/pics/' + path[9:]
    if path == '/img/frogfind.gif':
        return open(os.path.join(samples, 'frogfind-logo.gif'), 'rb').read()
    if path.startswith('/thumbnail'):
        return open(os.path.join(samples, 'frogfind-thumb.jpg'), 'rb').read()
    if not _PICS:
        _PICS.update(pictures())
    return _PICS.get(path)


def pages():
    return [
        ('pics.html', PICS_PAGE.encode('utf-8'), 'utf-8', 'text/html'),
        ('slowpics.html', SLOW_PAGE.encode('utf-8'), 'utf-8', 'text/html'),
        ('polish.html', polish_body('utf-8'), 'utf-8', 'text/html'),
        ('polish1250.html', polish_body('windows-1250'), None, 'text/html'),
        ('polish88592.html', polish_body('iso-8859-2'), 'iso-8859-2', 'text/html'),
        ('pl1250.html', charset_page('cp1250', 'windows-1250', 'meta'), None, 'text/html'),
        ('pl88592.html', charset_page('iso8859_2', 'ISO_8859-2', 'http'), None, 'text/html'),
        ('edge.html', edge(), None, 'text/html'),
        ('plain.txt', plain(), 'utf-8', 'text/plain'),
        ('long.html', long_page(), 'utf-8', 'text/html'),
        ('links.html', links_page(), 'utf-8', 'text/html'),
        ('look.html', LOOK.encode('utf-8'), 'utf-8', 'text/html'),
        ('polish1252.html', charset_page('cp1252', 'windows-1252', None), None, 'text/html'),
        ('entities.html', entities(), 'utf-8', 'text/html'),
        ('table.html', TABLE.encode('utf-8'), 'utf-8', 'text/html'),
        ('refresh.html', REFRESH.encode('utf-8'), 'utf-8', 'text/html'),
        ('refresh30.html', REFRESH30.encode('utf-8'), 'utf-8', 'text/html'),
        ('tall.html', TALL_PAGE.encode('utf-8'), 'utf-8', 'text/html'),
        ('badpics.html', BAD_PAGE.encode('utf-8'), 'utf-8', 'text/html'),
    ]

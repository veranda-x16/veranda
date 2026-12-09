# Veranda PDF

Veranda PDF reads PDF files: it shows their text, a page at a time, in
the screen's own font. The lines of a paragraph are joined again and
wrapped at the width of the screen, so nothing is cut at the right
edge. Version 1.2. It is in `/VERANDA/APPS/Office`.

It shows text only. Pictures appear as the line `[picture]`; the
PDF's own fonts, colours and layout are not drawn.

![Veranda PDF showing a letter exported from Veranda Write](img/pdf-letter.png)

## Start it

- Double-click a `.pdf` file on the desktop.
- Double-click **Veranda PDF** in `/VERANDA/APPS/Office`: the Open box
  appears. **File > Open...** (Ctrl+O, or Esc) shows it again.

Opening a PDF takes a moment: Veranda PDF reads the file's table of
contents and its first page. The other pages are read when you go to
them, and kept in memory while there is room, so going back is quick.

Veranda PDF remembers the page you were reading in each of the last 16
PDF files you opened: open one of them again and it starts at that
page. (A file that was changed since, or moved to another folder,
starts at its first page.) The list is kept in the file `PDF.PAGES` in
`/VERANDA/.SYSTEM`.

## Moving through a PDF

The status bar says which page is shown: **Page 3 of 12**.

| Key | Does |
|---|---|
| Down, Up | a line; past the end of a page, the next (or the previous) page |
| PgDn (or Space), PgUp | a screen; past the end of a page, the next (or the previous) page |
| Right, Left (or Ctrl+Right, Ctrl+Left) | the next page, the previous page |
| Home, End | the first page, the last page |
| Ctrl+T | the contents (the PDF's bookmarks) |
| Ctrl+F, Ctrl+G | Find, Find again |
| Ctrl+Shift+G | Go to page |
| Esc, Ctrl+O | the Open box |
| Ctrl+Q | Quit |

A click on the scroll bar's arrows moves a line, a click on its track a
screen.

## Menus

| Menu | Items |
|---|---|
| Veranda PDF | About Veranda PDF, Quit (Ctrl+Q) |
| File | Open... (Ctrl+O) |
| Go | Contents... (Ctrl+T), Find... (Ctrl+F), Find again (Ctrl+G), Go to page... (Ctrl+Shift+G), Next page, Previous page, First page, Last page |

- **Contents...** lists the PDF's bookmarks (its outline: the chapters
  and sections that other PDF readers show at the side), each indented
  by its level, with its page number at the right. The item of the
  page you are reading is chosen. Up and Down choose another one
  (PgUp, PgDn, Home and End too); Return, or a click on an item, goes
  to its page; Esc goes back to the page you were reading. An item
  with no page number points outside the PDF (a web address, for
  example). A PDF without bookmarks says so in the status bar.
- **Find...** looks for a word from where you are, through the following
  pages and then from the first page. Case does not matter, also for
  Polish letters (Ą and ą). The word found is shown reversed.
- **Go to page...** asks for a page number.

![The Go to page box](img/pdf-goto.png)

## What it reads

- PDF files of any version: the classic cross-reference table and the
  compressed one of PDF 1.5 and later (a cross-reference stream), also
  both in one file, and files that were changed and saved again. Objects
  kept in compressed object streams, as most PDF files made today have
  them, are read too. A file whose table is damaged or missing is
  repaired as it opens: Veranda PDF finds its parts by reading it
  through, which takes longer.
- Pages stored as they are, or compressed with Flate (the usual way),
  LZW or RunLength, also written as text (ASCII85 or ASCIIHex) and with
  several of these in a row.
- Text in the PDF's fonts with the usual encodings (WinAnsi, Standard,
  Mac Roman, and fonts that list their own characters by name), and
  through the table of characters a font carries (its ToUnicode map):
  so also the fonts of office programs such as LibreOffice and Word, and
  of web browsers, whose codes are their own or two bytes long.
  Polish letters and the other letters of Veranda's character set show
  as themselves; a letter the set does not have shows without its
  accent. Ligatures (fi, fl) show as their letters, curly quotes as
  quotes, dashes as `-`, bullets as `·`. A character with no near
  letter in the set, such as a Greek or Cyrillic one, shows as `?`.
- The layout of the text: lines, spaces between words (also when a PDF
  places each word on its own), paragraphs, lists, headings in a larger
  size. Lines of a table of contents (with dots or a page number far to
  the right), the rows of a table, list items (also with a bullet set
  apart from the text) and numbered headings such as `2.1` each start a
  line of their own.
- Encrypted PDFs that open without a password: those "protected"
  against copying, printing or changes, as many forms, statements and
  downloaded documents are. They are decrypted as they are read, with
  RC4 (keys of 40 to 128 bits) or AES with keys of 128 bits. Their
  pages take a little longer to read.
- Bookmarks (the outline): see **Contents...** above. Their titles may
  be in any of the encodings PDF files use for them; Polish letters
  show as themselves.

## What it does not read (yet)

- **Pictures**: each shows as `[picture]`. A PDF of pictures only, as a
  scanned document is, is refused: "No text in this PDF".
- **PDFs that need a password to open** are refused: "This PDF needs a
  password". Veranda PDF does not ask for passwords. Save or print such
  a file again without the password on another computer.
- **PDFs encrypted with AES-256** (the newest kind, with keys of 256
  bits) are refused: "This PDF's encryption cannot be read". So is a
  PDF protected by a security plug-in other than the standard one.
- **Fonts with two-byte codes and no table of characters** (some PDFs in
  Chinese, Japanese or Korean, and a few others): their text is left out
  and the page ends with a note, "[Some text on this page is in fonts
  that this version of Veranda PDF cannot read.]". The status bar says
  so too.
- Forms, links, annotations and the page's columns: the text comes in
  the order the PDF draws it. Page headers and footers stay in the text
  of each page.

## Sizes

| What | At most |
|---|---|
| A file | 16 MB (it is read from the card, not loaded) |
| Pages | 4,000 |
| A page's text | 16,000 characters (the rest is cut; the status bar says so) |
| A page's lines on the screen | 4,000 |
| A page's fonts, pictures | 24 each |
| Objects of a file | 16,379 |
| Different characters of one two-byte font | 512 (the rest show as `?`) |
| Items of the contents | 160 (about 7,500 characters of titles); 9 levels, indented up to 7 |
| Documents whose page is remembered | 16 |

Veranda PDF needs at least 24 free RAM banks (192 KB) and uses up to 52
(416 KB): up to 32 of them keep the pages' text already read (one of
them the contents), 6 the places of the file's parts, 4 the parts of
the file it has unpacked and 2 the tables of its fonts. With fewer free
banks it keeps fewer pages in memory and reads them again from the card
when you go back.

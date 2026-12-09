/* Veranda Web: what the parts share (DECISIONS V340-V343).

   main.c   main RAM: the start, the main loop's pass (tick), the fetch's
            sink (gzip's header and trailer around inflate, the bytes to
            the tokenizer), the overlays' doors, the helpers both
            overlays use, the switcher's aside routine
   http.c   main RAM: HTTP/1.1 on vrnet (Veranda Update's, V130 and
            V210, made general: the headers a page needs, 1 KB
            addresses, gzip asked for, a connection kept a host)
   doc.c    main RAM: the page in RAM banks (its stream, its rows, its
            links, the addresses' heap and its spill file), the history
   crc32.s  main RAM: CRC-32 (the SDK's src/pic, V300)
   ui.c     overlay 1 (appBank, mapped for good): the window's
            workings: the address line, scrolling, the keys, the mouse,
            the menus, the links visited
   tk.s     main RAM: typekit's door and its parameters (tkp)
   html.c   overlay 2: the HTML tokenizer and the page's model (charsets,
            entities, folds: tables.h, apps/web/mktab.py)
   inflate.s, gzip.c   overlay 3: the SDK's (src/pic; inflate with an
            end of its input given, INFL_EOF, V342)
   model.c  main RAM: the page's model, the stream's items (html.h)
   url.c    overlay 4: addresses (RFC 3986)
   chrome.c overlay 5: the window's chrome (the title band, the toolbar,
            the sheet, the scroll bar, the status bar), the palette
   tags.c, ent.c       overlay 6: what each tag does; the entities' and
            the charsets' names
   typekit.s overlay 7: the renderer (text in the UI and system fonts,
            the ROM's cells, pictures, lines, papers, rows moved)
   lay.c    overlay 8: the rows (a block wrapped to the column)
   draw.c   overlay 9: a row drawn; the link under a click; the status
            bar's texts
   nav.c    overlay 10 (stage W3, V370-V377): the forms' fields, the
            search field, Simplify, sites always simplified, the settings,
            Find, the history, the start's rest
   marks.c  overlay 11: the Bookmarks page and the bookmarks
   ours.c   overlay 8 (with lay.c): the pages of ours (start, Settings,
            the size warning), the cache of 2 pages
   status.c overlay 5 (with chrome.c): the status bar's right part, a
            failed fetch's boxes, a download's name, the menus' places
   text.c   overlay 6 (with tags.c): a page saved as text
   pic.c    overlay 12 (stage W4, V390-V395): a page's pictures: the
            table, fetched after the text, decoded twice, the tiles and
            palette rows, the rows' heights, the full view, Esc
   quant.c, qpx.s      overlay 13: a picture's 15 colours, the
            diffusion, its tiles
   picgif.c, pnear.s   overlay 14 with the SDK's jpghdr.c, gif.c and
            giflzw.s (its tables in VRAM): GIF's palette and scaling
   psinks.s overlays 15 (with jpegcore.s) and 16 (with png.c, pngcore.s):
            the decoders' sinks
   picdraw.c overlay 16: a picture's row drawn (its tiles' map entries,
            its placeholder), a caption made, the full view's area
   pdoor.s  main RAM: the doors between the pictures' overlays
   (stage W5, V460-V469) entl.s: the entities' lookup, beside ent.c's
            three tables (overlays 6, 14, 11); meta.s (overlay 4): a
            <meta> refresh; ptext.c: the panels' words and pictures
            (overlay 11's data; the test build's 18); chrome.c draws the
            panels, draw.c holds the RecoverVector's body

   MIT licence (see LICENSE). */
#ifndef WEB_H
#define WEB_H

#define RAMBANK (*(volatile unsigned char *)0)

/*--------------------------------------------------------------- addresses */
#define URLMAX   1024           /* an address with its 0 (FrogNews' are up to 695) */
#define HOSTMAX  64
#define TITLEMAX 80
extern char cur[URLMAX];        /* the page shown ("": none) */
extern char hurl[URLMAX];       /* the one asked for (http.c; a redirect's address replaces it) */
extern char rel[URLMAX];        /* an address as written (a link's, a Location's, an attribute's) */
extern char title[TITLEMAX];    /* the page's <title> (Veranda's set) */

/*--------------------------------------------------------------- the page (doc.c) */
#define DOCBANKS  8             /* the stream: 64,000 bytes at most (V341) */
#define ROWBANKS  3             /* the rows: 12 bytes each, 2,048 */
#define LINKBANKS 1             /* the links: 4 bytes each, 2,048 */
#define HEAPBANKS 4             /* the addresses: 32 KB, then WEB.URL on the card */
#define ALLBANKS  (DOCBANKS + ROWBANKS + LINKBANKS + HEAPBANKS)
                                /* (the history: the loader's two spare banks, V390) */
#define CACHEBANKS 4            /* the cache: 2 pages of 16 KB (V373), after crcbank */
#define CACHEB    (ALLBANKS + 1) /* (doc_bank's: the cache's first) */
#define DOCLIMIT  64000u
#define ROWMAX    2048
#define LINKMAX   2048
#define HEAPSIZE  32768u
#define HISTMAX   14

/* the stream's codes (tests/web_model.py) */
#define C_BLK   1               /* K F M: a block */
#define C_STY   2               /* S */
#define C_LNK   4               /* lo hi */
#define C_LEND  5
#define C_WID   6               /* K A ... C_WEND */
#define C_WEND  7
#define C_IMG   8               /* lo hi */
#define C_TAB   9               /* (V460) a table's next cell: its tab stop */
#define C_NL    10
#define K_P 'P'
#define K_H 'H'
#define K_L 'L'
#define K_R 'R'
#define K_T 'T'
#define K_I 'I'
#define ST_BOLD   1
#define ST_ITALIC 2
#define ST_SMALL  4
#define ST_CODE   8
#define ST_UNDER  16

extern unsigned char doc_bank;  /* the first of ALLBANKS */
extern unsigned int doc_len;    /* the stream's bytes */
extern unsigned int doc_rows;   /* the rows laid out */
extern unsigned int doc_tot;    /* the page's card rows laid out (lay.c) */
extern unsigned int doc_links;
extern unsigned char doc_forms;  /* the form's records in the links (V370) */
#define L_LINK  0               /* the links' kinds */
#define L_PIC   1
#define L_FORM  2
#define L_FEND  3
#define L_FIELD 4
extern unsigned char doc_full;  /* cut: more came than fits */
extern unsigned char doc_done;  /* all of it came */
extern unsigned long heap_len;  /* the heap's bytes (past HEAPSIZE: the spill file's) */
extern unsigned char heap_bad;  /* the spill file failed */
void doc_clear(void);
void __fastcall__ doc_put(const unsigned char *b, unsigned char n);     /* at doc_len */
void __fastcall__ doc_get(unsigned int o, unsigned char *b, unsigned int n);
unsigned long __fastcall__ heap_add(const char *s, unsigned int n);     /* 0xFFFFFF: failed */
unsigned int __fastcall__ heap_get(unsigned long o, char *s);           /* into s (URLMAX), its length */
unsigned char __fastcall__ link_add(unsigned long o, unsigned char kind);  /* 0: full */
unsigned char __fastcall__ link_get(unsigned int i, char *s);           /* its address into s; its kind (0xFF bad) */
unsigned char __fastcall__ link_vis(unsigned int i);                    /* link i visited */
void __fastcall__ link_setvis(unsigned int i);
void spill_end(void);                   /* the spill file closed (a page's end) */
unsigned char __fastcall__ link_kind(unsigned int i);                   /* L_* */

/* crcbank (doc_bank + ALLBANKS): CRC-32's table $A000, the page's links
   visited $A400 (a bit each), its fields $A500 (V371), the text fields'
   values $A900, the links visited ever $B000 (url.c's) */
#define CB_VBITS 0xA400
#define CB_FLD   0xA500
#define FLDMAX   128
#define CB_EDIT  0xA900
#define EDITMAX  8
#define EDITLEN  96             /* a value: its length, then its bytes (95 at most) */
/* the page's pictures (pic.c, V391): 32 entries of struct pic at $AC00 */
#define CB_PIC   0xAC00
#define PMAX     32
struct pic {
    unsigned int row;           /* its RT_IMG row */
    unsigned int link;          /* its address (a link of kind L_PIC) */
    unsigned int w, h;          /* its size (pixels); PI_MISS with why 0: w the HTTP status */
    unsigned long n;            /* its bytes */
    unsigned int ta, tb;        /* its tiles: tk tile rows from ta, the rest from tb */
    unsigned char st;           /* P_* */
    unsigned char kind;         /* K_* (0: not known) */
    unsigned char why;          /* PI_MISS: 0 a status, 1 not a picture, 2 damaged, 3 not loaded;
                                   PI_WAIT 9: no room for it (tried when the page moves) */
    unsigned char sz;           /* its footprint its own (tw x th cards), else 24 cards across */
    unsigned char tw, th, tk;
    unsigned char prow;         /* its palette row (2-10), 0: its tiles not held */
    unsigned char npal;         /* (V471) its palette rows from prow on (0, 1: one; the modem's
                                   1.1: up to 9, each tile's in VRAM's PTAB) */
    unsigned char nq;           /* (V471) the rows asked of the modem's 1.1 for it (0: not asked) */
};
#define PTAB 0xEC00             /* (V471) VRAM $1EC00 + t: tile t's palette row less its picture's
                                   prow (the modem's 1.1: several palettes; 0 else) */
#define PI_WAIT 0                /* not fetched yet */
#define PI_LOAD 1                /* coming */
#define PI_DEC  2                /* decoded (its size known) */
#define PI_DONE 3                /* shown */
#define PI_MISS 4                /* not shown: why */
#define PI_BIG  5                /* larger than 32 KB or 912 tiles: the view shows it */
#define PI_PROG 6                /* a progressive JPEG or an interlaced PNG */
#define PI_STOP 7                /* stopped (Esc): a click fetches it */
#define K_GIF  1
#define K_JPG  2
#define K_PNG  3
void __fastcall__ cbx(unsigned int a, void *p, unsigned int n, unsigned char to);   /* crcbank's a: p's n bytes to it (to), or from */
/* a field shown (a $06 of the stream; its record in the links) */
struct fld {
    unsigned int off;           /* its $06 in the stream */
    unsigned int rec;           /* its record (a link, L_FIELD) */
    unsigned int form;          /* its form's record (L_FORM), 0xFFFF none */
    unsigned char k;            /* 'T' 'S' 'B' 'R' 'C' */
    unsigned char s;            /* bit 0 checked; bits 4-7 its value's slot + 1 (a text field) */
};
extern unsigned char nfld;      /* the fields in the table */
extern struct fld FL;           /* (main RAM: fld_get's) */
void __fastcall__ fld_get(unsigned char i);                             /* into FL */
void __fastcall__ fld_put(unsigned char i);                             /* from FL */
unsigned char __fastcall__ fld_find(unsigned int off);                  /* the field whose $06 is at off, 0xFF */

/* a row (lay.c's; DECISIONS V362): a line of the page */
struct row {
    unsigned int y;             /* its top: the page's card row */
    unsigned int off;           /* its first token in the stream */
    unsigned int x;             /* its x (pixels) */
    unsigned int link;          /* the link + 1 at its start, 0 none */
    unsigned char st;           /* the style at its start */
    unsigned char f;            /* its block's flags (quotes, centred, lists deep) */
    unsigned char t;            /* RT_*: its kind, height, first, last, double size */
    unsigned char m;            /* its block's mark (a heading's level, a list item's number) */
};
extern struct row RW, RW2;      /* (main RAM: BankCopy reads and writes below $A000) */
void __fastcall__ row_get(unsigned int i, struct row *r);
void __fastcall__ row_put(unsigned int i, const struct row *r);
#define RT_P     0              /* text: a paragraph */
#define RT_H     1              /* a heading */
#define RT_L     2              /* a list item */
#define RT_I     3              /* a picture's caption */
#define RT_PRE   4              /* a preformatted line */
#define RT_BAND  5              /* a preformatted block's band */
#define RT_RULE  6
#define RT_IMG   7              /* a picture (W4, V391): m its card rows, its C_IMG at off */
#define RT_KIND  7
#define RT_X2    0x20           /* double size (h1) */
#define RT_LAST  0x40           /* its block's last row */
#define RT_FIRST 0x80           /* (bits 3-4: its card rows - 1) */

/* the history: entries of 1,152 bytes, 7 a bank (the address, the title,
   the row shown; ui.c's, marks.c reads them), in the two banks the loader
   gives a program's banked overlays besides theirs and keeps nothing in
   after the start (kernel/f/load.s: record 0's padding before overlay 1,
   the last record's after it; DECISIONS V125, V390): hbank[] (main.c) */
extern unsigned char hbank[2];
#define HSIZE   1152
#define HPER    7
#define HBANK(i) (hbank[(i) >= HPER])
#define HADDR(i) ((void *)(0xA000 + ((i) % HPER) * HSIZE))

/*--------------------------------------------------------------- the tokenizer (html.c, overlay 2) */
#define CS_UTF8  0
#define CS_W1252 1
#define CS_L2    2
#define CS_W1250 3
#define CS_L16   4
extern unsigned char h_cs, h_csfixed;   /* the charset (CS_*), given (the header's or a <meta>'s) */
extern unsigned char h_plain;           /* text/plain: no tags */
extern unsigned long h_base;            /* <base href>'s heap offset, 0xFFFFFF none */
extern unsigned int h_last;             /* the last block's start in the stream */
extern unsigned int h_refresh;          /* (V463) a <meta> refresh's link + 1, 0 none */
extern unsigned char h_rdelay;          /*   its seconds (99 at most) */
void html_start_o(void);                /* (h_cs, h_csfixed, h_plain set first) */
void __fastcall__ html_feed_o(const unsigned char *b, unsigned int n);
void html_end_o(void);
extern unsigned char ob[256];           /* (main RAM) the stream's bytes before doc_put */
extern char ename[12];                  /* (main RAM) an entity's name for ent_find */

/*--------------------------------------------------------------- addresses, rows (overlay 4) */
#define U_BAD   0
#define U_HTTP  1
#define U_OTHER 2
extern unsigned char u_ret;
void u_resolve_o(void);         /* rel against the page's base (cur, its <base>) into hurl: u_ret */
void u_redirect_o(void);        /* rel (a Location) against hurl into hurl: u_ret */
void u_typed_o(void);           /* the address line's text (rel) into hurl: a host gets http://, words FrogFind */
unsigned int __fastcall__ ent_find_o(unsigned char n);  /* ename's code point, 0 none */
unsigned char __fastcall__ cs_find_o(char *s);          /* a charset's name: CS_*, 0xFF none */
void lay_start_o(void);
void lay_run_o(void);           /* the blocks that have ended laid out (to h_last; all at doc_done) */
extern unsigned int lay_end;    /* (main RAM) the stream laid out: the last row's end */
#define COLX   128              /* the reader's column: pixels 128 .. 495 (cards 16-61) */

/*--------------------------------------------------------------- HTTP (http.c) */
#define H_RUN      0xFF
#define H_OK       0
#define H_EURL     1
#define H_ECONN    2            /* could not connect: hnet */
#define H_EDROP    3            /* the connection ended before the page's end */
#define H_ETIMEOUT 4            /* nothing for 30 s */
#define H_EHDR     5            /* not HTTP */
#define H_EREDIR   6            /* more than 6 redirects */
#define H_ESTATUS  7            /* (not used: every status is a page) */
#define H_ELOCAL   8            /* the sink refused (the page's room) */
#define H_EMODEM   9
#define H_ENOCARD  10
#define H_ECANCEL  11
#define H_ETYPE    12           /* not a page (hhead said so) */
extern unsigned int hstatus;
extern unsigned long hlen;      /* Content-Length, 0xFFFFFFFF none */
extern unsigned char hredir, hchunked, hgzip, htls, hdown;   /* hdown: a redirect from https to http */
extern unsigned char hctype;    /* HT_* */
extern char hcset[24];          /* the header's charset (lower case), "" none */
extern signed char hnet;
extern unsigned long hrx;       /* the body's bytes received (as sent: gzip's packed) */
extern unsigned char hreused;   /* the connection was the kept one */
#define HT_OTHER 0
#define HT_HTML  1
#define HT_TEXT  2
extern unsigned char __fastcall__ (*hsink)(const unsigned char *b, unsigned int n);
extern unsigned char (*hhead)(void);    /* a page's headers have ended (not a redirect's): 0 not one to show */
void http_get(void);            /* hurl */
void http_cancel(void);
unsigned char http_poll(void);  /* H_RUN while it goes */
extern char host[HOSTMAX];      /* the host asked (http.c's) */

/*--------------------------------------------------------------- the fetch (main.c) */
extern unsigned char fbusy;     /* a page is coming */
extern unsigned char ferr;      /* H_* when it ended */
extern unsigned char fgzbad;    /* gzip's header, stream or trailer was wrong */
extern unsigned long fout;      /* the page's bytes (unpacked) */
extern unsigned int ft0;        /* its start (frames) */
extern unsigned char fpage;     /* the reply is the page now (its headers came) */
void f_start(void);             /* hurl */
unsigned char f_poll(void);     /* 1 when it ended (ferr) */
void f_cancel(void);

/*--------------------------------------------------------------- overlay doors (main.c) */
extern unsigned char bOv2, bOv3, bOv4, bOv5, bOv6, bOv7, bOv8, bOv9, bOv10, bOv11, bOv12, bOv13, bOv14, bOv15, bOv16, bOvT;
void html_start(void);
void __fastcall__ html_feed(const unsigned char *b, unsigned int n);
void html_end(void);
void u_resolve(void);
void u_redirect(void);
void u_typed(void);
unsigned int __fastcall__ ent_find(unsigned char n);
unsigned char __fastcall__ cs_find(char *s);
void lay_start(void);
void lay_run(void);
/* draw.c (overlay 9) */
void __fastcall__ d_page(unsigned int ra, unsigned int rb);       /* the page's card rows ra .. rb - 1 drawn */
unsigned int __fastcall__ d_hit(unsigned int x, unsigned int y);  /* the link at (x, y) + 1, 0 none, 0xFFFF a field (d_off) */
unsigned int __fastcall__ d_next(unsigned int l, signed char dir); /* the link or field (its record) shown after
                                                                     link l (before it), 0xFFFF; a field: d_off */
void __fastcall__ d_link(unsigned int l);                         /* the rows shown with link l + 1 drawn again */
void __fastcall__ d_msg(unsigned char e, unsigned int t);         /* (chrome.c's) the status bar's texts (msg, right) */
void __fastcall__ d_page_o(unsigned int ra, unsigned int rb);
unsigned int __fastcall__ d_hit_o(unsigned int x, unsigned int y);
unsigned int __fastcall__ d_next_o(unsigned int l, signed char dir);
void __fastcall__ d_link_o(unsigned int l);
void __fastcall__ d_recover_o(unsigned char u);           /* (ui.c's RecoverVector's, V465) */
unsigned int __fastcall__ d_find_o(unsigned int l, unsigned int *x);
void __fastcall__ d_msg_o(unsigned char e, unsigned int t);
void __fastcall__ d_widths_o(unsigned char sys);
void __fastcall__ lay_widths_o(unsigned char sys);
/* chrome.c (overlay 5) */
void c_all(void), c_title(void), c_tool(void), c_sheet(void), c_status(void), c_palette(void);
void __fastcall__ c_scroll(unsigned char all);
void __fastcall__ c_field(unsigned char typed);
void c_all_o(void), c_title_o(void), c_tool_o(void), c_sheet_o(void), c_status_o(void);
void __fastcall__ c_scroll_o(unsigned char all);
void c_palette_o(void), c_theme_o(void);
void __fastcall__ c_field_o(unsigned char typed);
void c_search(void), c_search_o(void);
void c_panel_o(void);                   /* (V465: status.c's CS_PANEL, CS_PHIT) */
unsigned char c_phit_o(void);
/* url.c (overlay 4): the links visited (CRC-32s of their addresses: a bit each of 32,768 in crcbank) */
unsigned char __fastcall__ u_visited(unsigned int i);   /* link i's address resolved: visited */
void __fastcall__ u_visit(const char *s);               /* s (main RAM) visited */
unsigned char __fastcall__ u_visited_o(unsigned int i);
void __fastcall__ u_visit_o(const char *s);
extern unsigned char u_based;   /* url.c's page base is cur's (0: made again) */

/*--------------------------------------------------------------- typekit (typekit.s, overlay 7; tk.s) */
struct tkp {
    unsigned int x, y, x1, y1;  /* (TK_TEXT: the pen after in x) */
    const unsigned char *s;     /* main RAM */
    unsigned char n, f;
    unsigned int ct, cb;        /* the clip: pixel rows ct .. cb - 1 */
    unsigned char cx;           /* ... and byte columns below cx */
    unsigned char c;
};
extern struct tkp tkp;
unsigned char __fastcall__ tk(unsigned char op);
#define TK_INIT   0             /* the ROM's 8 x 8 sets found */
#define TK_TEXT   1             /* n bytes of s at x, the font's top row at y; f TF_* */
#define TK_HLINE  2             /* x .. x1 at y (TF_DOT) */
#define TK_FILL   3             /* x .. x1 by y .. y1 */
#define TK_CLEAR  4             /* byte columns x .. x1 - 1, rows y .. y1 - 1: no ink */
#define TK_CELLS  5             /* n bytes of s in 8 x 8 cells from card column x, row y */
#define TK_ICON   6             /* picture n (TP_*) at x, y (TF_DIM: every other pixel) */
#define TK_MAP    7             /* papers: n cards from column x, card rows y .. y1 - 1, tile c */
#define TK_MOVE   8             /* card rows y .. y + n - 1 to y1: byte columns x .. x1 - 1, f map cards from c */
#define TK_WIDTHS 9             /* s (256 bytes): the font's widths (f TF_SYS) */
#define TK_TILES  10            /* tile mode's room: palette 32-255 kept, tiles 0-15 solid */
#define TK_ROW15  11            /* palette row 15 the paper (a covered card) */
#define TF_BOLD 1
#define TF_X2   2
#define TF_SYS  4
#define TF_DOT  8
#define TF_MEAS 16
#define TF_DIM  32
#define TP_BACK    0            /* typekit's pictures (tests/web_look.py's S16) */
#define TP_FWD     1
#define TP_RELOAD  2
#define TP_STOP    3
#define TP_HOME    4
#define TP_STAR    5
#define TP_LOCK    6
#define TP_OPEN    7
#define TP_FIND    8
#define TP_LEAF    9
#define TP_CLOSE   10
#define TP_PICTURE 11
#define TP_RADIO   12
#define TP_CHECK   13

/*--------------------------------------------------------------- shared helpers (main.c) */
extern char line[200];
extern unsigned char ln[256];
extern unsigned char net_on;
void net_restart(void);
char *__fastcall__ unum(char *p, unsigned long v);
void __fastcall__ message(const char *a, const char *b);
unsigned char __fastcall__ ask(const char *a, const char *b);   /* YES or NO */
#define SBX   78                /* the scroll bar: cards 78-79 */

/*--------------------------------------------------------------- the window (ui.c) */
#define TOOLY   32              /* the toolbar: pixel rows 32-55 */
#define BODYY   56              /* the page: pixel rows 56-463 */
#define BROW    7               /* its card rows 7-57 */
#define SHOWN   51
#define FX      14              /* the address field: cards 14-53 */
#define FW      40
void ui_start(void);
void ui_tick(void);
void ui_done(void);
void ui_head(void);             /* the page's headers came: the page is new */
void __fastcall__ ui_status(const char *s);
extern unsigned int v_top;      /* the page's card row shown first */
extern unsigned int v_focus;    /* the focused link + 1, 0 none */
extern unsigned char v_dark;    /* dark mode */
extern unsigned char v_back;    /* (main.c's aside) back from Alt+Tab: the palette again; bit 1 a page was coming (V467) */
unsigned char ui_idle(void);
extern unsigned char hpos, hn;
extern char msg[96], right[40];
extern unsigned char v_edit;
extern unsigned int barx[6], barl[6];

/*--------------------------------------------------------------- navigation (nav.c, overlay 10; V370-V377) */
unsigned char __fastcall__ nav(unsigned char op);       /* (main.c's door) */
unsigned char __fastcall__ nav_o(unsigned char op);
extern unsigned int nv_a;       /* its parameters */
extern unsigned char nv_k;
#define NV_INIT    0            /* the start's rest (main.c's: main RAM's room) */
#define NV_SIMPLEH 1            /* hurl through FrogFind's reader: hurl (1 go) */
#define NV_FIELDS  3            /* the page's fields into the table (its end) */
#define NV_TYPE    4            /* field nv_a: key nv_k typed (1 changed) */
#define NV_TOGGLE  5            /* field nv_a: a radio button or a check box clicked */
#define NV_SUBMIT  6            /* field nv_a's form sent: hurl (1 go, 2 a page of ours shown again, 0 not) */
#define NV_SEARCH  7            /* sbuf: hurl, FrogFind's search (1 go) */
#define NV_SIMPLE  8            /* cur through FrogFind's reader: hurl (1 go) */
#define NV_FIND    12           /* Find's words from stream offset nv_a: fd0, fd1 (1 found) */
#define NV_ALWAYS  9            /* hurl's host is one always simplified (1) */
#define NV_ALWTOG  13           /* the page's host always simplified, or not */
#define NV_ALWCOPY 14           /* the sites always simplified into line */
#define NV_SETEND  17           /* (V412) the Settings page's end into line: nv_a 0 the modem's pictures, else Save */
#define NV_APPLY   15           /* the Settings form's query at nv_a applied, kept (WEB.SET) */
#define NV_HPUT    10           /* history entry nv_k: cur, title, the top nv_a (nv_k + $80: the top only) */
#define NV_HGET    11           /* history entry nv_k: its address into hurl, its top into nv_a */
#define NV_HSHIFT  16           /* the history's first entry dropped */
#define NV_FINDKEY 18           /* Find's words: key nv_k typed (1 go, 2 closed) */
#define NV_ROW     19           /* the page's card row of stream offset nv_a: nv_a */
extern char sbuf[48];           /* the search field's words */
extern unsigned char v_sedit;   /* the search field typed into */
extern unsigned char v_fld;     /* the field focused + 1, 0 none (V371) */
extern unsigned char v_star;    /* the page shown is a bookmark */
extern unsigned char v_marks;   /* the Bookmarks page shown (marks.c) */
extern unsigned char v_find;    /* Find's words typed (the status bar) */
extern unsigned int fd0, fd1;   /* Find's match in the stream (fd1 0: none) */
extern char ffbase[48];         /* FrogFind's address (WEB.SET: http://frogfind.com/) */
extern unsigned int set_limit;  /* the size warning's KB (0 never) */
extern unsigned char set_wiby;  /* the search field searches wiby.me */
extern unsigned char fanyway, fwarn, fdl;   /* (main.c) no size warning once; it was warned; downloading (the file) */
extern unsigned int d_off;      /* (draw.c's d_hit, d_next) a field's $06's place */
/* ours.c (overlay 8; V372, V376) */
unsigned char __fastcall__ og(unsigned char op);
unsigned char __fastcall__ og_o(unsigned char op);
#define OG_START   0            /* Veranda Web's own page into the model */
#define OG_LOCAL   1            /* hurl a page of ours (veranda:...): its model (1), 2 open cur anyway, 0 none */
#define OG_WARN    2            /* the size warning's page for cur (hlen) */
#define OG_CSTORE  3            /* the page shown into the cache (V373) */
#define OG_CLOAD   4            /* hurl's page from the cache (1 it was there) */
/* status.c (overlay 5) */
unsigned char __fastcall__ cs(unsigned char op);
unsigned char __fastcall__ cs_o(unsigned char op);
#define CS_WHERE   0            /* right: the lines shown, the modem (nv_k: its state) */
#define CS_FAIL    1            /* ferr's box (a fetch that brought no page) */
#define CS_DLNAME  2            /* hurl's file name into line (/DOCUMENTS) */
#define CS_LAYOUT  3            /* the menus' places */
#define CS_PANEL   4            /* (V465) panel nv_k (PK_*) drawn over the page; msg its status text */
#define CS_PHIT    5            /* the panel's button at (nv_a, card row nv_k): 1-3, 0 none */
#define PK_OFF     1            /* the panels: no modem or no card (the mock-up web-offline) */
#define PK_CONN    2            /* could not connect (the modem's ERROR: no such host, refused, TLS) */
#define PK_SLOW    3            /* no answer to the connect (its 15 s) */
#define PK_IDLE    4            /* nothing for 30 s */
#define PK_DROP    5            /* the connection closed before the page's end */
#define PANELX     18           /* its cards: 18-59 by 14-33, its shadow 60 and 34 */
#define PANELY     14
#define PANELW     42
#define PANELH     20
extern unsigned char v_panel;   /* the panel shown (PK_*), 0 none */
extern unsigned int hport;      /* (http.c) the port asked */
#define PT_TEXT    504          /* (ptext.c) the panels' words: their bytes */
/* text.c (overlay 6; V377): the page saved as text (/DOCUMENTS): msg */
void tx(void), tx_o(void);
/* marks.c (overlay 11; V374) */
unsigned char __fastcall__ mk(unsigned char op);
unsigned char __fastcall__ mk_o(unsigned char op);
#define MK_LOAD   0             /* WEB.MARKS (or the default bookmarks) */
#define MK_DRAW   1             /* the Bookmarks page (its card rows from v_top) */
#define MK_HIT    2             /* the bookmark or recent page at (nv_a, nv_k's row): hurl (1) */
#define MK_STAR   3             /* v_star for cur */
#define MK_TOGGLE 4             /* cur bookmarked, or not (saved) */
#define MK_COUNT  6             /* the status bar's text (msg) */
#define MK_DUMP   9             /* (the test's) the bookmarks, the recent pages: bm=, rc= lines to t_fh */

#define MARKS_URL "veranda:Bookmarks"

/*---------------------------------------------------------------- pictures (pic.c, overlay 12; V390-V397) */
unsigned char __fastcall__ pdo(unsigned char op);       /* (main.c's door) */
unsigned char __fastcall__ pdo_o(unsigned char op);
#define PC_RESET   0            /* another page: its pictures gone */
#define PC_HALT    1            /* a fetch begins: the pictures' work stopped */
#define PC_PAGE    2            /* the page whole: its pictures' table, then fetched */
#define PC_TICK    3            /* the main loop's pass */
#define PC_FETCHED 4            /* (main.c) a picture's fetch ended */
#define PC_VDRAW   7            /* (main.c's d_page while the view is shown) */
#define PC_STOP    8            /* Esc, Stop: 1 taken */
#define PC_CLICK   9            /* picture row nv_a clicked: 1 taken, 2 follow link nv_a - 1 */
#define PC_KEY     10           /* (the view) key nv_k: 1 taken */
#define PC_PRESS   11           /* (the view) a click: 1 taken */
#define PC_WHERE   12           /* (the test's) picture nv_a's row's top (the page's card row): nv_a */
#define PC_ASIDE   13           /* (main.c's aside) Alt+Tab: the work stopped, WEB.PIC closed */
#define PC_BACK    14           /* (ui.c) back from Alt+Tab: palette rows 2-15 are what the shell kept, so every
                                   picture is fetched again (its placeholder first) */

extern unsigned char fpic;      /* (main.c) the fetch is a picture's: into pic_fh */
extern unsigned char pic_fh;    /* WEB.PIC's handle (picconf.h's PIC_READ) */
extern unsigned char pbusy;     /* pictures to come */
extern unsigned char pview;     /* the full view shown: its picture + 1 (the table's), 0 none;
                                   (V473) bit 7: in the canvas (320 x 240, 236 colours: the
                                   modem's 1.1), nothing of the program's drawn meanwhile */
#define PV_CANV 0x80
extern unsigned char pnolim;    /* (the view's fetch) no size limit */
void p_fetch(void);             /* (main.c) hurl fetched into pic_fh */
/* pdoor.s: the function at bc_fn in RAM bank bc_bank (a/x, and the C stack's, passed) */
extern unsigned char bc_bank;
extern unsigned int bc_fn;
unsigned int __fastcall__ bcall(unsigned int a);
unsigned int __fastcall__ bcall2(unsigned int a, unsigned int b);
#define CALL(b, f, a) (bc_bank = (b), bc_fn = (unsigned int)(f), bcall(a))
#ifndef ENT_CALL
#define ENT_CALL(b, f, a) CALL(b, f, a)  /* (tests/web_host.c: a plain call) */
#endif
extern unsigned char pnp;       /* (pic.c's) the page's pictures in the table */
/* picdraw.c (overlay 16): pictures drawn */
unsigned char __fastcall__ pdraw(unsigned char op);     /* (main.c's door) */
unsigned char __fastcall__ pdraw_o(unsigned char op);
#define PD_ROW     0            /* (draw.c) picture row nv_a (RW) drawn at screen row d_off */
#define PD_CAP     1            /* (draw.c) a caption made (RW) at screen row d_off */
#define PD_KS      2            /* picture nv_a's kind and size into line */
#define PD_VIEW    3            /* the full view's area (tkp's clip its): picture nv_a's tiles, 0xFFFF none */
#define PLIMIT 32768u           /* a picture fetched by itself: its bytes at most */
/* mpic.c (overlay 3; V410-V414): pictures made by the modem's optional firmware (AT+VPIC) */
#define MP_RUN    0             /* mp_step: under way */
#define MP_HEAD   1             /*   its header: pw x ph shown at pow_ x poh, fout its file's bytes; the kind in the high byte */
#define MP_DONE   2             /*   its tiles all in VRAM, its CRC right */
#define MP_MISS   3             /*   the server's status (fout) */
#define MP_NOTPIC 4             /*   not a picture */
#define MP_BIG    5             /*   more than 912 tiles shown (pw x ph) */
#define MP_FAIL   6             /*   anything else: the X16's decoders */
#define MP_HEAD8  7             /*   (V473) the full view's header of form T8: the canvas (mp_canv), then mp_tiles */
void ui_again(void);            /* (V473, ui.c) the screen again after the canvas */
#define MP_V11    4             /* (V470) mp_have: the firmware is VPIC 1.1 or later (2: 1.0, 3: none) */
#define K_BMP  4
extern unsigned char set_mpic;  /* (V412) Settings: 0 pictures made by the modem when it can (Automatic), 1 never (Off) */

#ifdef WEB_TEST
void wt_tick(void);
void __fastcall__ wt_cyc(unsigned char what);   /* (tests/web_pics.c) the scroll's cycles logged: SCROLL, PAGE, FULL */
void __fastcall__ wt_press(unsigned char u);    /*   "WT PRESS x y" */
void __fastcall__ wt_status(unsigned char u);   /*   "WT STATUS msg" (V473: overlay 1's room) */
void __fastcall__ wt_pic(unsigned int k);       /*   (V474, pic.c's) a picture's times and its end: */
#define WP_FETCH 0              /*     its fetch begins */
#define WP_DEC   1              /*     its decoding (the modem's: its header) */
#define WP_OVER  2              /*     picture k >> 8 ended: "WT PIC link st", "WT PICTIME a b" */
#define WP_VIEW  3              /*     the view shown: "WT VIEWTIME a b" */
#define WP_DONE  4              /*     the page's pictures (k >> 8 shown): "WT PICSDONE n t" */
#define WP_PAGE  5              /*     a page's pictures begin (ft0) */
unsigned int __fastcall__ wp_where(unsigned char i);   /* (web_play.c's) picture i's row's top */
void __fastcall__ wt_log(const char *s);
extern unsigned char t_box, t_nbox, t_boxed, t_aside, t_mods, t_ans, t_fh, t_local, bOvP;
void wt_page(void);             /* (the test's) a page has ended: its model dumped */
#define t_page() (bc_bank = bOvT, bc_fn = (unsigned int)wt_page, bcall(0))     /* (from overlay 1) */
#endif

#endif

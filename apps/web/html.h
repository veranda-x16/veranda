/* Veranda Web: what the tokenizer's three parts share (DECISIONS V341):
   html.c (overlay 2: the bytes, entities, the charsets, attribute
   values), model.c (main RAM: the page's model, its stream's items and
   the context they are written in; the attributes' values), tags.c
   (overlay 6: what each tag does). tests/web_model.py is the three's
   model. MIT licence (see LICENSE). */
#ifndef HTML_H
#define HTML_H

#define NAMEMAX 10
#define ALTMAX  80
#define VALMAX  64
#define LISTMAX 8
#define DIVMAX  16
#define NOLINK  0xFFFF
#define BADOFF  0xFFFFFFUL

/* the tags known (tags.c's tagnames, in this order) */
enum { T_NONE, T_P, T_DIV, T_H1, T_H2, T_H3, T_H4, T_H5, T_H6, T_UL, T_OL, T_LI, T_BQ, T_PRE, T_HR, T_BR,
       T_CENTER, T_IMG, T_A, T_INPUT, T_TD, T_TH, T_BASE, T_META,
       T_B, T_STRONG, T_I, T_EM, T_CITE, T_VAR, T_DFN, T_SMALL, T_CODE, T_TT, T_KBD, T_SAMP, T_U, T_INS,
       T_SCRIPT, T_STYLE, T_TEXTAREA, T_IFRAME, T_NOSCRIPT, T_TITLE, T_SVG, T_SELECT, T_MATH,
       T_TR /* .. the last: blocks that end the one before */ };
/* the attributes kept (html.c's attrnames, in this order) */
enum { AT_NONE, AT_HREF, AT_SRC, AT_NAME, AT_ACTION, AT_ALT, AT_VALUE, AT_TYPE, AT_SIZE, AT_CHECKED, AT_CHARSET,
       AT_HTTPEQ, AT_CONTENT, AT_ALIGN, AT_METHOD };
/* (href, src, name, action: an address's way, into rel: the one the tag
   keeps, urlat; V370) */
#define AT_RAW0 AT_TYPE
#define NRAW (AT_METHOD - AT_RAW0 + 1)
/* the raw values' room (tests/web_model.py's RAWCAP): type 16, size 8,
   checked none (there or not), charset 32, http-equiv 16, align 8, method
   4; more is dropped; content (V463) is a <meta>'s address, in rel */
#define RAWSIZE 84
#define RAWP(a) (rawbuf + rawoff[(a) - AT_RAW0])
#ifdef HTML_RAWTAB
static const unsigned char rawoff[NRAW] = { 0, 16, 24, 24, 56, 72, 72, 80 };
#endif
#ifdef HTML_RAWCAP
static const unsigned char rawcap[NRAW] = { 16, 8, 0, 32, 16, 0, 8, 4 };
#endif
#define T_FORM (T_TR + 5)               /* (tagnames: tr table dl dt dd form) */

/* (model.c, main RAM) the tag and its attributes' values */
extern unsigned char tname[NAMEMAX + 1], tnn, tag, sc;
extern unsigned int seen;               /* the attributes there (1 << AT_*) */
extern unsigned int rn;                 /* the address's bytes (in rel) */
extern unsigned char urlat, longseen;   /* the address attribute this tag keeps (AT_HREF, AT_SRC); it was too long */
extern unsigned char alt[ALTMAX], altn, val[VALMAX], valn;
extern unsigned char rawbuf[RAWSIZE], rawn[NRAW];
/* the context */
extern unsigned char sup, cnt[5], center, quote, pre, prefirst, pcenter;
extern unsigned int divs;
extern unsigned char dn, dov;
extern unsigned char lol, lcnt[LISTMAX], lnn, lov;
extern unsigned char wl;                /* the link wanted: 0 none, 1 its address in the heap, 2 its number, 3 none (full) */
extern unsigned long wloff;
extern unsigned int wlidx, elink;
extern unsigned char blk, has, last, est, pend, pnl, col, nkind, nmark;
extern unsigned char tcell, thb;        /* (V460) the table row's cells so far; a <th>'s bold on */
extern unsigned int olen;
extern unsigned char obn;

/* (model.c) the stream's items */
void obflush(void);
unsigned char __fastcall__ room(unsigned char n);
void __fastcall__ put1(unsigned char a);
void __fastcall__ put2(unsigned char a, unsigned char b);
void __fastcall__ put3(unsigned char a, unsigned int v);
void __fastcall__ header(unsigned char k, unsigned char m);
void open_block(void);
void __fastcall__ flush(unsigned char k, unsigned char m);
#define FLUSH() flush(K_P, 0)
unsigned int want_link(void);
void ready(void);
void __fastcall__ chr_(unsigned char b);
void __fastcall__ meta_o(unsigned char u);  /* (meta.c, overlay 4: V463) a <meta>: a refresh, a charset */

/* (tags.c, overlay 6: main.c's doors) */
unsigned char tag_find_o(void);         /* tname's number (T_*) */
void start_tag_o(void);
void end_tag_o(void);
unsigned char tag_find(void);
void start_tag(void);
void end_tag(void);

#endif

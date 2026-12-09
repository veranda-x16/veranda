/* Veranda PDF: a text-only PDF reader (DECISIONS V550-V559, stage 2
   V580-V589, stage 3 V591-V599). The parts shared by the X16 build and
   the PC's (host.c,
   PDF_HOST: the same parser, lexer and fonts compiled with cc on a PC for
   the tests):

     obj.c   the object reader: the tokenizer, the dictionary walker, the
             cross-reference table (and its repair: every "n g obj" found
             by a scan), the trailer, the page tree, a page's parts
     font.c  the fonts: a code's character in Veranda's set (ISO-8859-16)
             and its width, from the font's encoding (WinAnsi, Standard,
             MacRoman, /Differences by glyph names) and /Widths
     lex.c   the content streams: the operators read a byte at a time
             (BT ET Tf Td TD Tm T* Tj TJ ' " TL Tc Tw Tz cm q Q Do BI ID),
             the text's lines, spaces and paragraphs, written to the page
             text (px_put)
     cmap.c  (stage 2) the ToUnicode CMaps: a simple font's codes, and a
             Type0 (CID) font's table of codes (two bytes, Identity-H)
     filt.c  (stage 2) the filters other than Flate: ASCII85, ASCIIHex,
             LZW, RunLength, and the PNG predictors
     crypt.c (stage 3, V591) the standard security handler: RC4 and
             AES-128 with an empty user password (crypta.s: MD5, RC4,
             AES on the X16)
     outl.c  (stage 3, V593) the contents: the outline's items and pages

   The platform (plat.c on the X16, host.c on the PC) gives the file, the
   RAM banks' tables and inflate.

   MIT licence (see LICENSE). */
#ifndef PDF_H
#define PDF_H

#ifdef PDF_HOST
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
#define FASTCALL
#else
typedef unsigned char u8;
typedef unsigned int u16;
typedef unsigned long u32;
typedef long s32;
#define FASTCALL __fastcall__
#endif

/*---------------------------------------------------------------
  limits (the manual's Veranda PDF page, "Sizes")
 ---------------------------------------------------------------*/
#define MAXPAGES   4000         /* pages read from the page tree */
#define MAXOBJ     16379        /* objects a repaired file may have (6 banks) */
#define MAXSEC     16           /* cross-reference subsections */
#define MAXCS      32           /* a page's content streams */
#define MAXF       24           /* a page's fonts */
#define MAXX       24           /* a page's XObjects */
#define MAXFORM    8            /* forms (XObjects with text) a page */
#define NAMEL      12           /* a resource's name kept (11 characters) */
#define PAGEMAX    16000        /* a page's text, bytes */

/*---------------------------------------------------------------
  the platform
 ---------------------------------------------------------------*/
/* the file, read through a buffer: rd_byte the next byte (-1 at the end),
   rd_seek, rd_tell (the next byte's offset), f_size */
extern u8 rbuf[256];
extern u16 rpos, rlen;
extern u32 rat;                         /* rbuf[0]'s offset */
int rd_fill(void);
#define rd_byte() (rpos < rlen ? rbuf[rpos++] : rd_fill())
void FASTCALL rd_seek(u32 off);
#define rd_tell() (rat + rpos)
extern u32 fsize;

/* the tables in RAM banks */
void FASTCALL ot_set(u16 n, u32 off);   /* a repaired file's objects (3 bytes each) */
u32 FASTCALL ot_get(u16 n);
void ot_clear(void);
void repair_x(void);                    /* (the X16: obj.c's repair in its overlay) */
void FASTCALL pl_set(u8 l, u16 i, u16 v);       /* the page lists: 0 the pages, 1 work */
u16 FASTCALL pl_get(u8 l, u16 i);
void FASTCALL fm_put(u8 slot);          /* fmap, fwid to font slot */
void FASTCALL fm_get(u8 slot);          /* font slot's table: cfp, cfb */

/* the page's text: px_put a byte, px_len so far; px_back (a space
   dropped) */
void FASTCALL px_put(u8 c);
void FASTCALL px_putn(const u8 *s, u8 n);   /* n bytes at once (s: main RAM or the bank mapped) */
extern u16 px_len;
u8 px_last(void);
void px_back(void);

/* a stream's filters (stage 2, V582): f1 a text filter (ASCII85,
   ASCIIHex) or none, f2 a compression (Flate, LZW, RunLength) or none,
   then a predictor (DecodeParms' Predictor >= 10: PNG's, by rows) */
#define FL_NONE  0
#define FL_FLATE 1
#define FL_LZW   2
#define FL_RL    3
#define FL_A85   4
#define FL_AHX   5
struct flt { u8 f1, f2, pred, colors, bpc, early, bad; u16 cols; };
extern struct flt sf;
void flt_ev(u8 d);                      /* (obj.c) a stream dictionary's Filter, DecodeParms at depth d */

/* a stream's bytes (decoded as sf says) to sink (lex_feed, scw_sink):
   off its data's start, len its length; 0 good, 1 bad */
extern void FASTCALL (*sink)(const u8 *b, u16 n);
u8 FASTCALL run_stream(u32 off, u32 len);

/* the streams kept decoded (object streams, CMaps, cross-reference
   streams: V581): an area of SCSIZE bytes in RAM banks; the reader
   reads a part of it (rd_area: at, len) instead of the file (rd_file) */
#define SCSIZE 0x8000U                  /* 4 banks */
void FASTCALL sc_write(u16 at, const u8 *b, u16 n);
void FASTCALL rd_area(u16 at, u16 len);
void rd_file(void);
extern u8 rsrc;                         /* 1: the reader is in the area */
/* the writer (a sink): the decoded bytes from scw_base on, at most
   scw_cap of them, at scw_at in the area; scw_full: there were more */
extern u32 scw_pos, scw_base;
extern u16 scw_at, scw_cap, scw_len;
extern u8 scw_full;
void FASTCALL scw_sink(const u8 *b, u16 n);
u8 FASTCALL objstm_x(u16 n, u16 stm);   /* (obj.c through a door) object n in object stream stm */

/* a long job's progress (the X16: the busy pointer) */
void busy(void);

/*---------------------------------------------------------------
  obj.c
 ---------------------------------------------------------------*/
enum { T_EOF, T_NUM, T_NAME, T_STR, T_LBR, T_RBR, T_LDICT, T_RDICT, T_KW };
extern u8 ttype;
extern s32 tnum;                        /* a number's whole part */
extern char tname[32];                  /* a name (decoded, without '/') or a keyword */
extern u8 *tsp, tsmax;                  /* (V591) a string's bytes: at tsp (tname), at most tsmax (31); tnum its length */
u8 tok(void);
s32 tfrac(void);                        /* the last number x 1000, 8.8 */

/* the walker: the value at the reader (a dictionary or an array), each
   leaf to evh with the dictionaries' keys (keys[1] the top's), wdep the
   depth (1: the top dictionary's values), warr 1 in an array, ttype and
   tnum/tname the value; EV_REF: tnum the object's number; EV_DICT: a
   dictionary starts at keys[wdep] (wdep its parent's depth) */
#define EV_REF   20
#define EV_DICT  21
extern u8 wdep, warr, wev;
extern char keys[6][16];
extern void (*evh)(void);
u8 walk(void);
u8 FASTCALL obj_open(u16 n);            /* the reader at object n's value: 1 */
extern u16 ogen;                        /* (V591) its generation (0xFFFF: in an object stream) */
u8 FASTCALL scan(u16 n);                /* obj_open, walk */
extern u32 sdata;                       /* (scan) a stream's data's offset (0: none) */
u8 FASTCALL key(u8 d, const char *k);   /* keys[d] is k */

/* the document */
extern u16 root, npages;
extern u8 encrypted, xstream, repaired, d_err;
#define DE_NOTPDF  1
#define DE_ENCRYPT 2
#define DE_BROKEN  3
#define DE_OBJSTM  4                    /* (stage 1's: no longer) */
#define DE_NOPAGES 5
#define DE_CRYPT   6                    /* (V591) an encryption it cannot read: AES-256, another handler */
u8 doc_open(void);                     /* the trailer, the page tree: 0 good, else DE_ */
u8 FASTCALL page_text(u16 k);           /* page k's text through lex: 0 good */

/* a page's resources */
struct fnt { char name[NAMEL]; u16 obj; u8 flags, slot, cslot; };   /* slot: its table (fm_put); cslot its
                                                                         codes' table (FF_TAB: ct_put) */
#define NFC 32                         /* the fonts' tables kept (two banks): a cache by object */
#define FF_CID   1                      /* a Type0 font whose codes cannot be read (no ToUnicode) */
#define FF_SYM   2                      /* a symbol font: '?' */
#define FF_UNI   4                      /* a ToUnicode CMap (cmap.c reads it) */
#define FF_BAD   8
#define FF_TAB   16                     /* a Type0 font read: its codes in a table (cslot) */
#define FF_TWO   32                     /*   two bytes a code */
#define FF_GID   64                     /* a subset font's own codes: those its CMap lacks '?' */
#define NCT      8                      /* the codes' tables: 2 KB each (two banks) */
#define CTN      512                    /* entries a table: codes (u16), then bytes, then widths */
void FASTCALL ct_put(u8 cslot, const u8 *t);    /* a table (2 KB) into its place */
void FASTCALL ct_get(u8 cslot);         /* its place: cfp, cfb */
extern u16 ctn[NCT];                    /* each table's entries */
extern u8 ctdw[NCT];                    /* its default width (DW / 4) */
extern u16 ctobj[NCT];                  /* its font's object */
void FASTCALL cmap_x(u8 i);             /* (cmap.c through a door) cfnt's CMap */
struct xob { char name[NAMEL]; u16 obj; u8 type; };
#define XT_IMAGE 1
#define XT_FORM  2
/* (V587) the page's fonts and XObjects are obj.c's (overlay 4): font.c
   and cmap.c make cfnt, the font being read (obj.c copies it), and
   lex.c finds a font (Tf) and an XObject (Do) by its name through a
   door into obj.c (font_find_x: cfnt; xo_find_x: its kind, a form put
   on the page's list of forms) */
extern struct fnt cfnt;
u8 FASTCALL font_find_x(const char *nm);
u8 FASTCALL xo_find_x(const char *nm);

/*---------------------------------------------------------------
  crypt.c (V591, overlay 11): the standard security handler, RC4 and
  AES-128; called through door (the X16: dbank its overlay's bank)
 ---------------------------------------------------------------*/
extern u8 cstm, cstr;                   /* the streams', the strings' method: 0 none, 1 RC4, 2 AES */
extern u16 kobj, kgen;                  /* the object being decrypted (kobj 0: not encrypted) */
extern u8 *cbuf, cn, clast;             /* the bytes, their count, the stream's last */
extern u8 cfid[33];                     /* the trailer's first /ID string: its length, its bytes */
u8 c_open(void);                        /* the /Encrypt dictionary kobj: 0, DE_ENCRYPT, DE_CRYPT */
u8 c_begin(void);                       /* a stream of kobj, kgen */
u8 c_dec(void);                         /* its bytes: the bytes out */
u8 c_str(void);                         /* a string: its length */
extern u8 dbank;
u8 FASTCALL door(u8 (*f)(void));        /* f in bank dbank (the PC: f()) */
extern u8 bOv11, bOv12, bOv13;

/*---------------------------------------------------------------
  font.c
 ---------------------------------------------------------------*/
extern u8 fmap[256], fwid[256];         /* the font being made: a code's byte, its width / 4 */
extern u8 *cfp, cfb;                    /* the current font's table: its 256 bytes, then its
                                           256 widths (FF_TAB: ct_get's); its RAM bank (0xFF: none) */
void FASTCALL font_load(u8 slot);       /* fonts[slot] into its table */

/* the bytes $80-$8F of a map: more than one character (fi, fl ...) */
extern const char *const multi[16];

/*---------------------------------------------------------------
  lex.c
 ---------------------------------------------------------------*/
void lex_start(void);                   /* a page's first stream */
void lex_stream(void);                  /* each stream (the state between operators) */
void FASTCALL lex_feed(const u8 *b, u16 n);
void lex_end(void);                     /* the page's text done */
void lex_start_x(void), lex_stream_x(void), lex_end_x(void);   /* (main RAM: doors into overlay 6) */
extern u8 lx_cur;                       /* the current font's slot (0xFF none) */
extern u8 lx_stop;                      /* endstream seen */
extern u16 lx_chars, lx_pics, lx_cid;   /* the page's characters, pictures, CID strings */
extern u8 lx_note;                      /* stage 2 notes: */
#define LN_CID    1                     /* text in fonts not read (a Type0 font without ToUnicode) */
#define LN_FILTER 2                     /* a stream not read (its filter) */
#define LN_FORMS  4                     /* forms past MAXFORM */
#define LN_LONG   8                     /* the page's text cut at PAGEMAX */

/* (PDF_PROF, a test build's: the emulator's cycles in each part, V587:
   0 a page, 1 its fonts, 2 its content streams, 3 lex_feed, 4 inflate,
   5 the file's reads, 6 walk, 7 the operators) */
#ifdef PDF_PROF
void FASTCALL prof_on(u8 k);
void FASTCALL prof_off(u8 k);
extern u32 prof[8];
#define PON(k) prof_on(k)
#define POFF(k) prof_off(k)
#else
#define PON(k)
#define POFF(k)
#endif

/* fixed point: 8 bits of fraction */
s32 FASTCALL fmul(s32 a, s32 b);

#endif

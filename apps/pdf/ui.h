/* Veranda PDF on the X16: what plat.c, disp.c and ui.c share
   (DECISIONS V554, V555). MIT licence (see LICENSE). */
#ifndef UI_H
#define UI_H

#define RAMBANK (*(volatile unsigned char *)0)
#define BANKMEM ((unsigned char *)0xA000)

/* plat.c */
extern u8 fh;
extern char fname[64];
extern u8 bOt, bPl, bFm, bLs, bPool, nPool, bSc, bCt;
extern u8 bOv3, bOv4, bOv5, bOv6, bOv8, bOv9, bOv10;
extern u32 pbase, psize;

/* the pages' text in the cache */
#define NCACHE 24
struct pc { u16 page; u32 off; u16 len; u16 chars, pics; u8 note; };
extern struct pc cache[NCACHE];
extern u8 ncache;
void cache_clear(void);
struct pc *FASTCALL get_page(u16 k);
u8 FASTCALL pb(u32 off);
void FASTCALL pcopy(u32 off, u8 *d, u16 n);     /* n bytes of the pool at off to d (main RAM) */
void FASTCALL ls_set(u16 k, u16 v);     /* each line's start in the page's text */
u16 FASTCALL ls_get(u16 k);
u8 doc_open_x(void);
void file_size(void);                   /* fsize, the reader at the start */
void FASTCALL page_text_x(u16 k);

/* disp.c: the view */
#define AREAY   32              /* the text: card rows 4-57 */
#define ROWS    54
#define TCOLS   78              /* its columns; cards 78-79 the scroll bar */
#define MAXL    4000            /* a page's lines on the screen (a RAM bank: ls_get) */
extern unsigned char font[2048];
extern u16 cur;                 /* the page shown */
extern struct pc *cp;           /* its text */
extern u16 nlines, top;
extern u16 mat;                 /* the match shown (its offset in the page), mlen its length */
extern u8 mlen;
extern char pat[32];
void font_load8(void);
void FASTCALL show_page(u16 k, u8 atend);
void draw_text(void);
void FASTCALL go_line(int t);
u8 find_next(void);             /* 1 found (cur, top, mat set) */
void blank(void);
/* (V593) the contents: outl.c's lines (ol_build, overlay 12) shown */
extern u8 toc;                  /* the contents shown */
extern u16 tsel;                /* the item chosen */
extern u16 ol_len;
u8 ol_build(void);
void toc_show(void);
void FASTCALL toc_key(u8 k);
void FASTCALL toc_click(u8 r);

/* overlay 13 (V594, V595): the page last read (lp_get: into kobj; lp_put:
   kobj's); a refusal's box (oarg its reason) */
u8 lp_get(void), lp_put(void), alert_x(void);
extern u8 oarg;

/* ui.c */
extern char docname[64];
extern char line[100];
void status(const char *s);
void page_status(void);

#endif

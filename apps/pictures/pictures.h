/* Veranda Pictures (DECISIONS V310): what main.c, quant.c and pics.s share.
   MIT licence (see LICENSE). */
#ifndef PICTURES_H
#define PICTURES_H

#define RAMBANK (*(volatile unsigned char *)0x00)

/* the RAM banks: the store (the picture decoded and scaled, RGB565, rows
   not across banks), the histogram, the map (and the errors' rows, the
   colours seen), giflzw.s's tables (then the canvas under the bars; BMP's
   RLE row), the folder's names */
#define STOREBANKS 20
extern unsigned char sbank, hbank, qbank, lbank, nbank;

/* pics.s */
extern unsigned char orow[640];
extern unsigned char rowbank[240], rowlo[240], rowhi[240];
extern unsigned int pq_w;
extern unsigned char pq_h;
extern unsigned char pq_addr[3];
extern unsigned int ndist;
extern unsigned char collide, dmax;
extern unsigned char bx[6];
extern unsigned char mlo[48], mmid[48], mhi[48];
extern unsigned char t_r8[256], t_b8[256], t_gh[256], t_gl[256], t_q[256], t_q16[256];
extern unsigned char pr8[256], pg8[256], pb8[256];
extern unsigned char cr[7];
void hist_run(void);
void box_scan(void);
void map_near(void);
extern unsigned char nseed, seed_e[236], seed_h[236], seed_l[236];
void __fastcall__ dither_run(unsigned char mode);
void __fastcall__ canvas_fill(unsigned char c);
void canvas_rect(void);
void bars_keep(void);
void bars_back(void);

#define DM_DIFFUSE 0
#define DM_ORDERED 1
#define DM_NONE    2

/* quant.c */
#define THEATRE 16                      /* the theatre's entry: $223 in both themes */
extern unsigned int pal12[256];         /* entries 16-255 ($0RGB); 17-20 the pointer's, not used */
extern unsigned char qfull, qn;         /* the picture fills the canvas (236 colours, else 235); the boxes */
void quantise(void);                    /* (overlay 2) */

/* (V450) main.c (main RAM) and ui.c (overlay 10) */
#define MAXN    110                     /* picture files a folder (V455: and their keys) */
#define NAMES   ((char *)0xA000)        /* (bank nbank) 64 bytes a name */
#define C_PAPER 0
#define C_INK   1
#define C_CHROME 2
#define BARS_IDLE 180                   /* frames */
#define SLIDE   300
enum { K_NONE, K_GIF, K_BMP, K_JPG, K_PNG };
extern char cur[64], tmp[64], kbuf[80], right[24], status[40];
extern unsigned char order[MAXN], nnames, idx;
extern unsigned char have, kind, dmode, emode, barson, slide, dirty, pend, ubase, sbase;
extern unsigned char left, top, sopts, porient;
extern volatile unsigned int frames;
extern unsigned int mark, shown_at, rows_in, lastmx, lastmy, dw, dh;
extern unsigned char inkpart, info_on, jsamp, jprog, ov5bank;
extern char jmake[24], jmodel[24], jdate[24];
unsigned char ink11(void);
void __fastcall__ kput(const char *s, unsigned int x, unsigned char y);
void __fastcall__ klog(const char *s);
void __fastcall__ kmsg(const char *a, const char *b);
void crect(unsigned int x, unsigned char y, unsigned int w, unsigned char h, unsigned char c);
void __fastcall__ ink_clear(unsigned char t, unsigned char b);
void bar_status(void);
char *__fastcall__ dec(char *p, unsigned int v);
void rows_at(void);
void draw(void);
void quant(void);
unsigned char decode(void);
unsigned char choose(void);
unsigned char choose_save(void);
void quit(void);
void __fastcall__ bars_put(unsigned char back);
/* (V455) */
extern unsigned char cmeta[10], qh, ov11bank, dent[128];
extern unsigned char ln[256];
void __fastcall__ nb_add(const char *n);
unsigned char __fastcall__ nb_find(const char *n);
void __fastcall__ name_at(unsigned char i);
unsigned char __fastcall__ call11(unsigned char (*f)(void));
unsigned char __fastcall__ call4(unsigned char (*f)(void));
unsigned char __fastcall__ call12(unsigned char (*f)(void));
unsigned char __fastcall__ call2(unsigned char (*f)(void));
extern unsigned int adelay;
extern unsigned char fb_clip, thumbing, st_first, st_sel, st_todo, st_prev, amap[256];
unsigned char kind11(void);
extern unsigned char ov4bank;
void __fastcall__ dither_top(unsigned char n);
void fb_blit(void);
unsigned int __fastcall__ bank_io(unsigned char w, unsigned int o, unsigned int n);
void __fastcall__ rec0(unsigned char back);
unsigned int __fastcall__ bank_pad(unsigned int o);
extern unsigned char *pk, *up, *uend;
void __fastcall__ row_get(unsigned char y);
void __fastcall__ row_put(unsigned char y);
void pack_row(void);
unsigned char unpack_row(void);
extern unsigned long fsize;
extern unsigned int dtime;
extern unsigned char pint, nframes, qn, collide;
extern unsigned int pal12[256];

#endif

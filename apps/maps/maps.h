/* Veranda Maps (DECISIONS V440-V449): what the parts share.
   MIT licence (see LICENSE). */
#ifndef MAPS_H
#define MAPS_H

#define RAMBANK (*(volatile unsigned char *)0x00)

/* the screen: the kernel's canvas (320 x 240, a byte a pixel) under the
   1 bpp screen's text */
#define MAP_Y0   16                     /* the map: rows 16-215 */
#define MAP_H    200
#define MAP_W    320
#define BAR_Y    216                    /* the bottom bar: rows 216-239 */

/* palette entries: 0-15 the theme's (the bars), 16 the map's ground
   while a tile comes, 17-20 the pointer's, 21-255 the map's colours */
#define C_PAPER  0
#define C_INK    1
#define C_CHROME 2
#define C_SELECT 4
#define C_GROUND 16
#define G_FIRST  21

/* the view: zoom z (MINZ-maxz), its centre in world pixels at z (the
   world 256 << z pixels across) */
#define MINZ     2
#define TOPZ     19
extern unsigned char z, maxz;
extern unsigned long cx, cy;
extern long vx, vy;                     /* the map's top left (world pixels) */

/* the tiles shown (live): at most 3 x 2 */
#define NLIVE    6
#define T_EMPTY  0
#define T_NEED   1                      /* not in the cache: the ground, a fetch wanted */
#define T_DRAWN  2                      /* drawn from the cache */
#define T_STALE  3                      /* drawn from the cache, older than the days kept: fetched again */
#define T_FAIL   4                      /* the server has none (or it failed): the ground */
#define T_WAIT   5                      /* (a stale one being fetched) */
struct live {
    unsigned char st;
    unsigned char lut;                  /* its LUT made (the palette's entries taken) */
    unsigned long tx, ty;
};
extern struct live lv[NLIVE];
extern unsigned char nlive;

/* banks */
extern unsigned char gbank;             /* the palette's: cells $A000 (4,096), refs $B000, colours $B100 */
extern unsigned char lbank;             /* the live tiles' LUTs ($A000 + 256 i) and entries used ($B000 + 32 i) */
extern unsigned char tbank;             /* a fetch's: tile palettes $A000, a tile row $A400, its rows $A800 */
extern unsigned char cbank;             /* the X16's PNG: colours to indices ($A000, 4,096) */
extern unsigned char ov1bank, ov2bank, ov3bank, ov4bank, ov5bank, ov6bank;

/* main RAM buffers */
extern unsigned char ln[256];           /* the files' bytes (the decoders' too) */
extern unsigned char row[256];          /* a tile's row of indices */
extern unsigned char lut[256];          /* the tile drawn now: index to entry */
extern unsigned char pkb[264];          /* a row PackBits */
extern unsigned int tpal[256];          /* a tile's colours ($0RGB) */
extern unsigned char tused[32];         /* the indices its pixels use */
extern char kbuf[128];                  /* a string for the kernel */
extern char kb2[64];
extern char tmp[96];
extern char status[48];
extern unsigned char ufnt;              /* (V503) Gate Sans 12, else FONT_UI */
extern char place[48];                  /* the top bar's name */

extern volatile unsigned int frames;
extern unsigned char dirty, busy, quitting;
extern unsigned char ubase, sbase;

/* settings (set.c) */
#define NSRV     3
#define NMARK    8
struct mark {
    char name[24];
    long lat, lon;                      /* 1e-7 degrees */
    unsigned char z;
};
extern unsigned char srv;               /* 0 OpenStreetMap, 1 OpenTopoMap, 2 the file's own */
extern unsigned char usemodem;          /* Automatic (1) or Off (0) */
extern unsigned char cachemb, keepdays;
extern struct mark home, marks[NMARK];
extern unsigned char nmarks;
extern char srvurl[96], srvatt[96], srvname[24], nomurl[80];
extern unsigned char srvmaxz;

/* the cache's tile file name of (z, tx, ty) into kbuf */
void __fastcall__ tname(unsigned char tz, unsigned long tx, unsigned long ty);

/* main.c (main RAM) */
void __fastcall__ kput(const char *s, unsigned int x, unsigned char y);
void __fastcall__ klog(const char *s);
void __fastcall__ kmsg(const char *a, const char *b);
unsigned char __fastcall__ callb(unsigned char bank, unsigned char (*f)(void));
char *__fastcall__ dec(char *p, unsigned long v);
void crect(unsigned int x, unsigned char y, unsigned int w, unsigned char h, unsigned char c);
void __fastcall__ ink_clear(unsigned char t, unsigned char b);
unsigned char __fastcall__ kopen(const char *name, unsigned char mode);
unsigned char today(void);
unsigned int daynum(void);
void quit(void);

/* view.c (main RAM) */
void view_set(void);                    /* the live tiles for cx, cy, z */
void __fastcall__ view_draw(int x, int y, int w, int h);       /* the map's area (screen) from the cache */
void view_all(void);                    /* the whole map again */
void ground(int x, int y, int w, int h);
void __fastcall__ lut_free(unsigned char i);
extern unsigned char pan_fill;
void __fastcall__ live_drop(unsigned char i);
void live_reset(void);
unsigned char __fastcall__ tile_draw(unsigned char i, int x0, int y0, int x1, int y1);
void pal_reset(void);
void pal_again(void);                   /* (Alt+Tab) the entries in use written again */

/* io.s (main RAM, assembly) */
extern unsigned char va[3];             /* a VRAM address */
extern unsigned char vn;                /* bytes */
void __fastcall__ vblit(const unsigned char *src);     /* vn bytes of src through lut to va (VERA's port 0, +1) */
void vfill(void);                       /* vr: x (2), y, w (2), h, the byte */
extern unsigned char vr[7];
void __fastcall__ vshift(signed char dir);     /* the map's rows moved: vr's x, y the source, w, h, va the destination */
unsigned char __fastcall__ unpack(void);       /* 256 bytes from the stream into row: 1 ok */
unsigned int __fastcall__ pack(void);   /* row PackBits to pkb: the bytes */
extern unsigned char ui, un;            /* unpack's stream: ln's next byte, its bytes (ui = un = 0: none yet) */
extern unsigned char ufh;               /* its file */

/* ui.c (overlay 1) */
void ui_start(void);
void ui_keys(void);
void ui_press(void);
void ui_poll(void);
void bars(void);
void bar_status(void);
void bar_top(void);

/* net.c (overlay 2) */
#define N_IDLE   0
extern unsigned char netst, nethave, netok;
unsigned char net_step(void);           /* the fetches' next step: 1 something done */
unsigned char search_go(void);          /* (tmp) Nominatim asked */
void net_halt(void);
extern unsigned char nres, srch;        /* the answer's places; a search's state */
struct res {
    char name[56];
    long lat, lon;
    unsigned char z;
};
#define NRES 8
extern struct res rs[NRES];

/* geo.c (overlay 3) */
unsigned char geo_to(void);             /* (g_lat, g_lon, g_z) to cx, cy, z */
unsigned char geo_from(void);           /* cx, cy, z to g_lat, g_lon */
unsigned char geo_fit(void);            /* (g_lat..: a box) the zoom that shows it: g_z */
unsigned char geo_scale(void);          /* the scale bar: g_px pixels, its text in tmp */
unsigned char geo_text(void);           /* g_lat, g_lon as text in tmp */
unsigned char geo_parse(void);          /* tmp "lat, lon[, zoom]" to g_*: 1 ok */
unsigned char geo_save(void);           /* g_* as "lat,lon,zoom" in tmp */
extern long g_lat, g_lon, g_lat2, g_lon2;
extern unsigned char g_z, g_px;
long __fastcall__ e7(const char *s);   /* (main.c) "52.2297" to 1e-7 degrees */
extern const char *e7end;
void __fastcall__ layer0(unsigned char on);
extern unsigned char nbuf[256];
extern char nurl[200], nhost[64];

/* set.c (overlay 6) */
unsigned char set_load(void);
unsigned char set_save(void);
unsigned char srv_pick(void);           /* srv's address, attribution, zoom */

#ifdef MAPS_TEST
void mt_poll(void);
void __fastcall__ mt_ask(char *buf);
void mt_quit(void);
void mt_step(void);
void __fastcall__ mt_log(const char *s);
unsigned char __fastcall__ mt_start(unsigned char opts);
void mt_clock0(void);
void __fastcall__ mt_clock(const char *what);
#define TLOG(s) mt_log(s)
void __fastcall__ tnum(const char *s, unsigned long v);
#define TNUM(s, v) tnum(s, v)
#else
#define TLOG(s)
#define TNUM(s, v)
#endif

#endif

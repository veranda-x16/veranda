/* Veranda Maps: OpenStreetMap's maps on the Commander X16 (DECISIONS
   V440-V449).

   The screen is the kernel's canvas mode (320 x 240, a byte a pixel,
   V166) under the 1 bpp screen's text: the top bar (rows 0-15), the map
   (rows 16-215), the bottom bar (216-239: the scale, the state, the
   map's attribution, always there). The map's tiles (256 x 256 PNG
   pictures from a tile server, OpenStreetMap's by default) are fetched
   through the Wi-Fi modem: made ready by the modem itself when it has
   Veranda Zimodem's AT+VPIC (V410, V470: 1.0 or 1.1), else fetched as
   PNG files and decoded by the X16 (the SDK's src/pic, slower); either
   way each is kept in the cache on the card (/VERANDA/.SYSTEM/MAPS) and
   drawn from there (view.c).

   This file is what must be in main RAM: the start, the kernel's vectors
   (each maps its overlay round the call), the strings the kernel reads
   (kbuf), the calls between overlays, the PNG decoder's glue.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrcanvas.h>
#include <vrpath.h>
#include <vrnet.h>
#include <theme.h>
#include "maps.h"
#include "pixsink.h"

unsigned char ln[256];
char kbuf[128];
char kb2[64];
char tmp[96];
char status[48];
char place[48];
volatile unsigned int frames;
unsigned char dirty, busy, quitting;
unsigned char ubase, sbase;
unsigned char ufnt = FONT_UI;          /* (V503) the bars' and lists' font: Gate Sans 12 (Polish), else the UI font */
unsigned char gbank, lbank, tbank, cbank;
unsigned char ov1bank, ov2bank, ov3bank, ov4bank, ov5bank, ov6bank;
unsigned char dent[128];                /* (a directory entry: the kernel writes it) */
unsigned char netok;

/* (shared by the overlays: main RAM) */
unsigned char nbuf[256];                /* the network's bytes (vrnet's buffers below $A000) */
char nurl[200];                         /* an address; a request */
char nhost[64];
char srvurl[96], srvatt[96], srvname[24], nomurl[80];
unsigned char srv, usemodem = 1, cachemb = 8, keepdays = 14, srvmaxz = 19;
struct mark home, marks[NMARK];
unsigned char nmarks;
long g_lat, g_lon, g_lat2, g_lon2;
unsigned char g_z, g_px;
unsigned char netst, nethave, nres, srch;
struct res rs[NRES];
char nq[100];                           /* (search.c, net.c) the query, as an address's part */
const unsigned char *jb;                /* (net.c to search.c) the answer's bytes */
unsigned int jlen;
const char *e7end;

/* "-52.2297" to 1e-7 degrees (e7end after it) */
long __fastcall__ e7(const char *s)
{
    static const unsigned long pw[7] = { 1000000UL, 100000UL, 10000UL, 1000UL, 100UL, 10UL, 1UL };
    unsigned long v = 0;
    unsigned char neg = 0, d = 0;
    while (*s == ' ' || *s == '"')
        ++s;
    if (*s == '-' || *s == '+')
        neg = *s++ == '-';
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    if (v > 400)
        v = 400;
    v *= 10000000UL;
    if (*s == '.') {
        ++s;
        while (*s >= '0' && *s <= '9') {
            if (d < 7)
                v += (*s - '0') * pw[d];
            ++d;
            ++s;
        }
    }
    e7end = s;
    return neg ? -(long)v : (long)v;
}

/* (V324's way) VERA's layer 0 (the canvas) on or off: the X16's PNG
   decoder's window is over it */
void __fastcall__ layer0(unsigned char on)
{
    unsigned char c = *(volatile unsigned char *)0x9F25;
    *(volatile unsigned char *)0x9F25 = c & 0x81;
    if (on)
        *(volatile unsigned char *)0x9F29 = (*(volatile unsigned char *)0x9F29 | screenSaver | 0x10) & 0x7F;
    else
        *(volatile unsigned char *)0x9F29 = (*(volatile unsigned char *)0x9F29 | screenSaver) & 0x6F;
    *(volatile unsigned char *)0x9F25 = c;
}

/* a message box (two lines and OK): r5, r6 */
static const struct {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2;
    unsigned char ok, xo, yo;
    unsigned char end;
} msgbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0C,
    DBVARSTR, TXT_LN_X, TXT_LN_3_Y, 0x0E,
    OK, DBI_X_0, DBI_Y_2,
    0
};

unsigned char nidle;                    /* (net.c) no job */
unsigned char panel, psel, pn;          /* (ui.c) the panel shown */
#ifdef MAPS_TEST
unsigned char mtmouse, mtb;             /* (the test's pointer) */
unsigned int mtx, mty;
#endif

static void tick(void)
{
    ++frames;
}

/*---------------------------------------------------------------- the kernel's strings */
void __fastcall__ kput(const char *s, unsigned int x, unsigned char y)
{
    strcpy(kbuf, s);
    PutString(kbuf, x, y);
}

void __fastcall__ klog(const char *s)
{
    strcpy(kbuf, s);
    LogText(kbuf);
}

void __fastcall__ kmsg(const char *a, const char *b)
{
    strcpy(kbuf, a);
    strcpy(kb2, b);
    r5 = (unsigned int)kbuf;
    r6 = (unsigned int)kb2;
    DoDlgBox((void *)&msgbox);
    dirty = 1;
}

/* an input box: the prompt, the text in buf (it starts with it), max
   characters: 1 OK */
static struct {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2, max;
    unsigned char ok, okx, oky;
    unsigned char cn, cnx, cny;
    unsigned char end;
} askbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0E,
    DBGETSTRING, TXT_LN_X, TXT_LN_3_Y, 0x0C, 40,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};

unsigned char __fastcall__ kask(const char *prompt, char *buf, unsigned char max)
{
    unsigned char r;
    strcpy(kb2, prompt);
    askbox.max = max;
    r6 = (unsigned int)kb2;
    r5 = (unsigned int)buf;
#ifdef MAPS_TEST
    mt_ask(buf);
#endif
    r = DoDlgBox((void *)&askbox);
    dirty = 1;
    return r == OK || r == DBGETSTRING;
}

unsigned char __fastcall__ kopen(const char *name, unsigned char mode)
{
    if (name != kbuf)
        strcpy(kbuf, name);
    return vr_fopen(kbuf, mode);
}

unsigned char __fastcall__ callb(unsigned char k, unsigned char (*f)(void))
{
    unsigned char r, b = RAMBANK;
    RAMBANK = k;
    r = f();
    RAMBANK = b;
    return r;
}

char *__fastcall__ dec(char *p, unsigned long v)
{
    char t[11];
    unsigned char n = 0;
    do {
        t[n++] = '0' + (unsigned char)(v % 10);
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

/* the canvas's rectangle (the bars) */
void crect(unsigned int x, unsigned char y, unsigned int w, unsigned char h, unsigned char c)
{
    vr[0] = (unsigned char)x;
    vr[1] = x >> 8;
    vr[2] = y;
    vr[3] = (unsigned char)w;
    vr[4] = w >> 8;
    vr[5] = h;
    vr[6] = c;
    vfill();
}

void __fastcall__ ink_clear(unsigned char t, unsigned char b)
{
    SetPattern(0);
    WRectangle(0, t, 319, b);
}

/* (V444) the date as days since 2000-01-01 (the X16's clock) */
static const unsigned int mdays[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
unsigned int daynum(void)
{
    unsigned char y = year % 100, m = month;
    unsigned int d;
    if (m < 1 || m > 12)
        m = 1;
    d = y * 365u + (y + 3) / 4 + mdays[m - 1] + *(volatile unsigned char *)0x0551 - 1;
    if (m > 2 && !(y & 3))
        ++d;
    return d;
}

/*---------------------------------------------------------------- the PNG decoder's glue */
/* (sink.s) the X16's decoding of a tile (png.c and pngcore.s in overlay 5) */
unsigned char pic_fh;

/*---------------------------------------------------------------- the end */
void quit(void)
{
#ifdef MAPS_TEST
    void mt_quit(void);
    mt_quit();
#endif
    callb(ov2bank, (unsigned char (*)(void))net_halt);
    callb(ov6bank, set_save);
    net_stop();
    vr_set_irq(0);
    vr_canvas_off();
    EnterDeskTop();
}

/*---------------------------------------------------------------- the canvas's covers */
/* (the kernel's cover routine, V166: a menu's or a box's cards are zero
   when it goes) the whole map and the bars drawn again from the main
   loop */
static void repaint(void)
{
    dirty = 1;
}

/*---------------------------------------------------------------- the kernel's vectors */
static void keys(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov1bank;
    ui_keys();
    RAMBANK = b;
}

static void press(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov1bank;
    ui_press();
    RAMBANK = b;
}

static void poll(void)
{
    unsigned char b = RAMBANK;
    net_poll();
    RAMBANK = ov1bank;
    ui_poll();
    RAMBANK = b;
}

static unsigned int net_aside;
unsigned int vr_canvas_aside;
static void aside(void)
{
    callb(ov2bank, (unsigned char (*)(void))net_halt);
    if (net_aside)
        ((void (*)(void))net_aside)();
    ((void (*)(void))vr_canvas_aside)();
}

int main(void)
{
    unsigned char opts = r0L;
    longNames = LONG_NAMES;
    LoadOverlay(1, 0);
    ov1bank = r1L;
    LoadOverlay(2, 0);
    ov2bank = r1L;
    LoadOverlay(3, 0);
    ov3bank = r1L;
    LoadOverlay(4, 0);
    ov4bank = r1L;
    LoadOverlay(5, 0);
    ov5bank = r1L;
    LoadOverlay(6, 0);
    ov6bank = r1L;
    gbank = BankAlloc(1);
    lbank = BankAlloc(1);
    tbank = BankAlloc(1);
    crcbank = BankAlloc(1);
    cbank = BankAlloc(1);
    if (!gbank || !lbank || !tbank || !crcbank || !cbank) {
        r5 = (unsigned int)"Veranda Maps needs 5";
        r6 = (unsigned int)"free RAM banks.";
        DoDlgBox((void *)&msgbox);
        EnterDeskTop();
    }
#ifdef MAPS_TEST
    opts = mt_start(opts);
#endif
    crc_init();
    FontInfo(FONT_UI, 0);
    ubase = r1H;
    ufnt = LoadFont("Gate Sans", 12);   /* (V503: the UI font's design with $A0-$FF, for the places' names) */
    if (ufnt == FONT_NONE)
        ufnt = FONT_UI;
#ifdef MAPS_TEST
    else
        klog("MAPS FONT GATE SANS");
#endif
    FontInfo(0, 0);
    sbase = r1H;
    vr_cd(VR_DATA);                     /* (V444: the cache's folder, the current one) */
    strcpy(kbuf, "MAPS");
    MkDir(kbuf);
    ChDir(kbuf);
    dispBufferOn = ST_WR_FORE;          /* (the back screen is the canvas's room) */
    if (vr_canvas_on(repaint))
        EnterDeskTop();
    vr_canvas_aside = asideVector;
    theme_load();
    theme_palette();
    vr_set_irq(tick);
    netok = net_start(0, 576) == NET_OK;
    net_aside = netok ? asideVector : 0;
    asideVector = VR_FN(aside);
    otherPressVec = VR_FN(press);
    appMain = VR_FN(poll);
    keyVector = VR_FN(keys);
    LogText("MAPS RUNNING");
    RAMBANK = ov1bank;
    ui_start();
    return 0;
}

/* Veranda SDK: an alert in Veranda Look 3 "Sunroom" (vralert.h;
   DECISIONS V148, V240). A DoDlgBox table made here: the position (38
   cards wide, 13 card rows high, or as wide and tall as the texts need,
   card aligned, centred), a DB_USR_ROUT that draws the icon and the texts
   and takes Return and Esc, the kernel's system icons for the buttons.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include "vralert.h"
#include "vr.h"
#include "theme.h"

const unsigned char *vr_alert_icon;

#define BW0     38              /* the box: cards (V148) */
#define BWMAX   70              /* (V240) at most */
#define BH0     13              /* card rows */
#define TX      64              /* the texts' left with an icon */
#define LH      13              /* a line */
#define NH      3               /* the headline's lines at most */
#define NT      14              /* the explanation's (the buttons' row a byte) */

static const char *hd, *tx;
static unsigned char dflt, esc, BW, nh, nt;
static unsigned char bwm, ntm;          /* (V265) the screen's: the widest box, the explanation's lines */
static unsigned int L, T, X;
static char ln[160];                    /* (V240) a text for TextWrap, below $A000 */
static struct {
    unsigned char pos;
    unsigned int top, bot, left, right;
    unsigned char usr;
    void *rout;
    unsigned char b[3][3];      /* the buttons: icon, card, row (0 ends) */
    unsigned char end;
} tab;

/* the kinds' buttons, left to right: the last is the default */
static const unsigned char btn[4][3] = {
    { OK, 0, 0 }, { NO, YES, 0 }, { NO, CANCEL, YES }, { CANCEL, OK, 0 }
};

static unsigned int y, w;
static unsigned char k;

/* the headline (h: bold, NH lines at most) or the explanation (NT) in
   lines of the box's width from x (L + X), baseline y (0: only counted;
   else nh, nt of them, and y the next baseline): the kernel's TextWrap
   (V240: wrapped at the spaces, the last line ending with "..." if more
   is left); the text copied below $A000 for it (its first 155
   characters and "..." if longer). The lines. */
static unsigned char __fastcall__ text(unsigned char h)
{
    const char *p = h ? hd : tx;
    if (!p || !*p)
        return 0;
    for (k = 0; k < sizeof ln - 4 && (ln[k] = p[k]) != 0; ++k)
        ;
    if (k == sizeof ln - 4) {
        ln[k] = p[k] ? '.' : 0;
        ln[k + 1] = ln[k + 2] = '.';
        ln[k + 3] = 0;
    }
    currentMode = h ? SET_BOLD : 0;
    k = TextWrap(ln, L + X, y, L + (BW << 3) - 16, h ? (y ? nh : NH) : (y ? nt : ntm));
    y = r12;
    currentMode = 0;
    return k;
}

static void draw(void)
{
    UseFont(FONT_UI);
    if (vr_alert_icon)
        WBitmapUp((void *)vr_alert_icon, (L >> 3) + 2, 4, T + 14, 0x8000 | 32);
    /* the headline (alone: beside the icon's middle), then the
       explanation */
    y = T + (nt ? 25 : 33);
    text(1);
    y += 4;
    text(0);
}

static void key(void)
{
    unsigned char r = 0;
    if (keyData == CR)
        r = dflt;
    else if (keyData == KEY_ESC)
        r = esc;
    if (r) {
        sysDBData = r;
        RstrFrmDialogue();
    }
}

static void rout(void)
{
    draw();
    keyVector = (unsigned int)vr_tramp(1, key);
}

/* the lines at width BW (measured in the UI font; the system font after
   it, as sysui's ui_text leaves it) */
static void fit(void)
{
    UseFont(FONT_UI);
    y = 0;
    nh = text(1);
    /* (V265) the explanation's lines: at 240 lines 10, so that with the
       headline's 3 the box is at most the screen less 16 (52 + 13 * 13) */
    ntm = screenHeight > 240 ? NT : NT - 4;
    nt = text(0);
    UseSystemFont();
}

unsigned char __fastcall__ vr_alert(unsigned char kind, const char *head, const char *text)
{
    static const unsigned char *b;
    static unsigned char j, d;
    b = btn[kind & 3];
    hd = head;
    tx = text;
    X = vr_alert_icon ? TX : 16;
    /* (V240) the width: vr_box_width, or 38 cards, wider (4 at a time, up
       to 70) while the headline takes more than two lines or the
       explanation more than three; the height: the lines' */
    /* (V265) at most the screen less 2 cards: 38 at 320 pixels */
    bwm = screenWidth > 320 ? BWMAX : BW0;
    BW = vr_box_width & 0xFE;
    vr_box_width = 0;
    if (BW >= 24 && BW <= bwm)
        fit();
    else
        for (BW = BW0 - 4; BW += 4, fit(), (nh > 2 || nt > 3) && BW < bwm;)
            ;
    /* the height: the last baseline and the buttons' room (36), 13 cards
       at least */
    for (j = nh + nt, y = nt ? 25 + 4 + 36 - LH : 33 + 36 - LH; j; --j)
        y += LH;
    y = (y + 7) & 0xFFF8;
    if (y < BH0 * 8)
        y = BH0 * 8;
    w = BW << 3;
    L = (screenWidth - w) >> 1;
    T = ((screenHeight - y) >> 1) & 0xFFF8;
    tab.pos = SET_DB_POS | WIDE_DB | (theme.dark ? 0 : 1);  /* a solid shadow, as the system's boxes;
                                           none in dark mode (theme_load done: it would glow) */
    tab.top = T;
    tab.bot = T + y - 1;
    tab.left = L;
    tab.right = L + w - 1;
    tab.usr = DB_USR_ROUT;
    tab.rout = vr_tramp(0, rout);
    d = BW - 8;
    k = 0;
    for (j = 3; j--;)                   /* right to left: the default first */
        if (b[j]) {
            tab.b[k][0] = b[j];
            tab.b[k][1] = b[j] == NO && kind == VA_YNC ? 2 : d;
            tab.b[k][2] = (unsigned char)y - 26;
            d -= 7;
            ++k;
        }
    if (k < 3)
        tab.b[k][0] = 0;
    dflt = b[kind == VA_YNC ? 2 : kind == VA_OK ? 0 : 1];
    esc = kind == VA_YNC || kind == VA_OKCANCEL ? CANCEL : kind == VA_YESNO ? NO : OK;
    return vr_dlgbox(&tab);
}

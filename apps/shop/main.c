/* Veranda Shop: Veranda's optional programs, installed, brought up to
   date and removed one by one (C, MIT; DECISIONS V480-V489).

   One window in Veranda's look (sysui, as Veranda Update and Disk Tools;
   light and dark with the theme): the categories as tabs (All, each of
   the catalogue's, Installed), a list of the programs with their
   versions, sizes and what the card has, and a page for each: what it
   is, what it needs, Install or Update, Remove (with a box for its
   settings and documents too).

   The catalogue, SHOP.LST (tools/mkshop.py; docs/SHOP.md), comes from
   where Veranda Update's does (its UPDATE.CFG, read here, never written):
   a GitHub release's SHOP.LST (the Stable channel the latest release's,
   the Test channel the release "test") or a PC on the home network
   (tools/update_server.py). The one fetched last is kept in
   /VERANDA/.SYSTEM/SHOP.LST; before any, the package's /VERANDA/SHOP.LST.
   So the Shop shows what the card has and removes programs with no
   network; Install and Update need it.

   Installing is Veranda Update's way (job.c, swap.c): each file fetched
   to /VERANDA/.SYSTEM/SHOPDL/DL.TMP, its size and CRC-32 checked, named
   after its asset; only when every file of the program has come whole
   are they moved into place (SHOP.ON lists the moves first, so a swap
   cut short is finished at the next start). A dropped connection, Esc,
   a wrong CRC-32: the card as it was.

   Memory: main RAM (this file, the SDK's vrhttp.c and crc32.s, vrnet,
   sysui), overlay 1 as appBank (job.c: hurl), overlay 2 (cat.c: the
   catalogue, the settings), overlay 3 (ui.c: the window), overlay 4
   (swap.c: the card, the SDK's vrcard.inc); RAM banks: the overlays' 4,
   the programs' 1, the files' 2, the texts' 2, the CRC table's 1, the
   journal's 1, a program's picture 1 (V502), vrnet's 2 while the modem is
   on: 14 at most of the 512 KB machine's 44.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <theme.h>
#include <vrnet.h>
#include <vrser.h>
#include "shop.h"

struct cfg C;
char line[128];
unsigned char iobuf[IOBUF];
unsigned char net_on;
const char http_ua[] = "VerandaShop/1.0";
char pa[72], pn[64];            /* (vrcard.inc's: the folder and the name its calls work in) */
unsigned char quick;            /* (vrcard.inc's fcheck_o: the size only) */
struct prog P;
struct fent F;
unsigned char nprog, nfent, pbank, fbank, tbank, jbank;
unsigned char sbank, shot_of = 0xFF, shot_st;  /* (V502) the picture's bank, its program, its state */
char txt[128];
unsigned char ncat;
unsigned char view, tab, sel, top, tick_all;   /* (ui.c's: main RAM, every overlay reads them) */
char catname[NCAT][24];

/*---------------------------------------------------------------- overlays */
unsigned char bOv2, bOv3, bOv4;

char *__fastcall__ K(const char *s)
{
    static char kb[2][72];
    static unsigned char ki;
    char *d = kb[ki ^= 1];
    strncpy(d, s, sizeof kb[0] - 1);
    d[sizeof kb[0] - 1] = 0;
    return d;
}

#define OVX(b, call) { unsigned char k_ = RAMBANK; RAMBANK = b; call; RAMBANK = k_; }
#define OVR(b, call) { unsigned char k_ = RAMBANK; RAMBANK = b; r = call; RAMBANK = k_; }
const char *__fastcall__ cat_load(const char *dir, const char *name)
{
    const char *r;
    OVR(bOv2, cat_load_o(dir, name));
    return r;
}
void cfg_load(void) OVX(bOv2, cfg_load_o())
unsigned char cat_same(void)
{
    unsigned char r;
    OVR(bOv2, cat_same_o());
    return r;
}
void ui_all(void) OVX(bOv3, ui_all_o())
void ui_body(void) OVX(bOv3, ui_body_o())
void ui_tools(void) OVX(bOv3, ui_tools_o())
void __fastcall__ ui_progress(const char *name) OVX(bOv3, ui_progress_o(name))
void __fastcall__ ui_row(unsigned char i) OVX(bOv3, ui_row_o(i))
unsigned char __fastcall__ ui_click(unsigned int x, unsigned int y)
{
    unsigned char r;
    OVR(bOv3, ui_click_o(x, y));
    return r;
}
unsigned char __fastcall__ fcheck(const char *p, unsigned long size, unsigned long crc)
{
    unsigned char r;
    OVR(bOv4, fcheck_o(p, size, crc));
    return r;
}
unsigned char __fastcall__ exists(const char *p)
{
    unsigned char r;
    OVR(bOv4, exists_o(p));
    return r;
}
void __fastcall__ del(const char *p) OVX(bOv4, del_o(p))
void __fastcall__ mkdirs(const char *p) OVX(bOv4, mkdirs_o(p))
void keep_cat(void) OVX(bOv4, keep_cat_o())
unsigned char swap_run(void)
{
    unsigned char r;
    OVR(bOv4, swap_run_o());
    return r;
}
unsigned char resume(void)
{
    unsigned char r;
    OVR(bOv4, resume_o());
    return r;
}
unsigned char __fastcall__ remove(unsigned char i, unsigned char all)
{
    unsigned char r;
    OVR(bOv4, remove_o(i, all));
    return r;
}
unsigned char room(void)
{
    unsigned char r;
    OVR(bOv4, room_o());
    return r;
}
unsigned char __fastcall__ aside_has(unsigned char i)
{
    unsigned char r;
    OVR(bOv4, aside_has_o(i));
    return r;
}

/*---------------------------------------------------------------- the tables in their banks */
void __fastcall__ prog_get(unsigned char i)
{
    BankCopy(BANKMEM + (unsigned int)i * PROG_SIZE, &P, PROG_SIZE, pbank, 0);
}

void __fastcall__ prog_put(unsigned char i)
{
    BankCopy(&P, BANKMEM + (unsigned int)i * PROG_SIZE, PROG_SIZE, 0, pbank);
}

void __fastcall__ fent_get(unsigned char i)
{
    BankCopy(BANKMEM + (unsigned int)(i % FENT_PER_BANK) * FENT_SIZE, &F, FENT_SIZE, fbank + i / FENT_PER_BANK, 0);
}

void __fastcall__ fent_put(unsigned char i)
{
    BankCopy(&F, BANKMEM + (unsigned int)(i % FENT_PER_BANK) * FENT_SIZE, FENT_SIZE, 0, fbank + i / FENT_PER_BANK);
}

/* the n-th text line from at into txt. (cat.c: each line ends in 0, none
   is empty, and none crosses from one bank into the next: a 0 where a
   line would start says the rest of that bank is unused) */
const char *__fastcall__ txt_get(unsigned int at, unsigned char n)
{
    txt[0] = 0;
    while (at < 0x4000) {
        BankCopy(BANKMEM + (at & 0x1FFF), txt, sizeof txt, tbank + (at >> 13), 0);
        if (!txt[0]) {
            at = (at + 0x2000) & 0xE000;
            continue;
        }
        txt[sizeof txt - 1] = 0;
        if (!n--)
            return txt;
        at += strlen(txt) + 1;
    }
    txt[0] = 0;
    return txt;
}

/*---------------------------------------------------------------- boxes, the status line, the log */
#ifdef SHOP_TEST
unsigned char t_no;                     /* bit 0: the next box's answer is Cancel, bit 1 the one after ... */
#endif

unsigned char __fastcall__ sh_confirm(const char *a, const char *b)
{
#ifdef SHOP_TEST
    unsigned char r = !(t_no & 1);
    t_no >>= 1;
    sh_log("BOX ", a);
    sh_log("BOX2 ", b);
    return r;
#else
    return ui_confirm(a, b);
#endif
}

void __fastcall__ sh_message(const char *a, const char *b)
{
#ifdef SHOP_TEST
    sh_log("BOX ", a);
    sh_log("BOX2 ", b);
#else
    ui_message(a, b);
#endif
}

void __fastcall__ sh_log(const char *a, const char *b)
{
#ifdef SHOP_TEST
    extern char ui_tl[140];
    strcpy(ui_tl, a);
    strncat(ui_tl, b, sizeof ui_tl - 1 - strlen(ui_tl));
    LogText(ui_tl);
#else
    (void)a;
    (void)b;
#endif
}

void __fastcall__ say(const char *s)
{
    static char t[100];                 /* (s may be an overlay's: copied below $A000) */
    strncpy(t, s, sizeof t - 1);
    ui_status(t, "Veranda Shop");
    SHLOG("SAY ", t);
}

/*---------------------------------------------------------------- the network */
static unsigned int net_aside;

static void aside(void)
{
    if (net_aside)
        ((void (*)(void))net_aside)();
    job_aside();
}

void net_restart(void)
{
    net_stop();
    net_on = net_start(0, 576) == NET_OK;
    net_aside = net_on ? asideVector : 0;
    asideVector = VR_FN(aside);
}

/*---------------------------------------------------------------- what the window's buttons do */
void act_install(void)
{
    if (!job && view == 1)
        job_install(sel);
}

void act_remove(void)
{
    if (job || view != 1)
        return;
    prog_get(sel);
    if (P.st == PS_NONE || P.st == PS_UNKNOWN)
        return;
    vstop();                            /* (V687: no file of the card left open) */
    if (remove(sel, tick_all)) {
        tick_all = 0;
        ui_all();
    }
}

void act_back(void)
{
    if (view == 1 && !job) {
        view = 0;
        tick_all = 0;
        ui_all();
    }
}

void act_refresh(void)
{
    if (job)
        return;
    if (!scanned)
        job_scan();                     /* (a look at the card stopped with Esc: again, then the list) */
    else
        job_cat();
}

/*---------------------------------------------------------------- menus */
static void m_about(void), m_quit(void), m_refresh(void), m_install(void), m_remove(void), m_back(void);

struct item { const char *text; unsigned char type; void *p; };
struct menu2 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[2]; };
struct menu4 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[4]; };

#define IH 14
static struct menu2 mapp = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { "About Veranda Shop...", MENU_ACTION, m_about }, { "\x1f" "Quit\tCtrl Q", MENU_ACTION, m_quit } } };
static struct menu4 mprg = { 14, 14 + 4 * IH, 0, 0, VERTICAL | 4, {
    { "Install or update\tI", MENU_ACTION, m_install }, { "Remove...\tR", MENU_ACTION, m_remove },
    { "Back to the list\tEsc", MENU_ACTION, m_back },
    { "\x1f" "Refresh the list\tF5", MENU_ACTION, m_refresh } } };
static struct menu2 mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 2, {
    { "Veranda Shop", SUB_MENU, &mapp }, { "Program", SUB_MENU, &mprg } } };
static const char *const barnames[2] = { "Veranda Shop", "Program" };
static const char *const longest[2] = { "About Veranda Shop...", "Refresh the list\tF5" };
static unsigned int *const lefts[2] = { &mapp.left, &mprg.left };
static unsigned int *const rights[2] = { &mapp.right, &mprg.right };
unsigned int barx[2], barl[2];

static void m_about(void)
{
    GotoFirstMenu();
    ui_message("Veranda Shop 1.0, MIT licence.", "Veranda's optional programs: free, installed one by one.");
}

void sh_quit(void)
{
    if (job)
        job_stop("");
    vstop();
    net_stop();
    if (pbank)
        BankFree(pbank);
    EnterDeskTop();                     /* (the desktop reads /VERANDA/APPS again: a program installed is there) */
}

static void m_quit(void) { GotoFirstMenu(); sh_quit(); }
static void m_refresh(void) { GotoFirstMenu(); act_refresh(); }
static void m_install(void) { GotoFirstMenu(); act_install(); }
static void m_remove(void) { GotoFirstMenu(); act_remove(); }
static void m_back(void) { GotoFirstMenu(); act_back(); }

/* the toolbar: All, the categories, Installed, then Refresh at the right
   (ui.c lays it out: its texts below $A000 for sysui) */
struct btn tools[NCAT + 3];
unsigned char ntools;

/* what a click in the body asks for (ui.c, overlay 3, says; done here,
   overlay 1 mapped again) */
static void __fastcall__ click(unsigned char a)
{
    if (job)
        return;
    if (a == 1)
        act_install();
    else if (a == 2)
        act_remove();
    else if (a == 3)
        act_back();
}

static void press(void)
{
    unsigned char t;
    if (mouseData & 0x80)
        return;
    if (mouseYPosW >= TOOL_TOP && mouseYPosW < BODY_TOP) {
        t = ui_tool_at(tools, ntools, mouseXPos);
        if (t == 0xFF || job)
            return;
        if (t == ntools - 1) {
            act_refresh();
            return;
        }
        tab = t;
        view = 0;
        top = 0;
        tick_all = 0;
        ui_tools();
        ui_body();
        return;
    }
    if (mouseYPosW >= BODY_TOP && mouseYPosW <= BODY_BOT)
        click(ui_click(mouseXPos, mouseYPosW));
}

static void key(void)
{
    unsigned char k = keyData;
    if (k == KEY_ESC) {
        if (job)
            job_stop("Stopped: nothing on the card was changed.");
        else
            act_back();
    } else if (k == 'q' - 96 && (keyDataMods & (2 | KEYM_ARROW)) == 2)
        sh_quit();                      /* Ctrl Q (KEY_DOWN is 17 too) */
    else if (job)
        return;
    else if (k == KEY_F5)
        act_refresh();
    else if (k == 'i' || k == 'I' || k == 'u' || k == 'U')
        act_install();
    else if (k == 'r' || k == 'R')
        act_remove();
    else if (view == 0 && (k == KEY_DOWN || k == KEY_UP))
        ui_click(0, k == KEY_DOWN ? 0xFFFE : 0xFFFD);   /* (the list's next or previous page) */
}

static void tick(void)
{
    job_tick();
#ifdef SHOP_TEST
    sh_test_tick();
#endif
}

int main(void)
{
    LoadOverlay(1, 0);                  /* (overlay 1: job.c; mapped for good, as appBank) */
    appBank = r1L;
    LoadOverlay(2, 0);                  /* (overlay 2: cat.c) */
    bOv2 = r1L;
    LoadOverlay(3, 0);                  /* (overlay 3: ui.c) */
    bOv3 = r1L;
    LoadOverlay(4, 0);                  /* (overlay 4: swap.c) */
    bOv4 = r1L;
    RAMBANK = appBank;
    dispBufferOn = ST_WR_FORE;          /* (the foreground only: menus and boxes save what they cover) */
    SetPattern(0);
    WRectangle(0, 0, 639, 15);
    theme_load();
    theme_palette();
    ui_window("Veranda Shop");
    theme_menus();
    ui_menus(barnames, 2, (unsigned int **)lefts, (unsigned int **)rights, longest, &mbar.right, barx, barl);
    DoMenu((void *)&mbar, 0);
    /* the programs 1, the files 2, the texts 2, the CRC's table 1, the
       journal 1, a program's picture 1 (V502) */
    pbank = BankAlloc(8);
    fbank = pbank + 1;
    tbank = pbank + 3;
    crcbank = pbank + 5;
    jbank = pbank + 6;
    sbank = pbank + 7;
    if (pbank)
        crc_init();
    cfg_load();
#ifdef SHOP_TEST
    sh_test_start();
#endif
    ui_all();
    if (!pbank)
        say("Not enough memory (8 RAM banks): quit a program put aside.");   /* (60 characters at most: the status bar) */
    else {
        resume();                       /* (an install cut short by the power: finished first) */
        cat_reload();                   /* (the list kept, else the package's) */
        ui_all();
        job_scan();                     /* (the card first, then the catalogue: job.c) */
    }
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    asideVector = VR_FN(aside);
    appMain = VR_FN(tick);
    return 0;
}

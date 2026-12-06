/* Veranda Maps (DECISIONS V446, V447): the bars, the panels, the keys and
   the pointer, in overlay 1 (main.c maps it round the kernel's vectors;
   what it calls elsewhere goes through main RAM's callb).

   The top bar: Menu, the place's name, Search, the zoom (- 12 +). The
   bottom bar: the scale, the state (what is loading, else the middle's
   latitude and longitude), and the map's attribution, always shown
   ("(c) OpenStreetMap contributors", or the tile server's own). Bars in
   the canvas (the theme's entries: chrome, ink), their text on the 1 bpp
   screen.

   Keys: the arrows move the map (64 pixels; with Shift 192), + and - (or
   the wheel, or the bar's buttons) zoom, / or F search (Nominatim: a list
   of places, Return goes to one), G goes to a latitude and longitude, H
   home, Shift+H makes this place home, B keeps this place, P the places
   kept (Delete forgets one), S the settings, M or Tab the menu, Esc closes
   a panel, else quits. The pointer drags the map.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrcanvas.h>
#include <theme.h>
#include "maps.h"
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")
#pragma data-name ("OVL1DATA")
#pragma bss-name ("OVL1BSS")

unsigned char __fastcall__ kask(const char *prompt, char *buf, unsigned char max);
unsigned char cache_scan(void);
unsigned char cache_clear(void);
extern unsigned char ov4bank, pan_fill;
extern unsigned long cadded;

/*---------------------------------------------------------------- text */
static unsigned int width(const char *s)
{
    unsigned int w = 0;
    for (; *s; ++s)
        w += GetCharWidth(*s);
    return w;
}

/* s cut with "..." to w pixels (the current font), into tmp */
static void cut(const char *s, unsigned int w)
{
    unsigned char n;
    strncpy(tmp, s, sizeof tmp - 4);
    tmp[sizeof tmp - 4] = 0;
    if (width(tmp) <= w)
        return;
    w -= width("...");
    n = strlen(tmp);
    while (n && width(tmp) > w)
        tmp[--n] = 0;
    strcpy(tmp + n, "...");
}

/*---------------------------------------------------------------- the bars */
#define B_MENU   0
#define B_SEARCH 1
#define B_OUT    2
#define B_IN     3
static const unsigned int bx0[4] = { 2, 220, 268, 304 };
static const unsigned int bx1[4] = { 34, 260, 282, 318 };
static const char *const blab[4] = { "Menu", "Search", "-", "+" };

static void button(unsigned char b)
{
    unsigned int x = bx0[b], w = bx1[b] - x;
    crect(x, 2, w, 1, C_INK);
    crect(x, 12, w, 1, C_INK);
    crect(x, 3, 1, 9, C_INK);
    crect(x + w - 1, 3, 1, 9, C_INK);
    crect(x + 1, 3, w - 2, 9, C_PAPER);
    kput(blab[b], x + (w - width(blab[b])) / 2, 1 + ubase);
}

void bar_top(void)
{
    char *p;
    unsigned char b;
    crect(0, 0, 320, 15, C_CHROME);
    crect(0, 15, 320, 1, C_INK);
    ink_clear(0, 15);
    UseFont(ufnt);
    currentMode = SET_PLAINTEXT;
    for (b = 0; b < 4; ++b)
        button(b);
    p = dec(kb2, z);
    *p = 0;
    kput(kb2, 286 + (16 - width(kb2)) / 2, 1 + ubase);
    currentMode = SET_BOLD;
    cut(place[0] ? place : "Veranda Maps", 214 - 40);
    kput(tmp, 40, 1 + ubase);
    currentMode = SET_PLAINTEXT;
}

/* the state at the bottom bar's right of its first line (else the
   middle's latitude and longitude) */
void bar_status(void)
{
    SetPattern(0);
    WRectangle(120, 217, 319, 227);
    UseSystemFont();
    currentMode = SET_PLAINTEXT;
    if (status[0])
        strcpy(tmp, status);
    else {
        callb(ov3bank, geo_from);
        callb(ov3bank, geo_text);
    }
    cut(status[0] ? status : tmp, 196);
    kput(tmp, 316 - width(tmp), 218 + sbase);
}

static void bar_bottom(void)
{
    crect(0, BAR_Y, 320, 1, C_INK);
    crect(0, BAR_Y + 1, 320, 23, C_CHROME);
    ink_clear(BAR_Y, 239);
    callb(ov3bank, geo_scale);
    crect(4, 224, g_px, 2, C_INK);          /* the scale: a bar and its ends */
    crect(4, 220, 1, 6, C_INK);
    crect(4 + g_px - 1, 220, 1, 6, C_INK);
    UseSystemFont();
    currentMode = SET_PLAINTEXT;
    kput(tmp, 8 + g_px, 218 + sbase);
    bar_status();
    UseSystemFont();
    cut(srvatt, 312);                       /* (V448: the attribution, always) */
    kput(tmp, 4, 229 + sbase);
}

void bars(void)
{
    bar_top();
    bar_bottom();
}

/*---------------------------------------------------------------- panels */
#define P_NONE     0
#define P_MENU     1
#define P_RESULTS  2
#define P_PLACES   3
#define P_SETTINGS 4
extern unsigned char panel, psel, pn;      /* (main RAM: the test reads them) */
#define PX0  20
#define PW   280
#define PY0  24
#define PTOP 15                         /* the title's rows */
#define PROW 12

static const char *const mitems[] = {
    "Search for a place", "Go to a latitude and longitude", "Home", "Make this place home",
    "Keep this place", "Places kept", "Settings", "Quit"
};
static const char *const mkeys[] = { "/", "G", "H", "Shift+H", "B", "P", "S", "Esc" };
#define NMENU 8

static unsigned char ph(void)
{
    return PTOP + pn * PROW + 4;
}

/* item i's text into tmp (and its key's into kb2) */
static const char *const tiles[3] = { "OpenStreetMap", "OpenTopoMap", "Own tiles" };
static void item(unsigned char i)
{
    char *p;
    kb2[0] = 0;
    switch (panel) {
    case P_MENU:
        strcpy(tmp, mitems[i]);
        strcpy(kb2, mkeys[i]);
        break;
    case P_RESULTS:
        strcpy(tmp, rs[i].name);
        break;
    case P_PLACES:
        strcpy(tmp, i ? marks[i - 1].name : "Home");
        if (i)
            kb2[0] = '0' + i, kb2[1] = 0;
        else
            strcpy(kb2, "H");
        break;
    default:
        switch (i) {
        case 0:
            strcpy(tmp, "Map: ");
            strcat(tmp, srv == 2 ? srvname : tiles[srv]);
            break;
        case 1:
            strcpy(tmp, "Tiles made by the modem: ");
            strcat(tmp, usemodem ? "Automatic" : "Off");
            break;
        case 2:
            strcpy(tmp, "Cache on the card: ");
            p = dec(tmp + strlen(tmp), cachemb);
            strcpy(p, " MB");
            break;
        case 3:
            strcpy(tmp, "Keep tiles for ");
            p = dec(tmp + strlen(tmp), keepdays);
            strcpy(p, " days");
            break;
        default:
            strcpy(tmp, "Empty the cache");
        }
    }
}

static void prow_draw(unsigned char i)
{
    unsigned char y = PY0 + PTOP + 2 + i * PROW;
    crect(PX0 + 1, y, PW - 2, PROW, i == psel ? C_SELECT : C_PAPER);
    SetPattern(0);
    WRectangle(PX0 + 1, y, PX0 + PW - 2, y + PROW - 1);
    UseFont(ufnt);
    currentMode = SET_PLAINTEXT;
    item(i);
    if (kb2[0]) {
        strcpy(kbuf, kb2);
        PutString(kbuf, PX0 + PW - 6 - width(kbuf), y + ubase);
    }
    strcpy(kbuf, tmp);
    cut(kbuf, PW - 16 - (kb2[0] ? 40 : 0));
    kput(tmp, PX0 + 6, y + ubase);
}


static const char *const ptitle[5] = { "", "Veranda Maps", "Places found", "Places kept", "Settings" };

static void panel_draw(void)
{
    unsigned char i, h = ph();
    crect(PX0, PY0, PW, h, C_PAPER);
    crect(PX0, PY0, PW, 1, C_INK);
    crect(PX0, PY0 + h - 1, PW, 1, C_INK);
    crect(PX0, PY0, 1, h, C_INK);
    crect(PX0 + PW - 1, PY0, 1, h, C_INK);
    crect(PX0 + 1, PY0 + 1, PW - 2, PTOP - 1, C_CHROME);
    crect(PX0 + 1, PY0 + PTOP, PW - 2, 1, C_INK);
    ink_clear(PY0, PY0 + h - 1);
    UseFont(ufnt);
    currentMode = SET_BOLD;
    kput(ptitle[panel], PX0 + 6, PY0 + 2 + ubase);
    currentMode = SET_PLAINTEXT;
    for (i = 0; i < pn; ++i)
        prow_draw(i);
}

static void panel_open(unsigned char p)
{
    panel = p;
    psel = 0;
    pn = p == P_MENU ? NMENU : p == P_RESULTS ? nres : p == P_PLACES ? nmarks + 1 : 5;
    panel_draw();
}

static void panel_close(void)
{
    unsigned char h = ph();
    panel = P_NONE;
    ink_clear(PY0, PY0 + h - 1);
    view_draw(PX0, PY0 - MAP_Y0, PW, h);
}

/*---------------------------------------------------------------- moving */
/* moved by dx, dy world pixels: the canvas's bytes moved, the rest drawn */
void view_pan(int dx, int dy)
{
    long ox = vx, oy = vy;
    int ddx, ddy, w, h;
    if (dx < 0 && (unsigned long)-dx > cx)
        cx = 0;
    else
        cx += dx;
    if (dy < 0 && (unsigned long)-dy > cy)
        cy = 0;
    else
        cy += dy;
    view_set();
    ddx = (int)(vx - ox);
    ddy = (int)(vy - oy);
    if (!ddx && !ddy)
        return;
    if (ddx <= -MAP_W || ddx >= MAP_W || ddy <= -MAP_H || ddy >= MAP_H) {
        view_draw(0, 0, MAP_W, MAP_H);
        return;
    }
    w = MAP_W - (ddx < 0 ? -ddx : ddx);
    h = MAP_H - (ddy < 0 ? -ddy : ddy);
    vr[0] = ddx > 0 ? (unsigned char)ddx : 0;
    vr[1] = ddx > 255 ? 1 : 0;
    vr[2] = (unsigned char)(MAP_Y0 + (ddy > 0 ? ddy : 0));
    vr[3] = (unsigned char)w;
    vr[4] = w >> 8;
    vr[5] = (unsigned char)h;
    va[0] = ddx < 0 ? (unsigned char)-ddx : 0;
    va[1] = ddx < -255 ? 1 : 0;
    va[2] = (unsigned char)(MAP_Y0 + (ddy < 0 ? -ddy : 0));
    vshift(0);
    /* (V689) what comes into view the ground at once, then its tiles: it
       held the old picture (moved away) until they were drawn, about a
       second of it shown twice */
    if (ddx > 0)
        ground(w, MAP_Y0, ddx, MAP_H);
    else if (ddx < 0)
        ground(0, MAP_Y0, -ddx, MAP_H);
    if (ddy > 0)
        ground(ddx < 0 ? -ddx : 0, MAP_Y0 + h, w, ddy);
    else if (ddy < 0)
        ground(ddx < 0 ? -ddx : 0, MAP_Y0, w, -ddy);
    if (pan_fill)
        return;
    if (ddx > 0)
        view_draw(w, 0, ddx, MAP_H);
    else if (ddx < 0)
        view_draw(0, 0, -ddx, MAP_H);
    if (ddy > 0)
        view_draw(ddx < 0 ? -ddx : 0, h, w, ddy);
    else if (ddy < 0)
        view_draw(ddx < 0 ? -ddx : 0, 0, w, -ddy);
}

void view_zoom(signed char d)
{
    if (d > 0 ? z >= maxz : z <= MINZ)
        return;
    ground(0, MAP_Y0, MAP_W, MAP_H);
    live_reset();                       /* (given back at their zoom) */
    if (d > 0) {
        ++z;
        cx <<= 1;
        cy <<= 1;
    } else {
        --z;
        cx >>= 1;
        cy >>= 1;
    }
    view_all();
}


static void again(void)
{
    status[0] = 0;
    view_set();
    bars();
    view_draw(0, 0, MAP_W, MAP_H);
}

/* g_lat, g_lon, g_z: the map there (name: the top bar's) */
static void go(const char *name)
{
    strncpy(place, name, sizeof place - 1);
    place[sizeof place - 1] = 0;
    crect(0, MAP_Y0, MAP_W, MAP_H, C_GROUND);
    live_reset();                       /* (the tiles shown given back at their zoom) */
    callb(ov3bank, geo_to);
    view_set();
    again();
}

static void pan(int dx, int dy)
{
#ifdef MAPS_TEST
    mt_clock0();
#endif
    view_pan(dx, dy);
    bar_bottom();
#ifdef MAPS_TEST
    mt_clock("pan");
#endif
}

static void zoom(signed char d)
{
    unsigned char z0 = z;
    view_zoom(d);
    if (z != z0) {
        status[0] = 0;
        bars();
    }
}

/*---------------------------------------------------------------- the actions */
static void do_search(void)
{
    unsigned char r;
    tmp[0] = 0;
    r = kask("Search for a place:", tmp, 40);
    if (!r || !tmp[0]) {
        dirty = 1;
        return;
    }
    callb(ov4bank, search_go);
    dirty = 1;
}

static void do_goto(void)
{
    callb(ov3bank, geo_from);
    callb(ov3bank, geo_save);           /* ("lat,lon,zoom") */
    if (!kask("Go to (latitude, longitude, zoom):", tmp, 40)) {
        dirty = 1;
        return;
    }
    if (!callb(ov3bank, geo_parse)) {
        kmsg("Not a latitude and longitude:", "for example 52.2297, 21.0122, 12");
        return;
    }
    callb(ov3bank, geo_text);
    strcpy(kb2, tmp);
    go(kb2);
}

static void go_mark(struct mark *m)
{
    g_lat = m->lat;
    g_lon = m->lon;
    g_z = m->z;
    go(m->name);
}

static void do_sethome(void)
{
    callb(ov3bank, geo_from);
    home.lat = g_lat;
    home.lon = g_lon;
    home.z = g_z;
    callb(ov6bank, set_save);
    strcpy(status, "This place is home now");
    bar_status();
}

static void do_keep(void)
{
    unsigned char i;
    strcpy(tmp, place[0] ? place : "A place");
    if (!kask("A name for this place:", tmp, 22) || !tmp[0]) {
        dirty = 1;
        return;
    }
    if (nmarks == NMARK) {               /* (the oldest goes) */
        for (i = 1; i < NMARK; ++i)
            marks[i - 1] = marks[i];
        --nmarks;
    }
    callb(ov3bank, geo_from);
    marks[nmarks].lat = g_lat;
    marks[nmarks].lon = g_lon;
    marks[nmarks].z = g_z;
    strncpy(marks[nmarks].name, tmp, sizeof marks[0].name - 1);
    marks[nmarks].name[sizeof marks[0].name - 1] = 0;
    ++nmarks;
    callb(ov6bank, set_save);
    strcpy(status, "Kept in Places");
    dirty = 1;
}

static void settings_do(unsigned char i)
{
    switch (i) {
    case 0:
        srv = srv == 2 ? 0 : srv + 1;
        callb(ov6bank, srv_pick);
        if (srv == 2 && !srvurl[0])
            srv = 0, callb(ov6bank, srv_pick);
        crect(0, MAP_Y0, MAP_W, MAP_H, C_GROUND);  /* (another map: its tiles when the panel goes) */
        live_reset();
        panel_draw();
        bar_bottom();
        break;
    case 1:
        usemodem = !usemodem;
        break;
    case 2:
        cachemb = cachemb >= 32 ? 2 : cachemb * 2;
        break;
    case 3:
        keepdays = keepdays >= 30 ? 7 : keepdays == 7 ? 14 : 30;
        break;
    default:
        callb(ov4bank, cache_clear);
        crect(0, MAP_Y0, MAP_W, MAP_H, C_GROUND);
        live_reset();
        panel_draw();
        strcpy(status, "The cache is empty");
        bar_status();
    }
    callb(ov6bank, set_save);
    prow_draw(i);
}

static void choose(void)
{
    unsigned char p = panel, i = psel;
    if (p == P_SETTINGS) {
        settings_do(i);
        return;
    }
    panel_close();
    if (p == P_MENU) {
        switch (i) {
        case 0: do_search(); break;
        case 1: do_goto(); break;
        case 2: go_mark(&home); break;
        case 3: do_sethome(); break;
        case 4: do_keep(); break;
        case 5: panel_open(P_PLACES); break;
        case 6: panel_open(P_SETTINGS); break;
        default: quit();
        }
    } else if (p == P_RESULTS) {
        g_lat = rs[i].lat;
        g_lon = rs[i].lon;
        g_z = rs[i].z;
        go(rs[i].name);
    } else if (p == P_PLACES)
        go_mark(i ? &marks[i - 1] : &home);
}

/*---------------------------------------------------------------- keys */
void ui_keys(void)
{
    unsigned char k = keyData, i;
    unsigned char arrow = keyDataMods & KEYM_ARROW;
    unsigned char sh = keyDataMods & 1;
    if ((keyDataMods & (2 | KEYM_ARROW)) == 2) {    /* (V520) Ctrl + a letter: Q quits, F finds; the
                                                       others nothing (Ctrl P, Q were the arrows' codes) */
        if (k == 'q' - 96) {
            quit();
            return;
        }
        if (k != 'f' - 96 || panel)
            return;
        k = 'f';
    }
    if (panel) {
        if (k == KEY_ESC) {
            if (panel == P_SETTINGS) {
                panel_close();
                again();
                return;
            }
            panel_close();
            return;
        }
        if (k == KEY_UP && psel) {
            i = psel--;
            prow_draw(i);
            prow_draw(psel);
            return;
        }
        if (k == KEY_DOWN && psel + 1 < pn) {
            i = psel++;
            prow_draw(i);
            prow_draw(psel);
            return;
        }
        if (k == 13 && pn) {
            choose();
            return;
        }
        if (panel == P_PLACES && (k == KEY_DELETE || (k == KEY_LEFT && !arrow)) && psel) {
            for (i = psel; i < nmarks; ++i)
                marks[i - 1] = marks[i];
            --nmarks;
            callb(ov6bank, set_save);
            panel_close();
            panel_open(P_PLACES);
            return;
        }
        return;
    }
    if (arrow || k == KEY_UP || k == KEY_DOWN || k == KEY_RIGHT) {
        i = sh ? 192 : 64;
        if (k == KEY_LEFT)
            pan(-i, 0);
        else if (k == KEY_RIGHT)
            pan(i, 0);
        else if (k == KEY_UP)
            pan(0, -i);
        else if (k == KEY_DOWN)
            pan(0, i);
        return;
    }
    switch (k) {
    case '+':
    case '=':
        zoom(1);
        break;
    case '-':
    case '_':
        zoom(-1);
        break;
    case '/':
    case 'f':
    case 'F':
        do_search();
        break;
    case 'g':
    case 'G':
        do_goto();
        break;
    case 'h':
        go_mark(&home);
        break;
    case 'H':
        do_sethome();
        break;
    case 'b':
    case 'B':
        do_keep();
        break;
    case 'p':
    case 'P':
        panel_open(P_PLACES);
        break;
    case 's':
    case 'S':
        panel_open(P_SETTINGS);
        break;
    case 'm':
    case 'M':
    case KEY_TAB:
        panel_open(P_MENU);
        break;
    case KEY_ESC:
        quit();
    }
}

/*---------------------------------------------------------------- the pointer */
#ifdef MAPS_TEST
extern unsigned char mtmouse, mtb;
extern unsigned int mtx, mty;
#define MX (mtmouse ? mtx : mouseXPos)
#define MY (mtmouse ? mty : mouseYPosW)
#define MB (mtmouse ? mtb : mouseButtons)
#define MUP (mtmouse ? !mtb : (mouseData & 0x80))
#else
#define MUP (mouseData & 0x80)
#define MX mouseXPos
#define MY mouseYPosW
#define MB mouseButtons
#endif
static unsigned char drag;
static unsigned int dmx, dmy;
static int ox, oy, mnx, mxx, mny, mxy;  /* (the drag's moves: the part never out of view) */

void ui_press(void)
{
    unsigned int x = MX, y = MY;
    unsigned char b, i;
    if (MUP) {                          /* (up) */
        if (drag) {
            drag = 0;
            pan_fill = 0;
            /* what came into view while dragging: all but what never left it */
            view_draw(0, 0, mxx - ox, MAP_H);
            view_draw(MAP_W + mnx - ox, 0, ox - mnx, MAP_H);
            view_draw(mxx - ox, 0, MAP_W - (mxx - mnx), mxy - oy);
            view_draw(mxx - ox, MAP_H + mny - oy, MAP_W - (mxx - mnx), oy - mny);
            bar_bottom();
        }
        return;
    }
    if (panel) {
        if (x >= PX0 && x < PX0 + PW && y >= PY0 + PTOP + 2 && y < PY0 + PTOP + 2 + pn * PROW) {
            i = psel;
            psel = (unsigned char)((y - PY0 - PTOP - 2) / PROW);
            prow_draw(i);
            prow_draw(psel);
            choose();
        } else if (x < PX0 || x >= PX0 + PW || y < PY0 || y >= PY0 + ph())
            panel_close();
        return;
    }
    if (y < 15) {
        for (b = 0; b < 4; ++b)
            if (x >= bx0[b] && x < bx1[b]) {
                if (b == B_MENU)
                    panel_open(P_MENU);
                else if (b == B_SEARCH)
                    do_search();
                else
                    zoom(b == B_IN ? 1 : -1);
            }
        return;
    }
    if (y >= MAP_Y0 && y < MAP_Y0 + MAP_H) {
        drag = 1;
        dmx = x;
        dmy = y;
        ox = oy = mnx = mxx = mny = mxy = 0;
        pan_fill = 1;
    }
}

void ui_poll(void)
{
    signed char w;
    int dx, dy;
#ifdef MAPS_TEST
    mt_poll();
#endif
    if (drag) {
        if (!(MB & 1)) {
#ifdef MAPS_TEST
            if (!mtmouse)
#endif
                mouseData = 0x80;
            ui_press();
            return;
        }
        dx = (int)dmx - (int)MX;
        dy = (int)dmy - (int)MY;
        if (dx > 3 || dx < -3 || dy > 3 || dy < -3) {
            long ovx = vx, ovy = vy;
            view_pan(dx, dy);
            ox += (int)(vx - ovx);
            oy += (int)(vy - ovy);
            if (ox < mnx) mnx = ox;
            if (ox > mxx) mxx = ox;
            if (oy < mny) mny = oy;
            if (oy > mxy) mxy = oy;
            dmx = MX;
            dmy = MY;
        }
        return;
    }
    if (vr_canvas_back()) {             /* (back after Alt+Tab: the canvas zeroed, entries 16-255 others') */
        theme_palette();
        pal_again();
        dirty = 1;
    }
    __asm__("sei");
    w = (signed char)mouseWheel;
    mouseWheel = 0;
    __asm__("cli");
    if (w) {
        if (!panel)
            zoom(w < 0 ? 1 : -1);
    }
    if (dirty) {
        dirty = 0;
        bars();
        view_draw(0, 0, MAP_W, MAP_H);
        if (panel)
            panel_draw();
    }
    if (srch == 3 || srch == 4) {        /* (the search's end: S_DONE, S_FAIL) */
        if (srch == 4)
            strcpy(status, "The search failed");
        else if (!nres)
            strcpy(status, "No places found");
        srch = 0;
        bar_status();
        if (nres && !panel)
            panel_open(P_RESULTS);
        return;
    }
    if (!panel && callb(ov2bank, net_step))
        return;
    if (!panel && cadded > 1000000UL) {
        cadded = 0;
        callb(ov4bank, cache_scan);
    }
}

void ui_start(void)
{
    callb(ov6bank, set_load);
    callb(ov4bank, cache_scan);
    pal_reset();
    crect(0, MAP_Y0, MAP_W, MAP_H, C_GROUND);
    view_set();
    again();
}

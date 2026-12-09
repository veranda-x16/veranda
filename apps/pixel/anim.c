/* Pixel Editor (DECISIONS V810-V815): animations, onion skin, the hitbox
   and the new menu items, overlay 10.

   A sprite's animations: up to NANIM named runs of frames (first, last,
   frames a second, loop / ping-pong / once), played in the preview
   (Frame > Play); saved as name.ani with the hitbox (one rectangle for
   the whole sprite, drawn as a dashed outline). Onion skin shows the
   frame before (and after) faintly where this one is see-through: every
   other pixel of its colour, as a row hook (main.c's screen_out).

   n_cmd runs the menus' items from K_DELANIM on (cmd.c's c_run).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"
#include "ui.h"
#pragma rodata-name ("OVL10RO")

#define ANAMES 0xA100           /* the attributes' names in sbank (map.c) */
void edit_out(void);
void __fastcall__ select_tool(unsigned char t);
void status(void);
void palette_area(void);
void pal_geom(void);

struct askdlg {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2, max;
    unsigned char ok, okx, oky;
    unsigned char cn, cnx, cny;
    unsigned char end;
};
static struct askdlg askbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0E,
    DBGETSTRING, TXT_LN_X, TXT_LN_3_Y, 0x0C, 8,
    OK, DBI_X_0, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};

/* namebuf edited (max letters): 1 OK with a name */
static unsigned char __fastcall__ ask(const char *prompt, unsigned char max)
{
    unsigned char r;
    askbox.max = max;
    strcpy(line + 48, prompt);          /* (main RAM: the kernel reads it) */
    r6 = (unsigned int)(line + 48);
    r5 = (unsigned int)namebuf;
    r = DoDlgBox((void *)&askbox);
    return (r == OK || r == DBGETSTRING) && namebuf[0];
}

static const unsigned char fpsteps[] = { 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 30, 60 };

static char *__fastcall__ num(char *s, unsigned int n)
{
    char b[6];
    unsigned char i = 0;
    do {
        b[i++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (i)
        *s++ = b[--i];
    *s = 0;
    return s;
}

/* the menus' texts as things are, the row hook chosen */
unsigned char x_hooks(void)
{
    char *s;
    hookb = 0;
    if (mview) {
        hookb = ov8;
        hookfn = m_hook;
    } else if (mode == M_SPRITE && (onion || hbw)) {
        hookb = ov10;
        hookfn = s_hook;
    }
    strcpy(tonion + 12, onion == 0 ? "off\tO" : onion == 1 ? "previous\tO" : "both\tO");
    s = tanim + 11;
    if (nanim)
        s = strcpy(s, anims[canim].name) + strlen(anims[canim].name);
    else
        s = strcpy(s, "all frames") + 10;
    strcpy(s, "\tN");
    strcpy(thow + 9, !nanim || anims[canim].how == 0 ? "loop" : anims[canim].how == 1 ? "ping-pong" : "once");
    strcpy(tmapv + 9, mview ? "tiles\tM" : "map\tM");
    num(tmw + 10, MW);
    num(tmh + 11, MH);
    strcpy(tapaint + 18, apaint ? "on\tA" : "off\tA");
    strcpy(tashow + 17, ashow ? "on" : "off");
    cmd(K_LAYOUT);
    return 0;
}

/* the preview's next frame while playing */
unsigned char a_step(void)
{
    struct anim *a = anims + canim;
    unsigned char l;
    if (!nanim) {
        if (++pvf >= nfr)
            pvf = 0;
        return 0;
    }
    l = a->last < nfr ? a->last : nfr - 1;
    if (pvf < a->first || pvf > l) {
        pvf = a->first < nfr ? a->first : 0;
        adir = 0;
        return 0;
    }
    if (a->how == 1) {                  /* ping-pong */
        if (adir) {
            if (pvf > a->first)
                --pvf;
            else {
                adir = 0;
                if (pvf < l)
                    ++pvf;
            }
        } else if (pvf < l)
            ++pvf;
        else {
            adir = 1;
            if (pvf > a->first)
                --pvf;
        }
    } else if (pvf < l)
        ++pvf;
    else if (a->how == 0)
        pvf = a->first;
    return 0;
}

static void restart(void)
{
    if (playing && nanim) {
        pvf = anims[canim].first;
        adir = 0;
        procs[0].frames = 60 / anims[canim].fps;
        InitProcesses(procs, 1);
        RestartProcess(0);
    }
}

/*---------------------------------------------------------------
  the row hook for sprites: onion skin, the hitbox
 ---------------------------------------------------------------*/
unsigned char s_hook(void)
{
    unsigned char y = hy, iy, c, g, v, i, w, b, gr, *o, *pr = mbuf, *nx = ptmp;
    int l, t, r, bo, x;
    if (y < gy || y >= gy2 || hr < gx || hl >= gx2)
        return 0;
    iy = (y - gy) / z + oy;
    gr = grid && z >= 4;
    if (onion && !(gr && (y - gy) % z == z - 1)) {
        b = cur > 0;
        g = onion == 2 && cur + 1 < nfr;
        if (b)
            fr_get(cur - 1, iy * fw + ox, pr, nvx);
        if (g)
            fr_get(cur + 1, iy * fw + ox, nx, nvx);
        w = z - gr;
        o = rowbuf + gx;
        for (c = 0; c < nvx; ++c, o += z) {
            if (pix[iy * fw + ox + c])
                continue;
            v = b && pr[c] ? pr[c] : g ? nx[c] : 0;
            if (!v)
                continue;
            v = disp[v];
            i = seethru || !disp[0] ? (((ox + c) ^ iy) & 1 ? C_CK1 : C_CK2) : disp[0];
            for (x = 0; x < w; ++x)
                o[x] = (x ^ y) & 1 ? v : i;
        }
    }
    if (hbw) {
        l = (int)gx + ((int)hbx - ox) * z;
        t = (int)gy + ((int)hby - oy) * z;
        r = (int)gx + ((int)hbx + hbw - ox) * z - 1;
        bo = (int)gy + ((int)hby + hbh - oy) * z - 1;
        if (y < t || y > bo)
            return 0;
        if (y == t || y == bo) {
            for (x = l < (int)gx ? gx : l; x <= r && x < (int)gx2; ++x)
                rowbuf[x] = ((x + y) >> 1) & 1 ? C_WHITE : C_DARK;
            erow = 0xFF;
            return 0;
        }
        v = (y >> 1) & 1 ? C_WHITE : C_DARK;
        if (l >= (int)gx)
            rowbuf[l] = v;
        if (r < (int)gx2)
            rowbuf[r] = v;
    }
    return 0;
}

unsigned char a_hitbox(void)
{
    int l = px0, t = py0, r = plx, b = ply, k;
    if (l > r) { k = l; l = r; r = k; }
    if (t > b) { k = t; t = b; b = k; }
    hbx = l;
    hby = t;
    hbw = r - l + 1;
    hbh = b - t + 1;
    hbdraw = 0;
    changed();
    x_hooks();
    edit_out();
    status();
    olog("PIXEL HITBOX SET");
    return 0;
}

/*---------------------------------------------------------------
  the items
 ---------------------------------------------------------------*/
static unsigned char sprite_only(void)
{
    if (mode == M_SPRITE)
        return 1;
    omsg("Animations, onion skin and the", "hitbox are a sprite's (File > New sprite).");
    return 0;
}

static unsigned char tiles_only(void)
{
    if (mode == M_TILE)
        return 1;
    omsg("The map goes with tiles:", "File > New tiles, or open a .til.");
    return 0;
}

static void anim_changed(void)
{
    changed();
    x_hooks();
    restart();
    status();
}

static void mapcmd(unsigned char c)
{
    ga = c;
    ovc(ov8, m_cmd);
}

unsigned char n_cmd(void)
{
    unsigned char k = ga, i;
    struct anim *a = anims + canim;
    switch (k) {
    case 200:                           /* faster, slower (the animation) */
    case 201:
        for (i = 0; i < sizeof fpsteps - 1 && fpsteps[i] < a->fps; ++i)
            ;
        if (k == 200 && i < sizeof fpsteps - 1)
            ++i;
        else if (k == 201 && i)
            --i;
        a->fps = fpsteps[i];
        anim_changed();
        break;
    case K_DELANIM:
        if (!nanim) {
            omsg("There is no animation:", "Frame > New animation makes one.");
            break;
        }
        --nanim;
        memmove(a, a + 1, (nanim - canim) * sizeof *a);
        if (canim && canim >= nanim)
            --canim;
        anim_changed();
        olog("PIXEL ANIM DELETED");
        break;
    case K_HBDRAW:
        if (!sprite_only())
            break;
        hbdraw = 1;
        select_tool(T_RECT);
        omsg("Drag a rectangle over the frame:", "it becomes the sprite's hitbox.");
        break;
    case K_HBCLEAR:
        hbw = hbdraw = 0;
        x_hooks();
        changed();
        edit_out();
        break;
    case K_ONION:
        if (!sprite_only())
            break;
        if (++onion > 2)
            onion = 0;
        x_hooks();
        edit_out();
        olog("PIXEL ONION");
        break;
    case K_ANIMNEXT:
        if (!sprite_only() || !nanim)
            break;
        if (++canim >= nanim)
            canim = 0;
        x_hooks();
        restart();
        status();
        break;
    case K_ANIMNEW:
        if (!sprite_only())
            break;
        if (nanim == NANIM) {
            omsg("There are 8 animations,", "the most a sprite keeps.");
            break;
        }
        strcpy(namebuf, nanim == 0 ? "walk" : nanim == 1 ? "idle" : "jump");
        if (!ask("The new animation's name:", 8))
            break;
        a = anims + nanim;
        memset(a, 0, sizeof *a);
        strncpy(a->name, namebuf, 8);
        for (i = 0; a->name[i]; ++i)
            if (a->name[i] == ' ')
                a->name[i] = '_';
        a->first = a->last = cur;
        a->fps = 8;
        canim = nanim++;
        anim_changed();
        olog("PIXEL ANIM NEW");
        break;
    case K_ANIMFROM:
    case K_ANIMTO:
        if (!sprite_only() || !nanim)
            break;
        if (k == K_ANIMFROM) {
            a->first = cur;
            if (a->last < cur)
                a->last = cur;
        } else {
            a->last = cur;
            if (a->first > cur)
                a->first = cur;
        }
        anim_changed();
        olog("PIXEL ANIM FRAMES");
        break;
    case K_ANIMHOW:
        if (!sprite_only() || !nanim)
            break;
        if (++a->how > 2)
            a->how = 0;
        anim_changed();
        break;
    case K_MAPVIEW:
        if (!tiles_only())
            break;
        mview = !mview;
        dragging = 0;
        if (!mview)
            apaint = 0;
        x_hooks();
        if (mview)
            mapcmd(MC_ENTER);
        redraw();
        olog(mview ? "PIXEL MAP VIEW" : "PIXEL TILE VIEW");
        break;
    case K_MAPW:
    case K_MAPH:
        if (!tiles_only())
            break;
        ga = mwl;
        gb = mhl;
        if (k == K_MAPW)
            ga = mwl == 8 ? 5 : mwl + 1;
        else
            gb = mhl == 8 ? 5 : mhl + 1;
        if (ovc(ov12, m_size))
            break;
        changed();
        x_hooks();
        if (mview)
            edit_out();
        preview_out();
        status();
        olog("PIXEL MAP SIZE");
        break;
    case K_APAINT:
        if (!tiles_only())
            break;
        if (!mview) {
            ga = K_MAPVIEW;
            n_cmd();
        }
        apaint = !apaint;
        x_hooks();
        pal_geom();
        palette_area();
        screen_out(0, WELLY, EX - 1, WELLY + 19);
        status();
        olog(apaint ? "PIXEL PAINT ATTRIBUTES" : "PIXEL PAINT TILES");
        break;
    case K_ASHOW:
        ashow = !ashow;
        x_hooks();
        if (mview)
            edit_out();
        break;
    case K_ANAME:
        if (!tiles_only())
            break;
        BankCopy((void *)(ANAMES + aval * 12), namebuf, 12, sbank, 0);
        strcpy(line, "Attribute ");
        strcpy(num(line + 10, aval), "'s name:");
        if (!ask(line, 11))
            break;
        namebuf[11] = 0;
        for (i = 0; namebuf[i]; ++i)
            if (namebuf[i] == ' ')
                namebuf[i] = '_';
        BankCopy(namebuf, (void *)(ANAMES + aval * 12), 12, 0, sbank);
        changed();
        status();
        olog("PIXEL ATTRIBUTE NAMED");
        break;
    case K_TRY:
        ovc(ov9, g_try);
        break;
    case K_METAKEEP:
    case K_METANEXT:
        if (mview)
            mapcmd(k == K_METAKEEP ? MC_KEEP : MC_META);
        break;
    }
    return 0;
}

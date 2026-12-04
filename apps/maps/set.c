/* Veranda Maps (DECISIONS V445, V446): the settings, the home, the
   places kept, the tile servers; in overlay 6.

   MAPS.SET in the cache's folder (/VERANDA/.SYSTEM/MAPS), a line each:
     tiles=osm | topo | custom      the map's tiles
     custom=<address>               a server of one's own: {z} {x} {y} in it
     custom.name=, custom.attrib=, custom.zoom=
     osm.url=, topo.url=            (another address for a built-in server)
     search=<address>               Nominatim's search (its /search)
     pictures=modem | x16           the modem's firmware used when it has
                                    AT+VPIC (Automatic), or never
     cache=<MB>  days=<days>        the cache's size and how long a tile is kept
     home=<lat>,<lon>,<zoom>
     mark=<lat>,<lon>,<zoom>,<name> (up to 8)
     view=<lat>,<lon>,<zoom>        where the map was left
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "maps.h"
#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma data-name ("OVL6DATA")
#pragma bss-name ("OVL6BSS")

static char cus[96], cusatt[64], cusname[24];
static unsigned char cusz;
static char ourl[2][72];
static struct mark view;

static const char *const sname[2] = { "OpenStreetMap", "OpenTopoMap" };
static const char *const surl[2] = { "https://tile.openstreetmap.org/{z}/{x}/{y}.png",
                                     "https://a.tile.opentopomap.org/{z}/{x}/{y}.png" };
static const char *const satt[2] = { "(c) OpenStreetMap contributors",
                                     "(c) OpenStreetMap contributors, SRTM, (c) OpenTopoMap CC-BY-SA" };
static const unsigned char sz[2] = { 19, 17 };
static const char setname[] = "MAPS.SET";
static const char nomdef[] = "https://nominatim.openstreetmap.org/search";

/* the server srv's address, attribution, name and deepest zoom */
unsigned char srv_pick(void)
{
    if (srv == 2 && !cus[0])
        srv = 0;
    if (srv < 2) {
        strcpy(srvurl, ourl[srv][0] ? ourl[srv] : surl[srv]);
        strcpy(srvatt, satt[srv]);
        strcpy(srvname, sname[srv]);
        srvmaxz = sz[srv];
    } else {
        strcpy(srvurl, cus);
        strcpy(srvatt, cusatt[0] ? cusatt : satt[0]);
        strcpy(srvname, cusname[0] ? cusname : "Own tiles");
        srvmaxz = cusz >= MINZ && cusz <= TOPZ ? cusz : 19;
    }
    maxz = srvmaxz;
    if (z > maxz) {
        cx >>= z - maxz;
        cy >>= z - maxz;
        z = maxz;
    }
    return 1;
}

/*---------------------------------------------------------------- the file's lines */
static unsigned char fh;
static unsigned int fp, fl;

/* a line into tmp: 1, or 0 at the end */
static unsigned char line(void)
{
    unsigned char n = 0, c;
    for (;;) {
        if (fp == fl) {
            fl = FRead(fh, ln, 256);
            fp = 0;
            if (!fl) {
                tmp[n] = 0;
                return n != 0;
            }
        }
        c = ln[fp++];
        if (c == 10)
            break;
        if (c != 13 && n < sizeof tmp - 1)
            tmp[n++] = c;
    }
    tmp[n] = 0;
    return 1;
}

static unsigned char is(const char *k)
{
    unsigned char n = strlen(k);
    return !memcmp(tmp, k, n) && tmp[n] == '=';
}

static void val(char *d, unsigned char max, const char *k)
{
    strncpy(d, tmp + strlen(k) + 1, max - 1);
    d[max - 1] = 0;
}

static unsigned char num(const char *k)
{
    const char *s = tmp + strlen(k) + 1;
    unsigned char v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    return v;
}

/* "lat,lon,zoom[,name]" after k= into m */
static void place_of(struct mark *m, const char *k)
{
    const char *s = tmp + strlen(k) + 1;
    m->lat = e7(s);
    s = e7end;
    if (*s == ',')
        ++s;
    m->lon = e7(s);
    s = e7end;
    m->z = 12;
    if (*s == ',') {
        m->z = 0;
        while (*++s >= '0' && *s <= '9')
            m->z = m->z * 10 + (*s - '0');
    }
    m->name[0] = 0;
    if (*s == ',') {
        strncpy(m->name, s + 1, sizeof m->name - 1);
        m->name[sizeof m->name - 1] = 0;
    }
}

unsigned char set_load(void)
{
    strcpy(nomurl, nomdef);
    home.lat = 522297000L;              /* (Warsaw: the user's) */
    home.lon = 210122000L;
    home.z = 12;
    strcpy(home.name, "Home");
    view.z = 0;
    fh = kopen(setname, 'r');
    if (fh) {
        fp = fl = 0;
        while (line()) {
            if (is("tiles"))
                srv = !strcmp(tmp + 6, "topo") ? 1 : !strcmp(tmp + 6, "custom") ? 2 : 0;
            else if (is("custom"))
                val(cus, sizeof cus, "custom");
            else if (is("custom.name"))
                val(cusname, sizeof cusname, "custom.name");
            else if (is("custom.attrib"))
                val(cusatt, sizeof cusatt, "custom.attrib");
            else if (is("custom.zoom"))
                cusz = num("custom.zoom");
            else if (is("osm.url"))
                val(ourl[0], sizeof ourl[0], "osm.url");
            else if (is("topo.url"))
                val(ourl[1], sizeof ourl[1], "topo.url");
            else if (is("search"))
                val(nomurl, 80, "search");
            else if (is("pictures"))
                usemodem = strcmp(tmp + 9, "x16") != 0;
            else if (is("cache"))
                cachemb = num("cache");
            else if (is("days"))
                keepdays = num("days");
            else if (is("home"))
                place_of(&home, "home");
            else if (is("view"))
                place_of(&view, "view");
            else if (is("mark") && nmarks < NMARK)
                place_of(&marks[nmarks++], "mark");
        }
        FClose(fh);
    }
    if (cachemb < 1)
        cachemb = 1;
    if (keepdays < 7)                   /* (V444: the tile servers' rule, a week at least) */
        keepdays = 7;
    srv_pick();
    g_lat = view.z ? view.lat : home.lat;
    g_lon = view.z ? view.lon : home.lon;
    g_z = view.z ? view.z : home.z;
    callb(ov3bank, geo_to);
    return 1;
}

/*---------------------------------------------------------------- writing */
static void put(const char *s)
{
    strcpy(kbuf, s);
    FWrite(fh, kbuf, strlen(kbuf));
}

static void kv(const char *k, const char *v)
{
    put(k);
    put("=");
    put(v);
    put("\n");
}

static void putplace(const char *k, struct mark *m, unsigned char nm)
{
    g_lat = m->lat;
    g_lon = m->lon;
    g_z = m->z;
    callb(ov3bank, geo_save);
    if (nm) {
        strcat(tmp, ",");
        strcat(tmp, m->name);
    }
    kv(k, tmp);
}

static const char *const tiles[3] = { "osm", "topo", "custom" };

unsigned char set_save(void)
{
    unsigned char i;
    fh = kopen(setname, 'w');
    if (!fh)
        return 0;
    kv("tiles", tiles[srv]);
    if (cus[0]) {
        kv("custom", cus);
        if (cusname[0])
            kv("custom.name", cusname);
        if (cusatt[0])
            kv("custom.attrib", cusatt);
        if (cusz) {
            dec(tmp, cusz);
            kv("custom.zoom", tmp);
        }
    }
    if (ourl[0][0])
        kv("osm.url", ourl[0]);
    if (ourl[1][0])
        kv("topo.url", ourl[1]);
    if (strcmp(nomurl, nomdef))
        kv("search", nomurl);
    kv("pictures", usemodem ? "modem" : "x16");
    dec(tmp, cachemb);
    kv("cache", tmp);
    dec(tmp, keepdays);
    kv("days", tmp);
    putplace("home", &home, 0);
    for (i = 0; i < nmarks; ++i)
        putplace("mark", &marks[i], 1);
    callb(ov3bank, geo_from);
    callb(ov3bank, geo_save);
    kv("view", tmp);
    FClose(fh);
    return 1;
}

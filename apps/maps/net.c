/* Veranda Maps (DECISIONS V443, V445): the network, in overlay 2.

   One job at a time, a step each pass of the main loop (net_step):

   - a tile the view wants (view.c's next_need: the nearest the middle;
     no tile beyond the view is ever asked for). With the modem's
     Veranda Zimodem firmware (asked once, AT+VPIC"?:0" through vrnet's
     net_opencmd: "VPIC 1.0" or "VPIC 1.1"; Zimodem itself says ERROR),
     the modem fetches the tile's PNG and sends it as 4 bpp tiles
     (AT+VPIC"256,256,1024,15,T4,FFF,R:<n>", 1.1 with ",15": up to 15
     palettes of 15 colours), which conv.c writes into the cache; a server
     status (404) ends it, any other failure gives the tile to the X16.
     Without the firmware (or Settings' "Pictures made by the modem: Off")
     the X16 fetches the PNG itself (HTTP GET, https through the modem's
     TLS, ATCS), keeps it as TILE.PNG and decodes it (the SDK's src/pic in
     overlay 5, sink.s), the canvas hidden meanwhile (the decoder's window
     is its VRAM); said once in the status line.
   - a search (search_go): Nominatim's /search?q=...&format=jsonv2&limit=8
     (its rules: a User-Agent of the program's own, a request a second at
     most, nothing as one types), its answer read as it comes (a JSON
     scanner: each place's display_name, lat, lon and boundingbox).

   Every request says "User-Agent: VerandaMaps/1.0 (Commander X16)".

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrnet.h>
#include <vrcs.h>
#include "maps.h"
#include "pixsink.h"
#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma data-name ("OVL2DATA")
#pragma bss-name ("OVL2BSS")

/* conv.c, sink.s (main RAM); pglue.c (overlay 5) */
unsigned char conv_open(void);
void __fastcall__ conv_tiles(const unsigned char *b, unsigned int n);
void __fastcall__ conv_tpals(const unsigned char *b, unsigned int o, unsigned int n);
unsigned char conv_close(unsigned char tz, unsigned long tx, unsigned long ty, unsigned char src, unsigned char ok);
extern unsigned char cform2, sk_ncol;
void sink_reset(void);
unsigned char pg_open(void);
unsigned char pg_step(void);
extern unsigned char pic_fh, nidle;

#define J_NONE   0
#define J_ASK    1                      /* AT+VPIC"?:0" */
#define J_VPIC   2                      /* a tile by the modem */
#define J_HTTP   3                      /* a tile's PNG (or a search) by HTTP */
#define J_DECODE 4                      /* TILE.PNG decoded by the X16 */
static unsigned char job;
static signed char sk;
static unsigned char jz, jsrc, said;
static unsigned long jtx, jty;
static unsigned int quiet;              /* the frame of the last byte */
static unsigned char issearch;
static unsigned int lastq;              /* (Nominatim: a second between requests) */
#define S_IDLE 0
#define S_WANT 1
#define S_RUN  2
#define S_DONE 3
#define S_FAIL 4

static const char ua[] = "User-Agent: VerandaMaps/1.0 (Commander X16)\r\n";

/*---------------------------------------------------------------- addresses */
#define url nurl
#define host nhost
static char *path;
static unsigned int port;
static unsigned char tls;

/* srvurl with {z} {x} {y} into url */
static void tile_url(void)
{
    const char *s = srvurl;
    char *d = url;
    while (*s && d < url + sizeof url - 12) {
        if (s[0] == '{' && s[2] == '}' && (s[1] == 'z' || s[1] == 'x' || s[1] == 'y')) {
            d = dec(d, s[1] == 'z' ? jz : s[1] == 'x' ? jtx : jty);
            s += 3;
        } else
            *d++ = *s++;
    }
    *d = 0;
}

/* url's host, port, path, tls: 1 ok */
static unsigned char split(void)
{
    char *s = url, *h = host;
    tls = 0;
    port = 80;
    if (!memcmp(s, "https://", 8)) {
        tls = 1;
        port = 443;
        s += 8;
    } else if (!memcmp(s, "http://", 7))
        s += 7;
    else
        return 0;
    while (*s && *s != '/' && *s != ':' && h < host + sizeof host - 1)
        *h++ = *s++;
    *h = 0;
    if (*s == ':') {
        port = 0;
        while (*++s >= '0' && *s <= '9')
            port = port * 10 + (*s - '0');
    }
    path = *s == '/' ? s : "/";
    return host[0] != 0;
}

/*---------------------------------------------------------------- status */
static void say(const char *s)
{
    strcpy(status, s);
    callb(ov1bank, (unsigned char (*)(void))bar_status);
}

static void count(void)
{
    unsigned char i, n = 0;
    char *p;
    for (i = 0; i < NLIVE; ++i)
        if (lv[i].st == T_NEED || lv[i].st == T_STALE || lv[i].st == T_WAIT)
            ++n;
    if (!n) {
        say("");
        return;
    }
    strcpy(tmp, "Loading ");
    p = dec(tmp + 8, n);
    strcpy(p, n == 1 ? " tile" : " tiles");
    if (nethave == 3 || !usemodem)
        strcat(tmp, said ? " (X16)" : " (X16: slower)");
    say(tmp);
}

/*---------------------------------------------------------------- the HTTP side */
#define H_HEAD 0
#define H_BODY 1
#define H_CHLEN 2                       /* (chunked) a chunk's size line */
#define H_CHEND 3                       /* the CR LF after a chunk */
static unsigned char hst, hfo, hchunk;
static unsigned int hcode;
static unsigned long hlen, hgot;
static unsigned char lnn;
static char hl[80];                     /* a header's line */
static unsigned char sent;

static void http_start(void)
{
    hst = H_HEAD;
    hcode = 0;
    hlen = 0xFFFFFFFFUL;
    hgot = 0;
    hchunk = 0;
    lnn = 0;
    sent = 0;
    net_tls = tls;
    sk = net_open(host, port);
    net_tls = 0;
    quiet = frames;
}

/* the request, once the socket takes it (written from main RAM: nbuf) */
static void http_send(void)
{
    char *p = (char *)nbuf;
    unsigned int n;
    if (sent)
        return;
    strcpy(p, "GET ");
    n = strlen(path);
    if (n > 200)
        return;
    if (net_room(sk) < n + 200)
        return;
    net_write(sk, p, 4);
    net_write(sk, path, n);             /* (nurl's: main RAM) */
    strcpy(p, " HTTP/1.1\r\nHost: ");
    strcat(p, host);
    strcat(p, "\r\n");
    strcat(p, ua);
    strcat(p, issearch ? "Accept: application/json\r\n" : "Accept: image/png\r\n");
    strcat(p, "Connection: close\r\n\r\n");
    net_write(sk, p, strlen(p));
    sent = 1;
}

static unsigned char hex(char c)
{
    return c <= '9' ? c - '0' : (c | 32) - 'a' + 10;
}

/* a header line in hl */
static void header(void)
{
    char *s;
    if (!hcode) {
        s = strchr(hl, ' ');
        if (s)
            while (*++s >= '0' && *s <= '9')
                hcode = hcode * 10 + (*s - '0');
        return;
    }
    for (s = hl; *s && *s != ':'; ++s)
        if (*s >= 'A' && *s <= 'Z')
            *s += 32;
    if (!memcmp(hl, "content-length:", 15)) {
        hlen = 0;
        for (s = hl + 15; *s == ' '; ++s)
            ;
        while (*s >= '0' && *s <= '9')
            hlen = hlen * 10 + (*s++ - '0');
    } else if (!memcmp(hl, "transfer-encoding:", 18) && strstr(hl, "hunked"))
        hchunk = 1;
}

unsigned char json_feed(void);
extern const unsigned char *jb;
extern unsigned int jlen;
extern char nq[100];

/* the body's bytes */
static void body(unsigned char *b, unsigned int n)
{
    hgot += n;
    if (issearch) {
        jb = b;
        jlen = n;
        callb(ov4bank, json_feed);
    }
    else
        FWrite(hfo, b, n);
}

/* the reply's bytes: 1 its end */
static unsigned char http_in(unsigned char *b, unsigned int n)
{
    unsigned char c;
    unsigned int k;
    while (n) {
        if (hst == H_BODY) {
            k = n;
            if (hlen - hgot < k)
                k = (unsigned int)(hlen - hgot);
            body(b, k);
            b += k;
            n -= k;
            if (hgot == hlen) {
                if (!hchunk)
                    return 1;
                hst = H_CHEND;
                lnn = 0;
            }
            continue;
        }
        c = *b++;
        --n;
        if (c == 13)
            continue;
        if (c != 10) {
            if (lnn < sizeof hl - 1)
                hl[lnn++] = c;
            continue;
        }
        hl[lnn] = 0;
        if (hst == H_HEAD) {
            if (lnn) {
                header();
                lnn = 0;
                continue;
            }
            lnn = 0;
            if (hchunk)
                hst = H_CHLEN;
            else {
                hst = H_BODY;
                if (!hlen)
                    return 1;
            }
            continue;
        }
        if (hst == H_CHEND) {
            hst = H_CHLEN;
            lnn = 0;
            continue;
        }
        /* a chunk's size */
        hlen = 0;
        for (k = 0; k < lnn && ((hl[k] >= '0' && hl[k] <= '9') || ((hl[k] | 32) >= 'a' && (hl[k] | 32) <= 'f')); ++k)
            hlen = hlen << 4 | hex(hl[k]);
        lnn = 0;
        if (!hlen)
            return 1;
        hgot = 0;
        hst = H_BODY;
    }
    return 0;
}

/*---------------------------------------------------------------- the modem's pictures */
static unsigned char vh[62];            /* the reply's header */
static unsigned int vk;                 /* its bytes so far, then the part's */
static unsigned char vpart;             /* 0 the header, 1 the palettes, 2 the tile palettes, 3 the tiles, 4 the CRC */
static unsigned char vnp;
static unsigned long vleft;
static unsigned char vcrc[4];
static const char qask[] = "+VPIC\"?";

static void vpal(const unsigned char *b, unsigned char p)
{
    unsigned char e;
    for (e = 1; e < 16; ++e, b += 2)
        tpal[(p << 4) + e] = b[0] | (b[1] & 15) << 8;
}

/* reply bytes: 0 more, 1 the end (good), 2 its status (vh[3]) */
static unsigned char vin(unsigned char *b, unsigned int n)
{
    unsigned int k;
    while (n) {
        switch (vpart) {
        case 0:
            k = 62 - vk;
            if (k > n)
                k = n;
            memcpy(vh + vk, b, k);
            vk += k;
            crc_add(b, k);
            b += k;
            n -= k;
            if (vk < 62)
                break;
            if (vh[0] != 'V' || vh[1] != 'P' || (vh[2] != 1 && vh[2] != 2))
                return 3;
            if (vh[3])
                return 2;
            if (vh[10] != 0 || vh[11] != 1 || vh[12] != 0 || vh[13] != 1)
                return 3;           /* (not 256 x 256) */
            cform2 = vh[2] == 2;
            vnp = cform2 ? vh[17] : 1;
            if (!vnp || vnp > 15)
                return 3;
            memset(tpal, 0, 512);
            vpal(vh + 32, 0);
            vpart = 1;
            vk = 0;
            vleft = (vnp - 1) * 30;
            if (!vleft)
                vpart = 2;
            break;
        case 1:                     /* the other palettes */
            k = 30 - vk;
            if (k > n)
                k = n;
            memcpy(vh + vk, b, k);
            vk += k;
            crc_add(b, k);
            b += k;
            n -= k;
            if (vk == 30) {
                vpal(vh, vnp - (unsigned char)(vleft / 30));
                vleft -= 30;
                vk = 0;
                if (!vleft)
                    vpart = 2;
            }
            break;
        case 2:                     /* each tile's palette (form 2) */
            if (!cform2) {
                vpart = 3;
                vleft = 32768UL;
                break;
            }
            k = 1024 - vk;
            if (k > n)
                k = n;
            conv_tpals(b, vk, k);
            vk += k;
            crc_add(b, k);
            b += k;
            n -= k;
            if (vk == 1024) {
                vpart = 3;
                vleft = 32768UL;
            }
            break;
        case 3:
            k = n;
            if (vleft < k)
                k = (unsigned int)vleft;
            conv_tiles(b, k);
            vleft -= k;
            crc_add(b, k);
            b += k;
            n -= k;
            if (!vleft) {
                vpart = 4;
                vk = 0;
            }
            break;
        default:
            while (n && vk < 4) {
                vcrc[vk++] = *b++;
                --n;
            }
            if (vk == 4)
                return 1;
        }
    }
    return 0;
}

/*---------------------------------------------------------------- the tiles wanted */
/* the live tile to fetch next: the nearest the middle that wants one */
unsigned char next_need(void)
{
    static unsigned char i, b;
    static unsigned long d, bd;
    static long mx, my;
    b = NLIVE;
    bd = 0xFFFFFFFFUL;
    for (i = 0; i < NLIVE; ++i) {
        if (lv[i].st != T_NEED && lv[i].st != T_STALE)
            continue;
        mx = (long)(lv[i].tx << 8) + 128 - (long)cx;
        my = (long)(lv[i].ty << 8) + 128 - (long)cy;
        d = (mx < 0 ? -mx : mx) + (my < 0 ? -my : my);
        if (d < bd) {
            bd = d;
            b = i;
        }
    }
    return b;
}

/* (net.c) a fetch's end: the tile's file is in the cache (ok), or none */
void tile_done(unsigned long tx, unsigned long ty, unsigned char tz, unsigned char ok)
{
    unsigned char i;
    long sx, sy;
    if (tz != z)
        return;
    for (i = 0; i < NLIVE; ++i)
        if (lv[i].st != T_EMPTY && lv[i].tx == tx && lv[i].ty == ty)
            break;
    if (i == NLIVE)
        return;
    if (!ok) {
        lv[i].st = lv[i].st == T_WAIT ? T_DRAWN : T_FAIL;
        return;
    }
    lut_free(i);
    lv[i].st = T_DRAWN;
    sx = (long)(tx << 8) - vx;
    sy = (long)(ty << 8) - vy;
    view_draw(sx < 0 ? 0 : (int)sx, sy < 0 ? 0 : (int)sy, 256 + (sx < 0 ? (int)sx : 0), 256 + (sy < 0 ? (int)sy : 0));
}

/*---------------------------------------------------------------- the jobs */
static void job_end(unsigned char ok)
{
    if (sk >= 0)
        net_close(sk);
    sk = -1;
    if (job != J_ASK && !issearch) {
        if (job == J_HTTP && hfo) {
            FClose(hfo);
            hfo = 0;
        }
        tile_done(jtx, jty, jz, ok);
    }
    job = J_NONE;
    count();
}

/* the tile's request to the modem: 1 under way */
static unsigned char vpic_go(void)
{
    unsigned int n;
    tile_url();
    n = strlen(url);
    strcpy(tmp, "+VPIC\"256,256,1024,15,T4,FFF,R");
    if (nethave == 4)
        strcat(tmp, ",15");
    sk = net_opencmd(tmp, n);
    if (sk < 0)
        return 0;
    if (!conv_open()) {
        net_close(sk);
        sk = -1;
        return 0;
    }
    vpart = 0;
    vk = 0;
    sent = 0;
    issearch = 0;
    crc_start();
    job = J_VPIC;
    jsrc = nethave == 4 ? 2 : 1;
    quiet = frames;
    return 1;
}

/* the tile's PNG by HTTP: 1 under way */
static unsigned char png_go(void)
{
    tile_url();
    if (!split())
        return 0;
    hfo = kopen("TILE.PNG", 'w');
    if (!hfo)
        return 0;
    issearch = 0;
    http_start();
    if (sk < 0) {
        FClose(hfo);
        hfo = 0;
        return 0;
    }
    job = J_HTTP;
    return 1;
}

/* TILE.PNG decoded into the cache: started (1) */
static unsigned char dec_go(void)
{
    unsigned char r;
    pic_fh = kopen("TILE.PNG", 'r');
    if (!pic_fh)
        return 0;
    if (!conv_open()) {
        FClose(pic_fh);
        return 0;
    }
    memset(tpal, 0, 512);
    sink_reset();
    layer0(0);
    if (r = callb(ov5bank, pg_open)) {
        TNUM("MAPS PNG BAD", r);
        conv_close(0, 0, 0, 0, 0);
        FClose(pic_fh);
        layer0(1);
        return 0;
    }
    if (!said) {
        said = 1;
        TLOG("MAPS SAY X16");
    }
    job = J_DECODE;
    jsrc = 0;
    return 1;
}

static void dec_end(unsigned char r)
{
    FClose(pic_fh);
    r = conv_close(jz, jtx, jty, 0, r == 1);
    layer0(1);
    dirty = 1;                          /* (the window was the canvas: all again) */
    job = J_NONE;
    tile_done(jtx, jty, jz, r);
    count();
}

/* the modem's job ended (its file, its socket): the tile by the X16 */
static void to_x16(void)
{
    conv_close(0, 0, 0, 0, 0);
    if (sk >= 0)
        net_close(sk);
    sk = -1;
    job = J_NONE;
    if (!png_go())
        tile_done(jtx, jty, jz, 0);
}

/* the next step: 1 when something was done */
unsigned char net_step(void)
{
    static unsigned char i, r;
    static int n;
    nidle = job == J_NONE && srch != S_WANT && srch != S_RUN;
    if (!netok || net_state() != NET_READY) {
        if ((!netok || net_state() == NET_FAULT) && !netst) {
            netst = 1;
            say("No modem: the map can't be fetched");
            TLOG("MAPS NOMODEM");
        }
        return 0;
    }
    /* a search first: a tile's fetch given up for it (asked again later) */
    if (srch == S_WANT && job != J_DECODE && job != J_ASK) {
        if ((unsigned int)(frames - lastq) < 60)
            return 0;
        if (job != J_NONE) {
            if (sk >= 0)
                net_close(sk);
            sk = -1;
            if (hfo) {
                FClose(hfo);
                hfo = 0;
            }
            conv_close(0, 0, 0, 0, 0);
            tile_done(jtx, jty, jz, 0);
            for (i = 0; i < NLIVE; ++i)     /* (not failed: asked again) */
                if (lv[i].st == T_FAIL && lv[i].tx == jtx && lv[i].ty == jty)
                    lv[i].st = T_NEED;
            job = J_NONE;
        }
        strcpy(url, nomurl);
        strcat(url, "?q=");
        strcat(url, nq);
        strcat(url, "&format=jsonv2&limit=8");
        if (!split()) {
            srch = S_FAIL;
            return 1;
        }
        issearch = 1;
        nres = 0;
        cs_dec_reset();
        jb = 0;
        callb(ov4bank, json_feed);
        http_start();
        if (sk < 0) {
            srch = S_FAIL;
            return 1;
        }
        lastq = frames;
        srch = S_RUN;
        job = J_HTTP;
        say("Searching...");
        TLOG("MAPS SEARCH");
        return 1;
    }
    switch (job) {
    case J_NONE:
        if (srch == S_RUN)
            return 0;
        i = next_need();
        if (i == NLIVE)
            return 0;
        jz = z;
        jtx = lv[i].tx;
        jty = lv[i].ty;
        if (lv[i].st == T_STALE)
            lv[i].st = T_WAIT;
        count();
        if (usemodem && !nethave) {
            strcpy(tmp, qask);
            sk = net_opencmd(tmp, 0);
            if (sk >= 0) {
                job = J_ASK;
                vk = 0;
                quiet = frames;
                return 1;
            }
            nethave = 3;
        }
        if (!usemodem || (nethave != 2 && nethave != 4) || !vpic_go())
            to_x16();
        return 1;
    case J_ASK:
        r = net_sock(sk);
        if (r == NET_FAILED) {
            nethave = 3;
            TLOG("MAPS VPIC NONE");
            to_x16();                   /* (the same tile by the X16) */
            return 1;
        }
        n = net_read(sk, nbuf, 64);
        if (n > 0 && vk < 60) {
            memcpy(vh + vk, nbuf, n > 60 - vk ? 60 - vk : n);
            vk += n;
        }
        if (n == NET_ECLOSED || (n < 0 && n != 0) || (unsigned int)(frames - quiet) > 600) {
            net_close(sk);
            sk = -1;
            nethave = vk >= 8 && !memcmp(vh, "VPIC 1.", 7) ? (vh[7] >= '1' ? 4 : 2) : 3;
            TLOG(nethave == 4 ? "MAPS VPIC 1.1" : nethave == 2 ? "MAPS VPIC 1.0" : "MAPS VPIC NONE");
            job = J_NONE;
            if (nethave == 3 || !vpic_go())
                to_x16();
        }
        return 1;
    case J_VPIC:
        r = net_sock(sk);
        if (r == NET_FAILED) {
            to_x16();
            return 1;
        }
        if (r == NET_OPEN && !sent) {
            n = strlen(url);
            if (net_room(sk) >= (unsigned int)n) {
                net_write(sk, url, n);
                sent = 1;
            }
            return 1;
        }
        n = net_read(sk, nbuf, 256);
        if (n > 0) {
            quiet = frames;
            r = vin(nbuf, n);
            if (r == 1) {
                crc_end();
                r = conv_close(jz, jtx, jty, jsrc, !memcmp(&crcv, vcrc, 4));
                job_end(r);
                return 1;
            }
            if (r == 2 && vh[3] == 1) {         /* (the server's status: none) */
                conv_close(0, 0, 0, 0, 0);
                job_end(0);
                return 1;
            }
            if (r >= 2)
                to_x16();
            return 1;
        }
        if (n < 0 || (unsigned int)(frames - quiet) > 2700)
            to_x16();
        return 1;
    case J_HTTP:
        r = net_sock(sk);
        if (r == NET_FAILED) {
            if (issearch) {
                srch = S_FAIL;
                net_close(sk);
                sk = -1;
                job = J_NONE;
                say("");
                return 1;
            }
            job_end(0);
            return 1;
        }
        if (r == NET_OPEN)
            http_send();
        n = net_read(sk, nbuf, 256);
        if (n > 0) {
            quiet = frames;
            if (http_in(nbuf, n))
                n = NET_ECLOSED;
            else
                return 1;
        }
        if (n == NET_ECLOSED) {
            r = hcode == 200 && (hst == H_BODY || hst == H_CHLEN) && (hlen == 0xFFFFFFFFUL || hgot == hlen || hchunk);
            if (issearch) {
                net_close(sk);
                sk = -1;
                job = J_NONE;
                srch = r ? S_DONE : S_FAIL;
                say("");
                return 1;
            }
            FClose(hfo);
            hfo = 0;
            net_close(sk);
            sk = -1;
            if (r && dec_go())
                return 1;
            job = J_HTTP;
            job_end(0);
            return 1;
        }
        if (n < 0 || (unsigned int)(frames - quiet) > 2700) {
            if (issearch) {
                srch = S_FAIL;
                net_close(sk);
                sk = -1;
                job = J_NONE;
                say("");
                return 1;
            }
            job_end(0);
        }
        return 1;
    case J_DECODE:
        r = callb(ov5bank, pg_step);
        if (r)
            dec_end(r);
        return 1;
    }
    return 0;
}

/* everything stopped (the program put aside or quitting) */
void net_halt(void)
{
    if (sk >= 0 && job != J_NONE)
        net_close(sk);
    sk = -1;
    if (hfo)
        FClose(hfo);
    hfo = 0;
    if (job == J_DECODE) {
        FClose(pic_fh);
        layer0(1);
    }
    conv_close(0, 0, 0, 0, 0);
    if (job != J_NONE && job != J_ASK && !issearch) {
        unsigned char i;
        tile_done(jtx, jty, jz, 0);
        for (i = 0; i < NLIVE; ++i)     /* (not failed: asked again when back) */
            if (lv[i].st == T_FAIL && lv[i].tx == jtx && lv[i].ty == jty)
                lv[i].st = T_NEED;
    }
    if (job == J_ASK)
        nethave = 0;                    /* (asked again) */
    if (srch == S_RUN)
        srch = S_FAIL;
    job = J_NONE;
}


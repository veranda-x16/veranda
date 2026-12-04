/* Veranda Web: navigation (overlay 10; DECISIONS V370-V377).

   The parts of stage W3 (veranda-dist/VERANDA_WEB_PLAN.md 4.3-4.5) that
   ui.c (overlay 1) asks for through main.c's door, nav(op), its
   parameters in main RAM (nv_a, nv_k):
     - a page's forms (V370, V371): the fields' table (their places in the
       stream, their records in the links, their forms; crcbank's CB_FLD),
       the text fields' values as typed (CB_EDIT), radio buttons and check
       boxes clicked, a form sent: GET, its fields' names and values
       percent-encoded (the values in UTF-8, a space as "+"), its address
       its action resolved against the page's base with its query
       replaced; POST is not sent;
     - the search field (FrogFind's search, or wiby.me's), Open simplified
       (FrogFind's reader, /read?a=, which shows its one-click page from
       outside FrogFind) and the sites always simplified (V372);
     - the cache of the last 2 pages (V373): a page left is copied whole
       (its stream, rows, links, addresses, title, status) into 2 banks of
       its own when it fits in them, and Back or Forward to it copies it
       back: no request;
     - Find (V375): Find's words in the stream, letters of either case,
       across rows, codes and the spaces between blocks;
     - the settings (WEB.SET in the system's folder: FrogFind's address,
       the search field's site, the size warning, the sites always
       simplified) and the pages of ours (V376): Veranda Web's start,
       Settings (a form sent to veranda:Settings), the size warning (Open
       simplified, Open anyway, Back);
     - the status bar's right part, the boxes a failed fetch shows.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrcs.h>
#include <vrpath.h>
#include <vrnet.h>
#include "web.h"
#pragma code-name ("OVERLAY10")
#pragma rodata-name ("OVL10RO")
#pragma bss-name ("OVL10BSS")
#pragma data-name ("OVL10DATA")

#define NONE 0xFFFF
extern unsigned char crcbank;
void crc_init(void);

static const char hexd[] = "0123456789ABCDEF";
extern unsigned char bOv10;

static void __fastcall__ say(const char *s)
{
    strncpy(msg, s, sizeof msg - 1);
    c_status();
}

/*---------------------------------------------------------------- writing an address */
static char *dp, *de;           /* the address being written, its end */

static void __fastcall__ put(unsigned char c)
{
    if (dp < de)
        *dp++ = c;
    *dp = 0;
}

static void __fastcall__ puts_(const char *s)
{
    while (*s)
        put(*s++);
}

/* n bytes percent-encoded (application/x-www-form-urlencoded: a space
   "+"); set: Veranda's set, sent as UTF-8; else bytes as they are */
static void __fastcall__ enc(const unsigned char *s, unsigned int n, unsigned char set)
{
    unsigned char c, k, i, u[3];
    while (n--) {
        c = *s++;
        if (c == ' ')
            put('+');
        else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.'
                 || c == '_' || c == '~')
            put(c);
        else {
            if (set && c >= 0x80)
                k = cs_utf8(c, (char *)u);
            else
                u[0] = c, k = 1;
            for (i = 0; i < k; ++i) {
                put('%');
                put(hexd[u[i] >> 4]);
                put(hexd[u[i] & 15]);
            }
        }
    }
}

static void __fastcall__ to_hurl(void)
{
    dp = hurl;
    de = hurl + URLMAX - 1;
    *dp = 0;
}

/*---------------------------------------------------------------- the stream, a window at a time */
#define wb ln                           /* (main RAM: doc_get writes there) */
static unsigned int wbase, wlen;

static unsigned char __fastcall__ sat(unsigned int o)
{
    if (o < wbase || o >= wbase + wlen) {
        wbase = o;
        wlen = doc_len - o < 256 ? doc_len - o : 256;
        doc_get(o, wb, wlen);
    }
    return wb[o - wbase];
}

/* the item at o: its bytes (a text byte 1) */
static unsigned int __fastcall__ skip(unsigned int o)
{
    unsigned char c = sat(o);
    if (c == C_BLK)
        return o + 4;
    if (c == C_STY)
        return o + 2;
    if (c == C_LNK || c == C_IMG)
        return o + 3;
    if (c == C_WID) {
        for (o += 3; o < doc_len && sat(o) != C_WEND; ++o)
            ;
        return o + 1;
    }
    return o + 1;
}

/*---------------------------------------------------------------- the fields (V371) */
static unsigned char ebuf[EDITLEN];     /* a value: its length, its bytes */

/* text field value slot s (from 1): into ebuf, or from it (to) */
static void __fastcall__ ecopy(unsigned char s, unsigned char to)
{
    unsigned int a = CB_EDIT + (s - 1) * EDITLEN;
    if (to)
        BankCopy(ebuf, (void *)a, EDITLEN, bOv10, crcbank);
    else
        BankCopy((void *)a, ebuf, EDITLEN, crcbank, bOv10);
}
static char nbuf[66];                   /* a name */

/* record i's name into nbuf, its value's place in rel (rel: the record) */
static char *__fastcall__ getrec(unsigned int i)
{
    char *v;
    link_get(i, rel);
    v = strchr(rel, 1);
    if (!v)
        v = rel + strlen(rel) - 1;
    memcpy(nbuf, rel + 2, v - rel - 2);
    nbuf[v - rel - 2] = 0;
    return v + 1;
}

static void fields(void)
{
    unsigned int i, o = 0, f = NONE;
    unsigned char k, slot = 0, n;
    char *v;
    nfld = 0;
    if (!doc_forms)
        return;
    wlen = 0;
    for (i = 0; i < doc_links && nfld < FLDMAX; ++i) {
        k = link_kind(i);
        if (k == L_FORM)
            f = i;
        else if (k == L_FEND)
            f = NONE;
        else if (k == L_FIELD) {
            v = getrec(i);
            if (rel[0] == 'H')
                continue;
            while (o < doc_len && sat(o) != C_WID)
                o = skip(o);
            if (o >= doc_len)
                break;
            FL.off = o;
            FL.rec = i;
            FL.form = f;
            FL.k = rel[0];
            FL.s = rel[1] == '1';
            if (FL.k == 'T' && slot < EDITMAX) {
                n = strlen(v);
                ebuf[0] = n = n > EDITLEN - 1 ? EDITLEN - 1 : n;
                memcpy(ebuf + 1, v, n);
                FL.s |= ++slot << 4;
                ecopy(slot, 1);
            }
            fld_put(nfld++);
            o = skip(o);
        }
    }
}

#define slot_get(s) ecopy(s, 0)

static unsigned char type_(void)
{
    unsigned char s, k = nv_k;
    fld_get(nv_a);
    s = FL.s >> 4;
    if (!s)
        return 0;
    slot_get(s);
    if (k == 8) {
        if (!ebuf[0])
            return 0;
        --ebuf[0];
    } else if (k >= 32 && k != 127 && (k < 0x80 || k >= 0xA0) && ebuf[0] < EDITLEN - 1)
        ebuf[++ebuf[0]] = k;
    else
        return 0;
    ecopy(s, 1);
    return 1;
}

static void toggle(void)
{
    unsigned char i, me = nv_a;
    unsigned int f;
    char name[66];
    fld_get(me);
    if (FL.k == 'C') {
        FL.s ^= 1;
        fld_put(me);
        return;
    }
    if (FL.k != 'R')
        return;
    f = FL.form;
    getrec(FL.rec);
    strcpy(name, nbuf);
    for (i = 0; i < nfld; ++i) {
        fld_get(i);
        if (FL.k == 'R' && FL.form == f && (FL.s & 1)) {
            getrec(FL.rec);
            if (!strcmp(nbuf, name)) {
                FL.s &= ~1;
                fld_put(i);
            }
        }
    }
    fld_get(me);
    FL.s |= 1;
    fld_put(me);
}

/* the field whose record is i: its index, 0xFF */
static unsigned char __fastcall__ byrec(unsigned int i)
{
    unsigned char j;
    for (j = 0; j < nfld; ++j) {
        fld_get(j);
        if (FL.rec == i)
            return j;
    }
    return 0xFF;
}


/* field nv_a's form sent (it the button pressed, or a text field's Return) */
static unsigned char submit(void)
{
    unsigned int f, i, sub;
    unsigned char k, j, first = 1;
    char *v, *q;
    fld_get(nv_a);
    f = FL.form;
    sub = FL.k == 'S' ? FL.rec : NONE;
    if (f == NONE) {
        say("This field is in no form.");
        return 0;
    }
    link_get(f, rel);
    if (rel[0] == 'P') {
        message("This form sends with POST,", "which Veranda Web can't do yet.");
        return 0;
    }
    memmove(rel, rel + 1, strlen(rel));
    u_resolve();                        /* (rel against the page's base: hurl) */
    if (u_ret != U_HTTP && strncmp(hurl, "veranda:", 8)) {
        say("The form's address is not one Veranda Web opens.");
        return 0;
    }
    q = strchr(hurl, '?');
    if (q)
        *q = 0;
    dp = hurl + strlen(hurl);
    de = hurl + URLMAX - 1;
    for (i = f + 1; i < doc_links; ++i) {
        k = link_kind(i);
        if (k == L_FORM || k == L_FEND)
            break;
        if (k != L_FIELD)
            continue;
        v = getrec(i);
        k = rel[0];
        if (!nbuf[0] || k == 'B')
            continue;
        if (k == 'S') {
            if (sub == NONE)
                sub = i;                /* (Return in a text field: the form's first button) */
            if (sub != i)
                continue;
        }
        if (k == 'T' || k == 'R' || k == 'C') {
            j = byrec(i);
            if (j == 0xFF)
                continue;
            if (k != 'T' && !(FL.s & 1))
                continue;
            if (k == 'T' && (FL.s >> 4)) {
                slot_get(FL.s >> 4);
                ebuf[ebuf[0] + 1] = 0;
                v = (char *)ebuf + 1;
            }
        }
        put(first ? '?' : '&');
        first = 0;
        enc((unsigned char *)nbuf, strlen(nbuf), 0);
        put('=');
        enc((unsigned char *)v, strlen(v), 1);
    }
    if (dp >= de) {
        say("The form's address is too long.");
        return 0;
    }
    return 1;
}

/*---------------------------------------------------------------- FrogFind (V372) */
static unsigned char search(void)
{
    if (!sbuf[0])
        return 0;
    to_hurl();
    puts_(set_wiby ? "http://wiby.me/" : ffbase);
    puts_("?q=");
    enc((unsigned char *)sbuf, strlen(sbuf), 1);
    return 1;
}

static unsigned char __fastcall__ simple(const char *u)
{
    if (strncmp(u, "http", 4))
        return 0;
    if (!strncmp(u, ffbase, strlen(ffbase))) {
        say("This page is FrogFind's already.");
        return 0;
    }
    if (u != rel)
        strcpy(rel, u);
    to_hurl();
    puts_(ffbase);
    puts_("read?a=");
    enc((unsigned char *)rel, strlen(rel), 0);
    return 1;
}

/*---------------------------------------------------------------- the sites always simplified, the settings (V372, V376) */
static char always[128] = "lite.cnn.com";
static void setsave(void);


/* u's host into nbuf */
static void __fastcall__ hostof(const char *u)
{
    const char *p = strstr(u, "://");
    unsigned char n = 0;
    nbuf[0] = 0;
    if (!p)
        return;
    for (p += 3; *p && *p != '/' && *p != ':' && *p != '?' && n < 64; ++p)
        nbuf[n++] = *p;
    nbuf[n] = 0;
}

/* the host in nbuf in the list: its place, else 0xFF */
static unsigned char inlist(void)
{
    unsigned char i = 0, n = strlen(nbuf);
    if (!n)
        return 0xFF;
    while (always[i]) {
        if (!strncmp(always + i, nbuf, n) && (always[i + n] == ' ' || !always[i + n]) && (!i || always[i - 1] == ' '))
            return i;
        ++i;
    }
    return 0xFF;
}

static unsigned char alw(void)
{
    if (!strncmp(hurl, ffbase, strlen(ffbase)))
        return 0;
    hostof(hurl);
    return inlist() != 0xFF;
}

static void alwtog(void)
{
    unsigned char i, n;
    hostof(cur);
    n = strlen(nbuf);
    if (!n || !strncmp(cur, ffbase, strlen(ffbase)))
        return;
    i = inlist();
    if (i != 0xFF) {
        memmove(always + i, always + i + n + (always[i + n] ? 1 : 0), strlen(always + i + n) + 1);
        n = strlen(always);
        if (n && always[n - 1] == ' ')
            always[n - 1] = 0;
        say("This site opens as it is from now on.");
    } else if (strlen(always) + n + 2 < sizeof always) {
        if (always[0])
            strcat(always, " ");
        strcat(always, nbuf);
        say("This site opens simplified through FrogFind from now on.");
    }
    setsave();
}

/*---------------------------------------------------------------- the settings (WEB.SET) */

static const char setname[] = "WEB.SET";

static void setload(void)
{
    unsigned char h, i, n;
    char *p, *e;
    strcpy(ffbase, "http://frogfind.com/");
    set_limit = 128;
    vr_cd(VR_DATA);
    strcpy(line, setname);
    h = FOpen(line, 'r');
    if (h < 2 || h > 4)
        return;
    n = FRead(h, ln, 255);
    FClose(h);
    ln[n] = 0;
    for (p = (char *)ln; *p; p = e) {
        for (e = p; *e && *e != '\n'; ++e)
            ;
        if (*e)
            *e++ = 0;
        i = strlen(p);
        if (i && p[i - 1] == '\r')
            p[i - 1] = 0;
        if (*p == 'p')
            set_mpic = p[9] == 'x';     /* (V412: pictures=modem, pictures=x16) */
        if (!strncmp(p, "frogfind=", 9))
            strncpy(ffbase, p + 9, sizeof ffbase - 1);
        else if (!strncmp(p, "search=", 7))
            set_wiby = p[7] == 'w';
        else if (!strncmp(p, "limit=", 6)) {
            for (set_limit = 0, p += 6; *p >= '0' && *p <= '9'; ++p)
                set_limit = set_limit * 10 + (*p - '0');
        } else if (!strncmp(p, "always=", 7))
            strncpy(always, p + 7, sizeof always - 1);
    }
}

/* (V412) the Settings page's end (ours.c's), into line: nv_a 0 the
   modem's pictures, else Save */
static const char se0[] = "\"></p><p><b>Pictures made by the modem</b> (its optional firmware):<br>"
    "<input type=radio name=mp value=0";
static const char se1[] = "> Automatic <input type=radio name=mp value=1";
static const char se2[] = "> Off</p>";
static const char se3[] = "<p><input type=submit value=\"Save\"></p></form><p><small>Saved in /VERANDA/.SYSTEM/WEB.SET.</small></p>";
static const char chk[] = " checked";

static void setend(void)
{
    if (nv_a) {
        strcpy(line, se3);
        return;
    }
    strcpy(line, se0);
    if (!set_mpic)
        strcat(line, chk);
    strcat(line, se1);
    if (set_mpic)
        strcat(line, chk);
    strcat(line, se2);
}

static void setsave(void)
{
    unsigned char h;
    char *p = (char *)ln;
    strcpy(p, "frogfind=");
    strcat(p, ffbase);
    strcat(p, set_wiby ? "\nsearch=wiby\nlimit=" : "\nsearch=frogfind\nlimit=");
    unum(p + strlen(p), set_limit);
    strcat(p, "\nalways=");
    strcat(p, always);
    strcat(p, set_mpic ? "\npictures=x16\n" : "\npictures=modem\n");
    vr_cd(VR_DATA);
    strcpy(line, setname);
    h = FOpen(line, 'w');
    if (h < 2 || h > 4)
        return;
    FWrite(h, ln, strlen(p));
    FClose(h);
}

/* the Settings page's form sent: its fields read */

static unsigned char __fastcall__ hexv(unsigned char c)
{
    return c <= '9' ? c - '0' : (c | 32) - 'a' + 10;
}

/* the Settings form's query (q: "ff=0&se=0&lim=128&as=lite.cnn.com"),
   percent-decoded, applied and kept */
static void __fastcall__ apply(char *q)
{
    char *v, *d, *e;
    unsigned char k;
    while (*q) {
        for (e = q; *e && *e != '&'; ++e)
            ;
        k = *e;
        *e = 0;
        v = strchr(q, '=');
        if (v) {
            for (d = ++v; *v; ++v, ++d) {
                *d = *v;
                if (*v == '+')
                    *d = ' ';
                else if (*v == '%' && v[1] && v[2]) {
                    *d = hexv(v[1]) << 4 | hexv(v[2]);
                    v += 2;
                }
            }
            *d = 0;
            d = strchr(q, '=') + 1;
            if (q[0] == 'f') {
                v = strstr(ffbase, "://");
                if (v) {
                    strcpy(line, *d == '1' ? "https" : "http");
                    strcat(line, v);
                    strncpy(ffbase, line, sizeof ffbase - 1);
                }
            } else if (q[0] == 's')
                set_wiby = *d == '1';
            else if (q[0] == 'l') {
                for (set_limit = 0; *d >= '0' && *d <= '9' && set_limit < 6000; ++d)
                    set_limit = set_limit * 10 + (*d - '0');
            } else if (q[0] == 'a')
                strncpy(always, d, sizeof always - 1);
            else if (q[0] == 'm')
                set_mpic = *d == '1';
        }
        if (!k)
            break;
        q = e + 1;
    }
    setsave();
}


/*---------------------------------------------------------------- Find (V375) */
static char fbuf[40];
static unsigned char fn;

static unsigned char __fastcall__ fold(unsigned char c)
{
    static const unsigned char up[] = { 0xA1, 0xA3, 0xA6, 0xAC, 0xAF, 0xB2, 0xB4, 0xBC, 0xAA, 0 };
    static const unsigned char lo[] = { 0xA2, 0xB3, 0xA8, 0xAE, 0xBF, 0xB9, 0xB8, 0xBD, 0xBA };
    unsigned char i;
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    if (c >= 0xC0 && c <= 0xDE)
        return c + 32;
    if (c == C_BLK || c == C_NL)
        return ' ';
    for (i = 0; up[i]; ++i)
        if (c == up[i])
            return lo[i];
    return c;
}

/* the text from o on (codes passed over; a block's start or a line break
   a space) matched against fbuf: its end, else 0 */
static unsigned int __fastcall__ match(unsigned int o)
{
    unsigned char i = 0, c;
    while (i < fn) {
        if (o >= doc_len)
            return 0;
        c = sat(o);
        if (c != C_BLK && c != C_NL && c < ' ') {
            o = skip(o);
            continue;
        }
        if (fold(c) != fold(fbuf[i]))
            return 0;
        o = skip(o);
        ++i;
    }
    return o;
}

static unsigned char fnew;              /* the words changed: from the page's start again */

/* the card row of the page where stream offset nv_a is shown */
static void rowof(void)
{
    unsigned int i, y = 0;
    for (i = 0; i < doc_rows; ++i) {
        row_get(i, &RW);
        if ((RW.t & RT_KIND) == RT_BAND)
            continue;
        if (RW.off > nv_a)
            break;
        y = RW.y;
    }
    nv_a = y;
}

/* the next match (nv_a: the highest top): fd0, fd1, v_top, msg; 1: the
   page to be drawn again */
static unsigned char find(void)
{
    unsigned int o = fd1 && !fnew ? fd0 + 1 : 0, e, mt = nv_a;
    unsigned char c, f, had = fd1 != 0;
    fd1 = 0;
    fnew = 0;
    if (!fn) {
        strcpy(msg, "Find: Ctrl+F, then the words.");
        return had;
    }
    wlen = 0;
    f = fold(fbuf[0]);
    while (o < doc_len) {
        c = sat(o);
        if (c >= ' ' && fold(c) == f) {
            e = match(o);
            if (e) {
                fd0 = o;
                fd1 = e;
                nv_a = o;
                rowof();
                if (nv_a < v_top + 4 || nv_a + 6 >= v_top + SHOWN) {
                    v_top = nv_a > 10 ? nv_a - 10 : 0;
                    if (v_top > mt)
                        v_top = mt;
                }
                strcpy(msg, "Found on line ");
                unum(msg + strlen(msg), (nv_a >> 1) + 1);
                strcat(msg, ". Ctrl+G finds the next.");
                return 1;
            }
        }
        o = skip(o);
    }
    strcpy(msg, "Not found: ");
    strcat(msg, fbuf);
    return had;
}

static unsigned char findkey(void)
{
    unsigned char k = nv_k;
    if (k == 13)
        return 1;
    if (k == KEY_ESC) {
        v_find = 0;
        return 2;
    }
    if (k == 8) {
        if (fn)
            fbuf[--fn] = 0;
        fnew = 1;
    } else if (k >= 32 && k != 127 && (k < 0x80 || k >= 0xA0) && fn < sizeof fbuf - 1) {
        fbuf[fn++] = k;
        fbuf[fn] = 0;
        fnew = 1;
    }
    strcpy(msg, "Find: ");
    strcat(msg, fbuf);
    strcat(msg, "_  (Return finds, Ctrl+G the next, Esc closes)");
    return 0;
}

/*---------------------------------------------------------------- the history (hbank's) */

/* entry nv_k: the page shown now (cur, title) and its row top nv_a (nv_k
   + $80: the top only) */
static void hput(void)
{
    unsigned char i = nv_k & 0x7F, b = HBANK(i);
    char *a = HADDR(i);
    if (!(nv_k & 0x80)) {
        BankCopy(cur, a, URLMAX, 0, b);
        BankCopy(title, a + URLMAX, TITLEMAX, 0, b);
    }
    BankCopy(&nv_a, a + URLMAX + TITLEMAX, 2, 0, b);
}

/* entry nv_k's address into hurl; its row top nv_a */
static void hget(void)
{
    unsigned char b = HBANK(nv_k);
    char *a = HADDR(nv_k);
    BankCopy(a, hurl, URLMAX, b, 0);
    BankCopy(a + URLMAX + TITLEMAX, &nv_a, 2, b, 0);
}

/* entry 0 dropped, the others down one */
static void hshift(void)
{
    unsigned char i;
    for (i = 0; i + 1 < HISTMAX; ++i)
        BankCopy(HADDR(i + 1), HADDR(i), HSIZE, HBANK(i + 1), HBANK(i));
}

/*---------------------------------------------------------------- the start */
static void init(void)
{
    unsigned int a;
    unsigned char b;
    doc_bank = BankAlloc(ALLBANKS + 1 + CACHEBANKS);
    if (!doc_bank) {
        message("Veranda Web needs more memory", "(22 RAM banks).");
        EnterDeskTop();
    }
    crcbank = doc_bank + ALLBANKS;
    crc_init();
    memset(ln, 0, 256);                 /* (the links visited ever: url.c's bits, none) */
    for (a = 0xB000; a < 0xC000; a += 256)
        BankCopy(ln, (void *)a, 256, 0, crcbank);
    for (b = 0; b < 2; ++b)             /* (the cache: empty) */
        BankCopy(ln, (void *)0xA000, 1, 0, doc_bank + ALLBANKS + 1 + 2 * b);
    doc_clear();
    setload();
    mk(MK_LOAD);
}

/*---------------------------------------------------------------- the door */
unsigned char __fastcall__ nav_o(unsigned char op)
{
    if (op == NV_SETEND) {              /* (not a case: cc65's switch here is at its branches' reach) */
        setend();
        return 0;
    }
    switch (op) {
    case NV_FIELDS:
        fields();
        break;
    case NV_TYPE:
        return type_();
    case NV_TOGGLE:
        toggle();
        break;
    case NV_SUBMIT:
        return submit();
    case NV_SEARCH:
        return search();
    case NV_SIMPLE:
        return simple(cur);
    case NV_SIMPLEH:
        return simple(hurl);
    case NV_FIND:
        return find();
    case NV_FINDKEY:
        return findkey();
    case NV_ROW:
        rowof();
        break;
    case NV_INIT:
        init();
        break;
    case NV_HPUT:
        hput();
        break;
    case NV_HGET:
        hget();
        break;
    case NV_HSHIFT:
        hshift();
        break;
    case NV_ALWAYS:
        return alw();
    case NV_ALWTOG:
        alwtog();
        break;
    case NV_ALWCOPY:
        strcpy(line, always);
        break;
    case NV_APPLY:
        apply((char *)nv_a);
        break;
    }
    return 0;
}

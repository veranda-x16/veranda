/* gate net's review sessions (tools/gate_net.sh; DECISIONS V630-V637): a
   test application for vrnet and vrhttp against tests/zimreal.py (Zimodem
   as its firmware behaves) and tests/net_review_servers.py.

   NET.TST, one line: "<session> <echo port> <http port> <closer port>
   <baud / 100>". Sessions:
     ids    (zimreal --first-id 254 or 1000) two connections at once, then
            a third: the modem's ids past 255 (CONNECT 256, ATH1001 ...):
            each echoes 600 bytes, each is hung up and its socket freed
     errs   (zimreal --attclose 55,77) a socket written 55 bytes and closed
            at once, its ATT answered ERROR (the server gone): the socket
            freed, its ATH sent; then two connections, and 77 bytes to one
            whose ATT gets ERROR: the modem runs them as commands (ath,
            atz, at&f): that socket NET_FAILED, the modem set up again, a
            new connection echoes "after"; net_stop's ATH
     cut    (zimreal --cutmark PADDING) a packet stops half way on
            the line for 4 s, its rest a forged "NO CARRIER <id>" and a
            packet with a good CRC for the other connection: the first
            socket NET_EIO, the other untouched (open, nothing in it), its
            echo of "after" exact
     http   (zimreal --hosts) vrhttp with keep-alive: raw. and
            objects.githubusercontent.com (one port, two servers): each
            answered by its own; then a request longer than vrnet's send
            ring to a server that closes at once: H_ECONN at once
     resend (V677; zimreal --corrupt, --lose, --cutmark PADDING) with
            net_resend_on: "HEAD PADDING TAIL" echoed, its packet stopped
            half way for 4 s (past vrnet's 3 s); then 12,000 bytes echoed
            with packets damaged on the line now and then (a byte changed,
            a byte lost): each asked again (ATL), the echoes exact, the
            socket never failed
   Each step logs a line "NET ..."; the end: the screen dumped (-dump V).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrser.h>
#include <vrnet.h>
#include <vrnetp.h>
#include <vrhttp.h>

static char tst[48], sess[10], w[4][8];
static unsigned int echo_port, http_port, closer_port, baud;
static unsigned char buf[256];
static char msg[80];
static unsigned char step, bad;
static unsigned int y_line, x_col = 24, t0, tstep;
static signed char sa, sb, sc;

char hurl[URLMAX];
unsigned char net_on;
const char http_ua[] = "NetReview/1.0";
void net_restart(void)
{
    net_on = net_state() != NET_OFF;
}

static void dump(void)
{
    *(volatile unsigned char *)0x9FB4 = 1;      /* EMU_SAVE_ON_EXIT */
    asm("jmp $FFFF");
}

static char *put_num(char *p, unsigned long v)
{
    char t[10];
    unsigned char n = 0;
    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

static void say(const char *s, long v, unsigned char with)
{
    char *p = msg;
    while (*s)
        *p++ = *s++;
    if (with) {
        *p++ = ' ';
        if (v < 0) {
            *p++ = '-';
            v = -v;
        }
        p = put_num(p, v);
    }
    *p = 0;
    LogText(msg);
    if (y_line > 456 && x_col == 24) {
        x_col = 330;
        y_line = 52;
    }
    if (y_line <= 456) {
        WPutString(msg + 4, x_col, y_line);
        y_line += 12;
    }
}

static void finish(void)
{
    say("NET PACKETS", net_stats.packets, 1);
    say("NET BADCRC", net_stats.badcrc, 1);
    say("NET ORPHANS", net_stats.orphans, 1);
    net_stop();
    say(bad ? "NET END FAILED" : "NET END", 0, 0);
    dump();
}

static void failed(const char *s, long v)
{
    bad = 1;
    say(s, v, 1);
    finish();
}

static void next(void)
{
    ++step;
    tstep = ser_frames;
}

static unsigned int frames(void)
{
    return ser_frames - tstep;
}

/* the modem's id of socket s (vrnet's insides: vrnetp.h) */
static unsigned int mid(signed char s)
{
    return net__sk[s].id;
}

/* an echo of len bytes through socket s, written as room allows, read back
   and checked: 1 when all has come back */
struct job { signed char s; unsigned char seed; unsigned int wrote, got, len; };
static struct job ja, jb, jc;

static unsigned char pat(const struct job *j, unsigned int i)
{
    return (unsigned char)(i * 7 + j->seed + (i >> 8));
}

static unsigned char run(struct job *j)
{
    int n, i;
    if (j->wrote < j->len && net_sock(j->s) == NET_OPEN) {
        n = net_room(j->s);
        if (n > (int)(j->len - j->wrote))
            n = j->len - j->wrote;
        if (n > (int)sizeof buf)
            n = sizeof buf;
        for (i = 0; i < n; ++i)
            buf[i] = pat(j, j->wrote + i);
        if (n && net_write(j->s, buf, n) != n)
            failed("NET FAIL WRITE", j->s);
        j->wrote += n;
    }
    n = net_read(j->s, buf, sizeof buf);
    if (n < 0)
        failed("NET FAIL READ", n);
    for (i = 0; i < n; ++i)
        if (buf[i] != pat(j, j->got + i))
            failed("NET FAIL BYTE AT", j->got + i);
    j->got += n;
    return j->got == j->len;
}

static void job(struct job *j, signed char s, unsigned char seed, unsigned int len)
{
    if (s < 0)
        failed("NET FAIL OPEN", s);
    j->s = s;
    j->seed = seed;
    j->wrote = j->got = 0;
    j->len = len;
}

/* n bytes from socket s into buf at *got: 1 when there are n */
static unsigned char take(signed char s, unsigned int *got, unsigned int n)
{
    int r = net_read(s, buf + *got, sizeof buf - *got);
    if (r < 0)
        failed("NET FAIL TAKE", r);
    *got += r;
    return *got >= n;
}
static unsigned int ga, gb;

/* Dallas/Maxim CRC-8, as the modem's */
static unsigned char crc8(const char *p, unsigned char n)
{
    unsigned char c = 0, b, k;
    while (n--) {
        b = *p++;
        for (k = 8; k; --k) {
            c = ((c ^ b) & 1) ? (c >> 1) ^ 0x8C : c >> 1;
            b >>= 1;
        }
    }
    return c;
}

static void opened(signed char s)
{
    if (net_sock(s) == NET_FAILED)
        failed("NET FAIL CONNECT", net_sockerr(s));
}

/*---------------------------------------------------------------- ids */
static void ids(void)
{
    switch (step) {
    case 1:
        job(&ja, net_open("127.0.0.1", echo_port), 1, 600);
        job(&jb, net_open("127.0.0.1", echo_port), 2, 600);
        next();
        break;
    case 2:
        opened(ja.s);
        opened(jb.s);
        if (run(&ja) & run(&jb)) {
            say("NET ID A", mid(ja.s), 1);
            say("NET ID B", mid(jb.s), 1);
            net_close(ja.s);
            net_close(jb.s);
            next();
        }
        break;
    case 3:
        if (net_sock(ja.s) == NET_FREE && net_sock(jb.s) == NET_FREE) {
            say("NET FREED AB FRAMES", frames(), 1);
            job(&jc, net_open("127.0.0.1", echo_port), 3, 600);
            next();
        }
        break;
    case 4:
        opened(jc.s);
        if (run(&jc)) {
            say("NET ID C", mid(jc.s), 1);
            net_close(jc.s);
            next();
        }
        break;
    case 5:
        if (net_sock(jc.s) == NET_FREE) {
            say("NET FREED C FRAMES", frames(), 1);
            say("NET IDS OK", 0, 0);
            finish();
        }
        break;
    }
}

/*---------------------------------------------------------------- errs */
static void errs(void)
{
    unsigned char i;
    switch (step) {
    case 1:
        sa = net_open("127.0.0.1", echo_port);
        next();
        break;
    case 2:
        opened(sa);
        if (net_sock(sa) == NET_OPEN) {
            memset(buf, 'y', 55);
            if (net_write(sa, buf, 55) != 55)
                failed("NET FAIL WRITE 55", 0);
            say("NET CLOSEERR ID", mid(sa), 1);
            net_close(sa);              /* (its ATT gets ERROR: the server gone) */
            next();
        }
        break;
    case 3:
        if (net_sock(sa) == NET_FREE) {
            say("NET CLOSEERR FREED FRAMES", frames(), 1);
            sa = net_open("127.0.0.1", echo_port);
            sb = net_open("127.0.0.1", echo_port);
            next();
        } else if (frames() > 600)
            failed("NET FAIL CLOSEERR NOT FREED", net_sock(sa));
        break;
    case 4:
        opened(sa);
        opened(sb);
        if (net_sock(sa) == NET_OPEN && net_sock(sb) == NET_OPEN) {
            net_write(sa, "hello", 5);
            net_write(sb, "hello", 5);
            ga = gb = 0;
            next();
        }
        break;
    case 5:
        if (take(sa, &ga, 5) & take(sb, &gb, 5)) {
            /* 77 bytes the modem will read as command lines */
            memset(buf, 'z', 77);
            memcpy(buf, "\r\nath\r\natz\r\nat&f\r\n", 17);
            say("NET ATTERR ID", mid(sb), 1);
            if (net_write(sb, buf, 77) != 77)
                failed("NET FAIL WRITE 77", 0);
            next();
        }
        break;
    case 6:
        i = net_sock(sb);
        if (i == NET_FAILED) {
            say("NET ATTERR FAILED", net_sockerr(sb), 1);
            net_close(sa);              /* (its channel hung up by the payload's ath) */
            net_close(sb);
            next();
        } else if (i != NET_OPEN)
            failed("NET FAIL ATTERR STATE", i);
        break;
    case 7:
        if (net_sock(sa) == NET_FREE && net_sock(sb) == NET_FREE && net_state() == NET_READY) {
            say("NET ATTERR RECOVERED FRAMES", frames(), 1);
            sc = net_open("127.0.0.1", echo_port);
            next();
        }
        break;
    case 8:
        opened(sc);
        if (net_sock(sc) == NET_OPEN) {
            net_write(sc, "after", 5);
            gb = 0;
            next();
        }
        break;
    case 9:
        if (take(sc, &gb, 5)) {
            if (gb != 5 || memcmp(buf, "after", 5))
                failed("NET FAIL AFTER", gb);
            say("NET AFTER OK", gb, 1);
            net_close(sc);
            next();
        }
        break;
    case 10:
        if (net_sock(sc) == NET_FREE) {
            say("NET ERRS OK", 0, 0);
            finish();
        }
        break;
    }
}

/*---------------------------------------------------------------- cut */
static void cut(void)
{
    char *p;
    signed char e;
    switch (step) {
    case 1:
        sa = net_open("127.0.0.1", echo_port);
        sb = net_open("127.0.0.1", echo_port);
        next();
        break;
    case 2:
        opened(sa);
        opened(sb);
        if (net_sock(sa) == NET_OPEN && net_sock(sb) == NET_OPEN) {
            net_write(sb, "bbbb", 4);
            gb = 0;
            next();
        }
        break;
    case 3:
        if (take(sb, &gb, 4)) {
            /* what the line carries after the cut: a NO CARRIER and a
               packet, good CRC and all, for the other connection */
            p = strcpy(msg, "PADDING\r\nNO CARRIER ") + 20;
            p = put_num(p, mid(sb));
            p = strcpy(p, "\r\n[ ") + 4;
            p = put_num(p, mid(sb));
            p = strcpy(p, " 5 ") + 3;
            p = put_num(p, crc8("EVIL!", 5));
            strcpy(p, " ]\r\nEVIL!\r\n");
            if (net_write(sa, msg, strlen(msg)) != (int)strlen(msg))
                failed("NET FAIL WRITE CUT", 0);
            say("NET CUT IDS", mid(sa) * 10000ul + mid(sb), 1);
            next();
        }
        break;
    case 4:
        e = net_sock(sa);
        if (e == NET_FAILED) {
            say("NET CUT FAILED", net_sockerr(sa), 1);
            if (net_sockerr(sa) != NET_EIO)
                failed("NET FAIL CUT ERR", net_sockerr(sa));
            net_close(sa);
            next();
        }
        break;
    case 5:                                     /* the line's rest come and gone */
        if (frames() > 420 && net_state() == NET_READY) {
            if (net_sock(sb) != NET_OPEN)
                failed("NET FAIL CUT OTHER STATE", net_sock(sb));
            if (net_avail(sb))
                failed("NET FAIL CUT OTHER FORGED", net_avail(sb));
            net_write(sb, "after", 5);
            gb = 0;
            next();
        }
        break;
    case 6:
        if (take(sb, &gb, 5)) {
            if (gb != 5 || memcmp(buf, "after", 5))
                failed("NET FAIL CUT AFTER", gb);
            say("NET CUT OK", 0, 0);
            finish();
        }
        break;
    }
}

/*---------------------------------------------------------------- resend (V677) */
static void resend(void)
{
    switch (step) {
    case 1:
        sa = net_open("127.0.0.1", echo_port);
        next();
        break;
    case 2:
        opened(sa);
        if (net_sock(sa) == NET_OPEN) {
            net_write(sa, "HEAD PADDING TAIL", 17);
            ga = 0;
            next();
        }
        break;
    case 3:
        if (net_sock(sa) == NET_FAILED)
            failed("NET FAIL RESEND CUT", net_sockerr(sa));
        if (take(sa, &ga, 17)) {
            if (ga != 17 || memcmp(buf, "HEAD PADDING TAIL", 17))
                failed("NET FAIL RESEND CUT ECHO", ga);
            say("NET RESEND CUT OK", net_stats.resends, 1);
            job(&ja, sa, 77, 12000);
            next();
        }
        break;
    case 4:
        if (net_sock(sa) == NET_FAILED)
            failed("NET FAIL RESEND", net_sockerr(sa));
        if (run(&ja)) {
            say("NET RESENDS", net_stats.resends, 1);
            say("NET RESEND OK", ja.got, 1);
            finish();
        }
        break;
    }
}

/*---------------------------------------------------------------- http */
static char body[16];
static unsigned char bn;
static unsigned char __fastcall__ sink(const unsigned char *b, unsigned int n)
{
    while (n-- && bn < sizeof body - 1)
        body[bn++] = *b++;
    body[bn] = 0;
    return 1;
}

static void get(const char *host, const char *path)
{
    char *p = strcpy(hurl, "http://") + 7;
    p = strcpy(p, host) + strlen(host);
    *p++ = ':';
    p = put_num(p, http_port);
    strcpy(p, path);
    bn = 0;
    body[0] = 0;
    http_get();
    next();
}

static void want(const char *b)
{
    static char t[32];
    say(strcat(strcpy(t, "NET BODY "), body), 0, 0);
    if (strcmp(body, b))
        failed("NET FAIL HTTP BODY", step);
}

static void http(void)
{
    unsigned char r;
    char *p;
    if (step == 1) {
        net_on = 1;
        hsink = sink;
        hkeep = 1;
        get("raw.githubusercontent.com", "/one");
        return;
    }
    r = http_poll();
    if (r == H_RUN)
        return;
    say("NET HTTP RESULT", r, 1);
    switch (step) {
    case 2:
        if (r != H_OK)
            failed("NET FAIL HTTP ONE", r);
        want("SERVR1");
        get("objects.githubusercontent.com", "/two");
        break;
    case 3:
        if (r != H_OK)
            failed("NET FAIL HTTP TWO", r);
        want("SERVR2");
        get("raw.githubusercontent.com", "/three");
        break;
    case 4:
        if (r != H_OK)
            failed("NET FAIL HTTP THREE", r);
        want("SERVR1");
        /* a request longer than the send ring (255) to a server that
           closes at once */
        hkeep = 0;
        p = strcpy(hurl, "http://127.0.0.1:") + 17;
        p = put_num(p, closer_port);
        *p++ = '/';
        memset(p, 'p', 300);
        p[300] = 0;
        http_get();
        next();
        break;
    case 5:
        say("NET CLOSER FRAMES", frames(), 1);
        if (r != H_ECONN)
            failed("NET FAIL CLOSER RESULT", r);
        say("NET HTTP OK", 0, 0);
        finish();
    }
}

static void tick(void)
{
    if (step == 0 || sess[0] != 'h' || step == 1)
        net_poll();
    if (net_state() == NET_FAULT)
        failed("NET FAIL FAULT", net_error());
    if (step == 0) {
        if (net_state() == NET_READY) {
            say("NET READY FRAMES", ser_frames - t0, 1);
            next();
        }
        return;
    }
    if (frames() > 60u * 40)
        failed("NET FAIL STEP TIMEOUT", step);
    switch (sess[0]) {
    case 'i': ids(); break;
    case 'e': errs(); break;
    case 'c': cut(); break;
    case 'h': http(); break;
    case 'r': resend(); break;
    }
}

static char *word(char *p, char *out)
{
    while (*p == ' ')
        ++p;
    while (*p > ' ')
        *out++ = *p++;
    *out = 0;
    return p;
}

static unsigned int atou(const char *s)
{
    unsigned int v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    return v;
}

int main(void)
{
    unsigned char h;
    char *p;
    signed char r;
    dispBufferOn = ST_WR_FORE | ST_WR_BACK;
    SetPattern(0);
    WRectangle(0, 0, 639, 479);
    WFrameRectangle(0xFF, 8, 8, 631, 471);
    y_line = 52;
    WPutString("vrnet: gate net's review sessions (V630-V637)", 24, 26);
    h = FOpen("NET.TST", 'r');
    if (h < 2) {
        LogText("NET NO NET.TST");
        dump();
    }
    tst[FRead(h, tst, sizeof tst - 1)] = 0;
    FClose(h);
    p = word(tst, sess);
    for (h = 0; h < 4; ++h)
        p = word(p, w[h]);
    echo_port = atou(w[0]);
    http_port = atou(w[1]);
    closer_port = atou(w[2]);
    baud = atou(w[3]);
    if (sess[0] == 'r')
        net_resend_on();                /* (V677) */
    r = net_start(0, baud);
    say("NET START", r, 1);
    if (r)
        failed("NET FAIL START", r);
    t0 = ser_frames;
    appMain = VR_FN(tick);
    return 0;
}

/*
 * imp.c -- Veranda Composer: a sound file into a sample slot (overlay 17:
 * co.h; DECISIONS V224). WAV (RIFF, format 1 PCM or EXTENSIBLE with PCM;
 * 8-bit unsigned or 16-bit signed; mono or stereo; any rate from 4 to 48
 * kHz) and ZCM (ZSMKit's PCM: an 8-byte header, then VERA PCM). The sound
 * is taken to 8-bit signed mono (stereo's two halves averaged, 16-bit's high
 * byte), re-sampled once to the stream's 12,207 Hz with a straight line
 * between two samples, at most 32,767 bytes (2.7 s), normalized when it is
 * quieter than full scale, and its overview made (256 columns: the loudest
 * sample in each). Float or ADPCM WAV and other files are refused: "Save it
 * as a 16-bit WAV".
 *
 * The slot's bytes go to the sample pool's pages after the others (smp.c
 * has the pool's layout), a 64-byte buffer at a time.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY16")
#pragma rodata-name ("OVL16RO")
#pragma data-name ("OVL16DATA")
#pragma bss-name ("OVL16BSS")

#define OUT_MAX 32767u
static unsigned char fh, bits, chans, bn, bi;
static unsigned long left;              /* the data's bytes left */
static unsigned char ob_n;
static unsigned int out_n, base_page;
static unsigned char peak;

static unsigned char eof;
static unsigned char rd8(void)
{
    if (bi == bn) {
        bn = (unsigned char)FRead(fh, fbuf, 255);
        bi = 0;
        if (!bn) {
            eof = 1;                    /* (V253: the file ends before its length) */
            return 0;
        }
    }
    return fbuf[bi++];
}

/* the next frame as a signed 8-bit sample; 0 at the end (and eof set) */
static signed char frame(void)
{
    int v = 0;
    unsigned char c, lo;
    if (left < (bits == 16 ? 2u : 1u) * chans) {  /* (V253: a part frame at the end, an odd length: none) */
        eof = 1;
        return 0;
    }
    for (c = 0; c < chans; ++c) {
        if (bits == 16) {
            lo = rd8();
            v += (signed char)rd8();
            (void)lo;
            left -= 2;
        } else if (bits == 8) {
            v += (int)rd8() - 128;
            left -= 1;
        } else {                        /* (ZCM: signed already) */
            v += (signed char)rd8();
            left -= 1;
        }
        if (!left && c + 1 < chans)
            break;
    }
    if (chans == 2)
        v >>= 1;
    return (signed char)v;
}

static void put(signed char v)
{
    unsigned char a = v < 0 ? -v : v;
    if (a > peak)
        peak = a;
    smp_ob[ob_n++] = (unsigned char)v;
    ++out_n;
    if (ob_n == 64) {
        pool_put(base_page, out_n - 64, smp_ob, 64);
        ob_n = 0;
    }
}

static unsigned long le32b(const unsigned char *p) { return p[0] | (unsigned long)p[1] << 8 | (unsigned long)p[2] << 16 | (unsigned long)p[3] << 24; }

/* the header: WAV's chunks to its data, or ZCM's 8 bytes; rate in Hz, 0 refused */
static unsigned long header(void)
{
    unsigned char h[24];
    unsigned long len, rate = 0;
    unsigned int fmt;
    if (FRead(fh, h, 12) != 12)
        return 0;
    if (memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) {
        /* ZCM: 3 zero bytes?, a 24-bit length, the geometry, the rate */
        left = h[3] | (unsigned long)h[4] << 8 | (unsigned long)h[5] << 16;
        bits = h[6] & 0x20 ? 16 : 0;
        chans = h[6] & 0x10 ? 2 : 1;
        rate = (unsigned long)h[7] * 48828UL / 128;
        /* (the 4 bytes after the header were read as the RIFF test: back) */
        bn = 4;
        bi = 0;
        memcpy(fbuf, h + 8, 4);
        return h[0] || h[1] || h[2] || !h[7] ? 0 : rate;
    }
    for (;;) {
        if (FRead(fh, h, 8) != 8)
            return 0;
        len = le32b(h + 4);
        if (!memcmp(h, "fmt ", 4)) {
            if (len < 16 || FRead(fh, h + 8, 16) != 16)
                return 0;
            fmt = h[8] | h[9] << 8;
            chans = h[10];
            rate = le32b(h + 12);
            bits = h[22];
            if (len > 64)               /* (V253: no 4 G reads of a damaged length) */
                return 0;
            for (len -= 16; len; --len)
                if (FRead(fh, h, 1) != 1)
                    return 0;
            if ((fmt != 1 && fmt != 0xFFFE) || (bits != 8 && bits != 16) || chans < 1 || chans > 2 ||
                rate < 4000 || rate > 48000)
                return 0;
        } else if (!memcmp(h, "data", 4)) {
            left = len;
            bn = bi = 0;
            return rate;
        } else
            for (len += len & 1; len; --len)
                if (FRead(fh, h, 1) != 1)
                    return 0;
    }
}

/* fname into slot t_slot: imp_err 0 done, 1 not opened, 2 refused, 3 no room */
void imp_file(void)
{
    unsigned long rate, step, pi = 0, ip = 1;
    signed char prev, cur;
    unsigned int room, i, pf = 0, sf, t;
    unsigned char fr, si;
    imp_err = 1;
    fh = FOpen(fname, 'r');
    if (fh < 2)
        return;
    SetPointer(PTR_BUSY);
    imp_err = 2;
    rate = header();
    if (!rate)
        goto done;
    imp_err = 3;
    base_page = pool_end();
    room = pool_room();
    if (room < 2)
        goto done;
    step = (rate << 16) / 12207;        /* (V253: its whole and fraction apart: past 65,535 source frames) */
    si = (unsigned char)(step >> 16);
    sf = (unsigned int)step;
    out_n = ob_n = peak = eof = 0;
    prev = frame();
    cur = frame();
    while (!eof && out_n < OUT_MAX && out_n < room) {
        while (pi >= ip && !eof) {
            prev = cur;
            cur = frame();
            ++ip;
        }
        fr = (unsigned char)(pf >> 8);
        put((signed char)(prev + (((int)cur - prev) * fr >> 8)));
        t = pf + sf;
        if (t < pf)
            ++pi;
        pf = t;
        pi += si;
    }
    if (ob_n)
        pool_put(base_page, out_n - ob_n, smp_ob, ob_n);
    imp_err = 0;
    imp_len = out_n;
    imp_page = base_page;
    /* normalized: the loudest at full scale */
    if (peak && peak < 120)
        for (i = 0; i < out_n; i += 64) {
            unsigned char k, m = out_n - i > 64 ? 64 : (unsigned char)(out_n - i);
            pool_get(base_page, i, smp_ob, m);
            for (k = 0; k < m; ++k)
                smp_ob[k] = (unsigned char)(signed char)((int)(signed char)smp_ob[k] * 127 / peak);
            pool_put(base_page, i, smp_ob, m);
        }
done:
    FClose(fh);
    SetPointer(PTR_ARROW);
}

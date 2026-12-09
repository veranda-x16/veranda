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

/* the next frame as a signed 8-bit sample; 0 at the end (and eof set).
   (V702) fsz, the frame's bytes, worked out once; `left` counted down once
   a frame (cc65's long arithmetic was a good part of each sample's time) */
static unsigned char fsz;
static signed char frame(void)
{
    int v;
    if (left < fsz) {                   /* (V253: a part frame at the end, an odd length: none) */
        eof = 1;
        return 0;
    }
    left -= fsz;
    if (bits == 16) {
        rd8();
        v = (signed char)rd8();
        if (chans == 2) {
            rd8();
            v = (v + (signed char)rd8()) >> 1;
        }
    } else if (bits == 8) {
        v = (int)rd8() - 128;
        if (chans == 2)
            v = (v + (int)rd8() - 128) >> 1;
    } else {                            /* (ZCM: signed already) */
        v = (signed char)rd8();
        if (chans == 2)
            v = (v + (signed char)rd8()) >> 1;
    }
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
    unsigned long rate, step;
    signed char prev, cur;
    unsigned int room, i, pf = 0, sf, t;
    unsigned char fr, si, adv;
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
    if (room > OUT_MAX)
        room = OUT_MAX;
    fsz = (bits == 16 ? 2 : 1) * chans;
    step = (rate << 16) / 12207;        /* (V253: its whole and fraction apart: past 65,535 source frames) */
    si = (unsigned char)(step >> 16);
    sf = (unsigned int)step;
    out_n = ob_n = peak = eof = 0;
    prev = frame();
    cur = frame();
    /* (V702) adv: the source frames to step over before the next output
       (the step's whole part and its fraction's carry), not two 32-bit
       positions compared each time; no multiply where the fraction is 0
       or the two frames are the same */
    adv = 0;
    while (!eof && out_n < room) {
        for (; adv && !eof; --adv) {
            prev = cur;
            cur = frame();
        }
        fr = (unsigned char)(pf >> 8);
        put(fr && cur != prev ? (signed char)(prev + (((int)cur - prev) * fr >> 8)) : prev);
        t = pf + sf;
        adv = si + (t < pf);
        pf = t;
    }
    if (ob_n)
        pool_put(base_page, out_n - ob_n, smp_ob, ob_n);
    imp_err = 0;
    imp_len = out_n;
    imp_page = base_page;
    /* normalized: the loudest at full scale (V702: the magnitudes 0 .. peak
       from a table in fbuf, the file read, not a division a sample) */
    if (peak && peak < 120) {
        for (i = 0; i <= peak; ++i)
            fbuf[i] = (unsigned char)(i * 127 / peak);
        for (i = 0; i < out_n; i += 64) {
            unsigned char k, a, m = out_n - i > 64 ? 64 : (unsigned char)(out_n - i);
            pool_get(base_page, i, smp_ob, m);
            for (k = 0; k < m; ++k) {
                a = smp_ob[k];
                smp_ob[k] = a & 0x80 ? (unsigned char)-fbuf[(unsigned char)-a] : fbuf[a];
            }
            pool_put(base_page, i, smp_ob, m);
        }
    }
done:
    FClose(fh);
    SetPointer(PTR_ARROW);
}

/* (V701) main.c's pool_alloc (here, overlay 16: room): pool_bank, 9 banks (64 KB and the overviews),
   the undo's given back first if need be (V238); then fewer, as many in a
   row as there are (at 512 KB the free banks are two runs, neither of 9:
   the samples had none), pool_kb their size */
void imp_pool_alloc(void)
{
    unsigned char n;
    if (pool_bank)
        return;
    if ((pool_bank = BankAlloc(9)) != 0)
        return;
    far_bank = trk_bank;
    far_call(undo_free);
    for (n = 9; n > 1 && !(pool_bank = BankAlloc(n)); --n)
        ;
    pool_kb = (n - 1) << 3;
}

/* (V700) smp.c's pack: the Veranda Kit's folder current (cr_r 0); the path
   in main RAM for the kernel (a string in an overlay's bank it reads as
   another bank's bytes: an empty "CD:") */
void imp_vkit(void)
{
    strcpy(sb, "/VERANDA/SAMPLES/VKIT");
    cr_r = ChDir(sb);
}

/* (V701) the Samples header's "n of m KB" in sb: cr_w KB used */
void imp_smp_mem(void)
{
    char *p = ui_num(sb, cr_w);
    strcpy(p, " of ");
    p = ui_num(p + 4, pool_kb);
    strcpy(p, " KB");
}

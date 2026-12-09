/*
 * fwrite.c -- Veranda Composer: a song written as a .VCS file (overlay
 * 16: co.h; file.c, overlay 6, opens and closes the file and reads songs;
 * tools/vcs.py is the reference for both). Version 1.1 (DECISIONS V223):
 * SONG gains the key, the master volume and the swing; TRKS's spare bytes
 * Tone's offsets; DROW the drum kit's rows; SECT the arrangement's
 * sections; INST a track's own patch (source $FF).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY16")
#pragma rodata-name ("OVL16RO")
#pragma data-name ("OVL16DATA")
#pragma bss-name ("OVL16BSS")

#define SONG_LEN1 65
#define TRK_LEN   32
#define CLIP_LEN  10
#define INST_HEAD 21
#define KIT_LEN   (NDRUM * 28)
#define DROW_LEN  8
#define SECT_LEN  12
#define SMPL_HEAD 55
#define fh fio_fh
#define ferr fio_err
static unsigned char fn;                /* bytes in fbuf */
static unsigned int crc;

/*---------------------------------------------------------------
  CRC-16 (CCITT, $1021, from $FFFF)
 ---------------------------------------------------------------*/
static void crc_add(const unsigned char *p, unsigned int n)
{
    unsigned char i;
    unsigned int c = crc;
    while (n--) {
        c ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 8; ++i)
            c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
    }
    crc = c;
}

/*---------------------------------------------------------------
  writing: through fbuf (main RAM: FWrite's buffer must be below $A000)
 ---------------------------------------------------------------*/
static void flush(void)
{
    if (fn && !ferr && FWrite(fh, fbuf, fn))
        ferr = 1;
    fn = 0;
}

static void out(const void *p, unsigned int n)
{
    const unsigned char *q = p;
    unsigned char k;
    while (n) {
        k = 255 - fn > n ? (unsigned char)n : (unsigned char)(255 - fn);
        if (!k) {
            flush();
            continue;
        }
        memcpy(fbuf + fn, q, k);
        fn += k;
        q += k;
        n -= k;
    }
}

static void outc(const void *p, unsigned int n)
{
    crc_add(p, n);
    out(p, n);
}

static void put8(unsigned char v) { outc(&v, 1); }
static void put16(unsigned int v) { outc(&v, 2); }
static void put32(unsigned long v) { outc(&v, 4); }
static void zeros(unsigned char n) { while (n--) put8(0); }

static void chunk(const char *id, unsigned long len)
{
    out(id, 4);
    out(&len, 4);
    crc = 0xFFFF;
}

static void chunk_end(void)
{
    unsigned int c = crc;
    out(&c, 2);
}

static unsigned int inst_len(unsigned char t) { return INST_HEAD + (trk[t].kind == 1 ? KIT_LEN : trk[t].kind == K_PSG ? 6 : trk[t].kind ? 0 : 26); }

void write_song(void)
{
    unsigned char nreg;
    unsigned char t, k;
    unsigned int i, n, len = e_len;
    unsigned long total = 16, ilen = 1, plen = 1;
    for (t = 0; t < NT; ++t) {
        ilen += inst_len(t);
        plen += 17 + 8UL * mdl_count(t);
    }
    total += 10 + SONG_LEN1;
    total += 10 + 1 + (unsigned long)ndrows * DROW_LEN;
    total += 10 + 1 + (unsigned long)song.nsect * SECT_LEN;
    for (k = 0, nreg = 0; k < 64; ++k) {
        cr_a = k;
        far_bank = reg_bank;
        far_call(reg_get);
        nreg += rgbuf[0] != 0xFF;
    }
    total += 10 + 1 + (unsigned long)nreg * 16;
    for (k = 1; k <= NSLOT; ++k)
        if (slots[k].len)
            total += 10 + SMPL_HEAD + (unsigned long)slots[k].len;
    total += 10 + 1 + NT * TRK_LEN;
    total += 10 + ilen;
    total += 10 + plen;
    total += 10;
    fn = 0;
    out("VCS\x1A\x01\x04\x10\x00", 8);     /* (1.4, V660: the PSG's sounds) */
    out(&total, 4);
    out("\0\0\0\0", 4);
    /* SONG */
    chunk("SONG", SONG_LEN1);
    {
        char tt[40];
        memset(tt, 0, 40);
        strncpy(tt, song.title, 40);
        outc(tt, 40);
    }
    put16(song.bpm * 100);
    put8(song.beats);
    put8(4);
    put16(PPQ);
    put8(0);
    put8(0);
    put32(song.lstart);
    put32(song.lend ? song.lend : len);  /* (1.2: the cycle's end, then the song's) */
    put32(len);
    put8(song.loop);
    put8(song.key);
    put8(song.master);
    put8(song.swing);
    put8(0);
    chunk_end();
    /* TRKS */
    chunk("TRKS", 1 + NT * TRK_LEN);
    put8(NT);
    for (t = 0; t < NT; ++t) {
        struct track *r = trk + t;
        put8(t);
        for (k = 0; k < 12; ++k)
            put8(k < strlen(r->name) ? r->name[k] : 0);
        put8(r->kind);
        put8(t);                        /* (its instrument's id) */
        put8(r->vol);
        put8(r->pan);
        put8(r->mute);
        put8(r->solo);
        put8(r->colour);
        put8(0);                        /* (polyphony: no cap) */
        put8(r->kind == 1 ? 2 : 0);     /* (FM channels kept) */
        put16(t);                       /* (its first clip) */
        put8(r->bright);                /* (1.1: Tone, V221) */
        put8(r->attack);
        put8(r->release);
        put8(r->vib);
        put8(r->octave);
        put8(r->flat);
        put8(r->custom == 2 ? 2 : 0);
        put8(r->kind == 2 ? r->slot : r->custom == 2 ? r->prog : 0);   /* (1.2: the GM program it is like: its picture; V243: a sample track's slot) */
    }
    chunk_end();
    /* INST */
    chunk("INST", ilen);
    put8(NT);
    for (t = 0; t < NT; ++t) {
        put8(t);
        put8(trk[t].kind);              /* backend: 0 FM, 1 FM drum kit, 2 a sample slot (V243: no data), 3 the PSG (V660) */
        if (trk[t].kind == 2)
            strcpy(gm, "Sample");
        else if (trk[t].kind == 1)
            strcpy(gm, "GM drum kit");
        else if (trk[t].custom || trk[t].kind == K_PSG)
            strcpy(gm, trk[t].pname);
        else {
            gm_prog = trk[t].prog;
            far_bank = trk_bank;
            far_call(gm_name);
        }
        for (k = 0; k < 16; ++k)
            put8(k < strlen(gm) ? gm[k] : 0);
        put8(trk[t].kind == K_PSG ? trk[t].prog : trk[t].kind || trk[t].custom == 2 ? 0xFF : trk[t].prog);
        if (trk[t].kind == 2)
            put16(0);
        else if (trk[t].kind == K_PSG) {  /* (its preset's base: wave, width, attack, decay, sustain, release) */
            unsigned char d[6];
            put16(6);
            pre_peek(d, PSG_BASE(t), 6);
            outc(d, 6);
        } else if (trk[t].kind) {
            put16(KIT_LEN);
            for (i = 0; i < KIT_LEN; i += 28) {
                unsigned char d[28];
                pre_peek(d, 0x1000 + i, 28);
                outc(d, 28);
            }
        } else {
            put16(26);
            {
                unsigned char d[26];        /* (the patch under Tone's offsets, V221) */
                pre_peek(d, trk[t].custom ? CUSTOM_PATCH(t) : 26 * trk[t].prog, 26);
                outc(d, 26);
            }
        }
    }
    chunk_end();
    /* PATT */
    chunk("PATT", plen);
    put8(NT);
    for (t = 0; t < NT; ++t) {
        n = mdl_count(t);
        put8(t);
        put8('P');
        put8('1');
        zeros(10);
        put16(len);
        put16(n);
        for (i = 0; i < n; i += 16) {
            unsigned char m = n - i > 16 ? 16 : (unsigned char)(n - i), j;
            unsigned char d[128];
            flush();
            mdl_out(t, i, m);           /* (into fbuf: copied out first) */
            memcpy(d, fbuf, m * 8);
            for (j = 0; j < m; ++j)
                d[j * 8 + 6] &= ~(NF_SEL | NF_REC);    /* (V251: a take's mark not saved) */
            outc(d, m * 8);
        }
    }
    chunk_end();
    /* (CLIP: not written since V255; 1.2 readers skip it) */
    /* DROW (1.1, V222): the kit's rows */
    chunk("DROW", 1 + ndrows * DROW_LEN);
    put8(ndrows);
    for (k = 0; k < ndrows; ++k) {
        put8(drows[k].smp ? 0x80 | drows[k].smp : drows[k].note);  /* (the source: a drum note; $80 + a sample slot, V224) */
        put8(drows[k].vol);
        zeros(2);                       /* (pan, pitch: later) */
        put8(drows[k].steps);           /* (1.3, V229: its own length, its choke group) */
        put8(drows[k].choke);
        put8(drows[k].mute | drows[k].solo << 1);
        put8(drows[k].note);            /* (its note in the track) */
    }
    chunk_end();
    /* SECT (1.1, V223): the arrangement's sections, for the regions' names */
    chunk("SECT", 1 + song.nsect * SECT_LEN);
    put8(song.nsect);
    for (k = 0; k < song.nsect; ++k) {
        unsigned char g[12];
        cr_a = k;
        far_bank = reg_bank;
        far_call(reg_sect_get);
        memcpy(g, rgbuf, 12);
        outc(g, 12);
    }
    chunk_end();
    /* REGN (1.2, V226): the regions: track, start, length, link, name[10] */
    chunk("REGN", 1 + nreg * 16);
    put8(nreg);
    for (k = 0; k < 64; ++k) {
        cr_a = k;
        far_bank = reg_bank;
        far_call(reg_get);
        if (rgbuf[0] != 0xFF) {
            unsigned char g[16];
            memcpy(g, rgbuf, 16);
            outc(g, 16);
        }
    }
    chunk_end();
    /* SMPL (1.1, V224): each slot with a sound */
    for (k = 1; k <= NSLOT; ++k) {
        struct sslot *q = slots + k;
        if (!q->len)
            continue;
        chunk("SMPL", SMPL_HEAD + (unsigned long)q->len);
        put8(k);
        put8(q->mode);
        put8(32);                       /* (AUDIO_RATE: 12,207 Hz) */
        put8(q->root);
        put8(0);                        /* (fine) */
        put8(q->vol);
        put16(0);                       /* (fade) */
        put16(q->ts);
        put8(0);
        put16(q->te);
        put8(0);
        put16(0);                       /* (the loop: the trimmed part whole) */
        put8(0);
        put16(q->te);
        put8(0);
        {
            char nm[32];
            memset(nm, 0, 32);
            strcpy(nm, q->name);
            outc(nm, 32);
        }
        put16(q->len);
        put8(0);
        for (i = 0; i < q->len; i += 64) {
            unsigned char m = q->len - i > 64 ? 64 : (unsigned char)(q->len - i), d[64];
            pool_get(q->page, i, smp_ob, m);
            memcpy(d, smp_ob, m);
            outc(d, m);
        }
        chunk_end();
    }
    chunk("END_", 0);
    chunk_end();
    flush();
}


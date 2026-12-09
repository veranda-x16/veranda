/* Veranda PDF: encrypted PDFs with an empty user password (overlay 11 on
   the X16; DECISIONS V591, V592). The standard security handler:

     c_open    the /Encrypt dictionary (kobj): /Filter /Standard, /V 1, 2
               or 4, /R 2-4, /Length, /O, /U, /P, /EncryptMetadata, the
               crypt filters of /CF (/CFM /V2 or /AESV2) that /StmF and
               /StrF name (/Identity: not encrypted); the file's key from
               the empty password (MD5: PDF's algorithm 2, 50 rounds more
               from R3 on), checked against /U (algorithms 4 and 5). A
               password that is not empty: DE_ENCRYPT; AES-256 (/V 5, R5,
               R6) or another handler: DE_CRYPT.
     c_begin   a stream's key (algorithm 1: the file's key, the object's
               number and generation, "sAlT" for AES), its cipher made
     c_dec     its bytes (cbuf, cn) decrypted in place: RC4, or AES-128 in
               CBC mode (the first 16 bytes the IV; the last block held
               back until the stream ends, its padding taken off then)
     c_str     a string (cbuf, cn) of object kobj, kgen decrypted in place

   The arguments in main RAM (kobj, kgen, cbuf, cn, clast), so that the
   other overlays call these through plat.c's door; cfid, the trailer's
   first /ID string (cfid[0] its length), is copied here by doc.c.

   MD5 (RFC 1321), RC4 and AES-128 (FIPS-197, the inverse cipher) are
   written here from their descriptions.

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"

#ifndef PDF_HOST
#pragma code-name ("OVERLAY11")
#pragma rodata-name ("OVL11RO")
#pragma bss-name ("OVL11BSS")
#pragma static-locals (on)
#endif

void tok_reset(void);

u8 cfid[33];                            /* the first /ID string: its length, its bytes */

static u8 fkey[16], fkl;                /* the file's key, its length (5-16) */
static u8 okey[16], okl;                /* an object's */
static u8 V, R, emeta, bad, nf;
static u16 klen;                        /* /Length: bits */
static s32 P;
static u8 O[32], U[32];
static char fnm[2][16];                 /* the crypt filters (/CF): their names, methods */
static u8 fmeth[2];
static char stmf[16], strf[16];
static u8 sb[64];                       /* a string read (tsp) */

/*---------------------------------------------------------------
  MD5, RC4, AES-128: the inner loops are crypta.s's on the X16 (the
  same in C here for the PC)
 ---------------------------------------------------------------*/
u8 md_st[16], md_mb[64];                /* MD5's state (A B C D), its block */
u8 *rc_p;                               /* RC4: the bytes, its state */
u8 rc_S[256], rc_i, rc_j;
u8 isbox[256], xt[256];                 /* AES: the inverse S-box; x times 2 in GF(2^8) */
u8 rk[176];                             /*   the round keys */
u8 iv[16];                              /*   CBC's block before */

#ifdef PDF_HOST
static const u32 K[64] = {
    0xd76aa478UL, 0xe8c7b756UL, 0x242070dbUL, 0xc1bdceeeUL, 0xf57c0fafUL, 0x4787c62aUL, 0xa8304613UL, 0xfd469501UL,
    0x698098d8UL, 0x8b44f7afUL, 0xffff5bb1UL, 0x895cd7beUL, 0x6b901122UL, 0xfd987193UL, 0xa679438eUL, 0x49b40821UL,
    0xf61e2562UL, 0xc040b340UL, 0x265e5a51UL, 0xe9b6c7aaUL, 0xd62f105dUL, 0x02441453UL, 0xd8a1e681UL, 0xe7d3fbc8UL,
    0x21e1cde6UL, 0xc33707d6UL, 0xf4d50d87UL, 0x455a14edUL, 0xa9e3e905UL, 0xfcefa3f8UL, 0x676f02d9UL, 0x8d2a4c8aUL,
    0xfffa3942UL, 0x8771f681UL, 0x6d9d6122UL, 0xfde5380cUL, 0xa4beea44UL, 0x4bdecfa9UL, 0xf6bb4b60UL, 0xbebfbc70UL,
    0x289b7ec6UL, 0xeaa127faUL, 0xd4ef3085UL, 0x04881d05UL, 0xd9d4d039UL, 0xe6db99e5UL, 0x1fa27cf8UL, 0xc4ac5665UL,
    0xf4292244UL, 0x432aff97UL, 0xab9423a7UL, 0xfc93a039UL, 0x655b59c3UL, 0x8f0ccc92UL, 0xffeff47dUL, 0x85845dd1UL,
    0x6fa87e4fUL, 0xfe2ce6e0UL, 0xa3014314UL, 0x4e0811a1UL, 0xf7537e82UL, 0xbd3af235UL, 0x2ad7d2bbUL, 0xeb86d391UL
};
static const u8 SH[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };

static u32 wd(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static void md5_block(void)
{
    u32 v[4], a, b, c, d, f;
    u8 i, g, s;
    for (i = 0; i < 4; ++i)
        v[i] = wd(md_st + 4 * i);
    a = v[0], b = v[1], c = v[2], d = v[3];
    for (i = 0; i < 64; ++i) {
        switch (i >> 4) {
        case 0: f = d ^ (b & (c ^ d)); g = i; break;
        case 1: f = c ^ (d & (b ^ c)); g = (5 * i + 1) & 15; break;
        case 2: f = b ^ c ^ d; g = (3 * i + 5) & 15; break;
        default: f = c ^ (b | ~d); g = (7 * i) & 15;
        }
        f += a + K[i] + wd(md_mb + 4 * g);
        s = SH[(i >> 4) << 2 | (i & 3)];
        a = d;
        d = c;
        c = b;
        b += f << s | f >> (32 - s);
    }
    v[0] += a, v[1] += b, v[2] += c, v[3] += d;
    for (i = 0; i < 16; ++i)
        md_st[i] = (u8)(v[i >> 2] >> ((i & 3) << 3));
}

static void rc4(u8 n)
{
    u8 t, *b = rc_p;
    while (n--) {
        t = rc_S[++rc_i];
        rc_j += t;
        rc_S[rc_i] = rc_S[rc_j];
        rc_S[rc_j] = t;
        *b++ ^= rc_S[(u8)(t + rc_S[rc_i])];
    }
}

static void aes_cbc(u8 *b)
{
    static const u8 perm[16] = { 0, 13, 10, 7, 4, 1, 14, 11, 8, 5, 2, 15, 12, 9, 6, 3 };
    u8 s[16], ct[16], u[16], r, i, c, x, y, t, a0, *p;
    memcpy(ct, b, 16);
    memcpy(s, b, 16);
    for (r = 10;; --r) {
        for (i = 0; i < 16; ++i)
            s[i] ^= rk[r * 16 + i];
        if (!r)
            break;
        if (r < 10)
            for (c = 0; c < 4; ++c) {
                p = s + 4 * c;
                x = xt[xt[p[0] ^ p[2]]];
                y = xt[xt[p[1] ^ p[3]]];
                p[0] ^= x, p[1] ^= y, p[2] ^= x, p[3] ^= y;
                a0 = p[0];
                t = p[0] ^ p[1] ^ p[2] ^ p[3];
                p[0] ^= t ^ xt[p[0] ^ p[1]];
                p[1] ^= t ^ xt[p[1] ^ p[2]];
                p[2] ^= t ^ xt[p[2] ^ p[3]];
                p[3] ^= t ^ xt[p[3] ^ a0];
            }
        for (i = 0; i < 16; ++i)
            u[i] = isbox[s[perm[i]]];
        memcpy(s, u, 16);
    }
    for (i = 0; i < 16; ++i)
        b[i] = s[i] ^ iv[i];
    memcpy(iv, ct, 16);
}
#else
void md5_block(void);
void FASTCALL rc4(u8 n);
void FASTCALL aes_cbc(u8 *b);
#endif

static u16 mlen;
static u8 mbn;
#define dig md_st                       /* (the digest: the state's bytes) */

static void md5_init(void)
{
    static const u8 init[16] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
                                 0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10 };
    memcpy(md_st, init, 16);
    mbn = 0;
    mlen = 0;
}

static void FASTCALL md5_add(const u8 *p, u8 n)
{
    mlen += n;
    while (n--) {
        md_mb[mbn++] = *p++;
        if (mbn == 64) {
            md5_block();
            mbn = 0;
        }
    }
}

static void md5_end(void)
{
    md_mb[mbn++] = 0x80;
    if (mbn > 56) {
        memset(md_mb + mbn, 0, 64 - mbn);
        md5_block();
        mbn = 0;
    }
    memset(md_mb + mbn, 0, 64 - mbn);
    md_mb[56] = (u8)(mlen << 3);
    md_mb[57] = (u8)(mlen >> 5);
    md_mb[58] = (u8)(mlen >> 13);
    md5_block();
}

static void FASTCALL rc4_init(const u8 *k, u8 n)
{
    u8 i = 0, j = 0, t, m = 0;
    do
        rc_S[i] = i;
    while (++i);
    do {
        t = rc_S[i];
        j += t + k[m];
        if (++m == n)
            m = 0;
        rc_S[i] = rc_S[j];
        rc_S[j] = t;
    } while (++i);
    rc_i = rc_j = 0;
}

static void FASTCALL rc4b(u8 *b, u8 n)
{
    rc_p = b;
    rc4(n);
}

static const u8 sbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16
};
static u8 aon;                          /* (isbox and xt made) */

/* the round keys of k (16 bytes) */
static void FASTCALL aes_key(const u8 *k)
{
    u8 i, rc = 1, *p;
    if (!aon) {
        i = 0;
        do {
            isbox[sbox[i]] = i;
            xt[i] = i & 0x80 ? (u8)(i << 1) ^ 0x1B : (u8)(i << 1);
        } while (++i);
        aon = 1;
    }
    memcpy(rk, k, 16);
    for (i = 16; i < 176; i += 4) {
        p = rk + i;
        if (!(i & 15)) {
            p[0] = p[-16] ^ sbox[p[-3]] ^ rc;
            p[1] = p[-15] ^ sbox[p[-2]];
            p[2] = p[-14] ^ sbox[p[-1]];
            p[3] = p[-13] ^ sbox[p[-4]];
            rc = xt[rc];
        } else {
            p[0] = p[-16] ^ p[-4];
            p[1] = p[-15] ^ p[-3];
            p[2] = p[-14] ^ p[-2];
            p[3] = p[-13] ^ p[-1];
        }
    }
}

/*---------------------------------------------------------------
  the keys
 ---------------------------------------------------------------*/
static const u8 pad[32] = {
    0x28, 0xBF, 0x4E, 0x5E, 0x4E, 0x75, 0x8A, 0x41, 0x64, 0x00, 0x4E, 0x56, 0xFF, 0xFA, 0x01, 0x08,
    0x2E, 0x2E, 0x00, 0xB6, 0xD0, 0x68, 0x3E, 0x80, 0x2F, 0x0C, 0xA9, 0xFE, 0x64, 0x53, 0x69, 0x7A
};
static const u8 salt[4] = { 's', 'A', 'l', 'T' };

/* object kobj's key (algorithm 1) for method m */
static void FASTCALL objkey(u8 m)
{
    u8 b[5];
    md5_init();
    md5_add(fkey, fkl);
    b[0] = (u8)kobj;
    b[1] = kobj >> 8;
    b[2] = 0;
    b[3] = (u8)kgen;
    b[4] = kgen >> 8;
    md5_add(b, 5);
    if (m == 2)
        md5_add(salt, 4);
    md5_end();
    memcpy(okey, dig, 16);
    okl = fkl + 5 > 16 ? 16 : fkl + 5;
}

static void ev_enc(void)
{
    u8 i;
    if (wdep == 1) {
        if (key(1, "Filter") && ttype == T_NAME)
            bad |= strcmp(tname, "Standard") != 0;
        else if (ttype == T_NUM) {
            if (key(1, "V"))
                V = (u8)tnum;
            else if (key(1, "R"))
                R = (u8)tnum;
            else if (key(1, "Length"))
                klen = (u16)tnum;
            else if (key(1, "P"))
                P = tnum;
        } else if (ttype == T_STR) {
            i = tnum > 32 ? 32 : (u8)tnum;
            if (key(1, "O"))
                memcpy(O, sb, i);
            else if (key(1, "U"))
                memcpy(U, sb, i);
        } else if (key(1, "EncryptMetadata") && ttype == T_KW)
            emeta = strcmp(tname, "false") != 0;
        else if (ttype == T_NAME) {
            if (key(1, "StmF"))
                strcpy(stmf, tname);
            else if (key(1, "StrF"))
                strcpy(strf, tname);
        }
    } else if (wdep == 3 && key(1, "CF") && ttype == T_NAME && key(3, "CFM") && nf < 2) {
        strcpy(fnm[nf], keys[2]);
        fmeth[nf++] = !strcmp(tname, "V2") ? 1 : !strcmp(tname, "AESV2") ? 2 : !strcmp(tname, "None") ? 0 : 3;
    }
}

/* a crypt filter's method by its name (Identity: 0; not there: 3) */
static u8 FASTCALL meth(const char *n)
{
    u8 i;
    if (!strcmp(n, "Identity"))
        return 0;
    for (i = 0; i < nf; ++i)
        if (!strcmp(fnm[i], n))
            return fmeth[i];
    return 3;
}

u8 cstm = 0, cstr = 0;                  /* (main RAM: with a value) the streams', the strings' method: 1 RC4, 2 AES */

u8 c_open(void)
{
    u8 i, n;
    V = R = bad = nf = 0;
    emeta = 1;
    klen = 40;
    P = 0;
    memset(O, 0, 32);
    memset(U, 0, 32);
    strcpy(stmf, "Identity");
    strcpy(strf, "Identity");
    tsp = sb;
    tsmax = 63;
    evh = ev_enc;
    n = scan(kobj);
    tsp = (u8 *)tname;
    tsmax = 31;
    if (!n || bad || V == 3 || V >= 5 || R >= 5 || R < 2)
        return DE_CRYPT;
    if (V == 4) {
        cstm = meth(stmf);
        cstr = meth(strf);
        if (cstm > 2 || cstr > 2)
            return DE_CRYPT;
        klen = 128;                     /* (V 4: a key of 16 bytes) */
    } else
        cstm = cstr = 1;
    fkl = R == 2 ? 5 : klen >= 40 && klen <= 128 ? klen >> 3 : 16;
    /* the key (algorithm 2): the padded empty password, O, P, the ID */
    md5_init();
    md5_add(pad, 32);
    md5_add(O, 32);
    sb[0] = (u8)P;
    sb[1] = (u8)(P >> 8);
    sb[2] = (u8)(P >> 16);
    sb[3] = (u8)(P >> 24);
    md5_add(sb, 4);
    md5_add(cfid + 1, cfid[0]);
    if (R >= 4 && !emeta) {
        memset(sb, 0xFF, 4);
        md5_add(sb, 4);
    }
    md5_end();
    if (R >= 3)
        for (i = 0; i < 50; ++i) {
            busy();
            memcpy(okey, dig, fkl);
            md5_init();
            md5_add(okey, fkl);
            md5_end();
        }
    memcpy(fkey, dig, fkl);
    /* the empty password is the user's? (algorithms 4, 5) */
    if (R == 2) {
        memcpy(sb, pad, 32);
        rc4_init(fkey, fkl);
        rc4b(sb, 32);
        n = 32;
    } else {
        md5_init();
        md5_add(pad, 32);
        md5_add(cfid + 1, cfid[0]);
        md5_end();
        memcpy(sb, dig, 16);
        for (i = 0; i < 20; ++i) {
            for (n = 0; n < fkl; ++n)
                okey[n] = fkey[n] ^ i;
            rc4_init(okey, fkl);
            rc4b(sb, 16);
        }
        n = 16;
    }
    if (memcmp(sb, U, n)) {
        cstm = cstr = 0;
        return DE_ENCRYPT;
    }
    return 0;
}

/*---------------------------------------------------------------
  a stream's bytes; a string
 ---------------------------------------------------------------*/
u16 kobj = 0, kgen = 0;                 /* (main RAM: the object to decrypt) */
u8 *cbuf = 0;
u8 cn = 0, clast = 0;
static u8 smode, ivn, hh;
static u8 held[16], ct[16];

u8 c_begin(void)
{
    smode = cstm;
    objkey(smode);
    if (smode == 1)
        rc4_init(okey, okl);
    else
        aes_key(okey);
    ivn = hh = 0;
    return 0;
}

/* blocks n x 16 at b decrypted in place (CBC: iv the block before) */
static void FASTCALL cbc(u8 *b, u8 n)
{
    for (; n; --n, b += 16)
        aes_cbc(b);
}

/* cn bytes at cbuf in place -> the bytes out (AES: up to 15 more than
   came in at the stream's end, clast) */
u8 c_dec(void)
{
    u8 *b = cbuf, *p = cbuf, k = cn, t, out;
    if (smode == 1) {
        rc4b(b, k);
        return k;
    }
    if (ivn < 16) {                     /* the IV first */
        t = 16 - ivn < k ? 16 - ivn : k;
        memcpy(iv + ivn, p, t);
        ivn += t;
        p += t;
        k -= t;
    }
    k &= 0xF0;
    out = 0;
    if (k) {
        cbc(p, k >> 4);
        memcpy(ct, p + k - 16, 16);     /* (the last block: held back) */
        if (hh) {
            memmove(b + 16, p, k - 16);
            memcpy(b, held, 16);
            out = k;
        } else {
            memmove(b, p, k - 16);
            out = k - 16;
        }
        memcpy(held, ct, 16);
        hh = 1;
    }
    if (clast && hh) {                  /* the end: the held block without its padding */
        t = held[15];
        if (t && t <= 16) {
            memcpy(b + out, held, 16 - t);
            out += 16 - t;
        }
        hh = 0;
    }
    return out;
}

/* a string: cn bytes at cbuf -> its length (kobj, kgen) */
u8 c_str(void)
{
    u8 n = cn, t;
    if (!cstr || kgen == 0xFFFF)
        return n;
    objkey(cstr);
    if (cstr == 1) {
        rc4_init(okey, okl);
        rc4b(cbuf, n);
        return n;
    }
    if (n < 32)
        return 0;
    aes_key(okey);
    memcpy(iv, cbuf, 16);
    n = (n - 16) & 0xF0;
    cbc(cbuf + 16, n >> 4);
    t = cbuf[15 + n];
    if (t && t <= 16)
        n -= t;
    memmove(cbuf, cbuf + 16, n);
    return n;
}

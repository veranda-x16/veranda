/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300): gzip (RFC 1952), a member's header and trailer around
   inflate.s (the deflate stream between them) and crc32.s (the trailer's
   CRC-32), for Veranda Web's pages (Content-Encoding: gzip) and .gz files.

     gz_start()            a new member
     gz_head(b, n)         the header from n bytes of b, as they come (a
                           packet at a time): the bytes it took; gz_state
                           GZ_HEAD (more wanted), GZ_BODY (done: the rest
                           of b is the deflate stream), GZ_BAD (not gzip,
                           a method other than deflate, a flag not known)
     gz_trail(t, crc, n)   the 8 bytes after the stream against the
                           output's CRC-32 (crc_end) and size: 0 good, 1
                           not

   The header's parts: ID1 ID2 CM FLG, MTIME, XFL, OS; FEXTRA (its length,
   its bytes), FNAME and FCOMMENT (to their zero), FHCRC (2 bytes, not
   checked). The program gives inflate (z_start) the stream's size: the
   member's less the header's and 8.

   MIT licence (see LICENSE). */
#include "picconf.h"
#include "pixsink.h"

unsigned char gz_state;
static unsigned char gstep, gflg;       /* the header's part, its flags */
static unsigned int gcount;             /* the part's bytes to go */
static unsigned char glo;               /* XLEN's low byte */

#define S_FIXED   0                     /* the first 10 bytes */
#define S_XLEN    1
#define S_EXTRA   2
#define S_NAME    3
#define S_COMMENT 4
#define S_HCRC    5

void gz_start(void)
{
    gz_state = GZ_HEAD;
    gstep = S_FIXED;
    gcount = 0;
}

/* the parts after the flags' next one from step s on */
static void __fastcall__ part(unsigned char s)
{
    for (;; ++s) {
        if (s == S_XLEN && (gflg & 4)) {
            gcount = 0;
            break;
        }
        if (s == S_NAME && (gflg & 8))
            break;
        if (s == S_COMMENT && (gflg & 16))
            break;
        if (s == S_HCRC && (gflg & 2)) {
            gcount = 0;
            break;
        }
        if (s > S_HCRC) {
            gz_state = GZ_BODY;
            break;
        }
    }
    gstep = s;
}

unsigned int __fastcall__ gz_head(const unsigned char *b, unsigned int n)
{
    unsigned int i;
    unsigned char c;
    for (i = 0; i < n && gz_state == GZ_HEAD; ++i) {
        c = b[i];
        switch (gstep) {
        case S_FIXED:
            if ((gcount == 0 && c != 0x1F) || (gcount == 1 && c != 0x8B) || (gcount == 2 && c != 8)
                || (gcount == 3 && (c & 0xE0))) {
                gz_state = GZ_BAD;
                return i;
            }
            if (gcount == 3)
                gflg = c;
            if (++gcount == 10)
                part(S_XLEN);
            break;
        case S_XLEN:
            if (!gcount) {
                glo = c;
                gcount = 1;
                break;
            }
            gcount = ((unsigned int)c << 8) | glo;
            if (gcount)
                gstep = S_EXTRA;
            else
                part(S_NAME);
            break;
        case S_EXTRA:
            if (!--gcount)
                part(S_NAME);
            break;
        case S_NAME:
        case S_COMMENT:
            if (!c)
                part(gstep + 1);
            break;
        case S_HCRC:
            if (++gcount == 2)
                part(S_HCRC + 1);
            break;
        }
    }
    return i;
}

unsigned char __fastcall__ gz_trail(const unsigned char *t, unsigned long crc, unsigned long size)
{
    unsigned char k;
    for (k = 0; k < 4; ++k)
        if (t[k] != ((unsigned char *)&crc)[k] || t[k + 4] != ((unsigned char *)&size)[k])
            return 1;
    return 0;
}

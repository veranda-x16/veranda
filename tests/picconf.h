/* The SDK's shared picture decoders (sdk/lib/pic; DECISIONS V192, V300)
   on the X16's own runtime (cc65's cx16 target, no Veranda): their
   picconf.h for tests/jpeg_bench.c (gate gemini) and tests/picdec.c (gate
   picdec). The file through stdio (pic_f), no slices, no overlays.
   MIT licence (see LICENSE). */
#ifndef PICCONF_H
#define PICCONF_H
#ifndef JPEG_BENCH
/* (picdec: letters as ASCII, not cc65's PETSCII for the cx16: png.c's
   "IDAT", gif.c's "GIF", bmp.c's "BM", the console's lines) */
#pragma charmap (0x41, 0x41)
#pragma charmap (0x42, 0x42)
#pragma charmap (0x43, 0x43)
#pragma charmap (0x44, 0x44)
#pragma charmap (0x45, 0x45)
#pragma charmap (0x46, 0x46)
#pragma charmap (0x47, 0x47)
#pragma charmap (0x48, 0x48)
#pragma charmap (0x49, 0x49)
#pragma charmap (0x4A, 0x4A)
#pragma charmap (0x4B, 0x4B)
#pragma charmap (0x4C, 0x4C)
#pragma charmap (0x4D, 0x4D)
#pragma charmap (0x4E, 0x4E)
#pragma charmap (0x4F, 0x4F)
#pragma charmap (0x50, 0x50)
#pragma charmap (0x51, 0x51)
#pragma charmap (0x52, 0x52)
#pragma charmap (0x53, 0x53)
#pragma charmap (0x54, 0x54)
#pragma charmap (0x55, 0x55)
#pragma charmap (0x56, 0x56)
#pragma charmap (0x57, 0x57)
#pragma charmap (0x58, 0x58)
#pragma charmap (0x59, 0x59)
#pragma charmap (0x5A, 0x5A)
#pragma charmap (0x61, 0x61)
#pragma charmap (0x62, 0x62)
#pragma charmap (0x63, 0x63)
#pragma charmap (0x64, 0x64)
#pragma charmap (0x65, 0x65)
#pragma charmap (0x66, 0x66)
#pragma charmap (0x67, 0x67)
#pragma charmap (0x68, 0x68)
#pragma charmap (0x69, 0x69)
#pragma charmap (0x6A, 0x6A)
#pragma charmap (0x6B, 0x6B)
#pragma charmap (0x6C, 0x6C)
#pragma charmap (0x6D, 0x6D)
#pragma charmap (0x6E, 0x6E)
#pragma charmap (0x6F, 0x6F)
#pragma charmap (0x70, 0x70)
#pragma charmap (0x71, 0x71)
#pragma charmap (0x72, 0x72)
#pragma charmap (0x73, 0x73)
#pragma charmap (0x74, 0x74)
#pragma charmap (0x75, 0x75)
#pragma charmap (0x76, 0x76)
#pragma charmap (0x77, 0x77)
#pragma charmap (0x78, 0x78)
#pragma charmap (0x79, 0x79)
#pragma charmap (0x7A, 0x7A)
#endif
#include <stdio.h>
#include <string.h>
extern unsigned char ln[256];
extern FILE *pic_f;
#define PIC_READ(n) ((unsigned int)fread(ln, 1, (n), pic_f))
#define PIC_NOW() 0
#define PIC_TOJ(d, s, n) memcpy((d), (s), (n))
#define PIC_FSBANK(n) (1 + (n))         /* (bmp.c's frame store: banks 1-100) */
#define PIC_FSBANKS 100
#define PIC_LZWBANK 103                 /* (giflzw.s: banks 103 and 104) */
/* (V323) PNG's inflate (inflate.s, its tables in bank 101), its output in ln */
extern unsigned int pic_zn;
void __fastcall__ z_start(unsigned long zsize);
void __fastcall__ z_feed(const unsigned char *b, unsigned int n);
unsigned char z_run(void);
extern unsigned int zcount;
#define PIC_ZSTART() (*(volatile unsigned char *)0 = 101, z_start(0xFFFFFFFFUL))
#define PIC_ZFEED(b, n) (*(volatile unsigned char *)0 = 101, z_feed((b), (n)))
#define PIC_ZRUN() pd_zrun()
unsigned char pd_zrun(void);
#endif

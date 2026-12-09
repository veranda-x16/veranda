/* Veranda Pictures (DECISIONS V310): the shared decoders' configuration
   (the SDK's src/pic, pixsink.h): the file through FRead into ln, the RLE
   row and giflzw.s's tables in the banks lbank and lbank + 1, a row hook
   for the progress and Esc; (V324) JPEG's tables between its overlays by
   BankCopy, PNG's inflate in an overlay of its own.
   MIT licence (see LICENSE). */
#ifndef PICCONF_H
#define PICCONF_H
#include <veranda.h>
extern unsigned char ln[256];
extern unsigned char pic_fh, lbank;
unsigned char pic_hook(void);
#define PIC_READ(n) FRead(pic_fh, ln, (n))
#define PIC_READBIG 1536               /* (V320: bmp.c's buffer, in its overlay) */
#define PIC_READTO(b, n) FRead(pic_fh, (b), (n))
#define PIC_NOW() frames                /* (V324: png_step's slices) */
extern volatile unsigned int frames;
/* (V324) JPEG: jpghdr.c (overlay 5) writes jpegcore.s's tables (overlay 6) */
extern unsigned char ov5bank, ov6bank, ov9bank;
#define PIC_TOJ(d, s, n) BankCopy((void *)(s), (void *)(d), (n), ov5bank, ov6bank)
/* (V324) PNG: inflate.s in overlay 9, its output in ln (main.c's) */
extern unsigned int pic_zn;
void pic_zstart(void);
void __fastcall__ pic_zfeed(const unsigned char *b, unsigned int n);
unsigned char pic_zrun(void);
#define PIC_ZSTART() pic_zstart()
#define PIC_ZFEED(b, n) pic_zfeed((b), (n))
#define PIC_ZRUN() pic_zrun()
#define PIC_FSBANK(n) (lbank + (n))
#define PIC_FSBANKS 2
#define PIC_LZWBANK lbank
#define PIC_ROWHOOK() pic_hook()
#define PIC_GIFOVL 1                    /* (V324: gif.c in overlay 4; its palette pics.s's pr8, pg8, pb8) */
#endif

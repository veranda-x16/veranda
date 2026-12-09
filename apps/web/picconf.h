/* Veranda Web: the SDK's shared decoders' configuration (src/pic,
   DECISIONS V300; pixsink.h). gzip.c and inflate.s read nothing through
   it. Stage W4 (V390-V393): the pictures' file WEB.PIC (pic.c's pic_fh)
   through main RAM's ln; png_step's and jstep's slices by vrser's frame
   counter; jpghdr.c (overlay 14) writes jpegcore.s's tables (15) by
   BankCopy; PNG's inflate is overlay 3's (main.c's pic_z*: its output in
   ln, iobuf.s); gif.c in overlay 12 with its palette there (pic.c's) and
   giflzw.s's tables in VRAM (GIF_VRAM), so no RAM bank. MIT licence (see
   LICENSE). */
#ifndef PICCONF_H
#define PICCONF_H
#include <veranda.h>
#include <vrser.h>
extern unsigned char ln[256];
extern unsigned char pic_fh;
#define PIC_READ(n) FRead(pic_fh, ln, (n))
#define PIC_NOW() ser_frames
extern unsigned char bOv14, bOv15;
#define PIC_TOJ(d, s, n) BankCopy((void *)(s), (void *)(d), (n), bOv14, bOv15)
extern unsigned int pic_zn;
void pic_zstart(void);
void __fastcall__ pic_zfeed(const unsigned char *b, unsigned int n);
unsigned char pic_zrun(void);
#define PIC_ZSTART() pic_zstart()
#define PIC_ZFEED(b, n) pic_zfeed((b), (n))
#define PIC_ZRUN() pic_zrun()
#define PIC_LZWBANK 0
#define PIC_GIFOVL 1
#endif

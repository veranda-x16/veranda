/* Veranda's shared picture decoders (sdk/lib/pic, installed as the SDK's
   src/pic; DECISIONS V300): the interface.

   The decoders are sources a program compiles into overlays of its own
   (as vrwin.c is), each with the sink it links beside it. A decoder reads
   its file through the program's picconf.h and hands each output pixel to
   the sink, a row at a time, already scaled to the size the program asked
   for (pow_ x poh):

     across   a box filter: an output pixel is the mean of the input pixels
              that end in it, (sum + n / 2) / n (pow_ / pw by a running
              sum: a pixel shown again when the picture is made larger)
     down     the nearest row: an input row is shown 0, 1, 2 ... times
              (poh / ph by a running sum)

   The sink's three calls, for a shown row only:

     rowgo    a shown row starts (the sink's x to 0)
     px       its next pixel, left to right: red, green, blue (0-255) and,
              for a palette of 16 colours or fewer (PM_DIRECT), the index
     row      the row is done; called once for each output row it is (twice
              when shown twice, the pixels the same)

   PNG (pngcore.s) and JPEG (jpegcore.s) call them in assembly, by fixed
   names, the pixel in the decoder's own bytes:

     PNG    _png_rowgo, _png_px, _png_row; the pixel png_r, png_g, png_b,
            png_i; _oy the output row (pngcore.s counts it after each
            _png_row); png_zq, png_zt, png_zv zero page the sink may use
            (2 bytes each), png_mul8 (a * x -> png_zv) and png_div255
            (png_zt / 255 -> a) its helpers
     JPEG   _jpg_rowgo, _jpg_px, _jpg_row; the pixel jpg_r, jpg_g, jpg_b
            (zero page); _joy the output row (counted after each _jpg_row);
            jpg_zc, jpg_zv, jpg_zd (2 bytes each), jpg_zt, jpg_zn (1)
            zero page the sink may use

   A PM_GRAY picture's px has red only right (green and blue are the last
   input pixel's); PM_DIRECT's the index and the last input pixel's
   colour (no mean: indices are not averaged). _rowgo and _px must leave
   VERA's ports, ADDRSEL and DCSEL as they were (the decoders read their
   work area through them while a row goes out); _row may use port 0 (the
   decoders set the ports again after it). A, X and Y need not be kept.

   GIF and BMP (gif.c with giflzw.s, bmp.c) scale through picscale.c and
   picscale.s, which call the sink: ps_rowgo(), ps_px() with ps_r, ps_g,
   ps_b, ps_row() with ps_oy the output row it is (V310: the rows may come
   in any order: an interlaced GIF's, a bottom-up BMP's). ps_px must not
   change ps_r, ps_g, ps_b.

   The work area: PIC_WORK, PIC_WORKSZ bytes of VRAM (pixsink.inc has the
   layout; the default $09600-$12BFF, the back screen). A program puts it
   elsewhere with -D PIC_WORK=... -D PIC_WORKSZ=... for the C files and
   --asm-define for the assembly, the same for all of them.

   picconf.h, the program's (on the include path before this):

     ln[256]           the file's bytes (main RAM)
     PIC_READ(n)       up to n bytes of the file into ln: the count (0 at
                       its end)
     PIC_NOW()         a frame counter (png_step's slices; 0 for none)
     PIC_TOJ(d, s, n)  n bytes from s (jpghdr.c's overlay) to d in
                       jpegcore.s's jsx (BankCopy between two overlays, or
                       memcpy)
     PIC_FSBANK(n),    (bmp.c's RLE) the frame store's n-th RAM bank, and
     PIC_FSBANKS       how many (picfs.h): a row of indices
     PIC_LZWBANK       (gif.c, V310) the first of two RAM banks for giflzw.s's
                       tables
     PIC_ROWHOOK()     (optional; gif.c, bmp.c) called after each input row:
                       nonzero stops the picture (PE_STOP)
     PIC_READBIG,      (optional; bmp.c, V320) the file read in blocks of
     PIC_READTO(b, n)  PIC_READBIG bytes into bmp.c's own buffer (its
                       segment's: an overlay's bank) through PIC_READTO, n
                       bytes into b: the count; else PIC_READ

   MIT licence (see LICENSE). */
#ifndef PIXSINK_H
#define PIXSINK_H

/* the work area (pixsink.inc) */
#ifndef PIC_WORK
#define PIC_WORK   0x09600UL
#endif
#ifndef PIC_WORKSZ
#define PIC_WORKSZ 0x9600u
#endif
#define PIC_CL     (PIC_WORK + PIC_WORKSZ - 768)
#define PIC_ROW    (PIC_WORK + 0x8000UL)
#define PNG_ROWMAX ((unsigned int)(PIC_CL - PIC_ROW))  /* (4,864: 1,216 pixels of RGBA) */
#define JPG_PLANES ((unsigned int)(PIC_CL - PIC_WORK)) /* (37,632) */
#define JPG_MAXW   (JPG_PLANES / 24)                    /* (1,568: a 4:2:0 MCU row's samples a column) */

/* the errors */
#define PE_NOTPNG    2          /* not this kind of file */
#define PE_DATA      3          /* damaged */
#define PE_INTERLACE 4          /* (PNG) interlaced (Adam7): refused */
#define PE_BIG       5          /* (PNG) a row of more than PNG_ROWMAX bytes, or 65,536 pixels;
                                   (JPEG) 12-bit, other samplings, wider than the planes */
#define PE_PROG      6          /* (JPEG) progressive or arithmetic-coded: refused */
#define PE_STOP      7          /* (GIF, BMP) PIC_ROWHOOK stopped it */

/* the colours' modes (pmode: the decoders set it, a sink may change it
   before the first step) */
#define PM_GRAY   0             /* grey (or a palette of greys): red alone */
#define PM_COLOUR 1             /* colour */
#define PM_DIRECT 2             /* (PNG) a palette of up to 16 colours: the index */

/* the picture (picvars.c: main RAM) */
extern unsigned int pw, ph, pow_, poh;  /* its size (decoded), the size shown */
extern unsigned char pdepth, pctype, pmode, perr;
extern unsigned int ppal[16];           /* (PNG, PM_DIRECT) its colours, VERA's 12 bits ($0RGB) */

#ifdef PIC_CROP
/* (V451) the output's window kept (picvars.c): rows outside it not made */
extern unsigned int pc_x, pc_y, pc_w, pc_h, pc_y1;
extern unsigned char pc_on;
#endif

/* PNG (png.c, pngcore.s) */
unsigned char png_open(void);           /* the header: 0, PE_*; pmode, ppal */
void png_start(void);                   /* (after pow_, poh are set) the decoder's start */
unsigned char __fastcall__ png_step(unsigned char frames);     /* about frames' worth: 0 more, 1 done, PE_* */

/* JPEG (jpghdr.c, jpegcore.s, jpeg.h) */
unsigned char jpg_open(void);           /* the header: 0, PE_* */
void jpg_start(void);                   /* (after pow_, poh are set) the size decoded (1/8 when it may), the planes */
void jinit(void);                       /* (jpegcore.s) the tables, the state */
unsigned char __fastcall__ jstep(unsigned char frames);        /* 0 more, 1 done, PE_* */

/* GIF (gif.c) and BMP (bmp.c): the first frame; through picscale.c */
unsigned char gif_open(void);           /* the header: 0, PE_* */
unsigned char gif_run(void);            /* the whole picture: 1 done, PE_* */
unsigned char bmp_open(void);
unsigned char bmp_run(void);

/* picscale.c: the C decoders' scaling */
extern unsigned char ps_r, ps_g, ps_b, ps_i;    /* the pixel, for ps_px */
#define PS_COLMAX 1024                   /* (picscale.s) a smaller picture's widest */
extern unsigned int ps_oy;              /* the output row ps_row is */
unsigned char ps_start(void);           /* a picture's start (pw, ph, pow_, poh set): 0, or PE_BIG (an
                                           output pixel of more than 255 input pixels across, a size
                                           over 32,767, more than twice) */
unsigned char __fastcall__ ps_at(unsigned int y);       /* input row y's output rows (0, 1, 2), ps_oy the first */
void __fastcall__ ps_in(unsigned char shown);   /* an input row starts: shown (ps_at's) or not */
void ps_put(void);                      /* (picscale.s) an input pixel (ps_r, ps_g, ps_b changed) */
void __fastcall__ ps_fill(unsigned int n);      /* (picscale.s) n input pixels of ps_r, ps_g, ps_b */
void ps_end(void);                      /* the input row's end: ps_row for each output row */
/* the sink's (the program's) */
void ps_rowgo(void);
void ps_px(void);
void ps_row(void);

/* inflate (inflate.s; INFL_OVL=n for overlay n): a raw deflate stream fed
   a packet at a time; the output into the program's iobuf (512 bytes) */
void __fastcall__ z_start(unsigned long zsize);
void __fastcall__ z_feed(const unsigned char *b, unsigned int n);
unsigned char z_run(void);              /* 0 more wanted, 1 iobuf full, 2 the end, 3 not deflate */
extern unsigned int zcount;             /* the bytes in iobuf */

/* CRC-32 (crc32.s, main RAM) */
extern unsigned long crcv;
extern unsigned char crcbank;           /* the table's RAM bank */
void crc_init(void);
void crc_start(void);
void __fastcall__ crc_add(const void *buf, unsigned int n);
unsigned long crc_end(void);

/* gzip (gzip.c): a member's header and trailer around inflate */
#define GZ_HEAD 0               /* more of the header wanted */
#define GZ_BODY 1               /* the header done: the deflate stream next */
#define GZ_BAD  2               /* not gzip (or a flag not known) */
extern unsigned char gz_state;
void gz_start(void);
unsigned int __fastcall__ gz_head(const unsigned char *b, unsigned int n);     /* the bytes of b it took */
unsigned char __fastcall__ gz_trail(const unsigned char *t, unsigned long crc, unsigned long size);   /* 0 good */

#endif

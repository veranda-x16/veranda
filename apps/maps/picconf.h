/* Veranda Maps (DECISIONS V443): the SDK's shared PNG decoder's
   configuration (pixsink.h): the tile's file (TILE.PNG) through main
   RAM's ln, the slices by the frame counter.
   MIT licence (see LICENSE). */
#ifndef PICCONF_H
#define PICCONF_H
#include <veranda.h>
extern unsigned char ln[256];
extern unsigned char pic_fh;
extern volatile unsigned int frames;
#define PIC_READ(n) FRead(pic_fh, ln, (n))
#define PIC_NOW() frames
#endif

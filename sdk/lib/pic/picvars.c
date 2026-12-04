/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300): the picture's numbers (pixsink.h), which the decoders
   in their overlays and the program read: compiled into main RAM (CODE,
   BSS: no segment options).
   MIT licence (see LICENSE). */
#include "pixsink.h"

unsigned int pw, ph, pow_, poh;
unsigned char pdepth, pctype, pmode, perr;
unsigned int ppal[16];

#ifdef PIC_CROP
/* (V451) the window of the output kept (a picture zoomed: pow_ x poh is
   the whole picture at the zoom, the program keeps pc_w x pc_h of it
   from (pc_x, pc_y)): picscale.c's ps_at gives no rows outside it,
   jpegcore.s (JPG_CROP) neither the rows nor the IDCT of blocks outside
   it (jpghdr.c's MCU ranges); pc_on 0: the whole picture */
unsigned int pc_x, pc_y, pc_w, pc_h, pc_y1;     /* (pc_y1 = pc_y + pc_h) */
unsigned char pc_on;
#endif

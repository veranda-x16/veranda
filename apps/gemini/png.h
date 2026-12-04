/* Veranda Gemini: pictures (DECISIONS V125, V192, V300): the SDK's shared
   decoders (src/pic: png.c and pngcore.s in overlay 5, jpghdr.c in
   overlay 6, jpegcore.s in overlay 7; pixsink.h), Gemini's sinks into
   the 16-colour tiles (pngtile.s, overlay 5; jpgtile.s, overlay 7) and
   their place on the page (pngplan.c, overlay 4).
   MIT licence (see LICENSE). */
#ifndef PNG_H
#define PNG_H
#include "pixsink.h"

extern unsigned char ptw, pth, ptx, pty;        /* (pngplan.c) its tiles: columns, rows, the first card */
extern unsigned char png_h;             /* the file's handle */
extern unsigned char pjpeg;             /* (V192) a JPEG: picglue.c hands it on to jpghdr.c, jpegcore.s */

void png_plan(void);                    /* (overlay 4, pngplan.c) the size shown, the colours, the tiles white, the map */

#endif

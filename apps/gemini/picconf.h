/* Veranda Gemini: the SDK's shared picture decoders' configuration
   (pixsink.h; DECISIONS V300): the picture's temporary file (png_h)
   through main RAM's ln, the slices by vrser's frame counter, jpghdr.c's
   tables from overlay 6 to jpegcore.s's jsx in overlay 7 by BankCopy.
   MIT licence (see LICENSE). */
#ifndef PICCONF_H
#define PICCONF_H
#include <veranda.h>
#include <vrser.h>
#include "gemini.h"
#include "png.h"
#define PIC_READ(n) FRead(png_h, ln, n)
#define PIC_NOW() ser_frames
#define PIC_TOJ(d, s, n) BankCopy((s), (d), (n), bOv6, bOv7)
#endif

/* Veranda Maps (DECISIONS V443): the X16's own PNG decoder (the SDK's
   src/pic: png.c and pngcore.s, beside this in overlay 5) for a tile when
   the modem has no AT+VPIC: TILE.PNG (256 x 256) into sink.s's rows.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include "picconf.h"
#include "pixsink.h"
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma bss-name ("OVL5BSS")

/* the header: 0 started, else PE_* (not a 256 x 256 tile: PE_BIG) */
unsigned char pg_open(void)
{
    unsigned char r = png_open();
    if (r)
        return r;
    if (pw != 256 || ph != 256)
        return PE_BIG;
    pmode = PM_COLOUR;
    pow_ = 256;
    poh = 256;
    png_start();
    return 0;
}

/* a slice: 0 more, 1 done, else PE_* */
unsigned char pg_step(void)
{
    return png_step(4);
}

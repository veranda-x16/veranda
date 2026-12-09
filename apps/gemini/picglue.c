/* Veranda Gemini: pic.c's calls into the SDK's shared decoders (src/pic;
   DECISIONS V125, V192, V300), through main.c's ov5 and ov6: a JPEG
   handed on from overlay 5 (the PNG decoder's) to overlays 6 and 7.
   (Overlay 6's part first: cc65 puts the string literals in the segment
   named last, overlay 5's.)
   MIT licence (see LICENSE). */
#include <string.h>
#include "picconf.h"
#include "jpeg.h"

/*---------------------------------------------------------------- overlay 6 */
#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma bss-name ("OVL6BSS")

void jpg_open_v(void)
{
    u_ret = jpg_open();
}

/*---------------------------------------------------------------- overlay 5 */
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma bss-name ("OVL5BSS")

extern unsigned int oy;                 /* (pngcore.s: the rows shown) */

void png_open_v(void)
{
    if (pjpeg)                          /* (V192: a JPEG, overlay 6) */
        ov6(jpg_open_v);
    else
        u_ret = png_open();
}

/* (after png_open_v and pngplan.c's png_plan) */
void png_start_v(void)
{
    if (pjpeg) {                        /* (overlays 6 and 7) */
        ov6(jpg_start);
        ov7(jinit);
        return;
    }
    png_start();
}

void png_step_v(void)
{
    if (pjpeg) {                        /* (overlay 7) */
        ov7(jpg_step_v);
        return;
    }
    u_ret = png_step(png_frames);
    oy_done = oy;
}

#ifdef GEMINI_TEST
extern unsigned int iy;                 /* (pngcore.s: the rows done) */
extern unsigned char png_sums;          /* (main.c's, the test's: every row's pixels summed, "GE IROW y sum") */
extern unsigned int rowsum;
void png_test_row(void)                 /* (pngcore.s's, PNG_ROWSUM) */
{
    if (!png_sums)
        return;
    strcpy(line, "GE IROW ");
    unum(line + 8, iy);
    strcat(line, " ");
    unum(line + strlen(line), rowsum);
    gt_log(line);
}
#endif

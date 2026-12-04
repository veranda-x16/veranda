/* Veranda SDK: vr_cvt_name (vrsave.h; DECISIONS V641): a CVT file's
   directory entry's name (bytes 3-18 of the file, $A0 padded, as the
   kernel's SaveFile writes it). MIT licence (see LICENSE). */
#include <veranda.h>
#include "vrsave.h"

unsigned char __fastcall__ vr_cvt_name(const char *file, const char *name)
{
    static unsigned char b[16];
    unsigned char h, i, e;
    for (i = 0; i < 16 && name[i]; ++i)
        b[i] = name[i];
    for (; i < 16; ++i)
        b[i] = 0xA0;
    h = FOpen((void *)file, 'm');
    if (h < 2)
        return FILE_NOT_FOUND;
    e = FSeek(h, 3, 0);
    if (!e)
        e = FWrite(h, b, 16);
    if (FClose(h) && !e)
        e = DOS_ERROR;
    return e;
}

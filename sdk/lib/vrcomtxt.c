/* Veranda SDK: vr_commit_text (vrsave.h; DECISIONS V640). MIT licence
   (see LICENSE). */
#include "vrsave.h"

static const char *const txt[] = {
    "",
    "The name is too long to save under: choose a shorter one.",
    "The file is locked (read-only): save it under another name.",
    "The card did not take the name: the old file is as it was.",
    "The card did not take the name: the old file is now " VR_BAK ".",
};

const char *__fastcall__ vr_commit_text(unsigned char e)
{
    return txt[e <= VC_BAK ? e : VC_FAIL];
}

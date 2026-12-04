/* Veranda's folders on the card (vrpath.h; DECISIONS V71). MIT licence.
   Directory commands go from the root with paths relative to it (the
   emulator's host folder refuses them elsewhere: DECISIONS V61). */
#include <veranda.h>
#include <string.h>
#include "vrpath.h"

/* (shared with vrhome.c: one copy of each in a program) */
const char vr_root_[] = "/";
const char vr_sysdir_[] = VR_SYSDIR;
#define root vr_root_

/* folder p made, from the root; 0 if it opens after */
static unsigned char made(const char *p)
{
    ChDir((void *)root);
    MkDir((void *)(p + 1));
    return ChDir((void *)p);
}

const char *vr_cd(unsigned char where)
{
    const char *p = where == VR_DATA ? VR_DATADIR : where == VR_APPS ? VR_APPSDIR
                  : where == VR_DOCS ? VR_DOCSDIR : vr_sysdir_;
    if (ChDir((void *)p) == 0)
        return p;
    if (where == VR_SYS || ChDir((void *)vr_sysdir_)) {
        ChDir((void *)root);                    /* no /VERANDA: the root */
        return root;
    }
    if (where == VR_APPS)
        return vr_sysdir_;               /* not set up: the applications here */
    if (made(p) == 0)
        return p;
    if (where == VR_DOCS) {
        ChDir((void *)root);
        return root;
    }
    ChDir((void *)vr_sysdir_);
    return vr_sysdir_;
}

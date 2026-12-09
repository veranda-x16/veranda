/* (V490) a program found by its name in the folders programs live in
   (vrpath.h's vr_app; its own file, so a program that does not use it
   does not carry it). MIT licence. */
#include <veranda.h>
#include <string.h>
#include "vrpath.h"

/* (V490) a program by its name in the folders programs live in */
static char vrDir[40];
static char vrName[48];

static unsigned char inHere(void)
{
    unsigned char h = FOpen(vrName, 'r');
    if (h >= 2 && h <= 9) {
        FClose(h);
        return dosStatus < 20;
    }
    return 0;
}

const char *vr_app(const char *name)
{
    const char *c = VR_CATS;
    unsigned char k;
    if (strlen(name) > sizeof vrName - 5)
        return 0;
    strcpy(vrName, name);
    strcat(vrName, ".cvt");
    strcpy(vrDir, VR_APPSDIR);
    if (ChDir(vrDir) == 0) {
        if (inHere())
            return vrDir;
        for (; *c; c += strlen(c) + 1) {
            strcpy(vrDir + sizeof VR_APPSDIR - 1, "/");
            strcat(vrDir, c);
            if (ChDir(vrDir) == 0 && inHere())
                return vrDir;
        }
    }
    for (k = 0; k < 2; ++k) {
        strcpy(vrDir, k ? "/" : VR_SYSDIR);
        if (ChDir(vrDir) == 0 && inHere())
            return vrDir;
    }
    ChDir((void *)"/");
    return 0;
}

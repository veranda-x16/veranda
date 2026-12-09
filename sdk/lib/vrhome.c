/* Veranda's folders on the card (vrpath.h; DECISIONS V71): vr_cdback,
   vr_insys, vr_home, apart from vr_cd (vrpath.c) since V491, so a
   program that only changes folders (a desk accessory) does not carry
   them. MIT licence. */
#include <veranda.h>
#include <string.h>
#include "vrpath.h"

extern const char vr_root_[], vr_sysdir_[];   /* (vrpath.c's, which vr_home needs anyway) */
#define root vr_root_

void vr_cdback(void)
{
    char *c = (char *)curDirName;
    if (c[0] != '/' || ChDir(c))
        ChDir((void *)root);
}

unsigned char vr_insys(const char *p)
{
    return strncmp(p, vr_sysdir_, sizeof VR_SYSDIR - 1) == 0
        && (p[sizeof VR_SYSDIR - 1] == 0 || p[sizeof VR_SYSDIR - 1] == '/');
}

void vr_home(unsigned char opts)
{
    char *c = (char *)curDirName;
    if (c[0] != '/' || ChDir((void *)vr_sysdir_))
        return;                         /* not from the shell (AUTOSTART), no /VERANDA: as before V71 */
    if (!(opts & ST_LD_DATA) && (c[1] == 0 || vr_insys(c)))
        strcpy(c, vr_cd(VR_DOCS));
    else if (ChDir(c))
        strcpy(c, vr_cd(VR_DOCS));      /* (its folder is gone) */
}


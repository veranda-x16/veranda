/* (V491) the desk accessories' folder (vrpath.h's vr_desk; its own file,
   so a program that does not list them does not carry it). MIT licence. */
#include <veranda.h>
#include "vrpath.h"

const char *vr_desk(void)
{
    if (ChDir((void *)VR_DESKDIR) == 0)
        return VR_DESKDIR;
    return vr_cd(VR_APPS);
}

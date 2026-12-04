/* Veranda Web: GIF's part of the pictures (overlay 14 with jpghdr.c, the
   SDK's gif.c and giflzw.s, pnear.s; stage W4, DECISIONS V393): gif.c's
   palette (PIC_GIFOVL: the program's) and its scaler's two calls in C, in
   place of the SDK's picscale.c: its limits, and input row y's output rows
   by the nearest row (floor((y + 1) poh / ph) - floor(y poh / ph), from
   floor(y poh / ph): rows may come in any order, an interlaced GIF's).
   Also (V394; overlay 12's room) the full view's S: WEB.PIC kept in
   /DOCUMENTS, named by its address.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrpath.h>
#include "web.h"
#include "pixsink.h"
#pragma code-name ("OVERLAY14")
#pragma rodata-name ("OVL14RO")
#pragma bss-name ("OVL14BSS")

unsigned char gif_pr[256], gif_pg[256], gif_pb[256];

unsigned char ps_start(void)
{
    return pw > 32767 || ph > 32767 ? PE_BIG : 0;
}

/* the full view's picture (its address: link) kept in /DOCUMENTS: msg */
void __fastcall__ pic_save(unsigned int link)
{
    unsigned char s, d;
    unsigned int n;
    link_get(link, rel);
    u_resolve();
    cs(CS_DLNAME);                      /* (hurl's last part: line) */
    strcpy(line + 120, line);
    vr_cd(VR_DATA);
    strcpy(line + 180, "WEB.PIC");
    s = FOpen(line + 180, 'r');
    vr_cd(VR_DOCS);
    d = FOpen(line + 120, 'w');
    ChDir((char *)curDirName);
    if (s < 2 || s > 4)
        s = 0;
    if (d < 2 || d > 4)
        d = 0;
    if (s && d)
        while ((n = FRead(s, ln, 256)) != 0 && !FWrite(d, ln, n))
            ;
    if (s)
        FClose(s);
    if (d)
        FClose(d);
    strcpy(msg, s && d ? "Saved as /DOCUMENTS/" : "Not saved: ");
    strcat(msg, line + 120);
    c_status();
}

unsigned char __fastcall__ ps_at(unsigned int y)
{
    unsigned long a = (unsigned long)y * poh;
    unsigned int o = (unsigned int)(a / ph);
    ps_oy = o;
    return (unsigned char)((unsigned int)((a + poh) / ph) - o);
}

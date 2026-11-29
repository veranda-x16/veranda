/*
 * dlg.c -- Veranda Composer's file dialog (overlay 5: co.h): the SDK's
 * Open and Save box (vrchoose.c, compiled into this overlay; its BSS in
 * main RAM), run for file.c (overlay 6) through far_call: dlg_mode and
 * dlg_title in (in main RAM: the box reads it with this overlay mapped,
 * DECISIONS V236), the name in fname, dlg_r out.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <vrchoose.h>

#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma data-name ("OVL5DATA")
#pragma bss-name ("OVL5BSS")

void dlg_run(void)
{
    rec_hold();
    LOG2("CO DLG TITLE ", dlg_title);   /* (V236, the gate: the title as the box reads it) */
    vr_file_types = dlg_ty;
    vr_file_max = 58;
    dlg_r = vr_file(dlg_mode, dlg_title, fname);
}

/*
 * alert.c -- Veranda Composer: the SDK's alert (vralert.c, compiled into
 * this overlay, 14, with the keyboard's pictures: co.h; DECISIONS V254)
 * for main.c's co_alert: cr_a its kind, al_a and al_bp its texts (main
 * RAM), cr_r the answer.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <vralert.h>

#pragma code-name ("OVERLAY14")
#pragma rodata-name ("OVL14RO")
#pragma data-name ("OVL14DATA")
#pragma bss-name ("OVL14BSS")

void alert_run(void)
{
    cr_r = vr_alert(cr_a, al_a, al_bp);
}

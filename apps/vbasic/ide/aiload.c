/* VeraBASIC, the editor: AI help's loader (DECISIONS V600), in B_SYN's
   bank for its room (syn.c's); B_CMD's do_ai calls it, ai_free gives the
   banks back (cmd2.c).

   AI help (B_AI, B_AIT: ai.c, aitext.c) is not two records but
   /VERANDA/HELP/VBASICAI.BIN (the Makefile: B11 to 8 KB, then B12),
   loaded into two RAM banks when the Ask menu is used and given back
   once no request waits for Veranda Ask's answer: a record holds its
   bank for good, and a program's run needs those banks.

   MIT licence (LICENSE). */
#include <string.h>
#include "ide.h"

static const void *const ai_want[6] = { (void *)0x4156, message, xcall, ide_fread, ed_insert, view_status_msg };

/* AI help's banks loaded (ide_banks[B_AI], [B_AIT]; 0: not, its box shown) */
void ai_up(void)
{
    unsigned char h, b;
    unsigned int n = 0;
    b = BankAlloc(2);
    if (!b) {
        message("Not enough memory for AI help:", "2 RAM banks.");
        return;
    }
    strcpy(XNAME, VR_HELPDIR);
    ChDir(XNAME);
    strcpy(XNAME, "VBASICAI.BIN");
    h = FOpen(XNAME, 'r');
    if (h >= 2 && h <= 4) {
        if (dosStatus < 20) {
            fr_bank = b;
            fr_at = (void *)0xA000;
            fr_n = 8192;
            n = ide_fread(h);
            fr_bank = b + 1;
            n += ide_fread(h);
        }
        FClose(h);
    }
    doc_dir();
    bg_bank = b;
    bg_at = (void *)0xA000;
    bg_to = XSRC;
    bg_n = sizeof ai_want;
    ide_bget();
    if (n <= 8192 || memcmp(XSRC, ai_want, sizeof ai_want)) {
        BankFree(b);
        message("AI help needs /VERANDA/HELP/VBASICAI.BIN", "of this VeraBASIC (Veranda Update).");
        return;
    }
    ide_banks[B_AI] = b;
    ide_banks[B_AIT] = b + 1;
}

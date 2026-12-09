/* Veranda SDK: vr_ask_save, vr_ask_replace (vrsave.h; DECISIONS V642,
   V645): the kernel's dialog box (DoDlgBox, as wide as its texts: V240),
   for programs without room for vr_alert. Its keys: Return or Y is Yes,
   N is No, Esc is Cancel (No when there is no Cancel). Its routines run
   through vr_tramp (vr.h, slots 0 and 1), so it may be compiled into a
   banked overlay (its source is in the SDK's src/; its data, read-only
   data and BSS must stay in main RAM, where the kernel reads the box).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "vrsave.h"
#include "vr.h"

static void keys(void);
static void usr(void);

static struct {
    unsigned char pos, w;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2;
    unsigned char u; void (*fn)(void);
    unsigned char b1, b1x, b1y;
    unsigned char b2, b2x, b2y;
    unsigned char b3, b3x, b3y;
    unsigned char end;
} box = {
    DEF_DB_POS | DB_WIDTH | 1, 0,
    DBVARSTR, TXT_LN_X, TXT_LN_1_Y, 0x0C,       /* r5 */
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0E,       /* r6: the name and "?" */
    DB_USR_ROUT, 0,                             /* (usr through vr_tramp) */
    YES, DBI_X_0, DBI_Y_2,
    NO, DBI_X_1, DBI_Y_2,
    CANCEL, DBI_X_2, DBI_Y_2,
    0
};
static char q[66];

/* (the box's routine: its keys instead of the kernel's, which has none
   for No beside Cancel) */
static void usr(void)
{
    keyVector = (unsigned int)vr_tramp(1, keys);
}

static void keys(void)
{
    unsigned char k = keyData, r;
    if (k == CR || (k | 0x20) == 'y')
        r = YES;
    else if ((k | 0x20) == 'n')
        r = NO;
    else if (k == KEY_ESC)
        r = box.b3 ? CANCEL : NO;
    else
        return;
    sysDBData = r;
    RstrFrmDialogue();
}

static unsigned char ask(const char *head, const char *name, unsigned char cancel)
{
    strncpy(q, name && *name ? name : "Untitled", sizeof q - 2);
    q[sizeof q - 2] = 0;
    strcat(q, "?");
    box.b3 = cancel;
    box.fn = (void (*)(void))vr_tramp(0, usr);
    r5 = (unsigned int)head;
    r6 = (unsigned int)q;
    return vr_dlgbox(&box);
}

unsigned char __fastcall__ vr_ask_save(const char *name)
{
    return ask("Save the changes to", name, CANCEL);
}

unsigned char __fastcall__ vr_ask_replace(const char *name)
{
    return ask("Replace the file", name, 0) == YES ? YES : NO;
}

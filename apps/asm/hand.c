/* Veranda Asm: the hand-offs to other programs (DECISIONS V755), overlay 4
   (with the SDK's window chrome; x16.c's call_hand maps it).

   Veranda Edit's request (/VERANDA/.SYSTEM/ASM.REQ, read and deleted at
   the start): "ASMREQ 1", "file <path>", "action assemble|run", "back
   <name>". Run: the desktop asked to start the program written
   (/VERANDA/.SYSTEM/START.REQ, DECISIONS V198) and the assembler put
   aside. Edit: when Veranda Edit (or the program named by "back") is
   aside, the assembler goes aside too (its dock item brings either back:
   both keep their state); else Veranda Edit is started on the source
   (GetFile with the document), which ends the assembler (a double click
   on the source starts it again with it).

   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include <vr.h>
#include <vrpath.h>
#include "as.h"
#include "x16.h"

#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma bss-name ("OVL4BSS")

static const char edit_name[] = "Veranda Edit";

/* h_path ("/DOCUMENTS/x.s") made the folder (curDirName) and src_name */
unsigned char set_source(void)
{
    char *path = h_path, *e = strrchr(path, '/');
    if (e) {
        *e = 0;
        strcpy((char *)curDirName, e == path ? "/" : path);
        path = e + 1;
    }
    strncpy(src_name, path, sizeof src_name - 1);
    src_name[sizeof src_name - 1] = 0;
    ChDir((char *)curDirName);
    n_msgs = 0;
    return 0;
}

/* ASM.REQ: 0 none, 1 assemble, 2 and run */
unsigned char hand_req(void)
{
    unsigned char act = 0, ok = 0;
    h_path[0] = 0;
    vr_cd(VR_DATA);
    if (rl_open("ASM.REQ")) {
        while (rl_get() >= 0) {
            if (!strcmp(rline, "ASMREQ 1"))
                ok = 1;
            else if (!strncmp(rline, "file ", 5))
                strncpy(h_path, rline + 5, sizeof h_path - 1);
            else if (!strncmp(rline, "back ", 5))
                strncpy(back_name, rline + 5, sizeof back_name - 1);
            else if (!strcmp(rline, "action run"))
                act = 2;
            else if (!strcmp(rline, "action assemble"))
                act = 1;
        }
        rl_close();
        strcpy((char *)iobuf, "ASM.REQ");
        FDelete(iobuf);
    }
    vr_cdback();
    if (!ok || !h_path[0])
        return 0;
    set_source();
    return act ? act : 1;
}

/* START.REQ for pk_name (a .cvt by its name, as the desktop knows it),
   the assembler put aside: 0, else 1 */
unsigned char hand_run(void)
{
    unsigned char h;
    char *p = (char *)iobuf;
    strcpy(p, (const char *)curDirName);
    if (p[1])
        strcat(p, "/");
    strcat(p, pk_name);
    h = strlen(p);
    if (h > 4 && !strcmp(p + h - 4, ".cvt"))
        p[h - 4] = 0;                   /* (a program is named without it) */
    strcat(p, "\r");
    vr_cd(VR_DATA);
    strcpy(h_path, "START.REQ");
    h = FOpen(h_path, 'w');
    if (h >= 2 && h <= 9) {
        FWrite(h, p, strlen(p));
        FClose(h);
        vr_cdback();
        TaskCtl(TASK_ASIDE, 0, 0);
        return 0;
    }
    vr_cdback();
    return 1;
}

/* a task put aside by its name: its number, 255 none */
static unsigned char __fastcall__ task_named(const char *name)
{
    unsigned char i;
    for (i = 0; i < TASK_MAX; ++i) {
        TaskCtl(TASK_INFO, i, iobuf);
        if (iobuf[TR_STATE] && !strncmp((char *)iobuf + TR_NAME, name, 16))
            return i;
    }
    return 255;
}

/* the source in Veranda Edit: 0 the assembler goes aside (Veranda Edit
   is in the dock), else it returns only when that failed (1 no Veranda
   Edit, 2 it did not start) */
unsigned char hand_edit(void)
{
    if (task_named(back_name[0] ? back_name : edit_name) != 255) {
        TaskCtl(TASK_ASIDE, 0, 0);
        return 0;
    }
    strcpy(h_path, edit_name);
    if (!vr_app(h_path)) {
        vr_cdback();
        return 1;
    }
    strcpy((char *)iobuf, src_name);
    longNames = LONG_NAMES;
    work_free();
    GetFile(h_path, ST_LD_DATA, 0, iobuf, 0);
    vr_cdback();
    return 2;
}

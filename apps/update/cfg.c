/* Veranda Update: the settings (UPDATE.CFG), a program's request
   (UPDATE.REQ), the progress line's speed (overlay 6, V289: from overlays
   2 and 5, for room there; DECISIONS V130, V198, V241). Called through
   main.c's wrappers. MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "up.h"

#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")      /* (a string the kernel reads goes through K(): main RAM) */
#pragma bss-name ("OVL6BSS")

/*---------------------------------------------------------------- the settings */
/* (main.c's until V198; overlay 2's, overlay 6's since V289) UPDATE.CFG in /VERANDA/.SYSTEM. The public
   repository (DECISIONS V139): the organisation's; a card that saved the
   one before (sandlbn/veranda-x16, before the organisation) reads the new
   one, and the next save writes it */
#define DEF_REPO "veranda-x16/veranda"
static const char oldRepo[] = "sandlbn/veranda-x16";
static unsigned char cfh;

void cfg_load_o(void)
{
    char *b = (char *)iobuf;
    unsigned char n, k;
    char *p, *e;
    C.src = SRC_GITHUB;
    strcpy(C.repo, DEF_REPO);
    C.pc[0] = 0;
    strcpy(C.gh, "github.com");
    if (ChDir(K(VR_DATADIR)))
        return;
    cfh = FOpen(K("UPDATE.CFG"), 'r');
    if (cfh < 2 || cfh > 9 || dosStatus >= 20)
        return;
    n = FRead(cfh, b, 200);
    FClose(cfh);
    b[n] = 0;
    for (p = b; *p; p = e) {
        for (e = p; *e && *e != '\n' && *e != '\r'; ++e)
            ;
        k = e - p;
        if (*e)
            *e++ = 0;
        if (!memcmp(p, "source=", 7))
            C.src = !strcmp(p + 7, "pc") ? SRC_PC : SRC_GITHUB;
        else if (!memcmp(p, "repo=", 5) && k - 5 < sizeof C.repo && k > 5 && strcmp(p + 5, oldRepo))
            strcpy(C.repo, p + 5);
        else if (!memcmp(p, "pc=", 3) && k - 3 < sizeof C.pc)
            strcpy(C.pc, p + 3);
        else if (!memcmp(p, "github=", 7) && k - 7 < sizeof C.gh && k > 7)
            strcpy(C.gh, p + 7);
        else if (!memcmp(p, "channel=", 8))
            C.test = !strcmp(p + 8, "test");
    }
}

unsigned char cfg_save_o(void)
{
    char *b = (char *)iobuf;
    strcpy(b, "source=");
    strcat(b, C.src == SRC_PC ? "pc" : "github");
    strcat(b, "\r\nrepo=");
    strcat(b, C.repo);
    strcat(b, "\r\npc=");
    strcat(b, C.pc);
    strcat(b, C.test ? "\r\nchannel=test\r\n" : "\r\nchannel=stable\r\n");
    if (strcmp(C.gh, "github.com")) {
        strcat(b, "github=");
        strcat(b, C.gh);
        strcat(b, "\r\n");
    }
    ChDir(K("/VERANDA"));
    MkDir(K(".SYSTEM"));
    if (ChDir(K(VR_DATADIR)))
        return 0;
    cfh = FOpen(K("UPDATE.CFG"), 'w');
    if (cfh < 2 || cfh > 9 || dosStatus >= 20)
        return 0;
    return !(FWrite(cfh, b, strlen(b)) | FClose(cfh));   /* (V287) */
}

/*---------------------------------------------------------------- the speed */
/* (V241) dl_spd: ", 5.1 KB/s, 4 min left" from 2 s in, else "" (V285:
   from overlay 1, for room there; overlay 2's UI has none) */
void spd_text_o(void)
{
    unsigned long bps, left;
    char *p = dl_spd;
    *p = 0;
    if (dl_el < 120 || !tdone)
        return;
    bps = tdone / (dl_el / 6) * 10;     /* (V289: not tdone * 60, past 32 bits from 71 MB) */
    if (!bps)
        return;
    *p++ = ',';
    *p++ = ' ';
    p = ui_num(p, bps >> 10);
    *p++ = '.';
    *p++ = '0' + (unsigned char)((bps & 1023) * 10 >> 10);
    strcpy(p, " KB/s, ");
    p += 7;
    left = tfetch > tdone ? (tfetch - tdone) / bps : 0;
    if (left >= 120) {
        p = ui_num(p, (left + 30) / 60);
        strcpy(p, " min left");
    } else {
        p = ui_num(p, left);
        strcpy(p, " s left");
    }
}

/*---------------------------------------------------------------- a request */
/* (V198) /VERANDA/.SYSTEM/UPDATE.REQ, written by a program that starts
   Veranda Update for something (Veranda Write's Tools > Get
   dictionaries: the line "dict"; "back <its GEOS name>": Quit brings that
   program back if it is aside). Read and deleted at the start: 1 if it
   asks for the dictionaries */
unsigned char req_load_o(void)
{
    unsigned char h, n, r = 0;
    char *p, *e;
    if (ChDir(K(VR_DATADIR)))
        return 0;
    h = FOpen(K("UPDATE.REQ"), 'r');
    if (h < 2 || h > 9)
        return 0;
    n = 0;
    if (dosStatus < 20)
        n = FRead(h, line, sizeof line - 1);
    FClose(h);
    if (!n)
        return 0;
    FDelete(K("UPDATE.REQ"));
    line[n] = 0;
    for (p = line; *p; p = e) {
        for (e = p; *e && *e != '\n' && *e != '\r'; ++e)
            ;
        if (*e)
            *e++ = 0;
        if (!strcmp(p, "dict"))
            r = 1;
        else if (!memcmp(p, "back ", 5) && strlen(p + 5) < sizeof back)
            strcpy(back, p + 5);
    }
    UPLOG("UP REQUEST ", r ? "dict" : "?");
    return r;
}

/* (V198: back to the program that asked, if it is aside) */
void back_o(void)
{
    unsigned char i;
    for (i = 0; i < TASK_MAX; ++i)
        if (!TaskCtl(TASK_INFO, i, iobuf) && iobuf[TR_STATE] && !strcmp((char *)iobuf + TR_NAME, back)) {
            UPLOG("UP BACK TO ", back);
            TaskCtl(TASK_RESUME, i, 0);
        }
}


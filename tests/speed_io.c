/* The speed bench's file operations (tools/speed_bench.sh, DECISIONS V560):
   as AUTOSTART on the bench's card, it times the calls the desktop's start
   is made of and logs "IO <what> <microseconds a call>" (the emulator's
   cycle counter, 8 MHz), then ends the emulator. */
#include <string.h>
#include <stdlib.h>
#include "veranda.h"

#define VREG(a) (*(volatile unsigned char *)(a))

static char msg[80];
static unsigned char buf[300];

static unsigned long cyc(void)
{
    unsigned long c = 0;
    unsigned char *q = (unsigned char *)&c;
    q[0] = VREG(0x9FB8);
    q[1] = VREG(0x9FB9);
    q[2] = VREG(0x9FBA);
    q[3] = VREG(0x9FBB);
    return c;
}

static void say(const char *what, unsigned long c, unsigned char n)
{
    strcpy(msg, "IO ");
    strcat(msg, what);
    strcat(msg, ": ");
    ultoa(c / n / 8, msg + strlen(msg), 10);
    LogText(msg);
}

static void rd(const char *name, unsigned int n, unsigned long at)
{
    unsigned char h = FOpen((void *)name, 'r');
    if (h < 2 || h > 9)
        return;
    if (at)
        FSeek(h, (unsigned int)at, (unsigned int)(at >> 16));
    if (n)
        FRead(h, buf, n);
    FClose(h);
}

int main(void)
{
    unsigned char i;
    unsigned long c;
    longNames = LONG_NAMES;
    c = cyc();
    for (i = 0; i < 10; ++i)
        ChDir("/DOCUMENTS");
    say("ChDir /DOCUMENTS", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 10; ++i)
        ChDir("/VERANDA/.SYSTEM");
    say("ChDir /VERANDA/.SYSTEM", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 10; ++i)
        ChDir("/VERANDA/APPS/Office");
    say("ChDir /VERANDA/APPS/Office", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 5; ++i) {
        ChDir("/VERANDA/.SYSTEM");
        ChDir("/DOCUMENTS");
    }
    say("ChDir there and back", cyc() - c, 5);
    ChDir("/VERANDA/.SYSTEM");
    c = cyc();
    for (i = 0; i < 10; ++i)
        rd("NOSUCH.FIL", 0, 0);
    say("FOpen, no such file", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 10; ++i)
        rd("SHELL.DSK", 0, 0);
    say("FOpen, FClose", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 10; ++i)
        rd("SHELL.DSK", 16, 0);
    say("FOpen, 16 bytes, FClose", cyc() - c, 10);
    ChDir("/DOCUMENTS");
    c = cyc();
    for (i = 0; i < 10; ++i)
        rd("//VERANDA/.SYSTEM/:SHELL.DSK", 16, 0);
    say("the same by its path from another folder", cyc() - c, 10);
    ChDir("/VERANDA");
    c = cyc();
    for (i = 0; i < 10; ++i)
        FindFile("SHELL");
    say("FindFile", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 10; ++i)
        FindFile("DESKTOP");
    say("FindFile, no such file", cyc() - c, 10);
    FindFile("SHELL");
    c = cyc();
    for (i = 0; i < 10; ++i)
        GetFHdrInfo((void *)dirEntryBuf);
    say("GetFHdrInfo", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 10; ++i)
        rd("SHELL.cvt", 254, 0);
    say("FOpen, 254 bytes, FClose", cyc() - c, 10);
    c = cyc();
    for (i = 0; i < 5; ++i)
        rd("SHELL.cvt", 254, 100000UL);
    say("FOpen, FSeek 100000, 254 bytes, FClose", cyc() - c, 5);
    LogText("IO DONE");
    ((void (*)(void))0xFFFF)();         /* (the emulator ends) */
    return 0;
}

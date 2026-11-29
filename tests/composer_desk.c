/* gate composer (DECISIONS V218): a test desktop (SHELL.cvt) that
   starts Veranda Composer as the shell does (after tests/midiplay_desk.c):
     doc    a song opened as the shell opens a document: the application's
            folder made current (/VERANDA/APPS), the document's folder in
            curDirName (/DOCUMENTS), GetFile with ST_LD_DATA and the document's
            name (ENG1.VCS)
     dock   as the dock starts a program (V206): no document, the
            application's folder current and in curDirName (/VERANDA/APPS)
   Once: the second time (after Veranda Composer quits; DOC.DONE in the top
   folder) it stops the emulator (dump.bin).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>

static char app[] = "Veranda Composer";
static char doc[] = "ENG1.VCS";
static char how[8];

int main(void)
{
    unsigned char h;
    LogText("CODESK");
    h = FOpen(VR_ROOTPATH "DOC.DONE", 'r');
    if (h >= 2 && h <= 4) {
        FClose(h);
        LogText("CODESK DONE");
        *(volatile unsigned char *)0x9FB4 = 1;
        asm("jmp $FFFF");
    }
    h = FOpen(VR_ROOTPATH "DOC.DONE", 'w');
    if (h >= 2 && h <= 4)
        FClose(h);
    h = FOpen(VR_ROOTPATH "CO.TST", 'r');
    if (h >= 2 && h <= 4) {
        FRead(h, how, 4);
        FClose(h);
    }
    longNames = LONG_NAMES;
    ChDir("/VERANDA/APPS");
    if (!memcmp(how, "dock", 4)) {
        strcpy((char *)curDirName, "/VERANDA/APPS");
        LogText("CODESK START FROM THE DOCK");
        GetFile(app, 0, 0, 0, 0);
    } else {
        strcpy((char *)curDirName, "/DOCUMENTS");
        LogText("CODESK OPEN ENG1.VCS");
        GetFile(app, ST_LD_DATA, 0, doc, 0);
    }
    LogText("CODESK NOT STARTED");
    *(volatile unsigned char *)0x9FB4 = 1;
    asm("jmp $FFFF");
    return 0;
}

/* Gate sdk (V722): the C template's files, linked into a copy of it built
   with -Dmain=app_main (the template's main.c unchanged). After its start
   it draws three dots (add_dot), saves them (save_to: the temporary file
   and vr_commit), forgets them, opens the file again (open_from) and logs
   "TEMPLATE FILES OK" when the three came back. -DTPL_DIALOG: then the
   Save dialog (vr_file) as File > Save opens it, left open (for a
   picture of it). Then a VRAM dump and the emulator stops. */
#undef main
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrchoose.h>
#include <vralert.h>

int app_main(void);
void add_dot(unsigned int x, unsigned int y);
unsigned char save_to(const char *name);
unsigned char open_from(const char *name);
extern unsigned char ndots;

static unsigned char frames;

/* the emulator: a VRAM dump, and stop (as tests/sdk_play.s ends) */
static void stop(void)
{
    *(unsigned char *)0x9FB4 = 1;
    __asm__("jmp $FFFF");
}

/* after 30 more passes of the main loop (or of the dialog's) */
static void later(void)
{
    if (++frames == 50)
        stop();
}

static void run(void)
{
#ifdef TPL_DIALOG
    static char pick[VRF_NAME + 1];
#endif
    if (++frames < 20)
        return;
    appMain = VR_FN(later);
    add_dot(180, 300);
    add_dot(260, 340);
    add_dot(340, 300);
    if (save_to("Test dots.dot")) {
        LogText("TEMPLATE FILES SAVE FAILED");
        return;
    }
    ndots = 0;
    if (open_from("Test dots.dot") || ndots != 3 || (appUnsaved & 0x80)) {
        LogText("TEMPLATE FILES OPEN FAILED");
        return;
    }
    LogText("TEMPLATE FILES OK");
#ifdef TPL_DIALOG
    strcpy(pick, "Test dots.dot");
    vr_file_types = "Dots:DOT";
    vr_file_hook = later;
    vr_file(VRF_SAVE, "Save the dots", pick);
#endif
}

int main(void)
{
    app_main();
    appMain = VR_FN(run);
    return 0;
}

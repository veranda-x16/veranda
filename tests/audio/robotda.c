/* tests/audio/robotda.c -- gate robot's desk accessory (DECISIONS V530-V533):
   an OK box (vr_alert: SND_ALERT; robotdas.s types the Return that closes it), then a progress box whose work waits a moment
   (vr_progress: SND_DONE when it returns); it waits a quarter of a second
   more (the emulator's cycle counter), logs and goes back (SND_CLOSE). */
#include <veranda.h>
#include <vralert.h>
#include <vrprog.h>
#define C0 (*(volatile unsigned char *)0x9FB8)
#define C2 (*(volatile unsigned char *)0x9FBA)
static unsigned char c;
void ret_on(void);
void ret_off(void);

static void pause(unsigned char n)
{
    C0 = 0;                     /* (reset; reading C0 latches) */
    do {
        c = C0;
        c = C2;
    } while (c < n);            /* n x 65,536 cycles */
}

static unsigned char work(void)
{
    pause(0x30);
    return 0;
}

int main(void)
{
    LogText("ROBOTDA START");
    ret_on();
    vr_alert(VA_OK, "Robot", "An OK box.");
    ret_off();
    LogText("ROBOTDA BOX CLOSED");
    LogText("ROBOTDA ALERT");
    pause(0x10);
    vr_progress("Working", work);
    LogText("ROBOTDA DONE");
    pause(0x20);
    RstrAppl();
    return 0;
}

/* gate boxes (DECISIONS V265): vr_alert in the 320 x 240 mode with texts
   that would make it as wide as 70 cards at 640: it stays on the screen
   (at most 38 cards, the screen less 2) and its lines fit its height.
   Run as TEST.PRG; 150 interrupts after the box opened the emulator stops
   and writes the VRAM dump (vralert320s.s). */
#include <veranda.h>
#include <vralert.h>

void shot_arm(void);

static const char head[] =
    "A headline long enough to need more than two lines in a box of thirty-eight cards";
static const char text[] =
    "An explanation that goes on and on, so that at 640 pixels the box would grow to seventy "
    "cards: words, words and more words, many of them, a line after another line after another "
    "line, then still more words to fill the box from its top to its bottom and beyond it, "
    "the screen of 240 lines being far too short for all of them, so that the last line that "
    "fits must end with three dots, and the box must not run off the bottom of the screen.";

int main(void)
{
    SetVideoMode(MODE_320x240);
    LogText("VRALERT 320 START");
    shot_arm();
    vr_alert(VA_OK, head, text);
    LogText("VRALERT 320 the box closed");
    return 0;
}

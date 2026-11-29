/* overlay 2: at $A000 in another bank */
#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma data-name ("OVL2DATA")
#pragma bss-name ("OVL2BSS")
#include <veranda.h>
void log_any(const char *s);
static unsigned char big[6000];         /* (V260) the overlay's BSS: 0 at the start */
int two(int x)
{
    unsigned i;
    for (i = 0; i < sizeof big && !big[i]; ++i)
        ;
    log_any(i == sizeof big ? "OVLC BSS 0" : "OVLC BSS NOT 0");
    big[100] = 1;
    log_any("OVLC TWO");
    return x + 100;
}

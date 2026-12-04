/* gate shop (DECISIONS V489): Veranda Shop's test build (apps/shop, make
   test: SHOP_TEST). SHOP.TST in the top folder: "run" and the steps (150
   characters at most), each waiting for the one before to end (no job),
   the first after the start's look at the card and its list (and a
   page's picture, V502):
     open:ID         program ID's page
     tab:N           the toolbar's tab N (0 All ... the last: Installed)
     install         Install or Update (its box answered OK)
     remove          Remove... (its box answered OK)
     tick            the page's box: also its settings and documents
     back            back to the list
     refresh         Refresh (the list fetched again)
     no              the next box answered Cancel
     nos:N           the boxes to come answered by N's bits (1 Cancel)
     free:KB         the card's free space taken as KB
     esc:KB          Esc once KB kilobytes of a file have come
     snap:NAME       the screen to NAME.RAW
     prog:KB         the screen to PROG.RAW once KB kilobytes have come
     cut:Kn          the power cut at the n-th step of kind K (swap.c's
                     CUT: 'b' a backup made, 'm' a file moved in): "SHOP
                     CUT", then nothing more
     checked         wait until the CRC-32s of the files of the right size
                     are read (in the background, V487)
     quit            Quit to the desktop ("SHOP END" first)
   Boxes are logged ("BOX ...") and answered at once. The session ends
   with "SHOP END" and dump.bin (the screen).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "../apps/shop/shop.h"

void __fastcall__ t_say(const char *s);
void __fastcall__ t_saynum(const char *a, unsigned long v);
void __fastcall__ snap(const char *name);
void __fastcall__ t_end(const char *pfx);
void sh_quit(void);

extern unsigned char t_no;
unsigned int t_free;
static unsigned int t_prog, t_esc;
static unsigned char pos, wait_, t_ck, t_cn, started, t_checked;
static char steps[152];                 /* (150 characters and a 0: the room of main RAM) */
static char w[24];

void __fastcall__ t_cut(unsigned char k)
{
    if (k == t_ck && !--t_cn) {
        t_say("SHOP CUT");
        for (;;)
            ;
    }
}

/* every program's state on the console (job.c, when the card has been
   looked at): SHOP STATE <id> none|part|ok|update */
void t_states(void)
{
    unsigned char i;
    for (i = 0; i < nprog; ++i) {
        prog_get(i);
        strcpy(line, P.id);
        strcat(line, P.st == PS_NONE ? " none" : P.st == PS_PART ? " part" : P.st == PS_OK ? " ok" : P.st == PS_UPD ? " update" : " ?");
        sh_log("SHOP STATE ", line);
    }
}

void sh_test_start(void)
{
    unsigned char h, n;
    steps[0] = 0;
    h = FOpen(VR_ROOTPATH "SHOP.TST", 'r');
    if (h >= 2 && h <= 4) {
        n = FRead(h, steps, sizeof steps - 1);
        FClose(h);
        steps[n] = 0;
        for (h = 0; h < n; ++h)
            if (steps[h] < ' ')
                steps[h] = 0;
    }
    if (!memcmp(steps, "run", 3))
        pos = 3;
    t_say("SHOP TEST");
    t_say(steps);
}

static unsigned char word(void)
{
    unsigned char n = 0;
    while (steps[pos] == ' ')
        ++pos;
    while (steps[pos] && steps[pos] != ' ' && n < sizeof w - 1)
        w[n++] = steps[pos++];
    w[n] = 0;
    return n;
}

static unsigned int __fastcall__ num(const char *s)
{
    unsigned int v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    return v;
}

void sh_test_tick(void)
{
    unsigned char i;
    if (t_prog && job == J_DL && tdone >= (unsigned long)t_prog << 10) {
        t_prog = 0;
        snap("PROG.RAW");
    }
    if (t_esc && job == J_DL && tdone >= (unsigned long)t_esc << 10) {
        t_esc = 0;
        t_say("SHOP ESC");
        job_stop("Stopped: nothing on the card was changed.");
    }
    if (job || shot_st == SH_RUN)       /* (V502: a page's picture coming: waited for too) */
        return;
    if (t_checked) {                    /* (checked: the CRC-32s read in the background, all) */
        if (vcur != 0xFF)
            return;
        t_checked = 0;
        t_say("SHOP ALL CHECKED");
    }
    if (!started) {                     /* (the start's look at the card, then its list) */
        if (!online)
            return;
        started = 1;
    }
    if (wait_)
        wait_ = 0;
    if (!word()) {
        t_end("SHOP");
        return;
    }
    t_say(w);
    if (!memcmp(w, "open:", 5)) {
        for (i = 0; i < nprog; ++i) {
            prog_get(i);
            if (!strcmp(P.id, w + 5))
                break;
        }
        if (i == nprog) {
            t_say("SHOP NO SUCH PROGRAM");
            return;
        }
        sel = i;
        sh_log("SHOP PAGE ", P.id);
        view = 1;
        tick_all = 0;
        ui_all();
    } else if (!memcmp(w, "tab:", 4)) {
        tab = (unsigned char)num(w + 4);
        view = 0;
        top = 0;
        ui_all();
    } else if (!strcmp(w, "install"))
        act_install();
    else if (!strcmp(w, "remove"))
        act_remove();
    else if (!strcmp(w, "checked"))
        t_checked = 1;
    else if (!strcmp(w, "tick"))
        tick_all = 1;
    else if (!strcmp(w, "back"))
        act_back();
    else if (!strcmp(w, "refresh"))
        act_refresh();
    else if (!strcmp(w, "no"))
        t_no = 1;
    else if (!memcmp(w, "nos:", 4))
        t_no = (unsigned char)num(w + 4);
    else if (!memcmp(w, "free:", 5))
        t_free = num(w + 5);
    else if (!memcmp(w, "esc:", 4))
        t_esc = num(w + 4);
    else if (!memcmp(w, "prog:", 5))
        t_prog = num(w + 5);
    else if (!memcmp(w, "snap:", 5)) {
        strcat(w, ".RAW");
        snap(w + 5);
    } else if (!memcmp(w, "cut:", 4)) {
        t_ck = w[4];
        t_cn = (unsigned char)num(w + 5);
    } else if (!strcmp(w, "quit")) {
        t_say("SHOP END");
        sh_quit();
    }
}

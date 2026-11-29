/* Veranda Update: the question after a swap or an undo cut short, Undo
   (overlay 5; DECISIONS V130, V280, V282), with its own copy of the
   card's files (files.inc).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "up.h"

#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")      /* (a string the kernel reads goes through K(): main RAM) */
#pragma bss-name ("OVL5BSS")
#define exists_o u_exists
#define del_o    u_del
#define mkdirs_o u_mkdirs
#define fcheck_o u_fcheck
#define FILES_UNDO                      /* (files.inc: what undo.c does not use left out) */
#include "files.inc"

static void __fastcall__ undo_go(unsigned char ask);

unsigned char job_resume_swap_o(void)
{
    unsigned int at = 0, n;
    char ph;
    if (exists_o(SYS_UPD "SWAP.ON") != 1)
        return 0;
    n = bload(SYS_UPD "SWAP.ON");
    oldb[0] = 0;
    if (bline(&at, n) && strlen(line) < sizeof oldb)
        strcpy(oldb, line);
    ph = bline(&at, n) ? line[0] : 0;   /* (V280: its phase, a, s or d) */
    if (!oldb[0])
        fline(SYS_OLD "LAST.UPD");      /* (a SWAP.ON cut short as it was written: LAST.UPD came first) */
    if (!oldb[0])
        return 0;
    /* (V284) until it is finished or undone nothing else runs (Check,
       Update and Dictionaries ask this again: main.c's pend_ask); 2: the
       system files' renames may have run (Quit does not go back to a
       desktop that may not match) */
    if (pend < 2)
        pend = ph == 'a' || !ph ? 1 : 2;
    if (ph == 'u') {                    /* (V282) */
        if (up_confirm("An undo was cut short.", "Finish it now? The old files come back."))
            undo_go(0);
        return 1;
    }
    if (!up_confirm("An update is not finished: some of its files", "are in place. Finish it now? (Cancel: undo it.)")) {
        if (up_confirm("Undo the update instead?", "The files it replaced come back."))
            undo_go(0);
        else
            say("Finish or undo the update first: Check and Update wait until then.");
        return 1;
    }
    if (man_load(K(UPD_DIR), K("NEW.LST")))
        nents = 0;                      /* (its manifest already in place: the rest is cleaning up) */
    UPLOG("UP RESUME SWAP ", oldb);
    swap_fin(ph);
    return 1;
}


/*---------------------------------------------------------------- Undo */
unsigned char undo_ready_o(void)
{
    fline(SYS_OLD "LAST.UPD");
    return oldb[0] != 0;
}

static unsigned char sin;               /* the system files UNDO.LST names (bit k: sysfiles[k]) */
static unsigned long ssz[NSYS];         /*   each backup's size */
static unsigned char sact[NSYS];

/* (V282) p's size, 0xFFFFFFFF if it cannot be read */
static unsigned long __fastcall__ fsize_(const char *p)
{
    unsigned char h;
    unsigned long v = 0xFFFFFFFFUL;
    const char *n = cd_of(p);
    if (ChDir(pa))
        return v;
    h = FOpen((char *)n, 'r');
    if (!h_ok(h))
        return v;
    FSize(h);
    v = (unsigned long)r1 << 16 | r0;
    FClose(h);
    return v;
}

/* OLD/<b>/N<k>.TMP into pt: where the update's system file k waits while
   its backup goes back */
static void __fastcall__ aside_of(const char *b, unsigned char k)
{
    strcpy(pt, SYS_OLD);
    strcat(pt, b);
    strcat(pt, "/N");
    ui_num(pt + strlen(pt), k);
    strcat(pt, ".TMP");
}

/* (V282) one step of UNDO.LST put back (p, lt; b the backup's folder):
   the backup (po) back into place, the update's file moved aside to
   OLD/<b>/AS.TMP first (never deleted before the backup is back); a new
   file without a backup deleted. 1 if done */
static unsigned char __fastcall__ back1(const char *b)
{
    unsigned char o, x;
    old_path(b, p);
    o = exists_o(po);
    x = exists_o(p);
    if (o == 2 || x == 2)
        return 0;
    if (!o) {                           /* (put back before a cut, or none: a new file) */
        if (lt == 'N' && x) {
            del_o(p);
            return !exists_o(p);
        }
        return 1;
    }
    old_file(b, "AS.TMP");
    if (x) {
        del_o(pb);
        if (!mv(p, pb))
            return 0;
    }
    CUT('u');
    mkdirs_o(p);
    if (!mv(po, p)) {
        if (x)
            mv(pb, p);                  /* (the update's file where it was) */
        return 0;
    }
    if (x)
        del_o(pb);
    return 1;
}

/* (V282) the system files put back as the swap put them in place: each
   backup there and its size known first, then the renames back to back
   from /VERANDA (the update's file to OLD/<b>/N<k>.TMP, the backup into
   place), then each one's size read back. 1 if done */
static unsigned char __fastcall__ back_sys(const char *b)
{
    unsigned char k, o, x;
    for (k = 0; k < NSYS; ++k) {
        sact[k] = 0;
        if (!(sin & 1 << k))
            continue;
        old_path(b, sysfiles[k]);
        o = exists_o(po);
        x = exists_o(sysfiles[k]);
        if (o == 2 || x == 2)
            return 0;
        if (!o)
            continue;                   /* (put back before a cut) */
        if ((ssz[k] = fsize_(po)) == 0xFFFFFFFFUL)
            return 0;
        aside_of(b, k);
        del_o(pt);
        sact[k] = x ? 3 : 2;
    }
    if (ChDir(K("/VERANDA")))
        return 0;
    for (k = 0; k < NSYS; ++k) {
        if (!sact[k])
            continue;
        old_path(b, sysfiles[k]);
        aside_of(b, k);
        if ((sact[k] & 1) && (FRename(K(sysfiles[k] + 8), K(pt + 8)) || dosStatus >= 20))
            return 0;
        CUT('s');
        if (FRename(K(po + 8), K(sysfiles[k] + 8)) || dosStatus >= 20)
            return 0;
        CUT('s');
    }
    quick = 1;
    for (k = 0; k < NSYS; ++k)
        if (sact[k] && fcheck_o(sysfiles[k], ssz[k], 0) != 1) {
            quick = 0;
            return 0;
        }
    quick = 0;
    for (k = 0; k < NSYS; ++k)
        if (sact[k] & 1) {
            aside_of(b, k);
            del_o(pt);
        }
    return 1;
}

/* Undo; ask 0: without its question (V282: an undo or a swap cut short) */
static void __fastcall__ undo_go(unsigned char ask)
{
    static char b[16], q[80], to[16];
    unsigned int pos, n;
    unsigned char k = 0, ok = 1, i, pass;
    if (job)
        return;
    if (!undo_ready_o()) {
        up_message("Nothing to undo:", "no update was made on this card (or it was undone).");
        return;
    }
    strcpy(b, oldb);
    old_file(b, "UNDO.LST");
    n = bload(pb);
    to[0] = 0;
    sin = 0;
    for (pos = 0; bline(&pos, n);) {
        if (!memcmp(line, "to ", 3) && strlen(line) < 19)
            strcpy(to, line + 3);
        if (uline()) {
            ++k;
            for (i = 0; i < NSYS; ++i)
                if (!strcmp(p, sysfiles[i]))
                    sin |= 1 << i;
        }
    }
    if (!k) {
        up_message("The last update's backup is not complete:", "it cannot be undone.");
        return;
    }
    if (!strcmp(b, X_TAG)) {            /* (V198: the dictionaries fetched) */
        strcpy(line, "Undo the dictionaries fetched last?");
        strcpy(q, "Those they replaced come back, the new ones go.");
    } else {
        strcpy(line, "Undo the update to build ");
        strcat(line, to);
        strcat(line, "?");
        strcpy(q, "Back to build ");
        strcat(q, b);
        /* (V285) a restart after the system files: what is put aside goes */
        strcat(q, sin ? ". Veranda restarts: save what is put aside first." : ": the files it replaced come back.");
    }
    if (ask && !up_confirm(line, q))
        return;
    say("Putting the old files back ...");
    /* (V282) SWAP.ON says an undo is under way: cut short, the next start
       asks to finish it, and nothing else runs before */
    strcpy(oldb, b);
    mkdirs_o(SYS_UPD "SWAP.ON");
    if (!phase("undo")) {
        stop("The card could not be written (/VERANDA/.SYSTEM/UPD).");
        return;
    }
    sys_touched = sin != 0;
    /* (V282) the swap's passes backwards (V280's cls): the list, Veranda
       Update, the system set (back_sys, its renames back to back), the
       rest; an older UNDO.LST's steps go by their path the same way */
    for (pass = 4; pass--;) {
        if (pass == 1) {
            if (sin && !back_sys(b)) {
                ok = 0;
                UPLOG("UP UNDO FAILED ", "the system files");
            }
            continue;
        }
        for (pos = 0; bline(&pos, n);) {
            if (!uline() || cls(p) != pass)
                continue;
            if (!back1(b)) {
                ok = 0;
                UPLOG("UP UNDO FAILED ", p);
            } else
                UPLOG("UP UNDO ", p);
        }
    }
    man_installed();
    checked = 0;
    ui_all();
    if (!ok) {
        /* (V282) the backup, LAST.UPD and SWAP.ON kept: Undo again */
        pend = sin ? 2 : 1;
        strcpy(line, "The undo is not complete: some files could not be put back.");
        say(line);
        UPLOG("UP UNDO INCOMPLETE", "");
        up_message(line, "Undo again; their backup stays in /VERANDA/.SYSTEM/OLD.");
        return;
    }
    old_clear(b);
    del_o(SYS_OLD "LAST.UPD");
    upd_clear();
    pend = 0;
    strcpy(line, "Undone: back to build ");
    strcat(line, ibuild[0] ? ibuild : b);
    strcat(line, ".");
    if (!strcmp(b, X_TAG))
        strcpy(line, "Undone: the dictionaries as they were.");
    say(line);
    UPLOG("UP UNDONE ", b);
    if (sys_touched)
        up_restart();
    else
        up_message(line, "The old versions start the next time they are opened.");
}

void job_undo_o(void)
{
    undo_go(1);
}

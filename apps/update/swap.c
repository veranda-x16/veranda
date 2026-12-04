/* Veranda Update: the swap (overlay 3; DECISIONS V130, V280; what it
   does: job.c's comment), with the card's files (files.inc) and the
   calls job.c makes through main.c's wrappers (exists_o, del_o, mkdirs_o,
   fcheck_o). The question after a swap cut short, Undo and a program's
   request: undo.c (overlay 5).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "up.h"

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")      /* (a string the kernel reads goes through K(): main RAM) */

#pragma bss-name ("OVL3BSS")
#include "files.inc"
static char tob[16];                    /* UNDO.LST's "to": the build the swap brings */
static unsigned char sidx[5], sact[5];  /* the system set: each one's entry, what is done to it */
static unsigned char sysph;             /* (V284) the system set's phase written */

/*---------------------------------------------------------------- the swap */

/* (V280) the file entry i (E) is put in place from, in UPD, into ps: its
   asset, or, for a file whose bytes another file of the list has too
   (VERANDA.PRG and AUTOBOOT.X16), its own copy C<i>.STG, made from the
   asset (stage), so every file is moved into place, none copied there */
static void __fastcall__ stage_of(unsigned char i)
{
    strcpy(ps, SYS_UPD);
    if (E.shared & 1) {
        strcat(ps, "C");
        ui_num(ps + strlen(ps), i);
        strcat(ps, ".STG");
    } else
        strcat(ps, E.asset);
}

static unsigned char stage(void)
{
    strcpy(pb, SYS_UPD);
    strcat(pb, E.asset);
    return (E.shared & 1) && exists_o(pb) == 1 && cpto(pb, ps);
}

static unsigned char __fastcall__ bad(const char *why)
{
    UPLOG(why, p);
    return 0;
}

/* (V280) one step of UNDO.LST (p, lt; E its entry): the new file (ps)
   there, whole, before the card's version (p) moves to OLD (po), then the
   new one moved into place. Each state a cut can leave is known by what
   is there: the new file gone from UPD means it is in place (moves never
   leave half a file under a real name: cpto); a backup in OLD is whole.
   1 if done */
static unsigned char place(void)
{
    unsigned char i = 0xFF, s, x, o, man = cls(p) == 3;
    if (man)
        strcpy(ps, SYS_UPD "NEW.LST");
    else {
        i = find(p);
        if (i == 0xFF)
            return !nents;              /* (no NEW.LST: the list's step decides) */
        stage_of(i);
    }
    old_path(oldb, p);
    s = exists_o(ps);
    if (s == 2)
        return bad("UP CANNOT READ ");
    if (!s) {
        if (man) {                      /* (the list in place before the cut, if the card says so) */
            man_installed();
            return !strcmp(ibuild, tob) ? 1 : bad("UP MISSING ");
        }
        if (fcheck_o(p, E.size, E.crc) == 1)
            return 1;                   /* (in place before the cut) */
        if (!stage())
            return bad("UP MISSING ");
    }
    quick = 1;                          /* (its size: it passed its CRC-32 as it came) */
    s = man || fcheck_o(ps, E.size, E.crc) == 1;
    quick = 0;
    if (!s)
        return bad("UP NOT WHOLE ");
    mkdirs_o(p);
    x = exists_o(p);
    o = exists_o(po);
    if (x == 2 || o == 2)
        return bad("UP CANNOT READ ");
    if (x) {
        if (o) {                        /* (its backup made before the cut) */
            del_o(p);
            if (exists_o(p))
                return bad("UP CANNOT DELETE ");
        } else if (lt == 'N' && !man && fcheck_o(p, E.size, E.crc) == 1) {
            del_o(ps);                  /* (copied into place before the cut) */
            return 1;
        } else if (!mv(p, po))
            return bad("UP MOVE FAILED ");
    }
    CUT('a');
    if (!mv(ps, p))
        return bad("UP PUT FAILED ");
    UPLOG("UP SWAP ", p);
    return 1;
}


/* (V280) the system set: every new one checked whole in UPD (its CRC-32;
   a file that shares its bytes its own copy), then the renames back to
   back from /VERANDA, at most two a file (the card's version into OLD,
   the new one into place), then each read back where it is; if one is
   not right, each is put back as it was (from OLD; the new one into UPD
   again). 1 if done */
static unsigned char __fastcall__ sys_set(unsigned int n)
{
    unsigned int at = 0;
    unsigned char k, i, s, x, o, any = 0;
    memset(sact, 0, sizeof sact);
    while (bline(&at, n)) {
        if (!uline() || cls(p) != 1)
            continue;
        for (k = 0; strcmp(p, sysfiles[k]); ++k)
            ;
        i = find(p);
        if (i == 0xFF) {
            if (nents)
                return bad("UP NOT IN THE LIST ");
            continue;
        }
        sys_touched = 1;
        sidx[k] = i;
        stage_of(i);
        old_path(oldb, p);
        s = exists_o(ps);
        if (s == 2)
            return bad("UP CANNOT READ ");
        if (!s) {
            if (fcheck_o(p, E.size, E.crc) == 1)
                continue;               /* (in place before the cut) */
            if (!stage())
                return bad("UP MISSING ");
        }
        if (fcheck_o(ps, E.size, E.crc) != 1)
            return bad("UP NOT WHOLE ");
        x = exists_o(p);
        o = exists_o(po);
        if (x == 2 || o == 2)
            return bad("UP CANNOT READ ");
        if (x) {
            if (!o)
                sact[k] = 1;            /* (the card's version to OLD first) */
            else {
                del_o(p);               /* (its backup made before the cut) */
                if (exists_o(p))
                    return bad("UP CANNOT DELETE ");
            }
        }
        sact[k] |= 2;
        any = 1;
    }
    if (!any)
        return 1;
    if (!phase("system"))
        return bad("UP CANNOT WRITE SWAP.ON ");
    sysph = 1;
    if (ChDir(K("/VERANDA")))
        return 0;
    for (k = 0; k < NSYS; ++k) {
        if (!sact[k])
            continue;
        ent_get(sidx[k]);
        stage_of(sidx[k]);
        old_path(oldb, sysfiles[k]);
        if (sact[k] & 1) {
            if (FRename(K(sysfiles[k] + 8), K(po + 8)) || dosStatus >= 20)
                goto back;
            sact[k] |= 4;
            CUT('s');
        }
        if (FRename(K(ps + 8), K(sysfiles[k] + 8)) || dosStatus >= 20)
            goto back;
        sact[k] |= 8;
        CUT('s');
    }
    for (k = 0; k < NSYS; ++k)
        if (sact[k]) {
            ent_get(sidx[k]);
            if (fcheck_o(sysfiles[k], E.size, E.crc) != 1)
                goto back;
            UPLOG("UP SWAP SYSTEM ", sysfiles[k]);
        }
    return 1;
back:
    for (k = 0; k < NSYS; ++k) {
        if (!(sact[k] & 12))
            continue;
        ent_get(sidx[k]);
        stage_of(sidx[k]);
        old_path(oldb, sysfiles[k]);
        ChDir(K("/VERANDA"));
        if (sact[k] & 8)
            FRename(K(sysfiles[k] + 8), K(ps + 8));
        if (sact[k] & 4)
            FRename(K(po + 8), K(sysfiles[k] + 8));
    }
    UPLOG("UP SYSTEM PUT BACK", "");
    return 0;
}

/* UNDO.LST's steps done (oldb: the backup's folder), in passes (V280):
   the applications and the rest, the system set, Veranda Update, the
   list; each step looks before it moves, so it may run again after a
   cut-short one. A pass that fails one stops the swap there (the rest
   wait: Finish or Undo). 1 if all done */
static unsigned char swap_run(void)
{
    unsigned int at, n;
    unsigned char pass, ok = 1;
    old_file(oldb, "UNDO.LST");
    n = bload(pb);
    sys_touched = sysph = 0;
    tob[0] = 0;
    for (at = 0; bline(&at, n);)
        if (!memcmp(line, "to ", 3) && strlen(line) < 3 + sizeof tob)
            strcpy(tob, line + 3);
    if (!tob[0])
        return 0;
    for (pass = 0; pass < 4 && ok; ++pass) {
        if (pass == 1) {
            ok = sys_set(n);
            continue;
        }
        for (at = 0; bline(&at, n);)
            if (uline() && cls(p) == pass && !place())
                ok = 0;
    }
    return ok;
}

/* (V283) every OLD/<build> but cur removed, one at a time (a folder whose
   name starts with a dot, or that will not go, left after a few tries) */
static void __fastcall__ old_others(const char *cur)
{
    static char dn[16];
    unsigned char k, f;
    for (k = 0; k < 30; ++k) {
        f = 0;
        if (ChDir(K(OLD_DIR)) || DirOpen(K("*")))
            return;
        while (!DirNext(iobuf))
            if (!f && iobuf[0] == 'D' && iobuf[3] != '.' && strlen((char *)iobuf + 3) < sizeof dn &&
                strcmp((char *)iobuf + 3, cur)) {
                strcpy(dn, (char *)iobuf + 3);
                f = 1;
            }
        if (!f)
            return;
        UPLOG("UP OLD BACKUP DELETED ", dn);
        old_clear(dn);
    }
}

/* the swap's end: b its backup's folder */
static void __fastcall__ swap_end(const char *b, unsigned char ok)
{
    static char cur_[16];
    strcpy(cur_, b);
    if (!ok) {
        /* (V280) SWAP.ON, UPD and the backup kept: Finish or Undo (V284) */
        pend = sysph || pend == 2 ? 2 : 1;
        man_installed();
        checked = 0;
        ui_all();
        UPLOG("UP SWAP INCOMPLETE", "");
        say("Not finished: some files could not be put in place.");
        up_message("Some files could not be put in place.", "Update or Undo last update: finish it or undo it.");
        return;
    }
    phase("done");
    pend = 0;
    /* (V283) every backup but this one deleted: one undo is kept (and the
       folders an older Update left, which never deleted the one before) */
    old_others(cur_);
    upd_clear();
    man_installed();
    checked = 0;
    ui_all();
    if (!strcmp(cur_, X_TAG)) {         /* (V198: the dictionaries; the card's build is as it was) */
        strcpy(line, "The dictionaries are in /VERANDA/DICT.");
        say(line);
        UPLOG("UP DONE ", cur_);
        up_message(line, "Veranda Write uses them the next time it checks spelling.");
        return;
    }
    strcpy(line, "Updated to build ");
    strcat(line, ibuild);
    strcat(line, " (");
    strcat(line, idate);
    strcat(line, ").");
    say(line);
    UPLOG("UP DONE ", ibuild);
    if (sys_touched)
        up_restart();
    else
        up_message(line, "The new versions start the next time they are opened.");
}

/*---------------------------------------------------------------- the swap's start */
/* E is to be put in place in this pass */
static unsigned char __fastcall__ todo(unsigned char pass)
{
    return (E.st == S_CHANGED || E.st == S_NEW) && cls(E.path) == pass;
}

void swap_go_o(void)
{
    unsigned char i, pass, h, e;
    unsigned int nb = 100;              /* (V289) UNDO.LST's bytes: bload reads 8000 */
    static char b[16];
    /* (V198) the dictionaries' backup is OLD/dict-1, apart from the
       builds' (the card's build does not change) */
    strcpy(b, xmode ? X_TAG : ibuild[0] ? ibuild : "unknown");
    strcpy(oldb, b);
    say("Putting the new files in place ...");
    UPLOG("UP SWAP START", "");
    old_clear(b);                       /* (a backup of the same build, from before; no swap is pending: V284) */
    old_file(b, "UNDO.LST");
    mkdirs_o(pb);
    /* (the manifest's step last; looked at before UNDO.LST is open) */
    strcpy(ps, xmode ? "" : exists_o(MAN) ? "R " MAN "\n" : "N " MAN "\n");
    cd_of(pb);
    ChDir(pa);
    h = FOpen(K("UNDO.LST"), 'w');
    if (!h_ok(h)) {
        stop("The card could not be written (/VERANDA/.SYSTEM/OLD).");
        return;
    }
    strcpy(line, "VERANDA-UNDO 1\nfrom ");
    strcat(line, b);
    strcat(line, "\nto ");
    strcat(line, xmode ? X_TAG : nbuild);
    strcat(line, "\n");
    e = FWrite(h, line, strlen(line));  /* (V287: each write's error kept) */
    for (pass = 0; pass < 3; ++pass)
        for (i = 0; i < nents; ++i) {
            ent_get(i);
            if (!todo(pass))
                continue;
            /* (V289) a file made at a new one's path since Check: backed up
               as a replaced one (Undo puts it back), never deleted */
            line[0] = E.st == S_CHANGED || exists_o(E.path) == 1 ? 'R' : 'N';
            line[1] = ' ';
            strcpy(line + 2, E.path);
            strcat(line, "\n");
            e |= FWrite(h, line, strlen(line));
            nb += strlen(line);
        }
    e |= FWrite(h, K(ps), strlen(ps));
    if (nb > 8000) {
        FClose(h);
        stop("Too many files for one update: copy the package by hand.");
        return;
    }
    if (FClose(h) | e) {
        stop("The card could not be written (/VERANDA/.SYSTEM/OLD).");
        return;
    }
    if (!fput(SYS_OLD "LAST.UPD", b) || !phase("apps")) {   /* (Undo can put a cut-short swap back) */
        stop("The card could not be written (/VERANDA/.SYSTEM).");
        return;
    }
    swap_end(oldb, swap_run());
}

/* (V280) the swap after a cut (undo.c's job_resume_swap_o): ph 'd' when
   SWAP.ON says its files are all in place already (the rest is cleaning
   up) */
void __fastcall__ swap_fin_o(unsigned char ph)
{
    swap_end(oldb, ph == 'd' || swap_run());
}

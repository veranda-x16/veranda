/*
 * file.c -- Veranda Composer's files (overlay 6: co.h; the file dialog in
 * overlay 5, dlg.c): the song as a
 * .VCS file (tools/vcs.py is the reference: read, write, check, dump),
 * New, Open, Save, Save As, Revert, the question to save before the
 * changes go, a document opened by the shell.
 *
 * .VCS: little-endian, a 16-byte header ("VCS" $1A, version 1.0, the
 * header's size, the file's length, flags) and chunks: an id of 4 letters,
 * a length (32 bits), the payload, its CRC-16 (CCITT, from $FFFF, as the
 * ROM's memory_crc). SONG, TRKS, INST, PATT, CLIP, END_; a chunk not known
 * is skipped; a count past its limit or a CRC that does not match refuses
 * the file. Each track's instrument is saved whole (the patch's 26
 * registers; a drum track the kit's 61 patches), so a song sounds the
 * same on a later ROM.
 *
 * Saving: written to "<name>.tmp", then the old file renamed
 * "<name>.bak" and the new one to its name: a failure leaves the old one.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <vralert.h>
#include <vrprog.h>
#include <vrsave.h>
#include "../sysui/sysui.h"

#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma data-name ("OVL6DATA")
#pragma bss-name ("OVL6BSS")

#define SONG_LEN  61             /* (what 1.0 has; 1.1 adds 4: the key, the master, the swing, 0) */
#define SONG_LEN1 65
#define DROW_LEN  8
#define SECT_LEN  12
#define TRK_LEN   32
#define CLIP_LEN  10
#define INST_HEAD 21            /* id, backend, name[16], source, data length (2) */
#define KIT_LEN   (NDRUM * 28)

#define fh fio_fh
static unsigned int crc;
#define ferr fio_err
#define tname sb                         /* (a name for the kernel: below $A000) */
#pragma rodata-name (push, "RODATA")
const char dlg_types[] = "Composer songs:VCS";
static const char ti_save[] = "Save the song as";
static const char ti_open[] = "Open a song";
#pragma rodata-name (pop)

/*---------------------------------------------------------------
  CRC-16 (CCITT, $1021, from $FFFF)
 ---------------------------------------------------------------*/
static void crc_add(const unsigned char *p, unsigned int n)
{
    unsigned char i;
    unsigned int c = crc;
    while (n--) {
        c ^= (unsigned int)*p++ << 8;
        for (i = 0; i < 8; ++i)
            c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
    }
    crc = c;
}

/*---------------------------------------------------------------
  reading
 ---------------------------------------------------------------*/
static unsigned long ldone, ltotal;     /* (V522) read so far, the file's size: the progress box's bar */

static unsigned char in(void *p, unsigned int n)
{
    unsigned int got;
    unsigned char *q = p, k;
    while (n) {
        k = n > 255 ? 255 : (unsigned char)n;
        got = FRead(fh, fbuf, k);
        if (got != k)
            return 1;
        memcpy(q, fbuf, k);
        q += k;
        n -= k;
        ldone += k;
    }
    if (ltotal)
        vr_progress_set((unsigned int)(ldone >> 8), (unsigned int)(ltotal >> 8));
    return 0;
}

static unsigned char inc(void *p, unsigned int n)
{
    if (in(p, n))
        return 1;
    crc_add(p, n);
    return 0;
}

static const char *bad;                 /* why the file was refused */
static char badid[5];

static unsigned char crc_ok(void)
{
    unsigned int c;
    if (in(&c, 2))
        return 0;
    return c == crc;
}

static unsigned char load(void)
{
    unsigned char h[16], id[4], t, k, n, d[32];
    unsigned long len;
    unsigned int i, cnt, plen;
    unsigned char seen = 0, ins[NT], ins_like[NT];
    bad = "The file is damaged";
    ldone = ltotal = 0;
    if (in(h, 16) || memcmp(h, "VCS\x1A", 4)) {
        bad = "Not a Composer song";
        return 1;
    }
    if (h[4] != 1) {
        bad = "From a newer Composer";
        return 1;
    }
    if (h[6] != 16 || h[7])
        return 1;
    memcpy(&ltotal, h + 8, 4);
    song_new();
    for (t = 0; t < NT; ++t)
        ins[t] = t, ins_like[t] = 0;   /* (V254: INST may come before TRKS) */
    for (;;) {
        if (in(id, 4) || in(&len, 4))
            return 1;
        memcpy(badid, id, 4);
        badid[4] = 0;
        crc = 0xFFFF;
        if (!memcmp(id, "END_", 4)) {
            if (len || !crc_ok())
                return 1;
            break;
        }
        if (!memcmp(id, "SONG", 4)) {
            if (len < SONG_LEN)
                return 1;
            if (inc(song.title, 40) || inc(d, 21))
                return 1;
            song.title[40] = 0;
            i = d[0] | (d[1] << 8);
            song.bpm = (unsigned char)(i / 100);
            song.beats = d[2];
            plen = (unsigned int)(d[12] | (d[13] << 8));    /* the loop's end */
            song.loop = d[20] & 1;
            song.lstart = d[8] | (d[9] << 8);
            if (h[5] >= 2) {                /* (1.2, V226: the song's end its own; the loop's end the cycle's) */
                song.lend = plen;
                plen = (unsigned int)(d[16] | (d[17] << 8));
                if (d[18] || d[19] || song.lend > plen)
                    return 1;
                if (song.lend == plen)
                    song.lend = 0;
            }
            if (song.bpm < BPM_MIN || song.bpm > BPM_MAX || (song.beats != 3 && song.beats != 4) ||
                d[4] != PPQ || d[5] || d[14] || d[15] || !plen || plen % (song.beats * PPQ) ||
                plen / (song.beats * PPQ) > BARS_MAX)
                return 1;
            song.bars = (unsigned char)(plen / (song.beats * PPQ));
            if (song.lstart >= plen || d[10] || d[11])
                return 1;
            len -= SONG_LEN;
            if (len >= 4) {                 /* (1.1) */
                if (inc(d, 4))
                    return 1;
                song.key = d[0];
                song.master = d[1] & 15;
                song.swing = d[2] < 50 || d[2] > 75 ? 50 : d[2];
                len -= 4;
            }
            for (; len; --len)
                if (inc(d, 1))
                    return 1;
            seen |= 1;
        } else if (!memcmp(id, "TRKS", 4)) {
            if (inc(&n, 1) || n > NT || len != 1 + (unsigned long)n * TRK_LEN)
                return 1;
            for (k = 0; k < n; ++k) {
                if (inc(d, TRK_LEN))
                    return 1;
                t = d[0];
                if (t >= NT || d[13] > K_PSG || d[15] > 15 || d[16] > 2)
                    return 1;
                memcpy(trk[t].name, d + 1, 12);
                trk[t].name[12] = 0;
                trk[t].kind = d[13];
                ins[t] = d[14];
                trk[t].vol = d[15];
                trk[t].pan = d[16];
                trk[t].mute = d[17] & 1;
                trk[t].solo = d[18] & 1;
                trk[t].colour = d[19] & 15;
                trk[t].bright = d[24];          /* (1.1: Tone; 1.0 has zeros) */
                trk[t].attack = d[25];
                trk[t].release = d[26];
                trk[t].vib = d[27] & 7;
                trk[t].octave = d[28];
                trk[t].flat = d[29] & 1;
                ins_like[t] = d[31] & 127;      /* (1.2: a patch of its own: the GM program it is like) */
                trk[t].slot = d[13] == 2 && d[31] && d[31] <= NSLOT ? d[31] : 1;    /* (V243: a sample track's slot) */
            }
            seen |= 2;
        } else if (!memcmp(id, "INST", 4)) {
            if (inc(&n, 1))
                return 1;
            len -= 1;
            for (k = 0; k < n; ++k) {
                unsigned char nm[16];
                if (len < INST_HEAD || inc(d, 2) || inc(nm, 16) || inc(d + 2, 3))
                    return 1;
                cnt = d[3] | (d[4] << 8);
                len -= INST_HEAD;
                if (cnt > len || (d[1] == 0 && cnt != 26) || (d[1] == 1 && cnt != KIT_LEN) || (d[1] == 2 && cnt) || (d[1] == K_PSG && cnt != 6) || d[1] > K_PSG)
                    return 1;
                len -= cnt;
                for (t = 0; t < NT; ++t)        /* (V660: a PSG sound's preset and name as an FM one's) */
                    if (ins[t] == d[0] && trk[t].kind != 1 && (d[1] == 0 || (d[1] == K_PSG && trk[t].kind == K_PSG))) {
                        trk[t].prog = d[2] & 127;
                        trk[t].custom = d[2] == 0xFF ? 2 : 0;   /* (a patch of its own, no GM program: V223) */
                        if (d[2] == 0xFF)
                            trk[t].prog = ins_like[t];
                        memcpy(trk[t].pname, nm, 16);
                        trk[t].pname[16] = 0;
                    }
                if (d[1] == 0 || d[1] == K_PSG) {
                    unsigned char p[26];
                    if (inc(p, cnt))
                        return 1;
                    for (t = 0; t < NT; ++t)
                        if (ins[t] == d[0] && trk[t].kind != 1) {
                            unsigned char g[26];    /* (not the GM program's: a patch of its own) */
                            if (d[1]) {             /* (1.4, V660) a PSG sound's base */
                                pre_poke(p, PSG_BASE(t), 6);
                                continue;
                            }
                            pre_peek(g, 26 * trk[t].prog, 26);
                            if (!trk[t].custom && memcmp(g, p, 26))
                                trk[t].custom = 1;
                            pre_poke(p, CUSTOM_PATCH(t), 26);
                        }
                } else if (d[1] == 1)
                    for (i = 0; i < KIT_LEN; i += 28) {
                        unsigned char p[28], z, j;
                        if (inc(p, 28))
                            return 1;
                        for (j = 0, z = 0; j < 28; ++j)
                            z |= p[j];
                        if (z)                  /* (all zeros: the ROM's drum kept, V225) */
                            pre_poke(p, 0x1000 + i, 28);
                    }
            }
            if (len)
                return 1;
            seen |= 4;
        } else if (!memcmp(id, "PATT", 4)) {
            if (inc(&n, 1) || n > NT)
                return 1;
            --len;
            for (k = 0; k < n; ++k) {
                if (len < 17 || inc(d, 17))
                    return 1;
                len -= 17;
                t = d[0];
                plen = d[13] | (d[14] << 8);
                cnt = d[15] | (d[16] << 8);
                if (t >= NT || cnt > NOTE_MAX || (unsigned long)cnt * 8 > len)   /* (V254: the chunk's length) */
                    return 1;
                len -= (unsigned long)cnt * 8;
                for (i = 0; i < cnt; i += 16) {
                    unsigned char m = cnt - i > 16 ? 16 : (unsigned char)(cnt - i);
                    unsigned char q[128];
                    if (inc(q, m * 8))
                        return 1;
                    memcpy(fbuf, q, m * 8);
                    mdl_in(t, i, m);
                }
                if (!mdl_loaded(t, cnt, (unsigned int)song.bars * song.beats * PPQ))
                    return 1;
            }
            if (len)                    /* (V254) */
                return 1;
            seen |= 8;
        } else if (!memcmp(id, "DROW", 4)) {
            if (inc(&n, 1) || !n || n > NDROW || len != 1 + (unsigned long)n * DROW_LEN)
                return 1;
            for (k = 0; k < n; ++k) {
                if (inc(d, DROW_LEN))
                    return 1;
                drows[k].smp = d[0] & 0x80 ? d[0] & 0x7F : 0;      /* (a sample slot's, V224: its note in d[7]) */
                if (drows[k].smp > NSLOT)
                    drows[k].smp = 0;
                d[0] = d[0] & 0x80 ? d[7] : d[0];
                drows[k].note = d[0] < DRUM0 || d[0] >= DRUM0 + NDRUM ? 36 : d[0];
                drows[k].vol = d[1] & 15;
                drows[k].steps = d[4] > 16 || d[4] == 1 ? 0 : d[4];     /* (1.3; before: zeros) */
                drows[k].choke = d[5] & 3;
                drows[k].mute = d[6] & 1;
                drows[k].solo = (d[6] >> 1) & 1;
            }
            ndrows = n;
            drow_cur = 0;
        } else if (!memcmp(id, "SMPL", 4)) {
            struct sslot *q;
            unsigned char nm2[16];
            if (len < 55 || inc(d, 20))
                return 1;
            k = d[0];
            if (!k || k > NSLOT || !pool_alloc())
                return 1;
            q = slots + k;
            if (inc(q->name, 16) || inc(nm2, 16) || inc(d + 20, 3))
                return 1;
            q->name[15] = 0;
            cnt = d[20] | (d[21] << 8);
            if (d[22] || len != 55 + (unsigned long)cnt || !cnt || cnt > 32767)
                return 1;
            q->mode = d[1] > 2 ? 0 : d[1];
            q->root = d[3] & 127;
            q->vol = d[5] & 3;
            q->ts = d[8] | (d[9] << 8);
            q->te = d[11] | (d[12] << 8);
            if (q->te > cnt || q->ts >= q->te)
                q->ts = 0, q->te = cnt;
            q->page = (unsigned char)pool_end();
            if (pool_room() < cnt)
                return 1;
            for (i = 0; i < cnt; i += 64) {
                unsigned char m = cnt - i > 64 ? 64 : (unsigned char)(cnt - i), b[64];
                if (inc(b, m))
                    return 1;
                memcpy(smp_ob, b, m);
                pool_put(q->page, i, smp_ob, m);
            }
            q->len = cnt;
        } else if (!memcmp(id, "REGN", 4)) {   /* (1.2, V226) the regions */
            if (inc(&n, 1) || n > 64 || len != 1 + (unsigned long)n * 16)
                return 1;
            far_bank = reg_bank;
            far_call(reg_clear);
            for (k = 0; k < n; ++k) {
                if (inc(rgbuf, 16))
                    return 1;
                i = rgbuf[1] | rgbuf[2] << 8;   /* (V254: inside the song, not empty) */
                cnt = rgbuf[3] | rgbuf[4] << 8;
                if (rgbuf[0] < NT && (!cnt || i + cnt < i || i + cnt > song.bars * song.beats * PPQ))
                    return 1;
                far_bank = reg_bank;
                far_call(reg_put);
            }
            seen |= 16;
        } else if (!memcmp(id, "SECT", 4)) {
            if (inc(&n, 1) || n > NSECT || len != 1 + (unsigned long)n * SECT_LEN)
                return 1;
            for (k = 0, i = 0; k < n; ++k) {
                if (inc(rgbuf, 12))
                    return 1;
                cnt = rgbuf[0] | rgbuf[1] << 8; /* (V254: in order, inside the song) */
                if ((k && cnt <= i) || cnt >= song.bars * song.beats * PPQ)
                    return 1;
                i = cnt;
                cr_a = k;
                far_bank = reg_bank;
                far_call(reg_sect_put);
            }
            song.nsect = n;
        } else {
            /* a chunk not known (and CLIP, unused since 1.2: V226): skipped */
            for (; len; --len)
                if (in(d, 1))
                    return 1;
            if (in(d, 2))
                return 1;
            continue;
        }
        if (!crc_ok()) {
            bad = "Part of it is damaged";
            return 1;
        }
    }
    if ((seen & 3) != 3)
        return 1;
    for (t = 0; t < NT; ++t)            /* (the patches with Tone's offsets over them) */
        if (trk[t].kind != 1)
            patch_make(t);
    drows_apply();
    eng_swing(song.swing);
    if (!(seen & 16)) {                 /* (before 1.2: the regions from the sections) */
        far_bank = reg_bank;
        far_call(reg_from_sects);
    }
    slots_apply();
    if (nslots) {
        far_bank = smp_bank;
        far_call(smp_overviews);
    }
    return 0;
}

/*---------------------------------------------------------------
  the commands
 ---------------------------------------------------------------*/
static void redraw(void)
{
    far_bank = ui_bank;
    far_call(ui_redraw);
}

/* the file dialog (overlay 5): 1 with a name in fname */
static unsigned char dialog(unsigned char mode, const char *title)
{
    dlg_mode = mode;
    dlg_title = title;
    far_bank = dlg_bank;
    far_call(dlg_run);
    return dlg_r;
}

static unsigned char has_ext(const char *s)
{
    unsigned char l = (unsigned char)strlen(s);
    return l > 4 && s[l - 4] == '.' && (s[l - 3] | 32) == 'v' && (s[l - 2] | 32) == 'c' && (s[l - 1] | 32) == 's';
}

static void alert(const char *a, const char *b)
{
    ph_hide();
#ifdef CO_TEST
    LOG2("CO ALERT ", a);
    (void)b;
#else
    rec_hold();
    co_alert(VA_OK, a, b);
#endif
}

/* (V522) the progress box's headlines (main RAM: the kernel draws them) */
#pragma rodata-name (push, "RODATA")
static const char pr_save[] = "Saving the song", pr_open[] = "Opening the song";
#pragma rodata-name (pop)

static unsigned char write_it(void)
{
    far_bank = fwr_bank;
    far_call(write_song);
    return 0;
}

/* fname with ".vcs" (when there is room) */
static void add_ext(void)
{
    if (!has_ext(fname) && strlen(fname) < 59)
        strcat(fname, ".vcs");
}

/* save as name (fname): 0 done. (V640) The song is written whole to
   ~VCS.TMP, then the SDK's vr_commit gives it the name: the file before
   is renamed aside first and deleted last (a long name, ".tmp" added,
   was cut by the card's rename command before). */
static unsigned char save_to(void)
{
    unsigned char e = 0;
    add_ext();
    strcpy(tname, "~VCS.TMP");
    SetPointer(PTR_BUSY);
    fh = FOpen(tname, 'w');
    ferr = fh < 2;
    if (!ferr) {
        vr_progress(pr_save, write_it); /* (V522: the box while it is written) */
        if (FClose(fh))
            ferr = 1;
        if (ferr)
            FDelete(tname);
        else if ((e = vr_commit(tname, fname)) == VC_LONG)
            FDelete(tname);
    }
    SetPointer(PTR_ARROW);
    if (ferr || e) {
        LOG2("CO SAVE FAILED ", fname);
        alert(e && e != VC_LONG ? "Not saved: the song is in ~VCS.TMP" : "The song could not be saved",
              e == VC_BAK ? "The old file is now " VR_BAK "." : "The card may be full. The file before is kept.");
        return 1;
    }
    strcpy(docname, fname);
    dirty = 0;
    ui_title();
    co_status("Saved");
    LOG2("CO SAVED ", fname);
    return 0;
}

/* (V645) onto a file that is there only when the user says so */
static unsigned char save_as(void)
{
    unsigned char h;
    ph_hide();
    strcpy(fname, docname[0] ? docname : "Song.vcs");
    for (;;) {
        if (!dialog(VRF_SAVE, ti_save))
            return 1;
        add_ext();
        h = FOpen(fname, 'r');
        if (h < 2)
            break;
        FClose(h);
        LOG2("CO REPLACE? ", fname);
        rec_hold();
        if (co_alert(VA_YESNO, "Replace the file?", fname) == YES)
            break;
    }
    return save_to();
}

void file_save_as(void) { save_as(); }

void file_save(void)
{
    if (!docname[0]) {
        save_as();
        return;
    }
    strcpy(fname, docname);
    save_to();
}

/* the changes kept or not: 1 to go on (saved, or not wanted), 0 cancelled */
static unsigned char ask_save(void)
{
    unsigned char r;
    if (!dirty)
        return 1;
    ph_hide();
    strcpy(tname, "Save the changes to ");
    strcat(tname, docname[0] ? docname : "Untitled");
    strcat(tname, "?");
    rec_hold();
    r = co_alert(VA_YNC, tname, "Unsaved changes are lost.");
    if (r == CANCEL)
        return 0;
    if (r == YES) {
        if (docname[0]) {
            strcpy(fname, docname);
            return !save_to();
        }
        return !save_as();
    }
    return 1;
}

void file_quit_ok(void) { f_ok = ask_save(); }

/* fname opened: 0 done (else the song is a new one and the alert said why) */
static unsigned char open_name(void)
{
    unsigned char r;
    eng_stop();
    SetPointer(PTR_BUSY);
    fh = FOpen(fname, 'r');
    if (fh < 2) {
        SetPointer(PTR_ARROW);
        LOG2("CO OPEN FAILED ", fname);
        alert("The song could not be opened", "The file was not found.");
        return 1;
    }
    r = vr_progress(pr_open, load);     /* (V522) */
    FClose(fh);
    SetPointer(PTR_ARROW);
    if (r) {
        song_new();
        LOG2("CO REFUSED ", badid);
        strcpy(tname, bad);
        if (badid[0] >= 'A' && badid[0] <= 'Z') {
            strcat(tname, " (");
            strcat(tname, badid);
            strcat(tname, ")");
        }
        redraw();
        alert("The song could not be opened", tname);
        return 1;
    }
    strcpy(docname, fname);
    song_apply();
    dirty = 0;
    cur_t = trk[1].kind ? 0 : 1;
    redraw();
    LOG2("CO OPENED ", fname);
    return 0;
}

void file_open(void)
{
    if (!ask_save())
        return;
    ph_hide();
    fname[0] = 0;
    if (!dialog(VRF_OPEN, ti_open))
        return;
    open_name();
}

void file_open_doc(void)
{
    strcpy(fname, docname);
    docname[0] = 0;
    open_name();
}

void file_revert(void)
{
    if (!docname[0] || !dirty)
        return;
    ph_hide();
    rec_hold();
    if (co_alert(VA_OKCANCEL, "Go back to the saved song?", "Changes since the save are lost.") != OK)
        return;
    strcpy(fname, docname);
    open_name();
}

void file_new(void)
{
    if (!ask_save())
        return;
    song_new();
    tpl_mode = 1;                       /* (V232) its template chosen first */
    redraw();
    LOG("CO NEW");
}

#ifdef CO_TEST
void t_save_as(void) { save_to(); }        /* (the name in fname) */
void t_open(void) { open_name(); }
#endif

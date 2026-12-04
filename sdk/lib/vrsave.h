/* Veranda SDK: saving a document safely (lib/veranda.lib; DECISIONS
   V640-V649). Each routine is an object of its own: a program links only
   what it calls.

   The way to save: write the whole document to a temporary file of a
   short fixed name in the same folder (10 characters at most, as
   "~VEDIT.TMP": a card's rename command holds "R:", both names and "="
   in 80 bytes), then vr_commit(temp, name). The old file is never
   deleted before the new one has its name:
     1. a backup of an earlier save that went wrong (VR_BAK) is deleted;
     2. the old file is renamed VR_BAK (none: a new document);
     3. the temporary file is renamed to the name;
     4. VR_BAK is deleted. When the card refuses that because the old
        file is read-only, the new file goes back to the temporary name
        and the old one to its name (VC_RDONLY).
   When step 3 fails the old file is renamed back. The temporary file is
   never deleted here: after any error but VC_LONG it holds the work. */
#ifndef VRSAVE_H
#define VRSAVE_H

#define VR_BAK    "~BAK.TMP"    /* the old file while it is replaced */

#define VC_OK     0     /* saved: the file of that name is the new one */
#define VC_LONG   1     /* the names too long for one rename command:
                           nothing was changed */
#define VC_RDONLY 2     /* the old file is read-only (locked): it is as it
                           was; the new one is the temporary file */
#define VC_FAIL   3     /* the card did not take the new name: the old file
                           is as it was (or there was none); the new one is
                           the temporary file */
#define VC_BAK    4     /* as VC_FAIL, but the old file could not be renamed
                           back either: it is VR_BAK */

/* the temporary file tmp (written whole and closed) becomes name, both in
   the current folder: VC_OK or an error above */
unsigned char __fastcall__ vr_commit(const char *tmp, const char *name);

/* a line that says what an error of vr_commit means for the user's
   files ("" for VC_OK) */
const char *__fastcall__ vr_commit_text(unsigned char e);

/* "Save the changes to name?": YES, NO or CANCEL (veranda.h; the keys:
   Return or Y Yes, N No, Esc Cancel). A dialog box of the kernel's
   (DoDlgBox), for programs without room for vralert.h's vr_alert; the
   menus must be closed. name 0 or "": "Untitled". */
unsigned char __fastcall__ vr_ask_save(const char *name);

/* "Replace the file name?" (Save As onto a file that is there): YES or
   NO (Return or Y Yes, N or Esc No) */
unsigned char __fastcall__ vr_ask_replace(const char *name);

/* a GEOS (CVT) file's own name, the 16 characters of its directory entry
   (the record files a program builds under a temporary name: their entry
   then says the document's name, as SaveFile writes it): 0 or the error */
unsigned char __fastcall__ vr_cvt_name(const char *file, const char *name);

#endif

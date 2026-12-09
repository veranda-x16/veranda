/* Veranda PDF on the X16: a refusal's box and the page last read in each
   document (overlay 13, with the SDK's vralert, so that
   overlay 1 has room for the contents; DECISIONS V594, V595).

   alert_x   ui.c's refuse through the door, its reason in oarg: DE_
             (doc_open's) or R_ (ui.c's); its texts here (the box reads
             them with this bank mapped)
   lp_get    the page last read in the open document (kobj; 0 none)
   lp_put    kobj remembered as its page (0: forgotten)

   PDF.PAGES in the system's data folder (//VERANDA/.SYSTEM/:, else the
   root, as the scraps: the folder stays as it is), 16 records of 10
   bytes, the last read first: the document (two 16-bit hashes of its
   folder and name, its size) and its page. Read and written through
   main RAM (sbuf: the file's calls write there).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vralert.h>
#include <string.h>
#include "pdf.h"

#pragma code-name ("OVERLAY13")
#pragma rodata-name ("OVL13RO")
#pragma bss-name ("OVL13BSS")
#pragma static-locals (on)

/*---------------------------------------------------------------
  the page last read
 ---------------------------------------------------------------*/
#define LPN 16
#define LPR 10
extern u8 sbuf[256];
extern char line[100];
extern char fname[64];
static const char *const dirs[2] = { VR_DATAPATH, VR_ROOTPATH };
static u16 kh[4];                       /* the document: two hashes, its size */

static void FASTCALL kadd(const u8 *p)
{
    for (; *p; ++p) {
        kh[0] = (kh[0] << 5) + kh[0] + *p;
        kh[1] = (kh[1] << 3 | kh[1] >> 13) ^ *p;
    }
}

static u8 FASTCALL lp_open(u8 d, u8 mode)
{
    u8 h;
    strcpy(line, dirs[d]);
    strcat(line, "PDF.PAGES");
    h = FOpen(line, mode);
    /* (the kernel's stream.s: a refused open returns its free slot, 0-2,
       not a handle; the PDF holds a stream whenever this runs, so a
       handle of ours is 3 or 4: a 2 is another stream, never closed
       here. An open that CMDR-DOS made for a file not there: closed) */
    if (h < 3 || h > 4)
        return 0;
    if (dosStatus < 20)
        return h;
    FClose(h);
    return 0;
}

/* the records in sbuf (none: zeros) -> the document's (LPN: none) */
static u8 lp_read(void)
{
    u8 h, d;
    u8 *p;
    memset(sbuf, 0, LPN * LPR);
    for (d = 0; d < 2; ++d)
        if ((h = lp_open(d, 'r')) != 0) {
            FRead(h, sbuf, LPN * LPR);
            FClose(h);
            break;
        }
    kh[0] = 5381;
    kh[1] = 0;
    kadd((const u8 *)curDirName);
    kadd((const u8 *)"/");
    kadd((const u8 *)fname);
    memcpy(kh + 2, &fsize, 4);
    for (d = 0, p = sbuf; d < LPN; ++d, p += LPR)
        if (!memcmp(p, kh, 8))
            break;
    return d;
}

u8 lp_get(void)
{
    u8 i = lp_read();
    kobj = i < LPN ? *(u16 *)(sbuf + i * LPR + 8) : 0;
    return 0;
}

u8 lp_put(void)
{
    u8 i = lp_read(), h, d;
    if (i == LPN) {
        if (!kobj)
            return 0;
        i = LPN - 1;
    }
    memmove(sbuf + LPR, sbuf, i * LPR);
    if (kobj) {
        memcpy(sbuf, kh, 8);
        *(u16 *)(sbuf + 8) = kobj;
    } else {
        memmove(sbuf, sbuf + LPR, (LPN - 1) * LPR);
        memset(sbuf + (LPN - 1) * LPR, 0, LPR);
    }
    for (d = 0; d < 2; ++d)
        if ((h = lp_open(d, 'w')) != 0) {
            FWrite(h, sbuf, LPN * LPR);
            FClose(h);
            break;
        }
    return 0;
}

/*---------------------------------------------------------------
  a refusal's box
 ---------------------------------------------------------------*/

extern const unsigned char vr_icon[128];
extern u8 oarg;
#define R_NOOPEN 10
#define R_NOTEXT 11

u8 alert_x(void)
{
    const char *h, *t;
    switch (oarg) {
    case DE_NOTPDF:
        h = "This is not a PDF file";
        t = "It does not start as a PDF file does, so Veranda PDF cannot show it.";
        break;
    case DE_ENCRYPT:
        h = "This PDF needs a password";
        t = "It is encrypted with a password that must be typed to open it, and Veranda PDF does not ask "
            "for passwords. Save or print it again without the password on another computer.";
        break;
    case DE_CRYPT:
        h = "This PDF's encryption cannot be read";
        t = "It is encrypted in a way Veranda PDF does not know (such as AES-256). Save or print it "
            "again without protection on another computer.";
        break;
    case DE_NOPAGES:
        h = "This PDF has no pages";
        t = "Its page list is empty or cannot be read.";
        break;
    case R_NOOPEN:
        h = "The file cannot be opened";
        t = "It may have been moved, or the card cannot be read.";
        break;
    case R_NOTEXT:
        h = "No text in this PDF";
        t = "Its pages are pictures only (a scanned document?). Veranda PDF shows the text of a PDF, "
            "not its pictures.";
        break;
    default:
        h = "This PDF cannot be read";
        t = "Its structure is damaged and could not be repaired.";
    }
    vr_alert_icon = vr_icon;
    return vr_alert(VA_OK, h, t);
}

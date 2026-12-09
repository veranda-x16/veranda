/* Veranda Console (DECISIONS V406): a name typed alone, started as the
   desktop's double click would (bank B_CMD, beside cmd.c; util.c's door
   try_file comes here): an X16 program (.PRG: BASIC runs it, the console
   closes), a BASIC program (.bas: loaded and run here), a script (.BAT:
   its lines typed one after the other), a Veranda application (the desktop
   starts it, the console waits aside), a document (its application opens
   it, the console closes).

   MIT licence (LICENSE). */
#include <string.h>
#include "con.h"
#include "kwrap.h"


/* path p: its folder (absolute: dir; "?" when there is none) and its
   last part (the returned pointer, in p) */
static char *split(char *p)
{
    static char keep[PATHMAX + 1];
    char *s = strrchr(p, '/');
    if (!s) {
        strcpy(dir, cwd);
        return p;
    }
    *s = 0;
    if (s == p)
        strcpy(dir, "/");
    else {
        strcpy(keep, cwd);
        if (cd_to(p)) {
            *s = '/';
            strcpy(dir, "?");
            return s + 1;
        }
        strcpy(dir, cwd);
        cd_to(keep);
    }
    *s = '/';
    return s + 1;
}

static unsigned char go(void)           /* into dir; 0 if it is there */
{
    if (dir[0] == '?')
        return 1;
    return ChDir(dir);
}

static void back(void)
{
    ChDir(cwd);
}

/*---------------------------------------------------------------
  a name typed alone: a program, a script, an application, a document
 ---------------------------------------------------------------*/
static unsigned char exists(const char *n)
{
    unsigned char h = FOpen(n, 'r');
    if (h < 2 || h > 9)
        return 0;
    FClose(h);
    return dosStatus < 20;
}

static void prg_run(void);
static void app_start(void);
static void doc_open(void);
static const char *const exts[5] = { "", ".PRG", ".BAS", ".BAT", ".cvt" };
static char src[PATHMAX + 2];

void d_try(void)
{
    unsigned char i, l, b, h;
    unsigned int n;
    char *f, *s = xa;
    xr = 0;
    if (*s == '"')
        arg(s, src);
    else
        strcpy(src, s);
    l = strlen(src);
    if (!l || l > PATHMAX || strpbrk(src, "=(;:\"<>+*,?"))
        return;
    f = split(src);
    if (go())
        return;
    for (i = 0; i < 5; ++i) {
        strcpy(t2, f);
        strcat(t2, exts[i]);
        if (exists(t2))
            break;
    }
    back();
    if (i == 5)
        return;
    xr = 1;
    /* t2: the file's name in dir */
    if (is_ext(t2, ".BAS")) {
        strcpy(t1, dir);
        if (t1[1])
            strcat(t1, "/");
        strcat(t1, t2);
        bas_load(t1, 1);
        return;
    }
    if (is_ext(t2, ".BAT")) {
        b = BankAlloc(1);
        go();
        h = FOpen(t2, 'r');
        back();
        if (!b || h < 2 || h > 9) {
            if (b)
                BankFree(b);
            if (h >= 2 && h <= 9)
                FClose(h);
            scr_line("The script could not be read.");
            return;
        }
        n = k_bread(h, b);
        FClose(h);
        feed_text(b, n);
        feed_script_on();
        return;
    }
    if (is_ext(t2, ".PRG")) {
        prg_run();
        return;
    }
    if (is_ext(t2, ".cvt")) {
        t2[strlen(t2) - 4] = 0;
        go();
        longNames = LONG_NAMES;
        i = FindFile(t2) == 0 && GetFHdrInfo((void *)dirEntryBuf) == 0;
        back();
        if (!i) {
            scr_line("This is not a Veranda program or document.");
            return;
        }
        if (dirEntryBuf[OFF_GFILE_TYPE] == APPLICATION) {
            app_start();
            return;
        }
        if (dirEntryBuf[OFF_GFILE_TYPE] == DESK_ACC) {
            scr_line("A desk accessory opens from the desktop.");
            return;
        }
    }
    doc_open();
}

/* a Veranda application (t2): the desktop starts it (V198's START.REQ)
   while the console waits aside, in the dock */
static char req[PATHMAX * 2 + 4];
static void app_start(void)
{
    unsigned char h;
    strcpy(req, dir);
    if (req[1])
        strcat(req, "/");
    strcat(req, t2);
    strcat(req, "\r");
    if (ChDir(VR_DATADIR) == 0 && (h = FOpen("START.REQ", 'w')) >= 2 && h <= 9) {
        k_write(h, req, strlen(req));
        FClose(h);
        back();
        scr_puts("Starting ");
        scr_puts(t2);
        scr_line(": the console waits in the dock (Alt+Tab brings it back).");
        scr_show();
        TaskCtl(TASK_ASIDE, 0, 0);
        return;
    }
    back();
    scr_line("The desktop could not be asked to start it.");
}

/* a document (t2): the application that opens it (a GEOS document: its
   parent's class; another file: one whose info block names its
   extension), here, in /VERANDA/APPS and (V490) its category folders,
   /VERANDA or the top folder, as the desktop's double click; the console
   ends */
#define CAT_(n) VR_APPSDIR "/" n
#define NHOMES 11
static const char *const homes[NHOMES] = { VR_APPSDIR, CAT_("Office"), CAT_("Graphics"), CAT_("Music and Video"),
    CAT_("Internet"), CAT_("Programming"), CAT_("Tools"), CAT_("Games"), CAT_("AI"), VR_SYSDIR, "/" };
static char cls[13], ext[5], app[18];
static void doc_open(void)
{
    unsigned char i, k, m, g = 0, j;
    const char *e;
    go();
    longNames = LONG_NAMES;
    if (FindFile(t2) == 0 && GetFHdrInfo((void *)dirEntryBuf) == 0 && dirEntryBuf[OFF_GFILE_TYPE] == APPL_DATA) {
        memcpy(cls, (char *)fileHeader + 117, 12);
        cls[12] = 0;
        g = 1;
    }
    back();
    if (!g) {
        e = strrchr(t2, '.');
        if (!e || !e[1] || strlen(e + 1) > 4) {
            scr_line("No program opens this file.");
            return;
        }
        memset(ext, ' ', 4);
        for (i = 0; e[1 + i]; ++i)
            ext[i] = upc(e[1 + i]);
        ext[4] = 0;
    }
    for (k = 0; k <= NHOMES; ++k) {
        if (k ? ChDir(homes[k - 1]) : go())
            continue;
        if (g) {
            if (k_types(APPLICATION, 1, cls) == 0) {
                strcpy(app, (char *)io);
                goto found;
            }
            continue;
        }
        m = 15 - k_types(APPLICATION, 15, 0);
        for (i = 0; i < m; ++i) {
            strcpy(app, (char *)io + 17 * i);
            if (FindFile(app) == 0 && GetFHdrInfo((void *)dirEntryBuf) == 0)
                for (j = 0; j < 16; j += 4)
                    if (fileHeader[144 + j] && !memcmp((char *)fileHeader + 144 + j, ext, 4))
                        goto found;
        }
    }
    back();
    scr_line("No program opens this file.");
    return;
found:
    scr_puts("Opening ");
    scr_puts(t2);
    scr_puts(" with ");
    scr_puts(app);
    scr_line(": the console closes.");
    scr_show();
    strcpy((char *)curDirName, dir);
    longNames = LONG_NAMES;
    i = k_getfile(app, t2);
    back();
    cwd_set();
    scr_puts("It could not start: ");
    say_err(i);
}

/* an X16 program (t2): BASIC runs it, as the desktop's double click
   (shell/prg.c, DECISIONS V197): Veranda stays in memory and comes back
   after it, to the desktop (the console is not kept) */
#define SCRIPT  0xBF00
#define MAXPRG  (0x9F00 - 0x0801 + 2)
static unsigned char rbk;
static char *num(unsigned int n, char *p)
{
    char t[6];
    unsigned char i = 0;
    do {
        t[i++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (i)
        *p++ = t[--i];
    *p = 0;
    return p;
}

static char sc[PATHMAX * 2 + 64];
static void prg_run(void)
{
    unsigned char h;
    unsigned long sz = 0;
    go();
    h = FOpen(t2, 'r');
    io[0] = io[1] = 0;
    if (h >= 2 && h <= 9) {
        FRead(h, io, 2);
        if (!FSize(h))
            sz = r0 | (unsigned long)r1 << 16;
        FClose(h);
    }
    back();
    if (io[0] != 0x01 || io[1] != 0x08) {
        scr_line("BASIC cannot RUN this: it loads elsewhere.");
        return;
    }
    if (sz > MAXPRG) {
        scr_line("It is too big to run beside Veranda.");
        return;
    }
    strcpy(t1, "Run ");
    strcat(t1, t2);
    strcat(t1, "?");
    if (!ask_box(t1, "BASIC runs it; the desktop comes back", "when it ends (the console closes).")) {
        scr_line("Not run.");
        return;
    }
    strcpy(sc, "DOS\"CD:");
    strcat(sc, dir);
    strcat(sc, "\"\rLOAD\"");
    strcat(sc, t2);
    strcat(sc, "\",8\rRUN\rDOS\"CD:");
    strcat(sc, ChDir(VR_SYSDIR) ? "/" : VR_SYSDIR);
    strcat(sc, "\"\rLOAD\"RBOOT\",8\rRUN\r");
    __asm__("sec");
    __asm__("jsr $FF99");
    __asm__("sta %v", rbk);
    --rbk;
    strcpy((char *)curDirName, dir);
    k_bput(rbk, SCRIPT, sc, strlen(sc) + 1);
    strcpy(t1, "EXEC$BF00,");
    num(rbk, t1 + 10);
    strcpy(t2, "EXEC");
    num((unsigned int)t1, t2 + 4);
    k_tobasic(t2);
}

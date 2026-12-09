/* Veranda Asm: the window (DECISIONS V754), overlay 2 (appBank).

   One window: the toolbar (Open, Edit, Assemble, Run, the output's
   kind), the source, the output, the result and the time, then the
   errors and warnings, a line each ("file:line: message"; Up, Down,
   PgUp, PgDn scroll them). Menus: Veranda Asm (About, Quit), File (Open
   source, Edit source), Build (Assemble, Assemble and run, the output's
   kind).

   The source is edited in Veranda Edit (V755, hand.c): with Veranda Edit
   in the dock, Edit source puts the assembler aside too (Alt+Tab and the
   dock go between them, each as it was); else it starts Veranda Edit on
   the source (the assembler ends; a double click on the source starts
   it again with it). A program may ask for a build with ASM.REQ (read
   at the start). Run asks the desktop to start the program written
   (START.REQ) and puts the assembler aside, with no work banks held.

   MIT licence (see LICENSE). */
#include <string.h>
#include <veranda.h>
#include <vr.h>
#include <vrpath.h>
#include <vrchoose.h>
#include <theme.h>
#include "../sysui/sysui.h"
#include "as.h"
#include "x16.h"

/* (its variables in main RAM are x16.c's: cc65 puts a file's
   uninitialised variables where its last bss-name says) */
#define res ui_res
#define erec ui_erec
#define line_buf ui_line

#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma bss-name ("OVL2BSS")

#define C_ASM 1
#define C_RUN 2
#define C_REQ 3                         /* (the test build: ASM.REQ read again) */
#define C_SRC 4                         /* (the test build: t_path assembled) */

static unsigned int top;                /* the first message shown */
static unsigned char have;              /* a build was tried: its result shown */
static unsigned int pl;                 /* (progress) */

static const struct btn tools[5] = {
    { 1, 8, "Open" }, { 10, 8, "Edit" }, { 19, 11, "Assemble" }, { 31, 7, "Run" }, { 39, 14, "Output: .cvt" } };
static const struct btn tools_prg = { 39, 14, "Output: .prg" };
#define NTOOLS 5

#define Y0 (BODY_TOP + 8)
#define YHEAD (Y0 + 5 * LINE_H + 8)
#define YLIST (YHEAD + LINE_H + 4)
#define NROWS ((BODY_BOT - 16 - YLIST) / LINE_H)

/*---------------------------------------------------------------- texts */
static char *__fastcall__ hex4(char *p, unsigned int v)
{
    return ui_hex(p, v, 4);
}

static void source_line(void)
{
    char *p = line_buf;
    if (!src_name[0]) {
        ui_pair(Y0, "Source", "none: File > Open source (Ctrl O)");
        return;
    }
    strcpy(p, (const char *)curDirName);
    if (p[1])
        strcat(p, "/");
    strncat(p, src_name, sizeof line_buf - 1 - strlen(p));
    ui_pair(Y0, "Source", p);
}

static void draw_tools(void)
{
    static struct btn t[NTOOLS];
    memcpy(t, tools, sizeof t);
    if (out_kind)
        t[4] = tools_prg;
    ui_toolbar(t, NTOOLS, 0xFF);
    ui_pair(Y0 + LINE_H, "Output",
            out_kind ? "a raw program for BASIC (.prg: its load address, its bytes)"
                     : "a Veranda program (.cvt, as vpack packs it)");
}

static char *__fastcall__ cat_num(char *p, unsigned long v)
{
    return ui_num(p + strlen(p), v);
}

static void result_lines(void)
{
    char *p = line_buf;
    if (!have) {
        ui_pair(Y0 + 2 * LINE_H, "Result", "");
        ui_pair(Y0 + 3 * LINE_H, "Written", "");
        ui_pair(Y0 + 4 * LINE_H, "Time", "");
        return;
    }
    if (res == 2) {
        ui_pair(Y0 + 2 * LINE_H, "Result", "Not enough memory: 12 free RAM banks are needed");
        ui_pair(Y0 + 3 * LINE_H, "Written", "nothing");
        ui_pair(Y0 + 4 * LINE_H, "Time", "");
        return;
    }
    p[0] = 0;
    if (nerr) {
        cat_num(p, nerr);
        strcat(p, nerr == 1 ? " error" : " errors");
    } else
        strcpy(p, "No errors");
    if (nwarn) {
        strcat(p, ", ");
        cat_num(p, nwarn);
        strcat(p, nwarn == 1 ? " warning" : " warnings");
    }
    if (!nerr) {
        strcat(p, ": ");
        cat_num(p, out_len);
        strcat(p, " bytes at ");
        hex4(p + strlen(p), load_addr);
        if (bss_len) {
            strcat(p, ", BSS ");
            cat_num(p, bss_len);
        }
    }
    ui_pair(Y0 + 2 * LINE_H, "Result", p);
    if (nerr)
        strcpy(p, "nothing (the errors below)");
    else if (pk_err)
        strcpy(p, pk_err);
    else {
        strcpy(p, pk_name);
        if (pk_hdr[0]) {
            strcat(p, " (header ");
            strcat(p, pk_hdr);
            strcat(p, ")");
        } else if (!out_kind)
            strcat(p, " (no header: the defaults)");
    }
    ui_pair(Y0 + 3 * LINE_H, "Written", p);
    p[0] = 0;
    cat_num(p, lines_done);
    strcat(p, " lines, ");
    cat_num(p, pass);
    strcat(p, " passes, ");
    cat_num(p, nsyms);
    strcat(p, " symbols; ");
    if (as_secs < 10)
        strcat(p, "under a second");
    else {
        cat_num(p, as_secs / 10);
        strcat(p, " s, about ");
        cat_num(p, (unsigned long)lines_done * pass * 10 / as_secs);
        strcat(p, " lines a second");
    }
    ui_pair(Y0 + 4 * LINE_H, "Time", p);
}

/* message i as "file:line: text" in line_buf */
static void __fastcall__ msg_text(unsigned int i)
{
    char *p = line_buf;
    unsigned int ln;
    BankCopy((void *)(0xA000 + i * ERR_SIZE), erec, ERR_SIZE, bank_errs, 0);
    strcpy(p, erec[0] < nfiles ? fname[erec[0]] : "?");
    strcat(p, ":");
    ln = erec[1] | erec[2] << 8;
    cat_num(p, ln);
    strcat(p, erec[3] ? ": warning: " : ": ");
    strncat(p, (const char *)erec + 4, sizeof line_buf - 1 - strlen(p));
}

static void list(void)
{
    unsigned char r;
    unsigned int i;
    ui_clear(YHEAD, BODY_BOT);
    if (!have || res == 2)
        return;
    if (!n_msgs) {
        ui_text(16, YHEAD, "No errors or warnings.", 1);
        return;
    }
    ui_text(16, YHEAD, "Errors and warnings (Up, Down, PgUp, PgDn; Ctrl E: edit the source):", 1);
    for (r = 0; r < NROWS; ++r) {
        i = top + r;
        if (i >= n_msgs)
            break;
        msg_text(i);
        ui_text(16, YLIST + r * LINE_H, line_buf, 0);
    }
    if (n_msgs > NROWS) {
        strcpy(line_buf, "Shown: ");
        cat_num(line_buf, top + 1);
        strcat(line_buf, "-");
        cat_num(line_buf, top + r);
        strcat(line_buf, " of ");
        cat_num(line_buf, n_msgs);
        ui_text(16, YLIST + NROWS * LINE_H, line_buf, 0);
    }
}

static void draw(void)
{
    ui_clear(BODY_TOP, BODY_BOT);
    draw_tools();
    source_line();
    result_lines();
    list();
}

static void __fastcall__ status(const char *s)
{
    ui_status(s, "Veranda Asm 1.0");
}

/*---------------------------------------------------------------- building */
static void progress(void)
{
    char *p = line_buf;
    if (++pl & 3)
        return;
    strcpy(p, "Assembling: pass ");
    cat_num(p, pass);
    strcat(p, ", line ");
    cat_num(p, cur_line);
    strcat(p, " of ");
    strncat(p, fname[cur_file], 24);
    status(p);
}

static void __fastcall__ set_base(void)
{
    char *e;
    strncpy(src_base, src_name, sizeof src_base - 1);
    src_base[sizeof src_base - 1] = 0;
    e = strrchr(src_base, '.');
    if (e && e != src_base)
        *e = 0;
}

/* assemble the source, write the program; 1 when it was written */
static unsigned char build(void)
{
    if (!src_name[0]) {
        ui_message("There is no source yet.", "File > Open source (Ctrl O) chooses one.");
        return 0;
    }
    ui_busy = 1;
    have = 1;
    top = 0;
    pk_err = 0;
    pk_name[0] = pk_hdr[0] = 0;
    set_base();
    status("Assembling...");
    ChDir((char *)curDirName);
    as_progress_ui = progress;
    res = as_run(src_name);
    last_ok = 0;
    if (res == 0) {
        status("Writing the program...");
        call_pack(pack_out);
        last_ok = !pk_err;
    }
    work_free();
    draw();
    status(res == 2 ? "Not enough memory" : nerr ? "Errors: nothing written" :
           pk_err ? "Not written" : "Assembled and written");
    ui_busy = 0;
#ifdef ASM_TEST
    {
        extern void t_built(void);
        call_test(t_built);
    }
#endif
    return last_ok;
}

/* the desktop asked to start the program written (V198's START.REQ),
   the assembler put aside (hand.c) */
static void run(void)
{
    if (out_kind) {
        ui_message("A raw .prg runs from BASIC, not on Veranda.", "Output: .cvt makes a Veranda program to run.");
        return;
    }
    if (!last_ok)
        return;
    status("Running it: the assembler waits in the dock (Alt+Tab)");
    if (call_hand(hand_run))
        ui_message("The desktop could not be asked to start it.", pk_name);
}

static void do_asm(void)
{
    build();
}

static void assemble_run(void)
{
    if (build())
        run();
}

/*---------------------------------------------------------------- files */
static void open_src(void)
{
    char *name = (char *)iobuf;
    strcpy(name, src_name);
    vr_file_max = VRF_NAME;
    if (!file_dlg(VRF_OPEN, "Open the source", name))
        return;
    strncpy(src_name, name, sizeof src_name - 1);
    have = 0;
    n_msgs = 0;
    last_ok = 0;
    draw();
    status("Ctrl B assembles, Ctrl R assembles and runs");
}

static void edit_src(void)
{
    if (!src_name[0]) {
        open_src();
        if (!src_name[0])
            return;
    }
    switch (call_hand(hand_edit)) {
    case 0:
        status("Veranda Edit is in the dock: the assembler waits there too (Alt+Tab)");
        break;
    case 1:
        ui_message("Veranda Edit was not found.", "It is in /VERANDA/APPS/Office.");
        break;
    default:
        ui_message("Veranda Edit could not start.", "");
    }
}

/*---------------------------------------------------------------- menus */
static void m_about(void), m_quit(void), m_open(void), m_edit(void), m_asm(void), m_run(void), m_kind(void);

struct item { const char *text; unsigned char type; void *p; };
struct menu2 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[2]; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };

/* (the menus and their texts in DATA, in main RAM, where the kernel
   reads them: char arrays, as cc65 puts string literals where the file's
   last rodata-name says) */
#define IH 14
static char t_app[] = "Veranda Asm", t_file[] = "File", t_build[] = "Build";
static char t_about[] = "About Veranda Asm...", t_quit[] = "\x1f" "Quit\tCtrl Q";
static char t_open[] = "Open source...\tCtrl O", t_edit[] = "Edit source\tCtrl E";
static char t_asm[] = "Assemble\tCtrl B", t_run[] = "Assemble and run\tCtrl R";
static char t_okind[] = "\x1f" "Output: .cvt or .prg\tCtrl T";
static struct menu2 mapp = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { t_about, MENU_ACTION, m_about }, { t_quit, MENU_ACTION, m_quit } } };
static struct menu2 mfile = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { t_open, MENU_ACTION, m_open }, { t_edit, MENU_ACTION, m_edit } } };
static struct menu3 mbuild = { 14, 14 + 3 * IH, 0, 0, VERTICAL | 3, {
    { t_asm, MENU_ACTION, m_asm }, { t_run, MENU_ACTION, m_run }, { t_okind, MENU_ACTION, m_kind } } };
static struct menu3 mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 3, {
    { t_app, SUB_MENU, &mapp }, { t_file, SUB_MENU, &mfile }, { t_build, SUB_MENU, &mbuild } } };
static const char *const barnames[3] = { t_app, t_file, t_build };
static const char *const longest[3] = { t_about, t_open, t_okind };
static unsigned int *const lefts[3] = { &mapp.left, &mfile.left, &mbuild.left };
static unsigned int *const rights[3] = { &mapp.right, &mfile.right, &mbuild.right };
static unsigned int barx[3], barl[3];

static void kind(void)
{
    out_kind ^= 1;
    last_ok = 0;
    draw_tools();
}

static void quit(void)
{
    work_free();
    EnterDeskTop();
}

static void m_about(void)
{
    GotoFirstMenu();
    ui_message("Veranda Asm 1.0, MIT licence.", "65C02 assembly in ca65's syntax, on the X16.");
}

static void m_quit(void) { GotoFirstMenu(); quit(); }
static void m_open(void) { GotoFirstMenu(); open_src(); }
static void m_edit(void) { GotoFirstMenu(); edit_src(); }
static void m_asm(void) { GotoFirstMenu(); do_asm(); }
static void m_run(void) { GotoFirstMenu(); assemble_run(); }
static void m_kind(void) { GotoFirstMenu(); kind(); }

/*---------------------------------------------------------------- input */
static void __fastcall__ scroll(int d)
{
    long t = (long)top + d;
    unsigned int max = n_msgs > NROWS ? n_msgs - NROWS : 0;
    if (t < 0)
        t = 0;
    if (t > (long)max)
        t = max;
    if ((unsigned int)t != top) {
        top = (unsigned int)t;
        list();
    }
}

static void press(void)
{
    unsigned int x = mouseXPos, y = mouseYPosW;
    if (mouseData & 0x80)
        return;
    if (y >= TOOL_TOP && y < BODY_TOP) {
        switch (ui_tool_at(tools, NTOOLS, x)) {
        case 0: open_src(); break;
        case 1: edit_src(); break;
        case 2: do_asm(); break;
        case 3: assemble_run(); break;
        case 4: kind(); break;
        }
    } else if (y >= YLIST && have && n_msgs && x < 600)
        edit_src();
}

static void key(void)
{
    unsigned char k = keyData, ctrl = (keyDataMods & (2 | KEYM_ARROW)) == 2;
    if (ctrl) {
        switch (k) {
        case 'q' - 96: quit(); return;
        case 'o' - 96: open_src(); return;
        case 'e' - 96: edit_src(); return;
        case 'b' - 96: do_asm(); return;
        case 'r' - 96: assemble_run(); return;
        case 't' - 96: kind(); return;
        }
    }
    switch (k) {
    case CR: do_asm(); break;
    case KEY_UP: scroll(-1); break;
    case KEY_DOWN: scroll(1); break;
    case KEY_PGUP: scroll(-NROWS); break;
    case KEY_PGDN: scroll(NROWS); break;
    }
}

static void tick(void)
{
#ifdef ASM_TEST
    unsigned char c;
    extern void t_tick(void);
    call_test(t_tick);
    c = t_cmd;
    t_cmd = 0;
    switch (c) {
    case C_ASM: do_asm(); break;
    case C_RUN: assemble_run(); break;
    case C_REQ:
        c = call_hand(hand_req);
        if (c) {
            draw();
            if (c == 2)
                assemble_run();
            else
                do_asm();
        }
        break;
    case C_SRC:
        strcpy(h_path, t_path);
        call_hand(set_source);
        have = 0;
        out_kind = t_kind;
        draw();
        do_asm();
        break;
    }
#endif
}

void __fastcall__ ui_main(unsigned char opts)
{
    unsigned char act;
    dispBufferOn = ST_WR_FORE;
    vr_home(opts);
    SetPattern(0);
    WRectangle(0, 0, 639, 15);
    theme_load();
    theme_palette();
    ui_window("Veranda Asm");
    theme_menus();
    ui_menus(barnames, 3, (unsigned int **)lefts, (unsigned int **)rights, longest, &mbar.right, barx, barl);
    DoMenu((void *)&mbar, 0);
    act = call_hand(hand_req);
    if (!act && (opts & ST_LD_DATA) && dataLongName[0]) {
        strncpy(src_name, (const char *)dataLongName, sizeof src_name - 1);
        act = 3;
    }
    draw();
    status(src_name[0] ? "Ctrl B assembles, Ctrl R assembles and runs" : "File > Open source (Ctrl O) chooses a source");
    otherPressVec = VR_FN(press);
    keyVector = VR_FN(key);
    appMain = VR_FN(tick);
    strcpy(line_buf, "ASM RUNNING");
    LogText(line_buf);
    if (act == 1)
        do_asm();
    else if (act == 2)
        assemble_run();
}

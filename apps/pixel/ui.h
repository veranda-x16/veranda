/* Pixel Editor: the resident screen's parts that cmd.c (overlay 7) uses.
   MIT licence (see LICENSE). */
#ifndef UI_H
#define UI_H

/* the layout (320 x 240) and the chrome's palette entries */
#define EX      24              /* the edit area */
#define EY      16
#define ES      192
#define RX      216             /* the right panel */
#define PVX     226             /* the preview: 64 x 64 */
#define PVY     18
#define PALX    222             /* the palette */
#define PALY    88
#define ROWY    114             /* the row's - and + (bpp < 8) */
#define RGBX    234             /* red, green, blue: 16 cells of 5 */
#define RGBY    172
#define TY      16              /* the tools: 19 a row */
#define TH      19
#define WELLY   152
#define STY     214             /* the status lines */

#define C_BG    0               /* the paper */
#define C_INK   1
#define C_DARK  17              /* (the pointer's entries: fixed colours) */
#define C_WHITE 18
#define C_GRID  19
#define C_LIGHT 20
#define C_CK1   18              /* see-through: a checker */
#define C_CK2   20

struct item { const char *text; unsigned char type; void *p; };
#define MENU(n) struct { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[n]; }

enum { T_PENCIL, T_ERASER, T_LINE, T_RECT, T_BOX, T_FILL, T_PICK, TOOLS };

extern unsigned char tool, seethru, grid, z, ox, oy, nvx, nvy, pvf, playing, speed, dragging;
extern unsigned char disp[256];
extern unsigned char ubank, rbank, ufr[], rfr[], uhead, ucount, rcount, ulevels;
extern int sx_, sy_;
extern const char *ftypes;
extern char tgrid[], tsee[], thdr[];
extern const char *const barnames[];
extern const unsigned char nitems[];
extern void *const menus[];
extern void *const mbarp;               /* the bar (its right edge: word 2) */

void __fastcall__ umove(unsigned char bank, unsigned char i, unsigned char to);
void show_all(void);
void screen_out(unsigned int l, unsigned int t, unsigned int r, unsigned int b);
void edit_out(void);
void preview_out(void);
void palette_area(void);
void fit(void);
void layout(void);
void pal_geom(void);
unsigned char colours(void);
unsigned char __fastcall__ file_dlg(unsigned char m, const char *ttl);
void __fastcall__ set_col(unsigned char c);
void status(void);

/* cmd.c */
void u_status(void);
void __fastcall__ c_run(unsigned char k);
void c_keys(void);
void __fastcall__ c_press(unsigned int mx, unsigned int my);
void __fastcall__ select_tool(unsigned char t);
void __fastcall__ scroll(signed char dx, signed char dy);
void preview_out(void);
extern unsigned char cpr, cw, ch;

#define NBAR 6
#define IH   16

enum {
    K_NEWICON, K_NEWSPRITE, K_NEWTILES, K_SAVEAS, K_SAVE, K_OPEN, K_FROMCVT, K_APPLY, K_SAVEPAL, K_EXPC,
    K_EXPBAS, K_ABOUT, K_DESK, K_QUIT, K_UNDO, K_REDO, K_COPY, K_PASTE, K_CLEAR, K_FLIPH, K_FLIPV, K_ROT,
    K_SHL, K_SHR, K_SHU, K_SHD, K_SMALL, K_W8, K_W16, K_W32, K_W64, K_H8, K_H16, K_H32, K_H64, K_B1, K_B2,
    K_B4, K_B8, K_NEXT, K_PREV, K_INS, K_DUP, K_DEL, K_PLAY, K_FASTER, K_SLOWER, K_ZIN, K_ZOUT, K_GRID,
    K_SEETHRU, K_ROWUP, K_ROWDN, K_HDR, K_LAYOUT, K_FRESH, K_OPENDOC,
    /* (V800-V829) anim.c's n_cmd from here */
    K_DELANIM, K_HBDRAW, K_HBCLEAR, K_ONION, K_ANIMNEXT, K_ANIMNEW, K_ANIMFROM, K_ANIMTO, K_ANIMHOW,
    K_MAPVIEW, K_MAPW, K_MAPH, K_APAINT, K_ASHOW, K_ANAME, K_TRY, K_METAKEEP, K_METANEXT, K_STATUS
};
/* map.c's m_cmd (ga) */
enum { MC_ACOL, MC_COPY, MC_PASTE, MC_SCROLL, MC_ZOOM, MC_FLIP, MC_ENTER, MC_KEEP, MC_META };
extern char tonion[], tanim[], thow[], tmapv[], tmw[], tmh[], tapaint[], tashow[];
void __fastcall__ cmd(unsigned char k);

#endif

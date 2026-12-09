/* ui.h -- what Veranda Radio's window (ui.c, overlay 1) and its menus
   in main RAM (menus.c) share. MIT licence (see LICENSE). */
#ifndef UI_H
#define UI_H
struct item { const char *text; unsigned char type; void *p; };
struct menu2 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[2]; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };
struct menu7 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[7]; };
extern struct menu2 mapp, mst;
extern struct menu7 mplay;
extern struct menu3 mbar;
extern const char t_sh0[], t_sh1[];
extern const char *const barnames[3];
extern const char *const longest[3];
extern unsigned int *const lefts[3];
extern unsigned int *const rights[3];
extern unsigned int barx[3], barl[3];
extern const unsigned char (*const rd_pics)[22];
extern const unsigned char pic_radio[9], pic_playing[9];
/* ui.c's (overlay 1) */
void m_about(void), m_quit(void), m_play(void), m_stop(void), m_next(void), m_prev(void);
void m_loud(void), m_soft(void), m_shuf(void), m_read(void), m_tune(void);
#endif

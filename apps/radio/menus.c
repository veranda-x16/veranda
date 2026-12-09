/*
 * menus.c -- what of Veranda Radio's window the kernel reads, in main RAM:
 * the menus (their structures and texts) and the toolbar's signs for
 * WBitmapUp. The kernel runs in its own RAM banks, so it cannot read an
 * overlay's $A000-$BFFF (ui.c, overlay 1); the routines the menus call are
 * ui.c's (overlay 1 is appBank, mapped when the kernel calls them).
 *
 * MIT licence (see LICENSE).
 */
#include "radio.h"
#include "../midiplay/pics.h"
#include "ui.h"

const unsigned char (*const rd_pics)[22] = pics;
const unsigned char pic_radio[9] = { 0x88, 0x04, 0x08, 0x7F, 0x41, 0x55, 0x41, 0x7F, 0x00 };
const unsigned char pic_playing[9] = { 0x88, 0x40, 0x60, 0x70, 0x78, 0x70, 0x60, 0x40, 0x00 };

#define IH 14
const char t_sh0[] = "\x1f" "Shuffle: off\tS", t_sh1[] = "\x1f" "Shuffle: on\tS";
struct menu2 mapp = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { "About Veranda Radio...", MENU_ACTION, m_about }, { "\x1f" "Quit\tCtrl Q", MENU_ACTION, m_quit } } };
struct menu7 mplay = { 14, 14 + 7 * IH, 0, 0, VERTICAL | 7, {
    { "Play or pause\tSpace", MENU_ACTION, m_play }, { "Stop\tEsc", MENU_ACTION, m_stop },
    { "Next\tRight", MENU_ACTION, m_next }, { "Previous\tLeft", MENU_ACTION, m_prev },
    { "\x1f" "Volume up\t+", MENU_ACTION, m_loud }, { "Volume down\t-", MENU_ACTION, m_soft },
    { t_sh0, MENU_ACTION, m_shuf } } };
struct menu2 mst = { 14, 14 + 2 * IH, 0, 0, VERTICAL | 2, {
    { "Tune in\tReturn", MENU_ACTION, m_tune }, { "Read the stations again", MENU_ACTION, m_read } } };
struct menu3 mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 3, {
    { "Radio", SUB_MENU, &mapp }, { "Play", SUB_MENU, &mplay }, { "Stations", SUB_MENU, &mst } } };
const char *const barnames[3] = { "Radio", "Play", "Stations" };
const char *const longest[3] = { "About Veranda Radio...", "Play or pause\tSpace", "Read the stations again" };
unsigned int *const lefts[3] = { &mapp.left, &mplay.left, &mst.left };
unsigned int *const rights[3] = { &mapp.right, &mplay.right, &mst.right };
unsigned int barx[3], barl[3];

/*
 * panel.h - ncurses panel(3X) library on top of termui.h
 *
 * Panels are windows with a depth order.  update_panels() refreshes the
 * whole deck bottom-to-top into the virtual screen (stdscr is the implicit
 * bottom panel); call doupdate() afterwards.
 */
#ifndef TERMUI_PANEL_H
#define TERMUI_PANEL_H

#include "termui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct panel {
    WINDOW *win;
    struct panel *below;
    struct panel *above;
    const void *user;
} PANEL;

WINDOW *panel_window(const PANEL *pan);
void update_panels(void);
int hide_panel(PANEL *pan);
int show_panel(PANEL *pan);
int del_panel(PANEL *pan);
int top_panel(PANEL *pan);
int bottom_panel(PANEL *pan);
PANEL *new_panel(WINDOW *win);
PANEL *panel_above(const PANEL *pan);
PANEL *panel_below(const PANEL *pan);
int set_panel_userptr(PANEL *pan, const void *ptr);
const void *panel_userptr(const PANEL *pan);
int move_panel(PANEL *pan, int starty, int startx);
int replace_panel(PANEL *pan, WINDOW *win);
int panel_hidden(const PANEL *pan);

/* SCREEN-aware variants (single screen supported) */
PANEL *ground_panel(SCREEN *sp);
PANEL *ceiling_panel(SCREEN *sp);
void update_panels_sp(SCREEN *sp);

#ifdef __cplusplus
}
#endif

#endif /* TERMUI_PANEL_H */

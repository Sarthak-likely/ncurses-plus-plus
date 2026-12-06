/*
 * panel.c - ncurses panel(3X) library implemented on the public termui.h API.
 *
 * The deck is a doubly linked list.  A static pseudo panel wrapping stdscr
 * is always the bottom of the deck (it is never returned to the caller).
 */
#include <stdlib.h>
#include "panel.h"

static PANEL pseudo;              /* stdscr pseudo panel (bottom)          */
static PANEL *deck_top = NULL;    /* topmost panel, NULL = only stdscr     */

static PANEL *bottom(void)
{
    pseudo.win = stdscr;
    pseudo.below = NULL;
    if (deck_top == NULL) {
        pseudo.above = NULL;
        deck_top = &pseudo;
    }
    return &pseudo;
}

static int is_linked(const PANEL *pan)
{
    return pan == &pseudo || pan->below != NULL || pan->above != NULL ||
           deck_top == pan;
}

/* Compute overlap of two windows in screen coordinates. */
static int overlap(WINDOW *a, WINDOW *b, int *y0, int *y1, int *x0, int *x1)
{
    int ay, ax, ah, aw, by, bx, bh, bw;
    if (!a || !b) return 0;
    ay = getbegy(a); ax = getbegx(a); ah = getmaxy(a); aw = getmaxx(a);
    by = getbegy(b); bx = getbegx(b); bh = getmaxy(b); bw = getmaxx(b);
    *y0 = ay > by ? ay : by;
    *x0 = ax > bx ? ax : bx;
    *y1 = (ay + ah < by + bh ? ay + ah : by + bh) - 1;
    *x1 = (ax + aw < bx + bw ? ax + aw : bx + bw) - 1;
    return *y0 <= *y1 && *x0 <= *x1;
}

/* For every line of `src` that is touched inside the overlap with `dst`,
 * touch the corresponding line of `dst`. */
static void propagate(PANEL *src, PANEL *dst)
{
    int y0, y1, x0, x1, y;
    if (src == dst || !src->win || !dst->win) return;
    if (!overlap(src->win, dst->win, &y0, &y1, &x0, &x1)) return;
    for (y = y0; y <= y1; y++) {
        if (is_linetouched(src->win, y - getbegy(src->win)))
            touchline(dst->win, y - getbegy(dst->win), 1);
    }
}

/* Propagate touches of `pan` to all panels of the deck from `start`
 * (NULL = bottom) upward. */
static void panel_update(PANEL *pan, PANEL *start)
{
    PANEL *p = start ? start : bottom();
    for (; p; p = p->above)
        propagate(pan, p);
}

static void touchpan(PANEL *pan)
{
    if (pan->win) touchwin(pan->win);
}

static void unlink_panel(PANEL *pan)
{
    if (pan->above) pan->above->below = pan->below;
    if (pan->below) pan->below->above = pan->above;
    if (deck_top == pan) deck_top = pan->below;
    pan->above = pan->below = NULL;
}

static void hide_linked(PANEL *pan)
{
    if (is_linked(pan)) {
        touchpan(pan);
        panel_update(pan, NULL);
        unlink_panel(pan);
    }
}

WINDOW *panel_window(const PANEL *pan)
{
    return pan ? pan->win : NULL;
}

PANEL *new_panel(WINDOW *win)
{
    PANEL *pan;
    if (!win) return NULL;
    bottom();
    pan = (PANEL *)calloc(1, sizeof *pan);
    if (!pan) return NULL;
    pan->win = win;
    show_panel(pan);
    return pan;
}

int del_panel(PANEL *pan)
{
    if (!pan || pan == &pseudo) return ERR;
    bottom();
    hide_linked(pan);
    free(pan);
    return OK;
}

int hide_panel(PANEL *pan)
{
    if (!pan || pan == &pseudo) return ERR;
    bottom();
    if (!is_linked(pan)) return ERR;
    hide_linked(pan);
    return OK;
}

int panel_hidden(const PANEL *pan)
{
    if (!pan) return ERR;
    bottom();
    return is_linked(pan) ? FALSE : TRUE;
}

int show_panel(PANEL *pan)
{
    if (!pan || pan == &pseudo) return ERR;
    bottom();
    if (deck_top == pan) return OK;
    hide_linked(pan);
    pan->below = deck_top;
    pan->above = NULL;
    deck_top->above = pan;
    deck_top = pan;
    touchpan(pan);
    return OK;
}

int top_panel(PANEL *pan)
{
    return show_panel(pan);
}

int bottom_panel(PANEL *pan)
{
    PANEL *b;
    if (!pan || pan == &pseudo) return ERR;
    b = bottom();
    if (b->above == pan) return OK;
    hide_linked(pan);
    pan->below = b;
    pan->above = b->above;
    if (b->above) b->above->below = pan;
    b->above = pan;
    if (deck_top == b) deck_top = pan;
    touchpan(pan);
    return OK;
}

int move_panel(PANEL *pan, int starty, int startx)
{
    int rc;
    if (!pan || pan == &pseudo) return ERR;
    bottom();
    if (is_linked(pan)) {
        touchpan(pan);
        panel_update(pan, NULL);
    }
    rc = mvwin(pan->win, starty, startx);
    if (rc == OK) touchwin(pan->win);
    return rc;
}

int replace_panel(PANEL *pan, WINDOW *win)
{
    if (!pan || pan == &pseudo || !win) return ERR;
    bottom();
    if (is_linked(pan)) {
        touchpan(pan);
        panel_update(pan, NULL);
    }
    pan->win = win;
    touchwin(win);
    return OK;
}

PANEL *panel_above(const PANEL *pan)
{
    PANEL *b = bottom();
    if (!pan) return b->above;               /* bottom-most user panel */
    if (!is_linked(pan)) return NULL;
    return pan->above;
}

PANEL *panel_below(const PANEL *pan)
{
    PANEL *b = bottom();
    if (!pan) return deck_top == b ? NULL : deck_top;   /* top panel */
    if (!is_linked(pan) || pan->below == b) return NULL;
    return pan->below;
}

int set_panel_userptr(PANEL *pan, const void *ptr)
{
    if (!pan) return ERR;
    pan->user = ptr;
    return OK;
}

const void *panel_userptr(const PANEL *pan)
{
    return pan ? pan->user : NULL;
}

PANEL *ground_panel(SCREEN *sp)
{
    (void)sp;
    return panel_above(NULL);
}

PANEL *ceiling_panel(SCREEN *sp)
{
    (void)sp;
    return panel_below(NULL);
}

void update_panels(void)
{
    PANEL *p;
    if (!stdscr) return;
    bottom();
    /* Propagate damage upward: anything a lower window changes must be
     * redrawn by the panels covering it. */
    for (p = &pseudo; p; p = p->above)
        panel_update(p, p->above);
    for (p = &pseudo; p; p = p->above)
        if (p->win) wnoutrefresh(p->win);
}

void update_panels_sp(SCREEN *sp)
{
    (void)sp;
    update_panels();
}

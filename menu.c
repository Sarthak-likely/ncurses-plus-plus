/*
 * menu.c - ncurses menu(3X) library implemented on the public termui.h API.
 *
 * Items are drawn directly into the menu's subwindow (only the visible
 * rows are rendered); the caller refreshes the menu window as usual.
 */
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"

#define ST_POSTED    0x01
#define ST_IN_DRIVER 0x02

#define ALL_MENU_OPTS (O_ONEVALUE | O_SHOWDESC | O_ROWMAJOR | O_IGNORECASE | \
                       O_SHOWMATCH | O_NONCYCLIC | O_MOUSE_MENU)
#define ALL_ITEM_OPTS (O_SELECTABLE)
#define MAX_SPC_ROWS  3

static char default_mark_static[] = "-";

static MENU default_menu = {
    1, 0,                         /* height, width */
    0, 0,                         /* rows, cols */
    16, 1,                        /* frows, fcols */
    0,                            /* arows */
    0, 0, 1, 0,                   /* namelen, desclen, marklen, itemlen */
    1, 1, 1,                      /* spc_desc, spc_cols, spc_rows */
    NULL, 0,                      /* pattern, pindex */
    NULL, NULL, NULL, NULL,       /* win, sub, userwin, usersub */
    NULL, 0, NULL, 0,             /* items, nitems, curitem, toprow */
    A_REVERSE, A_NORMAL, A_UNDERLINE,
    ' ',
    NULL, NULL, NULL, NULL,
    NULL,
    default_mark_static,
    ALL_MENU_OPTS,
    0
};

static ITEM default_item = {
    { NULL, 0 }, { NULL, 0 }, NULL, NULL, O_SELECTABLE, 0, 0, 0, FALSE, 0, 0
};

#define NORM_MENU(m) ((m) ? (m) : &default_menu)
#define NORM_ITEM(i) ((i) ? (i) : &default_item)

/* ------------------------------------------------------------------ */
/* UTF-8 width helpers                                                 */
/* ------------------------------------------------------------------ */
static int cp_width(unsigned long c)
{
    if (c == 0) return 0;
    if (c < 0x20 || (c >= 0x7f && c < 0xa0)) return 0;
    if ((c >= 0x0300 && c <= 0x036F) || (c >= 0x0483 && c <= 0x0489) ||
        (c >= 0x0591 && c <= 0x05BD) || (c >= 0x0610 && c <= 0x061A) ||
        (c >= 0x064B && c <= 0x065F) || (c >= 0x1AB0 && c <= 0x1AFF) ||
        (c >= 0x1DC0 && c <= 0x1DFF) || (c >= 0x200B && c <= 0x200F) ||
        (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xFE00 && c <= 0xFE0F) ||
        (c >= 0xFE20 && c <= 0xFE2F) || (c >= 0xE0100 && c <= 0xE01EF))
        return 0;
    if ((c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0x303E) ||
        (c >= 0x3041 && c <= 0x33FF) || (c >= 0x3400 && c <= 0x4DBF) ||
        (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xA000 && c <= 0xA4CF) ||
        (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0xF900 && c <= 0xFAFF) ||
        (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60) ||
        (c >= 0xFFE0 && c <= 0xFFE6) || (c >= 0x1F300 && c <= 0x1F64F) ||
        (c >= 0x1F900 && c <= 0x1F9FF) || (c >= 0x20000 && c <= 0x3FFFD))
        return 2;
    return 1;
}

static int u8_width(const char *s, int nbytes)
{
    const unsigned char *p = (const unsigned char *)s;
    const unsigned char *e = p + nbytes;
    int w = 0;
    if (!s) return 0;
    while (p < e && *p) {
        unsigned long c;
        int n, i;
        if (*p < 0x80) { c = *p; n = 1; }
        else if ((*p & 0xE0) == 0xC0) { c = *p & 0x1F; n = 2; }
        else if ((*p & 0xF0) == 0xE0) { c = *p & 0x0F; n = 3; }
        else if ((*p & 0xF8) == 0xF0) { c = *p & 0x07; n = 4; }
        else { p++; w++; continue; }        /* stray byte: count as 1 */
        for (i = 1; i < n; i++) {
            if (p + i >= e || (p[i] & 0xC0) != 0x80) break;
            c = (c << 6) | (p[i] & 0x3F);
        }
        if (i < n) { p++; w++; continue; }
        p += n;
        w += cp_width(c);
    }
    return w;
}

/* Printable: no ASCII control characters (UTF-8 bytes allowed). */
static int printable_string(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    for (; *p; p++)
        if (*p < 0x80 && !isprint(*p)) return 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Layout                                                               */
/* ------------------------------------------------------------------ */
static void call_hook(MENU *m, Menu_Hook h)
{
    if (h) {
        m->status |= ST_IN_DRIVER;
        h(m);
        m->status &= (unsigned short)~ST_IN_DRIVER;
    }
}

static void calc_lengths(MENU *m)
{
    int i, nl = 0, dl = 0, nb = 0;
    for (i = 0; i < m->nitems; i++) {
        ITEM *it = m->items[i];
        if (it->namewidth > nl) nl = it->namewidth;
        if (it->descwidth > dl) dl = it->descwidth;
        if (it->name.length > nb) nb = it->name.length;
    }
    m->namelen = (short)nl;
    m->desclen = (short)((m->opt & O_SHOWDESC) ? dl : 0);
    m->marklen = (short)(m->mark ? u8_width(m->mark, (int)strlen(m->mark)) : 0);
    m->itemlen = (short)(m->namelen + m->marklen);
    if (m->desclen > 0)
        m->itemlen = (short)(m->itemlen + m->desclen + m->spc_desc);
    m->width = (short)((m->itemlen + m->spc_cols) * (m->cols > 0 ? m->cols : 1)
                       - m->spc_cols);
    m->height = (short)(1 + m->spc_rows * ((m->arows > 0 ? m->arows : 1) - 1));

    /* pattern buffer large enough for the longest name */
    {
        char *np = (char *)realloc(m->pattern, (size_t)nb + 1);
        if (np) {
            m->pattern = np;
            if (m->pindex > nb) m->pindex = 0;
            m->pattern[m->pindex] = '\0';
        }
    }
}

static void relayout(MENU *m)
{
    int i, n = m->nitems;
    if (n <= 0) {
        m->rows = m->cols = 0;
        m->arows = 0;
        m->toprow = 0;
        m->curitem = NULL;
        calc_lengths(m);
        return;
    }
    {
        int fc = m->fcols > 0 ? m->fcols : 1;
        int trows = (n - 1) / fc + 1;
        int tcols = (m->opt & O_ROWMAJOR) ? (n < fc ? n : fc)
                                          : (n - 1) / trows + 1;
        m->rows = (short)trows;
        m->cols = (short)tcols;
    }
    m->arows = (short)(m->rows < m->frows ? m->rows : m->frows);
    m->toprow = 0;
    m->curitem = m->items[0];
    for (i = 0; i < n; i++) {
        ITEM *it = m->items[i];
        if (m->opt & O_ROWMAJOR) {
            it->y = (short)(i / m->cols);
            it->x = (short)(i % m->cols);
        } else {
            it->x = (short)(i / m->rows);
            it->y = (short)(i % m->rows);
        }
    }
    calc_lengths(m);
}

static ITEM *grid_item(const MENU *m, int row, int col)
{
    int idx;
    if (row < 0 || col < 0 || row >= m->rows || col >= m->cols) return NULL;
    idx = (m->opt & O_ROWMAJOR) ? row * m->cols + col : col * m->rows + row;
    return (idx >= 0 && idx < m->nitems) ? m->items[idx] : NULL;
}

static int cycles(const MENU *m)
{
    return !(m->opt & O_NONCYCLIC);
}

static ITEM *nb_left(const MENU *m, ITEM *it)
{
    int c;
    if (it->x > 0) return grid_item(m, it->y, it->x - 1);
    if (!cycles(m)) return NULL;
    for (c = m->cols - 1; c >= 0; c--) {
        ITEM *r = grid_item(m, it->y, c);
        if (r) return r;
    }
    return NULL;
}

static ITEM *nb_right(const MENU *m, ITEM *it)
{
    ITEM *r = grid_item(m, it->y, it->x + 1);
    if (r) return r;
    return cycles(m) ? grid_item(m, it->y, 0) : NULL;
}

static ITEM *nb_up(const MENU *m, ITEM *it)
{
    int r;
    if (it->y > 0) return grid_item(m, it->y - 1, it->x);
    if (!cycles(m)) return NULL;
    for (r = m->rows - 1; r >= 0; r--) {
        ITEM *i = grid_item(m, r, it->x);
        if (i) return i;
    }
    return NULL;
}

static ITEM *nb_down(const MENU *m, ITEM *it)
{
    ITEM *r = grid_item(m, it->y + 1, it->x);
    if (r) return r;
    return cycles(m) ? grid_item(m, 0, it->x) : NULL;
}

/* Item in `row` closest to column `col` (for scrolling). */
static ITEM *row_item(const MENU *m, int row, int col)
{
    for (; col >= 0; col--) {
        ITEM *i = grid_item(m, row, col);
        if (i) return i;
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Drawing                                                              */
/* ------------------------------------------------------------------ */
static void put_blanks(WINDOW *w, int n, int ch)
{
    while (n-- > 0) waddch(w, (chtype)ch);
}

static int is_visible(const MENU *m, const ITEM *it)
{
    return it->y >= m->toprow && it->y < m->toprow + m->arows;
}

static void draw_item(MENU *m, ITEM *it)
{
    WINDOW *w = m->sub;
    int y, x, sel, cur, onev;
    chtype a;
    if (!w || !it || !is_visible(m, it)) return;
    y = (it->y - m->toprow) * m->spc_rows;
    x = it->x * (m->itemlen + m->spc_cols);
    sel = (it->opt & O_SELECTABLE) != 0;
    cur = (it == m->curitem);
    onev = (m->opt & O_ONEVALUE) != 0;
    a = !sel ? m->grey : (it->value || cur) ? m->fore : m->back;

    if (wmove(w, y, x) == ERR) return;
    if (m->marklen > 0) {
        if (cur || (!onev && it->value)) {
            wattrset(w, (!onev && it->value && !cur) ? m->fore
                        : (sel ? m->back : m->grey));
            waddstr(w, m->mark);
        } else {
            wattrset(w, sel ? m->back : m->grey);
            put_blanks(w, m->marklen, ' ');
        }
    }
    wattrset(w, a);
    waddnstr(w, it->name.str, it->name.length);
    put_blanks(w, m->namelen - it->namewidth, m->pad);
    if (m->desclen > 0) {
        put_blanks(w, m->spc_desc, m->pad);
        if (it->description.str)
            waddnstr(w, it->description.str, it->description.length);
        put_blanks(w, m->desclen - it->descwidth, ' ');
    }
    wattrset(w, m->back);
}

static void show_menu(MENU *m)
{
    WINDOW *w = m->sub;
    attr_t oa = 0;
    short op = 0;
    int r, c, k;
    if (!w) return;
    wattr_get(w, &oa, &op, NULL);
    for (r = 0; r < m->arows; r++) {
        int row = m->toprow + r;
        int y = r * m->spc_rows;
        for (k = 1; k < m->spc_rows && r + 1 < m->arows; k++) {
            wattrset(w, m->back);
            if (wmove(w, y + k, 0) != ERR) put_blanks(w, m->width, ' ');
        }
        for (c = 0; c < m->cols; c++) {
            ITEM *it = grid_item(m, row, c);
            int x = c * (m->itemlen + m->spc_cols);
            if (it) {
                draw_item(m, it);
            } else {
                wattrset(w, m->back);
                if (wmove(w, y, x) != ERR) put_blanks(w, m->itemlen, ' ');
            }
            if (c + 1 < m->cols) {
                wattrset(w, m->back);
                if (wmove(w, y, x + m->itemlen) != ERR)
                    put_blanks(w, m->spc_cols, ' ');
            }
        }
    }
    wattr_set(w, oa, op, NULL);
    if (is_subwin(w)) wsyncup(w);
}

/* Move to new top row / current item, calling the hooks like ncurses. */
static void adjust(MENU *m, int top, ITEM *item)
{
    ITEM *old = m->curitem;
    int ichg, mchg;
    if (!item) return;
    if (item->y < top) top = item->y;
    if (item->y >= top + m->arows) top = item->y - m->arows + 1;
    if (top < 0) top = 0;
    ichg = item != old;
    mchg = top != m->toprow;
    if (m->status & ST_POSTED) {
        if (ichg) call_hook(m, m->itemterm);
        if (mchg) call_hook(m, m->menuterm);
        m->curitem = item;
        m->toprow = (short)top;
        if (mchg) {
            show_menu(m);
        } else if (ichg) {
            attr_t oa = 0;
            short op = 0;
            wattr_get(m->sub, &oa, &op, NULL);
            draw_item(m, old);
            draw_item(m, item);
            wattr_set(m->sub, oa, op, NULL);
            if (is_subwin(m->sub)) wsyncup(m->sub);
        }
        if (mchg) call_hook(m, m->menuinit);
        if (ichg) call_hook(m, m->iteminit);
        pos_menu_cursor(m);
    } else {
        m->curitem = item;
        m->toprow = (short)top;
    }
}

static void redraw_one(MENU *m, ITEM *it)
{
    attr_t oa = 0;
    short op = 0;
    if (!(m->status & ST_POSTED)) return;
    wattr_get(m->sub, &oa, &op, NULL);
    draw_item(m, it);
    wattr_set(m->sub, oa, op, NULL);
    if (is_subwin(m->sub)) wsyncup(m->sub);
    pos_menu_cursor(m);
}

static void redraw_all(MENU *m)
{
    if (m->status & ST_POSTED) {
        show_menu(m);
        pos_menu_cursor(m);
    }
}

/* ------------------------------------------------------------------ */
/* Pattern matching                                                     */
/* ------------------------------------------------------------------ */
static int name_matches(const MENU *m, const ITEM *it, const char *pat, int len)
{
    int i;
    if (len > it->name.length) return 0;
    for (i = 0; i < len; i++) {
        unsigned char a = (unsigned char)it->name.str[i];
        unsigned char b = (unsigned char)pat[i];
        if (m->opt & O_IGNORECASE) {
            if (a < 0x80) a = (unsigned char)toupper(a);
            if (b < 0x80) b = (unsigned char)toupper(b);
        }
        if (a != b) return 0;
    }
    return 1;
}

/* Search cyclically from current item (dir 0 = include current, +1 next,
 * -1 previous) for an item matching `pat`. */
static ITEM *find_match(const MENU *m, const char *pat, int len, int dir)
{
    int n = m->nitems, k, start = m->curitem ? m->curitem->index : 0;
    if (n <= 0) return NULL;
    for (k = (dir == 0 ? 0 : 1); k <= n; k++) {
        int step = dir < 0 ? -k : k;
        int idx = ((start + step) % n + n) % n;
        if (dir == 0 && k == n) break;
        if (name_matches(m, m->items[idx], pat, len)) return m->items[idx];
    }
    return NULL;
}

static void reset_pattern(MENU *m)
{
    m->pindex = 0;
    if (m->pattern) m->pattern[0] = '\0';
}

static int add_pattern_char(MENU *m, int ch, ITEM **item)
{
    ITEM *found;
    if (!m->pattern || m->pindex >= m->namelen * 4 + 4) return E_NO_MATCH;
    {
        int i, maxb = 0;
        for (i = 0; i < m->nitems; i++)
            if (m->items[i]->name.length > maxb) maxb = m->items[i]->name.length;
        if (m->pindex + 1 > maxb) return E_NO_MATCH;
    }
    m->pattern[m->pindex] = (char)ch;
    m->pattern[m->pindex + 1] = '\0';
    found = find_match(m, m->pattern, m->pindex + 1, 0);
    if (!found) {
        m->pattern[m->pindex] = '\0';
        return E_NO_MATCH;
    }
    m->pindex++;
    *item = found;
    return E_OK;
}

/* ------------------------------------------------------------------ */
/* Items                                                                */
/* ------------------------------------------------------------------ */
ITEM *new_item(const char *name, const char *description)
{
    ITEM *it;
    if (!name || !*name || !printable_string(name) ||
        (description && !printable_string(description))) {
        errno = E_BAD_ARGUMENT;
        return NULL;
    }
    it = (ITEM *)malloc(sizeof *it);
    if (!it) {
        errno = E_SYSTEM_ERROR;
        return NULL;
    }
    *it = default_item;
    it->name.str = name;
    it->name.length = (unsigned short)strlen(name);
    it->namewidth = (short)u8_width(name, it->name.length);
    if (description) {
        it->description.str = description;
        it->description.length = (unsigned short)strlen(description);
        it->descwidth = (short)u8_width(description, it->description.length);
    } else {
        it->description.str = NULL;
        it->description.length = 0;
        it->descwidth = 0;
    }
    it->imenu = NULL;
    return it;
}

int free_item(ITEM *item)
{
    if (!item) return E_BAD_ARGUMENT;
    if (item->imenu) return E_CONNECTED;
    free(item);
    return E_OK;
}

const char *item_name(const ITEM *item)
{
    return item ? item->name.str : NULL;
}

const char *item_description(const ITEM *item)
{
    return item ? item->description.str : NULL;
}

int set_item_userptr(ITEM *item, void *userptr)
{
    NORM_ITEM(item)->userptr = userptr;
    return E_OK;
}

void *item_userptr(const ITEM *item)
{
    return item ? item->userptr : default_item.userptr;
}

int set_item_opts(ITEM *item, Item_Options opts)
{
    if (opts & ~ALL_ITEM_OPTS) return E_BAD_ARGUMENT;
    if (!item) {
        default_item.opt = opts;
        return E_OK;
    }
    if (item->opt != opts) {
        MENU *m = item->imenu;
        item->opt = opts;
        if (!(opts & O_SELECTABLE) && item->value) item->value = FALSE;
        if (m) redraw_one(m, item);
    }
    return E_OK;
}

Item_Options item_opts(const ITEM *item)
{
    return item ? item->opt : default_item.opt;
}

int item_opts_on(ITEM *item, Item_Options opts)
{
    if (opts & ~ALL_ITEM_OPTS) return E_BAD_ARGUMENT;
    return set_item_opts(item, item_opts(item) | opts);
}

int item_opts_off(ITEM *item, Item_Options opts)
{
    if (opts & ~ALL_ITEM_OPTS) return E_BAD_ARGUMENT;
    return set_item_opts(item, item_opts(item) & ~opts);
}

int item_index(const ITEM *item)
{
    return (item && item->imenu) ? item->index : ERR;
}

int set_item_value(ITEM *item, bool value)
{
    if (!item) {
        default_item.value = value ? TRUE : FALSE;
        return E_OK;
    }
    if (!(item->opt & O_SELECTABLE) ||
        (item->imenu && (item->imenu->opt & O_ONEVALUE)))
        return E_REQUEST_DENIED;
    if ((item->value ? 1 : 0) != (value ? 1 : 0)) {
        item->value = value ? TRUE : FALSE;
        if (item->imenu) redraw_one(item->imenu, item);
    }
    return E_OK;
}

bool item_value(const ITEM *item)
{
    return item ? item->value : default_item.value;
}

bool item_visible(const ITEM *item)
{
    const MENU *m;
    if (!item || !(m = item->imenu) || !(m->status & ST_POSTED)) return FALSE;
    return is_visible(m, item) ? TRUE : FALSE;
}

/* ------------------------------------------------------------------ */
/* Menu creation and item connection                                    */
/* ------------------------------------------------------------------ */
static void disconnect_items(MENU *m)
{
    int i;
    for (i = 0; i < m->nitems; i++)
        if (m->items[i] && m->items[i]->imenu == m)
            m->items[i]->imenu = NULL;
    m->items = NULL;
    m->nitems = 0;
    m->curitem = NULL;
    m->toprow = 0;
}

static int connect_items(MENU *m, ITEM **items)
{
    int i, n;
    for (n = 0; items[n]; n++)
        if (items[n]->imenu) {
            int j;
            for (j = 0; j < n; j++) items[j]->imenu = NULL;
            return 0;
        } else {
            items[n]->imenu = m;   /* mark to detect duplicates */
        }
    if (n == 0) return 0;
    for (i = 0; i < n; i++) {
        items[i]->index = (short)i;
        if (m->opt & O_ONEVALUE) items[i]->value = FALSE;
    }
    m->items = items;
    m->nitems = (short)n;
    reset_pattern(m);
    relayout(m);
    return 1;
}

MENU *new_menu(ITEM **items)
{
    MENU *m = (MENU *)malloc(sizeof *m);
    if (!m) {
        errno = E_SYSTEM_ERROR;
        return NULL;
    }
    *m = default_menu;
    m->status = 0;
    m->items = NULL;
    m->nitems = 0;
    m->pattern = NULL;
    m->pindex = 0;
    m->win = m->sub = NULL;
    m->mark = NULL;
    if (default_menu.mark) {
        m->mark = (char *)malloc(strlen(default_menu.mark) + 1);
        if (!m->mark) {
            free(m);
            errno = E_SYSTEM_ERROR;
            return NULL;
        }
        strcpy(m->mark, default_menu.mark);
    }
    if (items && *items) {
        if (!connect_items(m, items)) {
            free(m->mark);
            free(m);
            errno = E_NOT_CONNECTED;
            return NULL;
        }
    } else {
        relayout(m);
    }
    return m;
}

int free_menu(MENU *menu)
{
    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_POSTED) return E_POSTED;
    disconnect_items(menu);
    free(menu->pattern);
    free(menu->mark);
    free(menu);
    return E_OK;
}

int set_menu_items(MENU *menu, ITEM **items)
{
    if (!menu || (items && !*items)) return E_BAD_ARGUMENT;
    if (menu->status & ST_POSTED) return E_POSTED;
    disconnect_items(menu);
    if (items) {
        if (!connect_items(menu, items)) {
            relayout(menu);
            return E_CONNECTED;
        }
    } else {
        relayout(menu);
    }
    return E_OK;
}

ITEM **menu_items(const MENU *menu)
{
    return menu ? menu->items : NULL;
}

int item_count(const MENU *menu)
{
    return menu ? menu->nitems : -1;
}

/* ------------------------------------------------------------------ */
/* Posting                                                              */
/* ------------------------------------------------------------------ */
int post_menu(MENU *menu)
{
    WINDOW *win, *sub;
    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    if (menu->status & ST_POSTED) return E_POSTED;
    if (!menu->items || menu->nitems <= 0) return E_NOT_CONNECTED;
    win = menu->userwin ? menu->userwin : stdscr;
    sub = menu->usersub ? menu->usersub : win;
    if (!win || !sub) return E_SYSTEM_ERROR;
    if (menu->height > getmaxy(sub) || menu->width > getmaxx(sub))
        return E_NO_ROOM;
    menu->win = win;
    menu->sub = sub;
    menu->status |= ST_POSTED;
    if (!(menu->opt & O_ONEVALUE)) {
        int i;
        for (i = 0; i < menu->nitems; i++)
            if (!(menu->items[i]->opt & O_SELECTABLE))
                menu->items[i]->value = FALSE;
    }
    call_hook(menu, menu->menuinit);
    call_hook(menu, menu->iteminit);
    show_menu(menu);
    pos_menu_cursor(menu);
    return E_OK;
}

int unpost_menu(MENU *menu)
{
    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    if (!(menu->status & ST_POSTED)) return E_NOT_POSTED;
    call_hook(menu, menu->itemterm);
    call_hook(menu, menu->menuterm);
    if (menu->sub) {
        werase(menu->sub);
        if (is_subwin(menu->sub)) wsyncup(menu->sub);
    }
    menu->status &= (unsigned short)~ST_POSTED;
    menu->win = menu->sub = NULL;
    return E_OK;
}

int pos_menu_cursor(const MENU *menu)
{
    const ITEM *it;
    int y, x;
    if (!menu) return E_BAD_ARGUMENT;
    if (!(menu->status & ST_POSTED)) return E_NOT_POSTED;
    it = menu->curitem;
    if (!it || !menu->sub) return E_SYSTEM_ERROR;
    y = (it->y - menu->toprow) * menu->spc_rows;
    x = it->x * (menu->itemlen + menu->spc_cols);
    if ((menu->opt & O_SHOWMATCH) && menu->pindex > 0)
        x += u8_width(menu->pattern, menu->pindex) + menu->marklen - 1;
    wmove(menu->sub, y, x);
    if (menu->sub != menu->win && is_subwin(menu->sub))
        wcursyncup(menu->sub);
    return E_OK;
}

/* ------------------------------------------------------------------ */
/* Driver                                                               */
/* ------------------------------------------------------------------ */
static int mouse_request(MENU *m, ITEM **item, int *top)
{
    MEVENT ev;
    int y, x, sy, sx;
    if (getmouse(&ev) != OK) return E_REQUEST_DENIED;
    y = ev.y;
    x = ev.x;
    if (m->sub && wenclose(m->sub, y, x)) {
        int cw = m->itemlen + m->spc_cols, row, col;
        ITEM *it;
        if (ev.bstate & (BUTTON4_PRESSED))
            return menu_driver(m, REQ_SCR_ULINE);
        if (ev.bstate & (BUTTON5_PRESSED))
            return menu_driver(m, REQ_SCR_DLINE);
        sy = y; sx = x;
        wmouse_trafo(m->sub, &sy, &sx, FALSE);
        if (sy % m->spc_rows || cw <= 0 || sx % cw >= m->itemlen)
            return E_REQUEST_DENIED;
        row = m->toprow + sy / m->spc_rows;
        col = sx / cw;
        if (row >= m->toprow + m->arows) return E_REQUEST_DENIED;
        it = grid_item(m, row, col);
        if (!it) return E_REQUEST_DENIED;
        if (ev.bstate & (BUTTON1_CLICKED | BUTTON1_PRESSED |
                         BUTTON1_RELEASED | BUTTON1_DOUBLE_CLICKED |
                         BUTTON1_TRIPLE_CLICKED)) {
            *item = it;
            if (ev.bstate & (BUTTON1_DOUBLE_CLICKED | BUTTON1_TRIPLE_CLICKED)) {
                adjust(m, *top, it);
                *item = m->curitem;
                *top = m->toprow;
                return E_UNKNOWN_COMMAND;
            }
            return E_OK;
        }
        return E_REQUEST_DENIED;
    }
    if (m->win && wenclose(m->win, y, x)) {
        int by = m->sub ? getbegy(m->sub) : getbegy(m->win);
        int dbl = (ev.bstate & BUTTON1_DOUBLE_CLICKED) != 0;
        if (ev.bstate & BUTTON4_PRESSED) return menu_driver(m, REQ_SCR_ULINE);
        if (ev.bstate & BUTTON5_PRESSED) return menu_driver(m, REQ_SCR_DLINE);
        if (!(ev.bstate & (BUTTON1_CLICKED | BUTTON1_PRESSED |
                           BUTTON1_DOUBLE_CLICKED)))
            return E_REQUEST_DENIED;
        if (y < by)
            return menu_driver(m, dbl ? REQ_SCR_UPAGE : REQ_SCR_ULINE);
        if (y >= by + (m->sub ? getmaxy(m->sub) : 0))
            return menu_driver(m, dbl ? REQ_SCR_DPAGE : REQ_SCR_DLINE);
        return E_REQUEST_DENIED;
    }
    if (m->opt & O_MOUSE_MENU) ungetmouse(&ev);
    return E_REQUEST_DENIED;
}

int menu_driver(MENU *menu, int c)
{
    ITEM *item;
    int top, rc = E_OK;

    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    if (!(menu->status & ST_POSTED)) return E_NOT_POSTED;
    item = menu->curitem;
    top = menu->toprow;
    if (!item) return E_NOT_CONNECTED;

    if (c >= MIN_MENU_COMMAND && c <= MAX_MENU_COMMAND) {
        if (c != REQ_BACK_PATTERN && c != REQ_NEXT_MATCH && c != REQ_PREV_MATCH)
            reset_pattern(menu);
        switch (c) {
        case REQ_LEFT_ITEM:  { ITEM *n = nb_left(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_RIGHT_ITEM: { ITEM *n = nb_right(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_UP_ITEM:    { ITEM *n = nb_up(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_DOWN_ITEM:  { ITEM *n = nb_down(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_SCR_ULINE:
            if (top == 0 || item->y == 0) rc = E_REQUEST_DENIED;
            else { top--; item = row_item(menu, item->y - 1, item->x); }
            break;
        case REQ_SCR_DLINE:
            if (top + menu->arows >= menu->rows || item->y + 1 >= menu->rows)
                rc = E_REQUEST_DENIED;
            else { top++; item = row_item(menu, item->y + 1, item->x); }
            break;
        case REQ_SCR_DPAGE: {
            int rdiff = menu->rows - (menu->arows + top);
            if (rdiff > menu->arows) rdiff = menu->arows;
            if (rdiff <= 0) rc = E_REQUEST_DENIED;
            else {
                int ny = item->y + rdiff;
                if (ny >= menu->rows) ny = menu->rows - 1;
                top += rdiff;
                item = row_item(menu, ny, item->x);
            }
            break;
        }
        case REQ_SCR_UPAGE: {
            int rdiff = menu->arows < top ? menu->arows : top;
            if (rdiff <= 0) rc = E_REQUEST_DENIED;
            else {
                int ny = item->y - rdiff;
                if (ny < 0) ny = 0;
                top -= rdiff;
                item = row_item(menu, ny, item->x);
            }
            break;
        }
        case REQ_FIRST_ITEM: item = menu->items[0]; break;
        case REQ_LAST_ITEM:  item = menu->items[menu->nitems - 1]; break;
        case REQ_NEXT_ITEM:
            if (item->index + 1 < menu->nitems) item = menu->items[item->index + 1];
            else if (cycles(menu)) item = menu->items[0];
            else rc = E_REQUEST_DENIED;
            break;
        case REQ_PREV_ITEM:
            if (item->index > 0) item = menu->items[item->index - 1];
            else if (cycles(menu)) item = menu->items[menu->nitems - 1];
            else rc = E_REQUEST_DENIED;
            break;
        case REQ_TOGGLE_ITEM:
            if (menu->opt & O_ONEVALUE) rc = E_REQUEST_DENIED;
            else if (!(item->opt & O_SELECTABLE)) rc = E_NOT_SELECTABLE;
            else {
                item->value = item->value ? FALSE : TRUE;
                redraw_one(menu, item);
            }
            break;
        case REQ_CLEAR_PATTERN:
            break;                           /* already reset above */
        case REQ_BACK_PATTERN:
            if (menu->pindex > 0) {
                menu->pindex--;
                menu->pattern[menu->pindex] = '\0';
            } else rc = E_REQUEST_DENIED;
            break;
        case REQ_NEXT_MATCH:
        case REQ_PREV_MATCH: {
            int dir = (c == REQ_NEXT_MATCH) ? 1 : -1;
            if (menu->pindex > 0) {
                ITEM *f = find_match(menu, menu->pattern, menu->pindex, dir);
                if (f) item = f; else rc = E_NO_MATCH;
            } else if (dir > 0) {
                if (item->index + 1 < menu->nitems) item = menu->items[item->index + 1];
                else if (cycles(menu)) item = menu->items[0];
                else rc = E_REQUEST_DENIED;
            } else {
                if (item->index > 0) item = menu->items[item->index - 1];
                else if (cycles(menu)) item = menu->items[menu->nitems - 1];
                else rc = E_REQUEST_DENIED;
            }
            break;
        }
        default:
            rc = E_UNKNOWN_COMMAND;
            break;
        }
    } else if (c >= 0 && c < 256 && isprint(c)) {
        rc = add_pattern_char(menu, c, &item);
    } else if (c == KEY_MOUSE) {
        rc = mouse_request(menu, &item, &top);
    } else {
        rc = E_UNKNOWN_COMMAND;
    }

    if (rc == E_OK) {
        if (!item) item = menu->curitem;
        adjust(menu, top, item);
        pos_menu_cursor(menu);
    }
    return rc;
}

/* ------------------------------------------------------------------ */
/* Windows, format and appearance                                       */
/* ------------------------------------------------------------------ */
int set_menu_win(MENU *menu, WINDOW *win)
{
    if (menu) {
        if (menu->status & ST_POSTED) return E_POSTED;
        menu->userwin = win;
        calc_lengths(menu);
    } else {
        default_menu.userwin = win;
    }
    return E_OK;
}

WINDOW *menu_win(const MENU *menu)
{
    const MENU *m = NORM_MENU(menu);
    return m->userwin ? m->userwin : stdscr;
}

int set_menu_sub(MENU *menu, WINDOW *sub)
{
    if (menu) {
        if (menu->status & ST_POSTED) return E_POSTED;
        menu->usersub = sub;
        calc_lengths(menu);
    } else {
        default_menu.usersub = sub;
    }
    return E_OK;
}

WINDOW *menu_sub(const MENU *menu)
{
    const MENU *m = NORM_MENU(menu);
    return m->usersub ? m->usersub : menu_win(menu);
}

int scale_menu(const MENU *menu, int *rows, int *columns)
{
    if (!menu) return E_BAD_ARGUMENT;
    if (!menu->items || menu->nitems <= 0) return E_NOT_CONNECTED;
    if (rows) *rows = menu->height;
    if (columns) *columns = menu->width;
    return E_OK;
}

int set_menu_format(MENU *menu, int rows, int cols)
{
    if (rows < 0 || cols < 0) return E_BAD_ARGUMENT;
    if (menu) {
        if (menu->status & ST_POSTED) return E_POSTED;
        if (rows == 0) rows = menu->frows;
        if (cols == 0) cols = menu->fcols;
        menu->frows = (short)rows;
        menu->fcols = (short)cols;
        reset_pattern(menu);
        relayout(menu);
    } else {
        if (rows > 0) default_menu.frows = (short)rows;
        if (cols > 0) default_menu.fcols = (short)cols;
    }
    return E_OK;
}

void menu_format(const MENU *menu, int *rows, int *cols)
{
    const MENU *m = NORM_MENU(menu);
    if (rows) *rows = m->frows;
    if (cols) *cols = m->fcols;
}

int set_menu_mark(MENU *menu, const char *mark)
{
    MENU *m = NORM_MENU(menu);
    char *copy = NULL;
    int newlen = 0;
    if (mark && *mark) {
        if (!printable_string(mark)) return E_BAD_ARGUMENT;
        newlen = u8_width(mark, (int)strlen(mark));
        copy = (char *)malloc(strlen(mark) + 1);
        if (!copy) return E_SYSTEM_ERROR;
        strcpy(copy, mark);
    }
    if ((m->status & ST_POSTED) && newlen != m->marklen) {
        free(copy);
        return E_BAD_ARGUMENT;
    }
    if (m->mark != default_mark_static) free(m->mark);
    m->mark = copy;
    if (menu) {
        calc_lengths(m);
        redraw_all(m);
    }
    return E_OK;
}

const char *menu_mark(const MENU *menu)
{
    const MENU *m = NORM_MENU(menu);
    return m->mark ? m->mark : "";
}

static int set_attr(MENU *menu, chtype *slot_of_default, int which, chtype attr)
{
    chtype *slot;
    if (attr & ~(A_ATTRIBUTES | A_COLOR)) return E_BAD_ARGUMENT;
    if (!menu) { *slot_of_default = attr; return E_OK; }
    slot = which == 0 ? &menu->fore : which == 1 ? &menu->back : &menu->grey;
    if (*slot != attr) {
        *slot = attr;
        redraw_all(menu);
    }
    return E_OK;
}

int set_menu_fore(MENU *menu, chtype attr)
{
    return set_attr(menu, &default_menu.fore, 0, attr);
}

chtype menu_fore(const MENU *menu)
{
    return NORM_MENU(menu)->fore;
}

int set_menu_back(MENU *menu, chtype attr)
{
    return set_attr(menu, &default_menu.back, 1, attr);
}

chtype menu_back(const MENU *menu)
{
    return NORM_MENU(menu)->back;
}

int set_menu_grey(MENU *menu, chtype attr)
{
    return set_attr(menu, &default_menu.grey, 2, attr);
}

chtype menu_grey(const MENU *menu)
{
    return NORM_MENU(menu)->grey;
}

int set_menu_pad(MENU *menu, int pad)
{
    MENU *m = NORM_MENU(menu);
    if (pad < 0 || pad > 255 || !isprint(pad)) return E_BAD_ARGUMENT;
    m->pad = (unsigned char)pad;
    if (menu) redraw_all(m);
    return E_OK;
}

int menu_pad(const MENU *menu)
{
    return NORM_MENU(menu)->pad;
}

int set_menu_spacing(MENU *menu, int s_desc, int s_row, int s_col)
{
    MENU *m = NORM_MENU(menu);
    int tab = TABSIZE > 0 ? TABSIZE : 8;
    if (m->status & ST_POSTED) return E_POSTED;
    if (s_desc < 0 || s_desc > tab || s_row < 0 || s_row > MAX_SPC_ROWS ||
        s_col < 0 || s_col > tab)
        return E_BAD_ARGUMENT;
    m->spc_desc = (short)(s_desc ? s_desc : 1);
    m->spc_rows = (short)(s_row ? s_row : 1);
    m->spc_cols = (short)(s_col ? s_col : 1);
    if (menu) calc_lengths(m);
    return E_OK;
}

int menu_spacing(const MENU *menu, int *s_desc, int *s_row, int *s_col)
{
    const MENU *m = NORM_MENU(menu);
    if (s_desc) *s_desc = m->spc_desc;
    if (s_row) *s_row = m->spc_rows;
    if (s_col) *s_col = m->spc_cols;
    return E_OK;
}

int set_menu_opts(MENU *menu, Menu_Options opts)
{
    Menu_Options old;
    if (opts & ~ALL_MENU_OPTS) return E_BAD_ARGUMENT;
    if (!menu) {
        default_menu.opt = opts;
        return E_OK;
    }
    old = menu->opt;
    if ((menu->status & ST_POSTED) && ((old ^ opts) & O_ROWMAJOR))
        return E_POSTED;
    menu->opt = opts;
    if ((opts & O_ONEVALUE) && !(old & O_ONEVALUE)) {
        int i;
        for (i = 0; i < menu->nitems; i++) menu->items[i]->value = FALSE;
    }
    if ((old ^ opts) & O_ROWMAJOR) {
        reset_pattern(menu);
        relayout(menu);
    } else if ((old ^ opts) & O_SHOWDESC) {
        if (menu->status & ST_POSTED) {
            /* width changes; keep posted layout consistent */
            menu->opt = old;
            return E_POSTED;
        }
        calc_lengths(menu);
    }
    redraw_all(menu);
    return E_OK;
}

int menu_opts_on(MENU *menu, Menu_Options opts)
{
    if (opts & ~ALL_MENU_OPTS) return E_BAD_ARGUMENT;
    return set_menu_opts(menu, NORM_MENU(menu)->opt | opts);
}

int menu_opts_off(MENU *menu, Menu_Options opts)
{
    if (opts & ~ALL_MENU_OPTS) return E_BAD_ARGUMENT;
    return set_menu_opts(menu, NORM_MENU(menu)->opt & ~opts);
}

Menu_Options menu_opts(const MENU *menu)
{
    return NORM_MENU(menu)->opt & ALL_MENU_OPTS;
}

/* ------------------------------------------------------------------ */
/* Current item, top row, pattern                                       */
/* ------------------------------------------------------------------ */
int set_current_item(MENU *menu, ITEM *item)
{
    if (!menu || !item || item->imenu != menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    if (item != menu->curitem) {
        reset_pattern(menu);
        adjust(menu, menu->toprow, item);
    }
    return E_OK;
}

ITEM *current_item(const MENU *menu)
{
    return (menu && menu->items) ? menu->curitem : NULL;
}

int set_top_row(MENU *menu, int row)
{
    ITEM *item;
    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    if (!menu->items || menu->nitems <= 0) return E_NOT_CONNECTED;
    if (row < 0 || row > menu->rows - menu->arows) return E_BAD_ARGUMENT;
    if (row != menu->toprow) {
        item = menu->items[(menu->opt & O_ROWMAJOR) ? row * menu->cols : row];
        reset_pattern(menu);
        adjust(menu, row, item);
    }
    return E_OK;
}

int top_row(const MENU *menu)
{
    if (menu && menu->items && *menu->items) return menu->toprow;
    return ERR;
}

char *menu_pattern(const MENU *menu)
{
    static char empty[] = "";
    if (!menu) return NULL;
    return menu->pattern ? menu->pattern : empty;
}

int set_menu_pattern(MENU *menu, const char *p)
{
    ITEM *found;
    int len;
    if (!menu || !p) return E_BAD_ARGUMENT;
    if (!menu->items || menu->nitems <= 0) return E_NOT_CONNECTED;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    reset_pattern(menu);
    len = (int)strlen(p);
    if (len == 0) {
        adjust(menu, menu->toprow, menu->items[0]);
        return E_OK;
    }
    if (!printable_string(p)) return E_BAD_ARGUMENT;
    found = find_match(menu, p, len, 0);
    if (!found) return E_NO_MATCH;
    memcpy(menu->pattern, p, (size_t)len);   /* fits: len <= name length */
    menu->pattern[len] = '\0';
    menu->pindex = (short)len;
    adjust(menu, menu->toprow, found);
    if (menu->status & ST_POSTED) pos_menu_cursor(menu);
    return E_OK;
}

/* ------------------------------------------------------------------ */
/* Hooks and user pointers                                              */
/* ------------------------------------------------------------------ */
#define HOOK_FUNCS(setname, getname, field)                   \
    int setname(MENU *menu, Menu_Hook func)                   \
    {                                                         \
        NORM_MENU(menu)->field = func;                        \
        return E_OK;                                          \
    }                                                         \
    Menu_Hook getname(const MENU *menu)                       \
    {                                                         \
        return NORM_MENU(menu)->field;                        \
    }

HOOK_FUNCS(set_menu_init, menu_init, menuinit)
HOOK_FUNCS(set_menu_term, menu_term, menuterm)
HOOK_FUNCS(set_item_init, item_init, iteminit)
HOOK_FUNCS(set_item_term, item_term, itemterm)

int set_menu_userptr(MENU *menu, void *userptr)
{
    NORM_MENU(menu)->userptr = userptr;
    return E_OK;
}

void *menu_userptr(const MENU *menu)
{
    return NORM_MENU(menu)->userptr;
}

/* ------------------------------------------------------------------ */
/* Request names                                                        */
/* ------------------------------------------------------------------ */
static const char *const request_names[MAX_MENU_COMMAND - MIN_MENU_COMMAND + 1] = {
    "LEFT_ITEM", "RIGHT_ITEM", "UP_ITEM", "DOWN_ITEM",
    "SCR_ULINE", "SCR_DLINE", "SCR_DPAGE", "SCR_UPAGE",
    "FIRST_ITEM", "LAST_ITEM", "NEXT_ITEM", "PREV_ITEM",
    "TOGGLE_ITEM", "CLEAR_PATTERN", "BACK_PATTERN",
    "NEXT_MATCH", "PREV_MATCH"
};

const char *menu_request_name(int request)
{
    if (request < MIN_MENU_COMMAND || request > MAX_MENU_COMMAND) {
        errno = E_BAD_ARGUMENT;
        return NULL;
    }
    return request_names[request - MIN_MENU_COMMAND];
}

int menu_request_by_name(const char *name)
{
    char buf[16];
    int i;
    if (!name) return E_NO_MATCH;
    for (i = 0; i < (int)sizeof buf - 1 && name[i]; i++)
        buf[i] = (char)toupper((unsigned char)name[i]);
    buf[i] = '\0';
    if (name[i]) return E_NO_MATCH;
    for (i = 0; i <= MAX_MENU_COMMAND - MIN_MENU_COMMAND; i++)
        if (strcmp(request_names[i], buf) == 0) return MIN_MENU_COMMAND + i;
    return E_NO_MATCH;
}

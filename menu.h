/*
 * menu.h - ncurses menu(3X) library on top of termui.h
 */
#ifndef TERMUI_MENU_H
#define TERMUI_MENU_H

#include "termui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Error codes shared with form.h */
#ifndef E_OK
#define E_OK              (0)
#define E_SYSTEM_ERROR    (-1)
#define E_BAD_ARGUMENT    (-2)
#define E_POSTED          (-3)
#define E_CONNECTED       (-4)
#define E_BAD_STATE       (-5)
#define E_NO_ROOM         (-6)
#define E_NOT_POSTED      (-7)
#define E_UNKNOWN_COMMAND (-8)
#define E_NO_MATCH        (-9)
#define E_NOT_SELECTABLE  (-10)
#define E_NOT_CONNECTED   (-11)
#define E_REQUEST_DENIED  (-12)
#define E_INVALID_FIELD   (-13)
#define E_CURRENT         (-14)
#endif

typedef int Menu_Options;
typedef int Item_Options;

/* Menu options */
#define O_ONEVALUE    (0x01)
#define O_SHOWDESC    (0x02)
#define O_ROWMAJOR    (0x04)
#define O_IGNORECASE  (0x08)
#define O_SHOWMATCH   (0x10)
#define O_NONCYCLIC   (0x20)
#define O_MOUSE_MENU  (0x40)

/* Item options */
#define O_SELECTABLE  (0x01)

typedef struct {
    const char *str;
    unsigned short length;
} TEXT;

typedef struct tagITEM ITEM;
typedef struct tagMENU MENU;
typedef void (*Menu_Hook)(MENU *);

struct tagITEM {
    TEXT name;
    TEXT description;
    MENU *imenu;
    void *userptr;
    Item_Options opt;
    short index;
    short y, x;          /* row / column in the item grid */
    bool value;
    short namewidth;     /* display widths (columns) */
    short descwidth;
};

struct tagMENU {
    short height, width;        /* size of the whole menu (all rows)     */
    short rows, cols;           /* item grid dimensions                  */
    short frows, fcols;         /* format: displayed rows / max columns  */
    short arows;                /* actually displayed rows               */
    short namelen, desclen, marklen, itemlen;
    short spc_desc, spc_cols, spc_rows;
    char *pattern;
    short pindex;
    WINDOW *win, *sub;          /* effective windows while posted        */
    WINDOW *userwin, *usersub;
    ITEM **items;
    short nitems;
    ITEM *curitem;
    short toprow;
    chtype fore, back, grey;
    unsigned char pad;
    Menu_Hook menuinit, menuterm, iteminit, itemterm;
    void *userptr;
    char *mark;
    Menu_Options opt;
    unsigned short status;
};

/* Requests */
#define REQ_LEFT_ITEM     (KEY_MAX + 1)
#define REQ_RIGHT_ITEM    (KEY_MAX + 2)
#define REQ_UP_ITEM       (KEY_MAX + 3)
#define REQ_DOWN_ITEM     (KEY_MAX + 4)
#define REQ_SCR_ULINE     (KEY_MAX + 5)
#define REQ_SCR_DLINE     (KEY_MAX + 6)
#define REQ_SCR_DPAGE     (KEY_MAX + 7)
#define REQ_SCR_UPAGE     (KEY_MAX + 8)
#define REQ_FIRST_ITEM    (KEY_MAX + 9)
#define REQ_LAST_ITEM     (KEY_MAX + 10)
#define REQ_NEXT_ITEM     (KEY_MAX + 11)
#define REQ_PREV_ITEM     (KEY_MAX + 12)
#define REQ_TOGGLE_ITEM   (KEY_MAX + 13)
#define REQ_CLEAR_PATTERN (KEY_MAX + 14)
#define REQ_BACK_PATTERN  (KEY_MAX + 15)
#define REQ_NEXT_MATCH    (KEY_MAX + 16)
#define REQ_PREV_MATCH    (KEY_MAX + 17)

#define MIN_MENU_COMMAND  (KEY_MAX + 1)
#define MAX_MENU_COMMAND  (KEY_MAX + 17)

#ifndef MAX_COMMAND
#define MAX_COMMAND (KEY_MAX + 128)
#endif

/* Items */
ITEM *new_item(const char *name, const char *description);
int free_item(ITEM *item);
const char *item_name(const ITEM *item);
const char *item_description(const ITEM *item);
int set_item_userptr(ITEM *item, void *userptr);
void *item_userptr(const ITEM *item);
int set_item_opts(ITEM *item, Item_Options opts);
Item_Options item_opts(const ITEM *item);
int item_opts_on(ITEM *item, Item_Options opts);
int item_opts_off(ITEM *item, Item_Options opts);
int item_index(const ITEM *item);
int set_item_value(ITEM *item, bool value);
bool item_value(const ITEM *item);
bool item_visible(const ITEM *item);
int set_item_init(MENU *menu, Menu_Hook func);
Menu_Hook item_init(const MENU *menu);
int set_item_term(MENU *menu, Menu_Hook func);
Menu_Hook item_term(const MENU *menu);

/* Menus */
MENU *new_menu(ITEM **items);
int free_menu(MENU *menu);
int set_menu_items(MENU *menu, ITEM **items);
ITEM **menu_items(const MENU *menu);
int item_count(const MENU *menu);
int post_menu(MENU *menu);
int unpost_menu(MENU *menu);
int menu_driver(MENU *menu, int c);
int set_menu_win(MENU *menu, WINDOW *win);
WINDOW *menu_win(const MENU *menu);
int set_menu_sub(MENU *menu, WINDOW *sub);
WINDOW *menu_sub(const MENU *menu);
int scale_menu(const MENU *menu, int *rows, int *columns);
int set_menu_format(MENU *menu, int rows, int cols);
void menu_format(const MENU *menu, int *rows, int *cols);
int set_menu_mark(MENU *menu, const char *mark);
const char *menu_mark(const MENU *menu);
int set_menu_fore(MENU *menu, chtype attr);
chtype menu_fore(const MENU *menu);
int set_menu_back(MENU *menu, chtype attr);
chtype menu_back(const MENU *menu);
int set_menu_grey(MENU *menu, chtype attr);
chtype menu_grey(const MENU *menu);
int set_menu_pad(MENU *menu, int pad);
int menu_pad(const MENU *menu);
int set_menu_spacing(MENU *menu, int spc_description, int spc_rows,
                     int spc_columns);
int menu_spacing(const MENU *menu, int *spc_description, int *spc_rows,
                 int *spc_columns);
int set_menu_opts(MENU *menu, Menu_Options opts);
int menu_opts_on(MENU *menu, Menu_Options opts);
int menu_opts_off(MENU *menu, Menu_Options opts);
Menu_Options menu_opts(const MENU *menu);
int set_current_item(MENU *menu, ITEM *item);
ITEM *current_item(const MENU *menu);
int set_top_row(MENU *menu, int row);
int top_row(const MENU *menu);
int pos_menu_cursor(const MENU *menu);
char *menu_pattern(const MENU *menu);
int set_menu_pattern(MENU *menu, const char *pattern);
int set_menu_init(MENU *menu, Menu_Hook func);
Menu_Hook menu_init(const MENU *menu);
int set_menu_term(MENU *menu, Menu_Hook func);
Menu_Hook menu_term(const MENU *menu);
int set_menu_userptr(MENU *menu, void *userptr);
void *menu_userptr(const MENU *menu);
const char *menu_request_name(int request);
int menu_request_by_name(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* TERMUI_MENU_H */

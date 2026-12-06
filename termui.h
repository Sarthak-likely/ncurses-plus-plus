/*
 * termui.h - a lightweight, zero-external-dependency C11 terminal UI library.
 *
 * A modern, source-compatible re-implementation of the ncurses(3X) API
 * (narrow + wide-character "ncursesw" interfaces, pads, sub-windows,
 * scrolling regions, soft labels, colors, mouse, terminfo emulation),
 * built only on:
 *   - POSIX <termios.h>, <sys/ioctl.h>, <poll.h>
 *   - VT100 / xterm ANSI escape sequences (no terminfo database, no
 *     libncurses)
 *
 * Companion libraries (implemented on top of this public API only):
 *   panel.h / panel.c   - the ncurses panel library (z-ordered windows)
 *   menu.h  / menu.c    - the ncurses menu library
 *   form.h  / form.c    - the ncurses form library
 * The convenience headers curses.h / ncurses.h simply include termui.h.
 *
 * Build (terminal demo):
 *   gcc -std=gnu11 -O2 -Wall -Wextra -o demo demo.c termui.c -lm
 *   tcc -std=gnu11 -O2 -Wall -Wextra -o demo demo.c termui.c -lm
 *
 * Design highlights
 * ----------------
 *  - Each WINDOW owns (or, for sub-windows, shares) a cell buffer; drawing
 *    only touches memory and marks lines as "touched".
 *  - wnoutrefresh() copies touched lines onto a virtual screen (newscr);
 *    doupdate() diffs it against curscr, emits minimal cursor positioning
 *    + SGR deltas into one byte buffer and flushes it in a single write().
 *  - Raw input is parsed by a UTF-8 + escape-sequence state machine; a lone
 *    ESC is disambiguated from CSI/SS3 sequences with a short (ESCDELAY)
 *    poll() timeout.
 *  - SIGWINCH sets a flag; the next wgetch()/doupdate() calls resizeterm()
 *    and wgetch() returns KEY_RESIZE.
 *
 * chtype layout (64-bit, so full Unicode fits in a chtype):
 *   bits  0..20  character (Unicode code point)         A_CHARTEXT
 *   bits 21..31  video attributes (A_BOLD, ...)          A_ATTRIBUTES
 *   bits 32..47  color pair number                       A_COLOR
 *   bits 48..55  extra (no-op) attributes (A_LEFT, ...)
 * so the classic idiom  waddch(win, 'x' | A_BOLD | COLOR_PAIR(2))  works,
 * as does  waddch(win, 0x2502)  for any code point.
 */

#ifndef TERMUI_H
#define TERMUI_H

#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stddef.h>
#include <wchar.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Version / basic constants                                           */
/* ------------------------------------------------------------------ */
#define NCURSES_VERSION_MAJOR 6
#define NCURSES_VERSION_MINOR 5
#define NCURSES_VERSION_PATCH 20261206
#define NCURSES_VERSION "6.5"
#define NCURSES_MOUSE_VERSION 2
#define NCURSES_EXT_FUNCS 1
#define NCURSES_EXT_COLORS 1
#define NCURSES_WIDECHAR 1
#define TERMUI_NCURSES 1

#ifndef OK
#define OK    0
#endif
#ifndef ERR
#define ERR   (-1)
#endif
#ifndef TRUE
#define TRUE  1
#endif
#ifndef FALSE
#define FALSE 0
#endif

typedef uint64_t chtype;
typedef chtype   attr_t;

/* ------------------------------------------------------------------ */
/* Attributes                                                          */
/* ------------------------------------------------------------------ */
#define NCURSES_ATTR_SHIFT 21
#define NCURSES_BITS(mask, shift) ((chtype)(mask) << ((shift) + NCURSES_ATTR_SHIFT))

#define A_NORMAL       ((chtype)0)
#define A_CHARTEXT     ((chtype)0x001FFFFFu)
#define A_STANDOUT     NCURSES_BITS(1u, 0)
#define A_UNDERLINE    NCURSES_BITS(1u, 1)
#define A_REVERSE      NCURSES_BITS(1u, 2)
#define A_BLINK        NCURSES_BITS(1u, 3)
#define A_DIM          NCURSES_BITS(1u, 4)
#define A_BOLD         NCURSES_BITS(1u, 5)
#define A_ALTCHARSET   NCURSES_BITS(1u, 6)
#define A_INVIS        NCURSES_BITS(1u, 7)
#define A_PROTECT      NCURSES_BITS(1u, 8)
#define A_ITALIC       NCURSES_BITS(1u, 9)
#define A_ATTRIBUTES   ((chtype)0x7FFu << NCURSES_ATTR_SHIFT)
#define A_COLOR        ((chtype)0xFFFFu << 32)
/* X/Open extras: accepted and stored, but have no visual effect. */
#define A_HORIZONTAL   ((chtype)1 << 48)
#define A_LEFT         ((chtype)1 << 49)
#define A_LOW          ((chtype)1 << 50)
#define A_RIGHT        ((chtype)1 << 51)
#define A_TOP          ((chtype)1 << 52)
#define A_VERTICAL     ((chtype)1 << 53)

#define COLOR_PAIR(n)   ((((chtype)(unsigned)(n)) << 32) & A_COLOR)
#define PAIR_NUMBER(a)  ((int)((((chtype)(a)) & A_COLOR) >> 32))

/* X/Open WA_* names (identical to the A_* values). */
#define WA_NORMAL      A_NORMAL
#define WA_ATTRIBUTES  A_ATTRIBUTES
#define WA_STANDOUT    A_STANDOUT
#define WA_UNDERLINE   A_UNDERLINE
#define WA_REVERSE     A_REVERSE
#define WA_BLINK       A_BLINK
#define WA_DIM         A_DIM
#define WA_BOLD        A_BOLD
#define WA_ALTCHARSET  A_ALTCHARSET
#define WA_INVIS       A_INVIS
#define WA_PROTECT     A_PROTECT
#define WA_ITALIC      A_ITALIC
#define WA_HORIZONTAL  A_HORIZONTAL
#define WA_LEFT        A_LEFT
#define WA_LOW         A_LOW
#define WA_RIGHT       A_RIGHT
#define WA_TOP         A_TOP
#define WA_VERTICAL    A_VERTICAL

/* ------------------------------------------------------------------ */
/* Colors                                                              */
/* ------------------------------------------------------------------ */
#define COLOR_BLACK     0
#define COLOR_RED       1
#define COLOR_GREEN     2
#define COLOR_YELLOW    3
#define COLOR_BLUE      4
#define COLOR_MAGENTA   5
#define COLOR_CYAN      6
#define COLOR_WHITE     7

extern int COLORS;         /* number of palette colors (8/16/256)      */
extern int COLOR_PAIRS;    /* number of usable color pairs              */

/* ------------------------------------------------------------------ */
/* Alternate character set (rendered as Unicode line drawing).         */
/* ACS_* are plain code points; a 7-bit char | A_ALTCHARSET is mapped  */
/* through acs_map[] when drawn, exactly like ncurses.                 */
/* ------------------------------------------------------------------ */
extern chtype acs_map[128];
#define NCURSES_ACS(c)  (acs_map[(unsigned char)(c)])

#define ACS_ULCORNER  ((chtype)0x250C) /* ┌ */
#define ACS_LLCORNER  ((chtype)0x2514) /* └ */
#define ACS_URCORNER  ((chtype)0x2510) /* ┐ */
#define ACS_LRCORNER  ((chtype)0x2518) /* ┘ */
#define ACS_LTEE      ((chtype)0x251C) /* ├ */
#define ACS_RTEE      ((chtype)0x2524) /* ┤ */
#define ACS_BTEE      ((chtype)0x2534) /* ┴ */
#define ACS_TTEE      ((chtype)0x252C) /* ┬ */
#define ACS_HLINE     ((chtype)0x2500) /* ─ */
#define ACS_VLINE     ((chtype)0x2502) /* │ */
#define ACS_PLUS      ((chtype)0x253C) /* ┼ */
#define ACS_S1        ((chtype)0x23BA) /* ⎺ */
#define ACS_S9        ((chtype)0x23BD) /* ⎽ */
#define ACS_DIAMOND   ((chtype)0x25C6) /* ◆ */
#define ACS_CKBOARD   ((chtype)0x2592) /* ▒ */
#define ACS_DEGREE    ((chtype)0x00B0) /* ° */
#define ACS_PLMINUS   ((chtype)0x00B1) /* ± */
#define ACS_BULLET    ((chtype)0x00B7) /* · */
#define ACS_LARROW    ((chtype)0x2190) /* ← */
#define ACS_RARROW    ((chtype)0x2192) /* → */
#define ACS_DARROW    ((chtype)0x2193) /* ↓ */
#define ACS_UARROW    ((chtype)0x2191) /* ↑ */
#define ACS_BOARD     ((chtype)0x2591) /* ░ */
#define ACS_LANTERN   ((chtype)0x2603) /* ☃ */
#define ACS_BLOCK     ((chtype)0x2588) /* █ */
#define ACS_S3        ((chtype)0x23BB) /* ⎻ */
#define ACS_S7        ((chtype)0x23BC) /* ⎼ */
#define ACS_LEQUAL    ((chtype)0x2264) /* ≤ */
#define ACS_GEQUAL    ((chtype)0x2265) /* ≥ */
#define ACS_PI        ((chtype)0x03C0) /* π */
#define ACS_NEQUAL    ((chtype)0x2260) /* ≠ */
#define ACS_STERLING  ((chtype)0x00A3) /* £ */
#define ACS_BSSB ACS_ULCORNER
#define ACS_SSBB ACS_LLCORNER
#define ACS_BBSS ACS_URCORNER
#define ACS_SBBS ACS_LRCORNER
#define ACS_SBSS ACS_RTEE
#define ACS_SSSB ACS_LTEE
#define ACS_SSBS ACS_BTEE
#define ACS_BSSS ACS_TTEE
#define ACS_BSBS ACS_HLINE
#define ACS_SBSB ACS_VLINE
#define ACS_SSSS ACS_PLUS

/* ------------------------------------------------------------------ */
/* Wide-character cell (cchar_t) and its WACS_* line-drawing set.      */
/* ------------------------------------------------------------------ */
#define CCHARW_MAX 5
typedef struct {
    attr_t  attr;
    wchar_t chars[CCHARW_MAX];
    int     ext_color;
} cchar_t;

extern cchar_t _nc_wacs[];
#define NCURSES_WACS(c) (&_nc_wacs[(unsigned char)(c)])
#define WACS_BSSB     NCURSES_WACS('l')
#define WACS_SSBB     NCURSES_WACS('m')
#define WACS_BBSS     NCURSES_WACS('k')
#define WACS_SBBS     NCURSES_WACS('j')
#define WACS_SBSS     NCURSES_WACS('u')
#define WACS_SSSB     NCURSES_WACS('t')
#define WACS_SSBS     NCURSES_WACS('v')
#define WACS_BSSS     NCURSES_WACS('w')
#define WACS_BSBS     NCURSES_WACS('q')
#define WACS_SBSB     NCURSES_WACS('x')
#define WACS_SSSS     NCURSES_WACS('n')
#define WACS_ULCORNER WACS_BSSB
#define WACS_LLCORNER WACS_SSBB
#define WACS_URCORNER WACS_BBSS
#define WACS_LRCORNER WACS_SBBS
#define WACS_RTEE     WACS_SBSS
#define WACS_LTEE     WACS_SSSB
#define WACS_BTEE     WACS_SSBS
#define WACS_TTEE     WACS_BSSS
#define WACS_HLINE    WACS_BSBS
#define WACS_VLINE    WACS_SBSB
#define WACS_PLUS     WACS_SSSS
#define WACS_S1       NCURSES_WACS('o')
#define WACS_S9       NCURSES_WACS('s')
#define WACS_DIAMOND  NCURSES_WACS('`')
#define WACS_CKBOARD  NCURSES_WACS('a')
#define WACS_DEGREE   NCURSES_WACS('f')
#define WACS_PLMINUS  NCURSES_WACS('g')
#define WACS_BULLET   NCURSES_WACS('~')
#define WACS_LARROW   NCURSES_WACS(',')
#define WACS_RARROW   NCURSES_WACS('+')
#define WACS_DARROW   NCURSES_WACS('.')
#define WACS_UARROW   NCURSES_WACS('-')
#define WACS_BOARD    NCURSES_WACS('h')
#define WACS_LANTERN  NCURSES_WACS('i')
#define WACS_BLOCK    NCURSES_WACS('0')
#define WACS_S3       NCURSES_WACS('p')
#define WACS_S7       NCURSES_WACS('r')
#define WACS_LEQUAL   NCURSES_WACS('y')
#define WACS_GEQUAL   NCURSES_WACS('z')
#define WACS_PI       NCURSES_WACS('{')
#define WACS_NEQUAL   NCURSES_WACS('|')
#define WACS_STERLING NCURSES_WACS('}')
/* thick / double line variants */
#define WACS_T_ULCORNER NCURSES_WACS('L')
#define WACS_T_LLCORNER NCURSES_WACS('M')
#define WACS_T_URCORNER NCURSES_WACS('K')
#define WACS_T_LRCORNER NCURSES_WACS('J')
#define WACS_T_LTEE     NCURSES_WACS('T')
#define WACS_T_RTEE     NCURSES_WACS('U')
#define WACS_T_BTEE     NCURSES_WACS('V')
#define WACS_T_TTEE     NCURSES_WACS('W')
#define WACS_T_HLINE    NCURSES_WACS('Q')
#define WACS_T_VLINE    NCURSES_WACS('X')
#define WACS_T_PLUS     NCURSES_WACS('N')
#define WACS_D_ULCORNER NCURSES_WACS('C')
#define WACS_D_LLCORNER NCURSES_WACS('D')
#define WACS_D_URCORNER NCURSES_WACS('B')
#define WACS_D_LRCORNER NCURSES_WACS('A')
#define WACS_D_LTEE     NCURSES_WACS('G')
#define WACS_D_RTEE     NCURSES_WACS('F')
#define WACS_D_BTEE     NCURSES_WACS('H')
#define WACS_D_TTEE     NCURSES_WACS('I')
#define WACS_D_HLINE    NCURSES_WACS('R')
#define WACS_D_VLINE    NCURSES_WACS('Y')
#define WACS_D_PLUS     NCURSES_WACS('E')

/* ------------------------------------------------------------------ */
/* KEY_* codes (ncurses-compatible values).                            */
/* ------------------------------------------------------------------ */
#define KEY_ESC        27      /* (extension) a lone Escape key press */
#define KEY_CODE_YES   0400
#define KEY_MIN        0401
#define KEY_BREAK      0401
#define KEY_SRESET     0530
#define KEY_RESET      0531
#define KEY_DOWN       0402
#define KEY_UP         0403
#define KEY_LEFT       0404
#define KEY_RIGHT      0405
#define KEY_HOME       0406
#define KEY_BACKSPACE  0407
#define KEY_F0         0410
#define KEY_F(n)       (KEY_F0 + (n))
#define KEY_DL         0510
#define KEY_IL         0511
#define KEY_DC         0512
#define KEY_IC         0513
#define KEY_EIC        0514
#define KEY_CLEAR      0515
#define KEY_EOS        0516
#define KEY_EOL        0517
#define KEY_SF         0520
#define KEY_SR         0521
#define KEY_NPAGE      0522
#define KEY_PPAGE      0523
#define KEY_STAB       0524
#define KEY_CTAB       0525
#define KEY_CATAB      0526
#define KEY_ENTER      0527
#define KEY_PRINT      0532
#define KEY_LL         0533
#define KEY_A1         0534
#define KEY_A3         0535
#define KEY_B2         0536
#define KEY_C1         0537
#define KEY_C3         0540
#define KEY_BTAB       0541
#define KEY_BEG        0542
#define KEY_CANCEL     0543
#define KEY_CLOSE      0544
#define KEY_COMMAND    0545
#define KEY_COPY       0546
#define KEY_CREATE     0547
#define KEY_END        0550
#define KEY_EXIT       0551
#define KEY_FIND       0552
#define KEY_HELP       0553
#define KEY_MARK       0554
#define KEY_MESSAGE    0555
#define KEY_MOVE       0556
#define KEY_NEXT       0557
#define KEY_OPEN       0560
#define KEY_OPTIONS    0561
#define KEY_PREVIOUS   0562
#define KEY_REDO       0563
#define KEY_REFERENCE  0564
#define KEY_REFRESH    0565
#define KEY_REPLACE    0566
#define KEY_RESTART    0567
#define KEY_RESUME     0570
#define KEY_SAVE       0571
#define KEY_SBEG       0572
#define KEY_SCANCEL    0573
#define KEY_SCOMMAND   0574
#define KEY_SCOPY      0575
#define KEY_SCREATE    0576
#define KEY_SDC        0577
#define KEY_SDL        0600
#define KEY_SELECT     0601
#define KEY_SEND       0602
#define KEY_SEOL       0603
#define KEY_SEXIT      0604
#define KEY_SFIND      0605
#define KEY_SHELP      0606
#define KEY_SHOME      0607
#define KEY_SIC        0610
#define KEY_SLEFT      0611
#define KEY_SMESSAGE   0612
#define KEY_SMOVE      0613
#define KEY_SNEXT      0614
#define KEY_SOPTIONS   0615
#define KEY_SPREVIOUS  0616
#define KEY_SPRINT     0617
#define KEY_SREDO      0620
#define KEY_SREPLACE   0621
#define KEY_SRIGHT     0622
#define KEY_SRSUME     0623
#define KEY_SSAVE      0624
#define KEY_SSUSPEND   0625
#define KEY_SUNDO      0626
#define KEY_SUSPEND    0627
#define KEY_UNDO       0630
#define KEY_MOUSE      0631
#define KEY_RESIZE     0632
#define KEY_EVENT      0633
#define KEY_FOCUS_IN   0634    /* (extension) focus gained, CSI ?1004h */
#define KEY_FOCUS_OUT  0635    /* (extension) focus lost               */
#define KEY_MAX        0777

/* ------------------------------------------------------------------ */
/* Mouse (xterm SGR 1006 reporting), ncurses mouse-version-2 layout.   */
/* ------------------------------------------------------------------ */
typedef unsigned long mmask_t;

typedef struct MEVENT {
    short id;        /* device id (always 0)                           */
    int x, y, z;     /* 0-based screen cell coordinates; z unused      */
    mmask_t bstate;  /* button/action bitmask                          */
} MEVENT;

#define NCURSES_MOUSE_MASK(b, m) ((mmask_t)(m) << (((b) - 1) * 5))
#define NCURSES_BUTTON_RELEASED 001L
#define NCURSES_BUTTON_PRESSED  002L
#define NCURSES_BUTTON_CLICKED  004L
#define NCURSES_DOUBLE_CLICKED  010L
#define NCURSES_TRIPLE_CLICKED  020L
#define NCURSES_RESERVED_EVENT  040L

#define BUTTON1_RELEASED       NCURSES_MOUSE_MASK(1, NCURSES_BUTTON_RELEASED)
#define BUTTON1_PRESSED        NCURSES_MOUSE_MASK(1, NCURSES_BUTTON_PRESSED)
#define BUTTON1_CLICKED        NCURSES_MOUSE_MASK(1, NCURSES_BUTTON_CLICKED)
#define BUTTON1_DOUBLE_CLICKED NCURSES_MOUSE_MASK(1, NCURSES_DOUBLE_CLICKED)
#define BUTTON1_TRIPLE_CLICKED NCURSES_MOUSE_MASK(1, NCURSES_TRIPLE_CLICKED)
#define BUTTON2_RELEASED       NCURSES_MOUSE_MASK(2, NCURSES_BUTTON_RELEASED)
#define BUTTON2_PRESSED        NCURSES_MOUSE_MASK(2, NCURSES_BUTTON_PRESSED)
#define BUTTON2_CLICKED        NCURSES_MOUSE_MASK(2, NCURSES_BUTTON_CLICKED)
#define BUTTON2_DOUBLE_CLICKED NCURSES_MOUSE_MASK(2, NCURSES_DOUBLE_CLICKED)
#define BUTTON2_TRIPLE_CLICKED NCURSES_MOUSE_MASK(2, NCURSES_TRIPLE_CLICKED)
#define BUTTON3_RELEASED       NCURSES_MOUSE_MASK(3, NCURSES_BUTTON_RELEASED)
#define BUTTON3_PRESSED        NCURSES_MOUSE_MASK(3, NCURSES_BUTTON_PRESSED)
#define BUTTON3_CLICKED        NCURSES_MOUSE_MASK(3, NCURSES_BUTTON_CLICKED)
#define BUTTON3_DOUBLE_CLICKED NCURSES_MOUSE_MASK(3, NCURSES_DOUBLE_CLICKED)
#define BUTTON3_TRIPLE_CLICKED NCURSES_MOUSE_MASK(3, NCURSES_TRIPLE_CLICKED)
#define BUTTON4_RELEASED       NCURSES_MOUSE_MASK(4, NCURSES_BUTTON_RELEASED)
#define BUTTON4_PRESSED        NCURSES_MOUSE_MASK(4, NCURSES_BUTTON_PRESSED)
#define BUTTON4_CLICKED        NCURSES_MOUSE_MASK(4, NCURSES_BUTTON_CLICKED)
#define BUTTON4_DOUBLE_CLICKED NCURSES_MOUSE_MASK(4, NCURSES_DOUBLE_CLICKED)
#define BUTTON4_TRIPLE_CLICKED NCURSES_MOUSE_MASK(4, NCURSES_TRIPLE_CLICKED)
#define BUTTON5_RELEASED       NCURSES_MOUSE_MASK(5, NCURSES_BUTTON_RELEASED)
#define BUTTON5_PRESSED        NCURSES_MOUSE_MASK(5, NCURSES_BUTTON_PRESSED)
#define BUTTON5_CLICKED        NCURSES_MOUSE_MASK(5, NCURSES_BUTTON_CLICKED)
#define BUTTON5_DOUBLE_CLICKED NCURSES_MOUSE_MASK(5, NCURSES_DOUBLE_CLICKED)
#define BUTTON5_TRIPLE_CLICKED NCURSES_MOUSE_MASK(5, NCURSES_TRIPLE_CLICKED)
#define BUTTON_CTRL            NCURSES_MOUSE_MASK(6, 0001L)
#define BUTTON_SHIFT           NCURSES_MOUSE_MASK(6, 0002L)
#define BUTTON_ALT             NCURSES_MOUSE_MASK(6, 0004L)
#define REPORT_MOUSE_POSITION  NCURSES_MOUSE_MASK(6, 0010L)
#define ALL_MOUSE_EVENTS       (REPORT_MOUSE_POSITION - 1)

#define BUTTON_RELEASE(e, x) ((e) & NCURSES_MOUSE_MASK(x, 001))
#define BUTTON_PRESS(e, x)   ((e) & NCURSES_MOUSE_MASK(x, 002))
#define BUTTON_CLICK(e, x)   ((e) & NCURSES_MOUSE_MASK(x, 004))
#define BUTTON_DOUBLE_CLICK(e, x) ((e) & NCURSES_MOUSE_MASK(x, 010))
#define BUTTON_TRIPLE_CLICK(e, x) ((e) & NCURSES_MOUSE_MASK(x, 020))
#define BUTTON_RESERVED_EVENT(e, x) ((e) & NCURSES_MOUSE_MASK(x, 040))

/* ------------------------------------------------------------------ */
/* Opaque window / screen types and global state.                      */
/* ------------------------------------------------------------------ */
typedef struct WINDOW WINDOW;
typedef struct SCREEN SCREEN;
typedef struct TERMINAL TERMINAL;
typedef int (*NCURSES_WINDOW_CB)(WINDOW *, void *);
typedef int (*NCURSES_SCREEN_CB)(SCREEN *, void *);

extern WINDOW *stdscr;     /* the default full-screen window            */
extern WINDOW *curscr;     /* what the terminal currently shows         */
extern WINDOW *newscr;     /* the virtual screen being composed         */
extern int LINES;          /* number of rows on the terminal            */
extern int COLS;           /* number of columns on the terminal         */
extern int TABSIZE;        /* tab stop width used by waddch('\t')       */
extern int ESCDELAY;       /* ms to wait after ESC for a sequence       */
extern TERMINAL *cur_term;
extern char ttytype[];

/* Coordinate macros (must be macros: they assign their arguments). */
#define getyx(w, y, x)    ((y) = getcury(w), (x) = getcurx(w))
#define getbegyx(w, y, x) ((y) = getbegy(w), (x) = getbegx(w))
#define getmaxyx(w, y, x) ((y) = getmaxy(w), (x) = getmaxx(w))
#define getparyx(w, y, x) ((y) = getpary(w), (x) = getparx(w))
#define getsyx(y, x) do { if (is_leaveok(newscr)) { (y) = (x) = -1; } \
                          else { getyx(newscr, (y), (x)); } } while (0)
#define setsyx(y, x) do { if ((y) == -1 && (x) == -1) leaveok(newscr, TRUE); \
                          else { leaveok(newscr, FALSE); \
                                 wmove(newscr, (y), (x)); } } while (0)

/* ------------------------------------------------------------------ */
/* Screen lifecycle (curs_initscr, curs_kernel, curs_util)             */
/* ------------------------------------------------------------------ */
WINDOW *initscr(void);
int endwin(void);
bool isendwin(void);
SCREEN *newterm(const char *type, FILE *outf, FILE *inf);
SCREEN *set_term(SCREEN *new_screen);
void delscreen(SCREEN *sp);
int def_prog_mode(void);
int def_shell_mode(void);
int reset_prog_mode(void);
int reset_shell_mode(void);
int resetty(void);
int savetty(void);
int ripoffline(int line, int (*init)(WINDOW *, int));
int curs_set(int visibility);
int napms(int ms);
int delay_output(int ms);
void filter(void);
void nofilter(void);
void use_env(bool f);
void use_tioctl(bool f);
int resizeterm(int lines, int columns);
int resize_term(int lines, int columns);
bool is_term_resized(int lines, int columns);
const char *curses_version(void);
int use_extended_names(bool enable);
int use_legacy_coding(int level);
int set_tabsize(int cols);
int set_escdelay(int ms);
int get_escdelay(void);
int use_window(WINDOW *win, NCURSES_WINDOW_CB func, void *data);
int use_screen(SCREEN *scr, NCURSES_SCREEN_CB func, void *data);

/* ------------------------------------------------------------------ */
/* Input options (curs_inopts)                                         */
/* ------------------------------------------------------------------ */
int raw(void);
int noraw(void);
int cbreak(void);
int nocbreak(void);
int halfdelay(int tenths);
int echo(void);
int noecho(void);
int nl(void);
int nonl(void);
int intrflush(WINDOW *win, bool bf);
int keypad(WINDOW *win, bool bf);
int meta(WINDOW *win, bool bf);
int nodelay(WINDOW *win, bool bf);
int notimeout(WINDOW *win, bool bf);
void timeout(int delay_ms);
void wtimeout(WINDOW *win, int delay_ms);
void qiflush(void);
void noqiflush(void);
int typeahead(int fd);
int flushinp(void);
int is_cbreak(void);
int is_echo(void);
int is_nl(void);
int is_raw(void);

/* ------------------------------------------------------------------ */
/* Output options (curs_outopts)                                       */
/* ------------------------------------------------------------------ */
int clearok(WINDOW *win, bool bf);
int idlok(WINDOW *win, bool bf);
void idcok(WINDOW *win, bool bf);
void immedok(WINDOW *win, bool bf);
int leaveok(WINDOW *win, bool bf);
int scrollok(WINDOW *win, bool bf);
int setscrreg(int top, int bot);
int wsetscrreg(WINDOW *win, int top, int bot);
int syncok(WINDOW *win, bool bf);

/* ------------------------------------------------------------------ */
/* Window management (curs_window, curs_pad, wresize, curs_overlay)    */
/* ------------------------------------------------------------------ */
WINDOW *newwin(int nlines, int ncols, int begin_y, int begin_x);
int delwin(WINDOW *win);
int mvwin(WINDOW *win, int y, int x);
WINDOW *subwin(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x);
WINDOW *derwin(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x);
int mvderwin(WINDOW *win, int par_y, int par_x);
WINDOW *dupwin(WINDOW *win);
void wsyncup(WINDOW *win);
void wcursyncup(WINDOW *win);
void wsyncdown(WINDOW *win);
int wresize(WINDOW *win, int lines, int columns);
WINDOW *newpad(int nlines, int ncols);
WINDOW *subpad(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x);
int prefresh(WINDOW *pad, int pminrow, int pmincol,
             int sminrow, int smincol, int smaxrow, int smaxcol);
int pnoutrefresh(WINDOW *pad, int pminrow, int pmincol,
                 int sminrow, int smincol, int smaxrow, int smaxcol);
int pechochar(WINDOW *pad, chtype ch);
int pecho_wchar(WINDOW *pad, const cchar_t *wch);
int overlay(const WINDOW *srcwin, WINDOW *dstwin);
int overwrite(const WINDOW *srcwin, WINDOW *dstwin);
int copywin(const WINDOW *srcwin, WINDOW *dstwin, int sminrow, int smincol,
            int dminrow, int dmincol, int dmaxrow, int dmaxcol, int overlay);

/* Opaque accessors (curs_opaque, curs_legacy) */
int getcurx(const WINDOW *win);
int getcury(const WINDOW *win);
int getbegx(const WINDOW *win);
int getbegy(const WINDOW *win);
int getmaxx(const WINDOW *win);
int getmaxy(const WINDOW *win);
int getparx(const WINDOW *win);
int getpary(const WINDOW *win);
attr_t getattrs(const WINDOW *win);
bool is_cleared(const WINDOW *win);
bool is_idcok(const WINDOW *win);
bool is_idlok(const WINDOW *win);
bool is_immedok(const WINDOW *win);
bool is_keypad(const WINDOW *win);
bool is_leaveok(const WINDOW *win);
bool is_nodelay(const WINDOW *win);
bool is_notimeout(const WINDOW *win);
bool is_pad(const WINDOW *win);
bool is_scrollok(const WINDOW *win);
bool is_subwin(const WINDOW *win);
bool is_syncok(const WINDOW *win);
int wgetdelay(const WINDOW *win);
WINDOW *wgetparent(const WINDOW *win);
int wgetscrreg(const WINDOW *win, int *top, int *bottom);

/* ------------------------------------------------------------------ */
/* Refresh (curs_refresh, curs_touch)                                  */
/* ------------------------------------------------------------------ */
int refresh(void);
int wrefresh(WINDOW *win);
int wnoutrefresh(WINDOW *win);
int doupdate(void);
int redrawwin(WINDOW *win);
int wredrawln(WINDOW *win, int beg_line, int num_lines);
int touchwin(WINDOW *win);
int touchline(WINDOW *win, int start, int count);
int untouchwin(WINDOW *win);
int wtouchln(WINDOW *win, int y, int n, int changed);
bool is_linetouched(WINDOW *win, int line);
bool is_wintouched(WINDOW *win);

/* ------------------------------------------------------------------ */
/* Moving, clearing, scrolling                                          */
/* ------------------------------------------------------------------ */
int move(int y, int x);
int wmove(WINDOW *win, int y, int x);
int erase(void);
int werase(WINDOW *win);
int clear(void);
int wclear(WINDOW *win);
int clrtobot(void);
int wclrtobot(WINDOW *win);
int clrtoeol(void);
int wclrtoeol(WINDOW *win);
int scroll(WINDOW *win);
int scrl(int n);
int wscrl(WINDOW *win, int n);

/* ------------------------------------------------------------------ */
/* Character output (curs_addch, curs_addchstr, curs_echochar)         */
/* ------------------------------------------------------------------ */
int addch(const chtype ch);
int waddch(WINDOW *win, const chtype ch);
int mvaddch(int y, int x, const chtype ch);
int mvwaddch(WINDOW *win, int y, int x, const chtype ch);
int echochar(const chtype ch);
int wechochar(WINDOW *win, const chtype ch);
int addchstr(const chtype *chstr);
int addchnstr(const chtype *chstr, int n);
int waddchstr(WINDOW *win, const chtype *chstr);
int waddchnstr(WINDOW *win, const chtype *chstr, int n);
int mvaddchstr(int y, int x, const chtype *chstr);
int mvaddchnstr(int y, int x, const chtype *chstr, int n);
int mvwaddchstr(WINDOW *win, int y, int x, const chtype *chstr);
int mvwaddchnstr(WINDOW *win, int y, int x, const chtype *chstr, int n);

/* String output (UTF-8 aware; curs_addstr) */
int addstr(const char *str);
int addnstr(const char *str, int n);
int waddstr(WINDOW *win, const char *str);
int waddnstr(WINDOW *win, const char *str, int n);
int mvaddstr(int y, int x, const char *str);
int mvaddnstr(int y, int x, const char *str, int n);
int mvwaddstr(WINDOW *win, int y, int x, const char *str);
int mvwaddnstr(WINDOW *win, int y, int x, const char *str, int n);

/* Formatted output (curs_printw) */
int printw(const char *fmt, ...);
int wprintw(WINDOW *win, const char *fmt, ...);
int mvprintw(int y, int x, const char *fmt, ...);
int mvwprintw(WINDOW *win, int y, int x, const char *fmt, ...);
int vwprintw(WINDOW *win, const char *fmt, va_list varglist);
int vw_printw(WINDOW *win, const char *fmt, va_list varglist);

/* Insertion / deletion (curs_insch, curs_insstr, curs_delch, curs_deleteln) */
int insch(chtype ch);
int winsch(WINDOW *win, chtype ch);
int mvinsch(int y, int x, chtype ch);
int mvwinsch(WINDOW *win, int y, int x, chtype ch);
int insstr(const char *str);
int insnstr(const char *str, int n);
int winsstr(WINDOW *win, const char *str);
int winsnstr(WINDOW *win, const char *str, int n);
int mvinsstr(int y, int x, const char *str);
int mvinsnstr(int y, int x, const char *str, int n);
int mvwinsstr(WINDOW *win, int y, int x, const char *str);
int mvwinsnstr(WINDOW *win, int y, int x, const char *str, int n);
int delch(void);
int wdelch(WINDOW *win);
int mvdelch(int y, int x);
int mvwdelch(WINDOW *win, int y, int x);
int deleteln(void);
int wdeleteln(WINDOW *win);
int insdelln(int n);
int winsdelln(WINDOW *win, int n);
int insertln(void);
int winsertln(WINDOW *win);

/* Reading back the window (curs_inch, curs_inchstr, curs_instr) */
chtype inch(void);
chtype winch(WINDOW *win);
chtype mvinch(int y, int x);
chtype mvwinch(WINDOW *win, int y, int x);
int inchstr(chtype *chstr);
int inchnstr(chtype *chstr, int n);
int winchstr(WINDOW *win, chtype *chstr);
int winchnstr(WINDOW *win, chtype *chstr, int n);
int mvinchstr(int y, int x, chtype *chstr);
int mvinchnstr(int y, int x, chtype *chstr, int n);
int mvwinchstr(WINDOW *win, int y, int x, chtype *chstr);
int mvwinchnstr(WINDOW *win, int y, int x, chtype *chstr, int n);
int instr(char *str);
int innstr(char *str, int n);
int winstr(WINDOW *win, char *str);
int winnstr(WINDOW *win, char *str, int n);
int mvinstr(int y, int x, char *str);
int mvinnstr(int y, int x, char *str, int n);
int mvwinstr(WINDOW *win, int y, int x, char *str);
int mvwinnstr(WINDOW *win, int y, int x, char *str, int n);

/* ------------------------------------------------------------------ */
/* Borders and lines (curs_border)                                     */
/* ------------------------------------------------------------------ */
int border(chtype ls, chtype rs, chtype ts, chtype bs,
           chtype tl, chtype tr, chtype bl, chtype br);
int wborder(WINDOW *win, chtype ls, chtype rs, chtype ts, chtype bs,
            chtype tl, chtype tr, chtype bl, chtype br);
int box(WINDOW *win, chtype verch, chtype horch);
int box_rounded(WINDOW *win);           /* (extension) ╭─╮│╰╯ */
int hline(chtype ch, int n);
int whline(WINDOW *win, chtype ch, int n);
int vline(chtype ch, int n);
int wvline(WINDOW *win, chtype ch, int n);
int mvhline(int y, int x, chtype ch, int n);
int mvwhline(WINDOW *win, int y, int x, chtype ch, int n);
int mvvline(int y, int x, chtype ch, int n);
int mvwvline(WINDOW *win, int y, int x, chtype ch, int n);

/* ------------------------------------------------------------------ */
/* Attributes (curs_attr) and backgrounds (curs_bkgd)                  */
/* ------------------------------------------------------------------ */
int attroff(attr_t attrs);
int wattroff(WINDOW *win, attr_t attrs);
int attron(attr_t attrs);
int wattron(WINDOW *win, attr_t attrs);
int attrset(attr_t attrs);
int wattrset(WINDOW *win, attr_t attrs);
int color_set(short pair, void *opts);
int wcolor_set(WINDOW *win, short pair, void *opts);
int standend(void);
int wstandend(WINDOW *win);
int standout(void);
int wstandout(WINDOW *win);
int attr_get(attr_t *attrs, short *pair, void *opts);
int wattr_get(WINDOW *win, attr_t *attrs, short *pair, void *opts);
int attr_off(attr_t attrs, void *opts);
int wattr_off(WINDOW *win, attr_t attrs, void *opts);
int attr_on(attr_t attrs, void *opts);
int wattr_on(WINDOW *win, attr_t attrs, void *opts);
int attr_set(attr_t attrs, short pair, void *opts);
int wattr_set(WINDOW *win, attr_t attrs, short pair, void *opts);
int chgat(int n, attr_t attr, short pair, const void *opts);
int wchgat(WINDOW *win, int n, attr_t attr, short pair, const void *opts);
int mvchgat(int y, int x, int n, attr_t attr, short pair, const void *opts);
int mvwchgat(WINDOW *win, int y, int x, int n, attr_t attr, short pair,
             const void *opts);
void bkgdset(chtype ch);
void wbkgdset(WINDOW *win, chtype ch);
int bkgd(chtype ch);
int wbkgd(WINDOW *win, chtype ch);
chtype getbkgd(WINDOW *win);

/* ------------------------------------------------------------------ */
/* Colors (curs_color, default_colors, new_pair)                       */
/* ------------------------------------------------------------------ */
int start_color(void);
bool has_colors(void);
bool can_change_color(void);
int init_pair(short pair, short fg, short bg);
int init_color(short color, short r, short g, short b);
int color_content(short color, short *r, short *g, short *b);
int pair_content(short pair, short *fg, short *bg);
int init_extended_pair(int pair, int fg, int bg);
int init_extended_color(int color, int r, int g, int b);
int extended_color_content(int color, int *r, int *g, int *b);
int extended_pair_content(int pair, int *fg, int *bg);
void reset_color_pairs(void);
int use_default_colors(void);
int assume_default_colors(int fg, int bg);
int alloc_pair(int fg, int bg);
int find_pair(int fg, int bg);
int free_pair(int pair);

/* ------------------------------------------------------------------ */
/* Input (curs_getch, curs_getstr, curs_scanw, curs_mouse)             */
/* ------------------------------------------------------------------ */
int getch(void);
int wgetch(WINDOW *win);
int mvgetch(int y, int x);
int mvwgetch(WINDOW *win, int y, int x);
int ungetch(int ch);
int has_key(int ch);
int getstr(char *str);
int getnstr(char *str, int n);
int wgetstr(WINDOW *win, char *str);
int wgetnstr(WINDOW *win, char *str, int n);
int mvgetstr(int y, int x, char *str);
int mvgetnstr(int y, int x, char *str, int n);
int mvwgetstr(WINDOW *win, int y, int x, char *str);
int mvwgetnstr(WINDOW *win, int y, int x, char *str, int n);
int scanw(const char *fmt, ...);
int wscanw(WINDOW *win, const char *fmt, ...);
int mvscanw(int y, int x, const char *fmt, ...);
int mvwscanw(WINDOW *win, int y, int x, const char *fmt, ...);
int vwscanw(WINDOW *win, const char *fmt, va_list varglist);
int vw_scanw(WINDOW *win, const char *fmt, va_list varglist);
int define_key(const char *definition, int keycode);
int key_defined(const char *definition);
int keyok(int keycode, bool enable);
char *keybound(int keycode, int count);

bool has_mouse(void);
int getmouse(MEVENT *event);
int ungetmouse(MEVENT *event);
mmask_t mousemask(mmask_t newmask, mmask_t *oldmask);
bool wenclose(const WINDOW *win, int y, int x);
bool mouse_trafo(int *pY, int *pX, bool to_screen);
bool wmouse_trafo(const WINDOW *win, int *pY, int *pX, bool to_screen);
int mouseinterval(int erval);

/* ------------------------------------------------------------------ */
/* Wide-character interfaces (curs_add_wch, curs_get_wch, ...)         */
/* ------------------------------------------------------------------ */
int setcchar(cchar_t *wcval, const wchar_t *wch, attr_t attrs, short pair,
             const void *opts);
int getcchar(const cchar_t *wcval, wchar_t *wch, attr_t *attrs, short *pair,
             void *opts);
int add_wch(const cchar_t *wch);
int wadd_wch(WINDOW *win, const cchar_t *wch);
int mvadd_wch(int y, int x, const cchar_t *wch);
int mvwadd_wch(WINDOW *win, int y, int x, const cchar_t *wch);
int echo_wchar(const cchar_t *wch);
int wecho_wchar(WINDOW *win, const cchar_t *wch);
int add_wchstr(const cchar_t *wchstr);
int add_wchnstr(const cchar_t *wchstr, int n);
int wadd_wchstr(WINDOW *win, const cchar_t *wchstr);
int wadd_wchnstr(WINDOW *win, const cchar_t *wchstr, int n);
int mvadd_wchstr(int y, int x, const cchar_t *wchstr);
int mvadd_wchnstr(int y, int x, const cchar_t *wchstr, int n);
int mvwadd_wchstr(WINDOW *win, int y, int x, const cchar_t *wchstr);
int mvwadd_wchnstr(WINDOW *win, int y, int x, const cchar_t *wchstr, int n);
int addwstr(const wchar_t *wstr);
int addnwstr(const wchar_t *wstr, int n);
int waddwstr(WINDOW *win, const wchar_t *wstr);
int waddnwstr(WINDOW *win, const wchar_t *wstr, int n);
int mvaddwstr(int y, int x, const wchar_t *wstr);
int mvaddnwstr(int y, int x, const wchar_t *wstr, int n);
int mvwaddwstr(WINDOW *win, int y, int x, const wchar_t *wstr);
int mvwaddnwstr(WINDOW *win, int y, int x, const wchar_t *wstr, int n);
int ins_wch(const cchar_t *wch);
int wins_wch(WINDOW *win, const cchar_t *wch);
int mvins_wch(int y, int x, const cchar_t *wch);
int mvwins_wch(WINDOW *win, int y, int x, const cchar_t *wch);
int ins_wstr(const wchar_t *wstr);
int ins_nwstr(const wchar_t *wstr, int n);
int wins_wstr(WINDOW *win, const wchar_t *wstr);
int wins_nwstr(WINDOW *win, const wchar_t *wstr, int n);
int mvins_wstr(int y, int x, const wchar_t *wstr);
int mvins_nwstr(int y, int x, const wchar_t *wstr, int n);
int mvwins_wstr(WINDOW *win, int y, int x, const wchar_t *wstr);
int mvwins_nwstr(WINDOW *win, int y, int x, const wchar_t *wstr, int n);
int in_wch(cchar_t *wcval);
int win_wch(WINDOW *win, cchar_t *wcval);
int mvin_wch(int y, int x, cchar_t *wcval);
int mvwin_wch(WINDOW *win, int y, int x, cchar_t *wcval);
int in_wchstr(cchar_t *wchstr);
int in_wchnstr(cchar_t *wchstr, int n);
int win_wchstr(WINDOW *win, cchar_t *wchstr);
int win_wchnstr(WINDOW *win, cchar_t *wchstr, int n);
int mvin_wchstr(int y, int x, cchar_t *wchstr);
int mvin_wchnstr(int y, int x, cchar_t *wchstr, int n);
int mvwin_wchstr(WINDOW *win, int y, int x, cchar_t *wchstr);
int mvwin_wchnstr(WINDOW *win, int y, int x, cchar_t *wchstr, int n);
int inwstr(wchar_t *wstr);
int innwstr(wchar_t *wstr, int n);
int winwstr(WINDOW *win, wchar_t *wstr);
int winnwstr(WINDOW *win, wchar_t *wstr, int n);
int mvinwstr(int y, int x, wchar_t *wstr);
int mvinnwstr(int y, int x, wchar_t *wstr, int n);
int mvwinwstr(WINDOW *win, int y, int x, wchar_t *wstr);
int mvwinnwstr(WINDOW *win, int y, int x, wchar_t *wstr, int n);
int get_wch(wint_t *wch);
int wget_wch(WINDOW *win, wint_t *wch);
int mvget_wch(int y, int x, wint_t *wch);
int mvwget_wch(WINDOW *win, int y, int x, wint_t *wch);
int unget_wch(const wchar_t wch);
int get_wstr(wint_t *wstr);
int getn_wstr(wint_t *wstr, int n);
int wget_wstr(WINDOW *win, wint_t *wstr);
int wgetn_wstr(WINDOW *win, wint_t *wstr, int n);
int mvget_wstr(int y, int x, wint_t *wstr);
int mvgetn_wstr(int y, int x, wint_t *wstr, int n);
int mvwget_wstr(WINDOW *win, int y, int x, wint_t *wstr);
int mvwgetn_wstr(WINDOW *win, int y, int x, wint_t *wstr, int n);
int border_set(const cchar_t *ls, const cchar_t *rs, const cchar_t *ts,
               const cchar_t *bs, const cchar_t *tl, const cchar_t *tr,
               const cchar_t *bl, const cchar_t *br);
int wborder_set(WINDOW *win, const cchar_t *ls, const cchar_t *rs,
                const cchar_t *ts, const cchar_t *bs, const cchar_t *tl,
                const cchar_t *tr, const cchar_t *bl, const cchar_t *br);
int box_set(WINDOW *win, const cchar_t *verch, const cchar_t *horch);
int hline_set(const cchar_t *wch, int n);
int whline_set(WINDOW *win, const cchar_t *wch, int n);
int mvhline_set(int y, int x, const cchar_t *wch, int n);
int mvwhline_set(WINDOW *win, int y, int x, const cchar_t *wch, int n);
int vline_set(const cchar_t *wch, int n);
int wvline_set(WINDOW *win, const cchar_t *wch, int n);
int mvvline_set(int y, int x, const cchar_t *wch, int n);
int mvwvline_set(WINDOW *win, int y, int x, const cchar_t *wch, int n);
int bkgrnd(const cchar_t *wch);
int wbkgrnd(WINDOW *win, const cchar_t *wch);
void bkgrndset(const cchar_t *wch);
void wbkgrndset(WINDOW *win, const cchar_t *wch);
int getbkgrnd(cchar_t *wch);
int wgetbkgrnd(WINDOW *win, cchar_t *wch);
const char *key_name(wchar_t w);
wchar_t *wunctrl(cchar_t *c);
int erasewchar(wchar_t *ch);
int killwchar(wchar_t *ch);
int slk_wset(int labnum, const wchar_t *label, int fmt);

/* ------------------------------------------------------------------ */
/* Soft label keys (curs_slk)                                          */
/* ------------------------------------------------------------------ */
int slk_init(int fmt);
int slk_set(int labnum, const char *label, int fmt);
char *slk_label(int labnum);
int slk_refresh(void);
int slk_noutrefresh(void);
int slk_clear(void);
int slk_restore(void);
int slk_touch(void);
int slk_attron(const chtype attrs);
int slk_attroff(const chtype attrs);
int slk_attrset(const chtype attrs);
int slk_attr_on(attr_t attrs, void *opts);
int slk_attr_off(const attr_t attrs, void *opts);
int slk_attr_set(const attr_t attrs, short pair, void *opts);
attr_t slk_attr(void);
int slk_color(short pair);
int extended_slk_color(int pair);

/* ------------------------------------------------------------------ */
/* Miscellaneous (curs_beep, curs_termattrs, curs_util, curs_scr_dump) */
/* ------------------------------------------------------------------ */
int beep(void);
int flash(void);
int baudrate(void);
char erasechar(void);
char killchar(void);
bool has_ic(void);
bool has_il(void);
char *longname(void);
char *termname(void);
chtype termattrs(void);
attr_t term_attrs(void);
const char *keyname(int c);
const char *unctrl(chtype c);
int putwin(WINDOW *win, FILE *filep);
WINDOW *getwin(FILE *filep);
int scr_dump(const char *filename);
int scr_restore(const char *filename);
int scr_init(const char *filename);
int scr_set(const char *filename);
int mcprint(char *data, int len);

/* ------------------------------------------------------------------ */
/* Low-level terminfo / termcap emulation (built-in xterm description) */
/* ------------------------------------------------------------------ */
int setupterm(const char *term, int filedes, int *errret);
TERMINAL *set_curterm(TERMINAL *nterm);
int del_curterm(TERMINAL *oterm);
int restartterm(const char *term, int filedes, int *errret);
char *tigetstr(const char *capname);
int tigetnum(const char *capname);
int tigetflag(const char *capname);
char *tparm(const char *str, ...);
char *tiparm(const char *str, ...);
int tputs(const char *str, int affcnt, int (*putc_fn)(int));
int putp(const char *str);
int vidputs(chtype attrs, int (*putc_fn)(int));
int vidattr(chtype attrs);
int vid_puts(attr_t attrs, short pair, void *opts, int (*putc_fn)(int));
int vid_attr(attr_t attrs, short pair, void *opts);
int mvcur(int oldrow, int oldcol, int newrow, int newcol);
int tgetent(char *bp, const char *name);
int tgetflag(const char *id);
int tgetnum(const char *id);
char *tgetstr(const char *id, char **area);
char *tgoto(const char *cap, int col, int row);


/* ------------------------------------------------------------------ */
/* Modern extensions (24-bit color, markup, widgets, terminal extras)  */
/* ------------------------------------------------------------------ */

/* --- color utilities --- */
uint32_t rgb(uint8_t r, uint8_t g, uint8_t b);
uint32_t rgb_lerp(uint32_t a, uint32_t b, float t);
void rgb_split(uint32_t c, uint8_t *r, uint8_t *g, uint8_t *b);

int wset_fg_rgb(WINDOW *win, uint32_t fg_rgb);
int wset_bg_rgb(WINDOW *win, uint32_t bg_rgb);
int wset_pair(WINDOW *win, short pair);   /* back to indexed color-pair mode */
int wset_rgb(WINDOW *win, uint32_t fg_rgb, uint32_t bg_rgb); /* (legacy) */

/* --- styled markup strings (wprintm) ---
 * Inline DSL recognized while the string is rendered:
 *   [b] bold   [i] italic   [u] underline   [d] dim   [r] reverse
 *   [x] reset attributes (clears all of the above)
 *   {fg:black|red|green|yellow|blue|magenta|cyan|white|default|#rrggbb}
 *   {bg:<same>}   {pair:N}   {x} reset colors to default white-on-black
 *   \[  \{  \\  escape a literal character
 * Multiple attr letters combine, e.g. [bu] = bold + underline.
 */
int wprintm(WINDOW *win, const char *str);
int printm(const char *str);
int mvprintm(int y, int x, const char *str);

/* --- gradient text: renders str with its foreground color ramped
 *     from c0 to c1 across the printed width. --- */
int wgradstr(WINDOW *win, const char *str, uint32_t c0, uint32_t c1);
int gradstr(const char *str, uint32_t c0, uint32_t c1);
int mvgradstr(int y, int x, const char *str, uint32_t c0, uint32_t c1);

/* --- transparent overlay windows ---
 * Blank cells in an overlay window do NOT occlude whatever is already on
 * the virtual screen underneath, enabling layered "floating" panes.
 * newwin_overlay() is shorthand for newwin() + wset_transparent(win, 1). */
WINDOW *newwin_overlay(int nlines, int ncols, int begin_y, int begin_x);
int wset_transparent(WINDOW *win, bool on);

/* --- widgets --- */
int wprogressbar(WINDOW *win, int y, int x, int width,
                 float pct, const char *label);

/* --- terminal integration --- */
int tui_title(const char *title);        /* OSC 0: set window title  */
int tui_clipboard(const char *text);     /* OSC 52: copy (base64)    */
int tui_bell(void);                      /* visual bell (flash)      */
int tui_flash(void);                     /* alias for tui_bell()     */
int tui_link(WINDOW *win, int y, int x, const char *url,
             const char *label);         /* OSC 8: hyperlink         */
int focusreport(bool on);                 /* CSI ?1004h/l focus events */

/* ------------------------------------------------------------------ */
/* Animation: easing, tweening, keyframes, effects                     */
/* ------------------------------------------------------------------ */

/* --- easing functions ---
 * Each takes normalized time t in [0,1] and returns an eased value in
 * [0,1]. tui_ease_map() safely clamps t before calling an easing. */
typedef float (*tui_ease_fn)(float t);

float tui_ease_linear(float t);
float tui_ease_smoothstep(float t);
float tui_ease_oscillate(float t);   /* (1-cos(2*pi*t))/2, smooth loop */
float tui_ease_sine_in(float t);
float tui_ease_sine_out(float t);
float tui_ease_sine_inout(float t);
float tui_ease_quad_in(float t);
float tui_ease_quad_out(float t);
float tui_ease_quad_inout(float t);
float tui_ease_cubic_in(float t);
float tui_ease_cubic_out(float t);
float tui_ease_cubic_inout(float t);
float tui_ease_quart_in(float t);
float tui_ease_quart_out(float t);
float tui_ease_quart_inout(float t);
float tui_ease_quint_in(float t);
float tui_ease_quint_out(float t);
float tui_ease_quint_inout(float t);
float tui_ease_expo_in(float t);
float tui_ease_expo_out(float t);
float tui_ease_expo_inout(float t);
float tui_ease_circ_in(float t);
float tui_ease_circ_out(float t);
float tui_ease_circ_inout(float t);
float tui_ease_back_in(float t);
float tui_ease_back_out(float t);
float tui_ease_back_inout(float t);
float tui_ease_elastic_in(float t);
float tui_ease_elastic_out(float t);
float tui_ease_elastic_inout(float t);
float tui_ease_bounce_in(float t);
float tui_ease_bounce_out(float t);
float tui_ease_bounce_inout(float t);

float tui_ease_map(tui_ease_fn fn, float t);

/* --- animator: a looping / ping-pong normalized clock ---
 * progress() returns 0..1. With loop, it cycles forever; with pingpong
 * it oscillates 0->1->0->... (loop must be set for pingpong to cycle). */
typedef struct {
    double t0;
    double dur;
    unsigned loop : 1;
    unsigned pingpong : 1;
    unsigned sine : 1;     /* smooth sine oscillator (1-cos)/2            */
    tui_ease_fn ease;      /* optional: shape the output (NULL = linear) */
} TUI_Animator;

void tui_animator_init(TUI_Animator *a, double dur_ms, bool loop, bool pingpong);
void tui_animator_init_eased(TUI_Animator *a, double dur_ms,
                             bool loop, bool pingpong, tui_ease_fn ease);
void tui_animator_init_sine(TUI_Animator *a, double dur_ms);
float tui_animator_progress(const TUI_Animator *a);

/* --- keyframes ---
 * A timeline of N keyframes (sorted ascending by t). Sampling linearly
 * interpolates a channel between the surrounding keyframes. */
#define TUI_KEYFRAME_CHANNELS 4
typedef struct {
    float t;                                  /* normalized time [0,1] */
    float v[TUI_KEYFRAME_CHANNELS];
} TUI_Keyframe;

float tui_keyframe_sample(const TUI_Keyframe *kf, int n, float t, int channel);

/* --- tween scheduler ---
 * Tweens animate 1..4 float channels over a duration using an easing.
 * tui_tween_start() copies the descriptor and schedules it (the copy
 * starts at the current monotonic time). While at least one tween is
 * active, tui_wait_anim_or_input() throttles to ~60fps so animation
 * progresses even when the application is idle. */
#define TUI_TWEEN_CHANNELS 4
typedef struct TUI_Tween {
    double duration_ms;
    tui_ease_fn ease;                          /* NULL = linear */
    float from[TUI_TWEEN_CHANNELS];
    float to[TUI_TWEEN_CHANNELS];
    int nchan;                                 /* 1..4 */
    int loop;                                  /* restart when finished */
    void *ud;
    int (*update)(void *ud, float t, const float *value); /* !=0 cancels */
    void (*done)(void *ud);
} TUI_Tween;

int tui_tween_start(const TUI_Tween *tw);
int tui_tween_cancel(void *ud);
void tui_tween_cancel_all(void);
int tui_tween_active(void);
void tui_anim_step(void);
int tui_wait_anim_or_input(int idle_ms);

/* --- window repositioning (for slide / shake effects) --- */
int tui_win_move(WINDOW *win, int y, int x);

/* --- progress-based effects ---
 * These are applied to a window AFTER it has been drawn but BEFORE it is
 * composited/refreshed. `p` is a normalized progress in [0,1] (typically
 * taken from an animator or easing). */
int tui_effect_fade_win(WINDOW *win, float p, uint32_t tint_rgb, bool fade_in);
int tui_effect_fade_out(WINDOW *win, float p, uint32_t bg_rgb);
int tui_effect_typewriter(WINDOW *win, int y, int x,
                          const char *str, float p);
int tui_effect_marquee(WINDOW *win, int y, int width,
                       const char *str, float p);

/* ------------------------------------------------------------------ */
/* Terminal profile & quality-of-life                                  */
/* ------------------------------------------------------------------ */

typedef struct {
    int supports_rgb;      /* 24-bit truecolor available                */
    int color_depth;       /* 8, 16, 256, or 16777216                  */
    const char *family;    /* "alacritty","kitty","wezterm","ghostty",  */
                           /* "iterm2","konsole","xterm","screen",      */
                           /* "vga", or "unknown"                      */
    uint32_t default_bg;   /* best-effort background RGB (0xRRGGBB)    */
    int bg_known;          /* whether default_bg is reliable            */
} TUI_TermInfo;

/* Detect from the environment (TERM / COLORTERM / TERM_PROGRAM / ...). */
TUI_TermInfo tui_terminal_detect(void);
/* Cached profile (detected on first call, then reused). */
void tui_terminal_info(TUI_TermInfo *out);
int tui_terminal_rgb_capable(void);
uint32_t tui_terminal_background(void);
void tui_set_terminal_background(uint32_t rgb);   /* override the guess */

/* Fade a window toward the detected/configured terminal background. */
int tui_effect_fade_to_bg(WINDOW *win, float p, bool fade_in);

/* Sinusoidal "glow": blend every RGB cell's background between the
 * terminal background and `color`, driven by phase01 in [0,1) (a full
 * cycle). The overlay's cells pulse smoothly into the page theme. */
int tui_effect_glow_to_bg(WINDOW *win, float phase01, uint32_t color);

/* ------------------------------------------------------------------ */
/* Sound (ALSA auto-detected, CPU-synthesized)                         */
/* ------------------------------------------------------------------ */

#define TUI_MAX_TONES 16          /* simultaneous voices                  */
#define TUI_WAV_CHANNELS 4        /* simultaneous sampled-WAV sources     */

typedef enum {
    TUI_WAVE_SINE = 0,
    TUI_WAVE_SQUARE,
    TUI_WAVE_TRIANGLE,
    TUI_WAVE_SAWTOOTH
} tui_wave_t;

/* Probe libasound via dlopen and start the mixer thread. Returns 1 if
 * audio is actually active, 0 if ALSA is absent/unavailable (all tone
 * calls then become safe no-ops). Call once before using tones. */
int tui_sound_init(void);
int tui_sound_active(void);

/* voice in [0, TUI_MAX_TONES). vol in [0,1]. freq clamped to a sane range.
 * tone_start plays indefinitely until stopped; tone_note auto-stops after
 * duration_ms. Returns OK on success, ERR if sound is disabled or voice
 * index is out of range. */
int tui_tone_start(int voice, tui_wave_t wave, float freq_hz, float vol);
int tui_tone_note(int voice, tui_wave_t wave, float freq_hz, float vol,
                  int duration_ms);
int tui_tone_stop(int voice);
void tui_tone_all_stop(void);

/* Play a pre-mixed PCM16 mono buffer (e.g. a rendered WAV) through the
 * mixer at unity gain (vol in [0,1], 1 = as-recorded). `source_rate` is the
 * sample rate the buffer was recorded at (it is resampled to the mixer's
 * 44100 Hz on the fly; pass 0 to assume the mixer rate). `loop` restarts at
 * the beginning. `chan` selects one of TUI_WAV_CHANNELS independent sources
 * (so music and outro effects can overlap). */
int tui_wav_play(int chan, const short *samples, long nframes,
                 int source_rate, int loop, float vol);
void tui_wav_stop(int chan);
int tui_wav_active(int chan);

/* Stop the mixer thread, close ALSA and unload the library. */
void tui_sound_shutdown(void);

/* ---- song sequencer (queue of waveform notes) ---------------------- */

#define TUI_SONG_MAX_NOTES 128

typedef struct {
    int wave;         /* tui_wave_t                                  */
    float f1, f2, f3; /* chord frequencies in Hz; <=0 = voice absent  */
    float vol;        /* 0..1                                        */
    double beats;     /* duration of this note in beats at the tempo  */
} TUI_Note;

/* Start playing a song: a queue of notes, sequenced at `bpm`, starting on
 * voice `voice` (chords use voice, voice+1, voice+2). If `loop` is true the
 * queue repeats. Frequencies/durations are copied in, so the caller's array
 * may be freed. Returns OK, or ERR if sound is disabled or notes/count are
 * invalid. Only one song plays at a time; starting a new one stops the old. */
int tui_song_play(const TUI_Note *notes, int count, double bpm,
                  int loop, int voice);
void tui_song_stop(void);
int tui_song_active(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* TERMUI_H */

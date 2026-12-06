/*
 * ncursespp.h - the complete ncurses++ library in a single header.
 *
 * A zero-external-dependency C11 re-implementation of the ncurses(3X) API
 * (narrow + wide-character "ncursesw" interfaces), plus the panel and menu
 * companion libraries.  Built only on POSIX <termios.h>, <sys/ioctl.h>,
 * <poll.h> and VT100/xterm ANSI escape sequences - no terminfo database,
 * no libncurses, no external dependencies.
 *
 * USAGE
 * -----
 * Include the header for the API.  In EXACTLY ONE translation unit, define
 * NCURSESPP_IMPLEMENTATION before including to emit the implementation:
 *
 *     #define NCURSESPP_IMPLEMENTATION
 *     #include "ncursespp.h"
 *
 * Every other file just does `#include "ncursespp.h"`.  The public API is
 * source-compatible with ncurses, so classic idioms such as
 *     waddch(win, 'x' | A_BOLD | COLOR_PAIR(2));
 * work unchanged.  chtype is a 64-bit value: low 21 bits = character,
 * bits 21..31 = attributes, bits 32..47 = color-pair number.
 */
#ifndef NCURSESPP_H
#define NCURSESPP_H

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

/* ================================================================== */
/* Panel library (panel.h)                                           */
/* ================================================================== */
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

/* ================================================================== */
/* Menu library (menu.h)                                            */
/* ================================================================== */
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

/* ================================================================== */
/* Form library (form.h)                                            */
/* ================================================================== */
#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Error codes (shared with menu.h, identical ncurses values)          */
/* ------------------------------------------------------------------ */
#ifndef E_OK
#define E_OK             (0)
#define E_SYSTEM_ERROR   (-1)
#define E_BAD_ARGUMENT   (-2)
#define E_POSTED         (-3)
#define E_CONNECTED      (-4)
#define E_BAD_STATE      (-5)
#define E_NO_ROOM        (-6)
#define E_NOT_POSTED     (-7)
#define E_UNKNOWN_COMMAND (-8)
#define E_NO_MATCH       (-9)
#define E_NOT_CONNECTED  (-10)
#define E_REQUEST_DENIED (-11)
#endif

/* ------------------------------------------------------------------ */
/* Opaque types                                                        */
/* ------------------------------------------------------------------ */
typedef struct _FIELD FIELD;
typedef struct _FORM FORM;
typedef struct _FIELDTYPE FIELDTYPE;

/* ------------------------------------------------------------------ */
/* Field options                                                       */
/* ------------------------------------------------------------------ */
#define O_VISIBLE   0x0001u
#define O_ACTIVE    0x0002u
#define O_PUBLIC    0x0004u
#define O_EDIT      0x0008u
#define O_WRAP      0x0010u
#define O_BLANK     0x0020u
#define O_AUTOSKIP  0x0040u
#define O_NULLOK    0x0080u
#define O_PASSOK    0x0100u
#define O_STATIC    0x0200u

/* Justification */
#define NO_JUSTIFICATION 0
#define JUSTIFY_LEFT     1
#define JUSTIFY_CENTER   2
#define JUSTIFY_RIGHT    3

/* Form options */
#define O_NL_OVERLOAD  0x0001u
#define O_BS_OVERLOAD  0x0002u

/* ------------------------------------------------------------------ */
/* Form driver requests                                                */
/* ------------------------------------------------------------------ */
#define REQ_FIRST      0x10000
#define REQ_NEXT_FIELD (REQ_FIRST + 1)
#define REQ_PREV_FIELD (REQ_FIRST + 2)
#define REQ_FIRST_FIELD (REQ_FIRST + 3)
#define REQ_LAST_FIELD (REQ_FIRST + 4)
#define REQ_NEXT_CHAR  (REQ_FIRST + 5)
#define REQ_PREV_CHAR (REQ_FIRST + 6)
#define REQ_NEXT_LINE  (REQ_FIRST + 7)
#define REQ_PREV_LINE (REQ_FIRST + 8)
#define REQ_NEXT_WORD  (REQ_FIRST + 9)
#define REQ_PREV_WORD (REQ_FIRST + 10)
#define REQ_BEG_FIELD  (REQ_FIRST + 11)
#define REQ_END_FIELD  (REQ_FIRST + 12)
#define REQ_BEG_LINE   (REQ_FIRST + 13)
#define REQ_END_LINE   (REQ_FIRST + 14)
#define REQ_LEFT_CHAR  (REQ_FIRST + 15)
#define REQ_RIGHT_CHAR (REQ_FIRST + 16)
#define REQ_UP_CHAR    (REQ_FIRST + 17)
#define REQ_DOWN_CHAR  (REQ_FIRST + 18)
#define REQ_NEW_LINE   (REQ_FIRST + 19)
#define REQ_INS_CHAR   (REQ_FIRST + 20)
#define REQ_INS_LINE   (REQ_FIRST + 21)
#define REQ_DEL_CHAR   (REQ_FIRST + 22)
#define REQ_DEL_PREV   (REQ_FIRST + 23)
#define REQ_DEL_LINE   (REQ_FIRST + 24)
#define REQ_DEL_WORD   (REQ_FIRST + 25)
#define REQ_CLR_EOL    (REQ_FIRST + 26)
#define REQ_CLR_EOF    (REQ_FIRST + 27)
#define REQ_CLR_FIELD  (REQ_FIRST + 28)
#define REQ_OVL_MODE   (REQ_FIRST + 29)
#define REQ_INS_MODE   (REQ_FIRST + 30)
#define REQ_SCR_FLINE  (REQ_FIRST + 31)
#define REQ_SCR_BLINE  (REQ_FIRST + 32)
#define REQ_SCR_FPAGE  (REQ_FIRST + 33)
#define REQ_SCR_BPAGE  (REQ_FIRST + 34)
#define REQ_SCR_FCHAR  (REQ_FIRST + 35)
#define REQ_SCR_BCHAR  (REQ_FIRST + 36)
#define REQ_SCR_HFLINE (REQ_FIRST + 37)
#define REQ_SCR_HBLINE (REQ_FIRST + 38)
#define REQ_SCR_HFHALF (REQ_FIRST + 39)
#define REQ_SCR_HBHALF (REQ_FIRST + 40)
#define REQ_VALIDATION (REQ_FIRST + 41)
#define REQ_NEXT_CHOICE (REQ_FIRST + 42)
#define REQ_PREV_CHOICE (REQ_FIRST + 43)
#define REQ_LAST (REQ_FIRST + 43)

/* ------------------------------------------------------------------ */
/* Built-in field types                                                */
/* ------------------------------------------------------------------ */
extern FIELDTYPE *TYPE_ALPHA;
extern FIELDTYPE *TYPE_ALNUM;
extern FIELDTYPE *TYPE_ENUM;
extern FIELDTYPE *TYPE_INTEGER;
extern FIELDTYPE *TYPE_NUMERIC;
extern FIELDTYPE *TYPE_REGEXP;
extern FIELDTYPE *TYPE_IPV4;
extern FIELDTYPE *TYPE_IPV6;

/* ------------------------------------------------------------------ */
/* Field routines                                                      */
/* ------------------------------------------------------------------ */
FIELD *new_field(int rows, int cols, int frow, int fcol,
                 int offscreen, int nbuffers);
void free_field(FIELD *field);
FIELD *dup_field(FIELD *field, int frow, int fcol);
FIELD *link_field(FIELD *field, int frow, int fcol);
int move_field(FIELD *field, int frow, int fcol);

int set_field_type(FIELD *field, FIELDTYPE *type, ...);
FIELDTYPE *field_type(FIELD *field);
void *field_arg(FIELD *field);

int field_info(const FIELD *field, int *rows, int *cols,
               int *frow, int *fcol, int *nrow, int *ncol);
int dynamic_field_info(const FIELD *field, int *rows, int *cols, int *max);
int set_max_field(FIELD *field, int max);

int field_just(const FIELD *field);
int set_field_just(FIELD *field, int just);
attr_t field_fore(const FIELD *field);
int set_field_fore(FIELD *field, attr_t fore);
attr_t field_back(const FIELD *field);
int set_field_back(FIELD *field, attr_t back);
char field_pad(const FIELD *field);
int set_field_pad(FIELD *field, char pad);
unsigned field_opts(const FIELD *field);
int set_field_opts(FIELD *field, unsigned opts);
int field_opts_off(FIELD *field, unsigned opts);
int field_opts_on(FIELD *field, unsigned opts);
bool field_status(const FIELD *field);
int set_field_status(FIELD *field, bool status);
void *field_userptr(const FIELD *field);
int set_field_userptr(FIELD *field, void *userptr);
char *field_buffer(const FIELD *field, int buffer);
int set_field_buffer(FIELD *field, int buffer, const char *value);
int field_index(const FIELD *field);

/* ------------------------------------------------------------------ */
/* Form routines                                                       */
/* ------------------------------------------------------------------ */
FORM *new_form(FIELD **fields);
void free_form(FORM *form);
FIELD **form_fields(FORM *form);
int set_form_fields(FORM *form, FIELD **fields);
int field_count(FORM *form);
int move_form(FORM *form, int frow, int fcol);

WINDOW *form_win(FORM *form);
int set_form_win(FORM *form, WINDOW *win);
WINDOW *form_sub(FORM *form);
int set_form_sub(FORM *form, WINDOW *sub);

unsigned form_opts(FORM *form);
int set_form_opts(FORM *form, unsigned opts);
int form_opts_off(FORM *form, unsigned opts);
int form_opts_on(FORM *form, unsigned opts);
attr_t form_fore(FORM *form);
int set_form_fore(FORM *form, attr_t fore);
attr_t form_back(FORM *form);
int set_form_back(FORM *form, attr_t back);
char form_pad(FORM *form);
int set_form_pad(FORM *form, char pad);

int scale_form(const FORM *form, int *rows, int *cols);
bool form_status(FORM *form);
int set_form_status(FORM *form, bool status);
void *form_userptr(FORM *form);
int set_form_userptr(FORM *form, void *userptr);

int form_page(FORM *form);
int set_form_page(FORM *form, int page);
FIELD *current_field(FORM *form);
int set_current_field(FORM *form, FIELD *field);
int post_form(FORM *form);
int unpost_form(FORM *form);
int form_driver(FORM *form, int c);
const char *form_request_name(int request);
int form_request_by_name(const char *name);

#ifdef __cplusplus
}
#endif

/* ================================================================== */
/* Implementation (emitted when NCURSESPP_IMPLEMENTATION is defined)  */
/* ================================================================== */
#ifdef NCURSESPP_IMPLEMENTATION
#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <poll.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <math.h>
#include <ctype.h>
#include <dlfcn.h>
#include <pthread.h>

/* ================================================================== */
/* Internal cell model                                                 */
/* ================================================================== */

typedef struct Cell {
    uint32_t cp;        /* codepoint; 0 = empty, 0xFFFFFFFF = wide-right */
    uint8_t  width;     /* 0 empty, 1 single, 2 wide-lead, 0xFE cont    */
    uint32_t fg;        /* foreground (24-bit RGB or indexed palette idx) */
    uint32_t bg;        /* background                                     */
    attr_t attrs;       /* A_* flags + color pair (ncurses chtype layout) */
    uint8_t  color_mode; /* 0 = indexed pair, 1 = 24-bit RGB             */
} Cell;

enum {
    CELL_WIDE_CONT  = 0xFEu,
    CELL_WIDE_LEAD  = 2u
};

#define CELL_CP_EMPTY   0u
#define CELL_CP_WIDE_CONT 0xFFFFFFFFu

static void ncp_cell_blank(Cell *c) {
    c->cp = CELL_CP_EMPTY;
    c->width = 0;
    c->fg = COLOR_WHITE;
    c->bg = COLOR_BLACK;
    c->attrs = A_NORMAL;
    c->color_mode = 0;
}

static int ncp_cell_eq(const Cell *a, const Cell *b) {
    return a->cp == b->cp && a->width == b->width &&
           a->fg == b->fg && a->bg == b->bg &&
           a->attrs == b->attrs && a->color_mode == b->color_mode;
}

/* ================================================================== */
/* Public global state                                                 */
/* ================================================================== */

WINDOW *stdscr = NULL;
WINDOW *curscr = NULL;
WINDOW *newscr = NULL;
int LINES = 24;
int COLS = 80;
int COLORS = 8;
int COLOR_PAIRS = 256;
int TABSIZE = 8;
int ESCDELAY = 100;
TERMINAL *cur_term = NULL;
char ttytype[32] = "xterm-256color";

/* Alternate character set (ASCII slot -> Unicode line-drawing) and its
 * wide-character counterpart. */
chtype acs_map[128];
cchar_t _nc_wacs[128];
static int ncp_s_acs_init = 0;

static void ncp_acs_init(void) {
    if (ncp_s_acs_init) return;
    ncp_s_acs_init = 1;
    for (int i = 0; i < 128; i++) {
        acs_map[i] = 0;
        memset(&_nc_wacs[i], 0, sizeof _nc_wacs[i]);
        _nc_wacs[i].attr = A_NORMAL;
    }
    static const struct { int c; chtype u; } T[] = {
        {'l', ACS_ULCORNER}, {'m', ACS_LLCORNER}, {'k', ACS_URCORNER},
        {'j', ACS_LRCORNER}, {'t', ACS_LTEE}, {'u', ACS_RTEE},
        {'v', ACS_BTEE}, {'w', ACS_TTEE}, {'q', ACS_HLINE},
        {'x', ACS_VLINE}, {'n', ACS_PLUS}, {'a', ACS_CKBOARD},
        {'f', ACS_DEGREE}, {'g', ACS_PLMINUS}, {'~', ACS_BULLET},
        {',', ACS_LARROW}, {'+', ACS_RARROW}, {'.', ACS_DARROW},
        {'-', ACS_UARROW}, {'h', ACS_BOARD}, {'0', ACS_BLOCK},
        {'`', ACS_DIAMOND}, {'y', ACS_LEQUAL}, {'z', ACS_GEQUAL},
        {'{', ACS_PI}, {'|', ACS_NEQUAL}, {'}', ACS_STERLING},
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
        acs_map[T[i].c] = T[i].u;
        _nc_wacs[T[i].c].chars[0] = (wchar_t)(T[i].u & A_CHARTEXT);
    }
    /* thick / double variants (WACS_T_* / WACS_D_*) */
    static const struct { int c; chtype u; } W[] = {
        {'L', 0x2554}, {'M', 0x255A}, {'K', 0x2557}, {'J', 0x255D},
        {'T', 0x2560}, {'U', 0x2563}, {'V', 0x2569}, {'W', 0x2566},
        {'Q', 0x2550}, {'X', 0x2551}, {'N', 0x256C},
        {'C', 0x255E}, {'D', 0x2561}, {'B', 0x2557}, {'A', 0x255D},
        {'G', 0x255F}, {'F', 0x2562}, {'H', 0x2564}, {'I', 0x2567},
        {'R', 0x2550}, {'Y', 0x2551}, {'E', 0x256A},
    };
    for (size_t i = 0; i < sizeof W / sizeof W[0]; i++)
        _nc_wacs[W[i].c].chars[0] = (wchar_t)(W[i].u & A_CHARTEXT);
}

/* Extended color table for init_color(). */
#define MAX_COLORS 256
static uint32_t ncp_color_rgb[MAX_COLORS];
static char ncp_color_rgb_valid[MAX_COLORS];
static void ncp_color_defaults(void) {
    static const uint32_t ncp_basic[8] = {
        0x000000, 0x800000, 0x008000, 0x808000,
        0x000080, 0x800080, 0x008080, 0xc0c0c0
    };
    for (int i = 0; i < 8; i++) {
        ncp_color_rgb[i] = ncp_basic[i];
        ncp_color_rgb_valid[i] = 1;
    }
}

/* ================================================================== */
/* Opaque window struct                                                */
/* ================================================================== */

struct WINDOW {
    int begy, begx;   /* origin on the physical screen                  */
    int maxy, maxx;   /* height / width                                 */
    int cury, curx;   /* logical cursor                                 */
    int pary, parx;   /* parent-relative origin (subwindows)            */
    int keypad_on;
    int delay_ms;     /* -1 = blocking, else timeout in milliseconds    */
    int nodelay_on;
    attr_t attrs;     /* current attribute set applied on draw          */
    uint32_t fg;      /* current foreground color                       */
    uint32_t bg;      /* current background color                       */
    uint8_t  color_mode; /* 0 pair / 1 rgb                              */
    int overlay;      /* transparent overlay: blank cells are skipped   */
    Cell *cells;      /* maxy * maxx buffer (NULL for subwindows)       */
    Cell bkgd;        /* background cell (wbkgdset)                     */
    struct WINDOW *parent; /* set for subwindows                        */
    int suby, subx;   /* offset into parent cell buffer                 */
    int is_pad;       /* pad (may be larger than screen)                */
    int scroll_top, scroll_bot; /* scrolling region                     */
    char *touched;    /* per-line touched flags (size maxy)             */
    unsigned flags;   /* option flags: leaveok/scrollok/...            */
};

/* Window option flag bits (mirrors ncurses' window option flags). */
enum {
    WIN_LEAVEOK   = 1u << 0,
    WIN_SCROLLOK  = 1u << 1,
    WIN_IDLOK     = 1u << 2,
    WIN_IDCOK     = 1u << 3,
    WIN_IMMEDOK   = 1u << 4,
    WIN_SYNCOK    = 1u << 5,
    WIN_CLEAROK   = 1u << 6,
    WIN_NOTIMEOUT = 1u << 7,
    WIN_KEYPAD    = 1u << 8
};

/* ================================================================== */
/* Private globals                                                     */
/* ================================================================== */

static struct termios ncp_orig_tio;
static int ncp_tio_saved = 0;
static int ncp_started = 0;        /* initscr() active                       */
static int ncp_ended = 1;          /* endwin() visited                       */

static Cell *ncp_front = NULL;     /* what the screen actually shows         */
static Cell *ncp_back = NULL;      /* what we want it to show                */

/* ---- output buffer: accumulates one diff, flushed in a single write */
static char ncp_obuf[1 << 16];
static size_t ncp_olen = 0;

static int ncp_last_row = 0;
static int ncp_last_col = -1;      /* forces an initial cursor move          */

static Cell ncp_prev_vis;          /* last emitted SGR state                 */
static int ncp_prev_vis_valid = 0;

/* ---- input state -------------------------------------------------- */
static unsigned char ncp_ibuf[512];
static size_t ncp_ilen = 0, ipos = 0;
static int ncp_input_delay = -1;   /* -1 = block, else ms                    */
static int ncp_input_nodelay = 0;
/* ungetch() push-ncp_back queue (drained by ncp_next_token). */
static int ncp_s_unget_stack[64];
static int ncp_s_unget_count = 0;

static mmask_t ncp_mouse_mask = 0;
static MEVENT ncp_last_mouse;
static int ncp_have_mouse = 0;

/* ---- signal flags -------------------------------------------------- */
static volatile sig_atomic_t ncp_s_resize = 0;
static volatile sig_atomic_t ncp_s_term = 0;

/* ================================================================== */
/* Output helpers                                                      */
/* ================================================================== */

static void ncp_ob_write(const void *data, size_t n) {
    if (ncp_olen + n > sizeof ncp_obuf) {
        /* flush if a single buffer is too small for a huge report */
        if (ncp_olen) {
            ssize_t wr = write(STDOUT_FILENO, ncp_obuf, ncp_olen);
            (void)wr;
            ncp_olen = 0;
        }
        if (n >= sizeof ncp_obuf) {
            ssize_t wr = write(STDOUT_FILENO, data, n);
            (void)wr;
            return;
        }
    }
    memcpy(ncp_obuf + ncp_olen, data, n);
    ncp_olen += n;
}

static void ncp_ob_puts(const char *s) {
    ncp_ob_write(s, strlen(s));
}

static void ncp_ob_printf(const char *fmt, ...) {
    char tmp[64];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0)
        ncp_ob_write(tmp, (size_t)n);
}

static void ncp_flush_out(void) {
    if (ncp_olen) {
        ssize_t wr = write(STDOUT_FILENO, ncp_obuf, ncp_olen);
        (void)wr;
        ncp_olen = 0;
    }
}

static void ncp_ob_utf8(uint32_t cp) {
    char b[4];
    size_t n;
    if (cp < 0x80) {
        b[0] = (char)cp; n = 1;
    } else if (cp < 0x800) {
        b[0] = (char)(0xC0 | (cp >> 6));
        b[1] = (char)(0x80 | (cp & 0x3F));
        n = 2;
    } else if (cp < 0x10000) {
        b[0] = (char)(0xE0 | (cp >> 12));
        b[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        b[2] = (char)(0x80 | (cp & 0x3F));
        n = 3;
    } else {
        b[0] = (char)(0xF0 | (cp >> 18));
        b[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        b[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        b[3] = (char)(0x80 | (cp & 0x3F));
        n = 4;
    }
    ncp_ob_write(b, n);
}

/* ================================================================== */
/* Color pair table                                                    */
/* ================================================================== */

#define MAX_PAIRS 256
static short ncp_pair_fg[MAX_PAIRS];
static short ncp_pair_bg[MAX_PAIRS];
static int ncp_pairs_initialized = 0;

static void ncp_pair_defaults(void) {
    for (int i = 0; i < MAX_PAIRS; i++) {
        ncp_pair_fg[i] = COLOR_WHITE;
        ncp_pair_bg[i] = COLOR_BLACK;
    }
    /* pair 0 is the default white-on-black. */
}

/* ================================================================== */
/* SGR emission                                                        */
/* ================================================================== */

/* Push one integer parameter onto the current SGR list. */
#define SGR_BUF_CAP 32
static int ncp_sgr_n;
static int ncp_sgr_buf[SGR_BUF_CAP];

static void ncp_sgr_reset(void) { ncp_sgr_n = 0; }
static void ncp_sgr_push(int v) {
    if (ncp_sgr_n < SGR_BUF_CAP)
        ncp_sgr_buf[ncp_sgr_n++] = v;
}
static void ncp_sgr_emit(void) {
    if (ncp_sgr_n == 0)
        return;
    ncp_ob_printf("\x1b[");
    for (int i = 0; i < ncp_sgr_n; i++) {
        if (i) ncp_ob_write(";", 1);
        ncp_ob_printf("%d", ncp_sgr_buf[i]);
    }
    ncp_ob_write("m", 1);
}

/* Compose the full SGR parameter list for a cell's visual state. */
static void ncp_compose_sgr(const Cell *c, uint32_t fg, uint32_t bg,
                        int rgb) {
    ncp_sgr_reset();
    ncp_sgr_push(0); /* always start from a clean slate */
    if (c->attrs & A_BOLD) ncp_sgr_push(1);
    if (c->attrs & A_DIM) ncp_sgr_push(2);
    if (c->attrs & A_ITALIC) ncp_sgr_push(3);
    if (c->attrs & A_UNDERLINE) ncp_sgr_push(4);
    if (c->attrs & A_BLINK) ncp_sgr_push(5);
    if (c->attrs & A_REVERSE) ncp_sgr_push(7);

    uint32_t f = fg, b = bg;
    if (c->attrs & A_REVERSE) { uint32_t t = f; f = b; b = t; }

    if (rgb) {
        ncp_sgr_push(38); ncp_sgr_push(2);
        ncp_sgr_push((int)((f >> 16) & 0xFF));
        ncp_sgr_push((int)((f >> 8) & 0xFF));
        ncp_sgr_push((int)(f & 0xFF));
        ncp_sgr_push(48); ncp_sgr_push(2);
        ncp_sgr_push((int)((b >> 16) & 0xFF));
        ncp_sgr_push((int)((b >> 8) & 0xFF));
        ncp_sgr_push((int)(b & 0xFF));
    } else {
        if (f <= 7) ncp_sgr_push(30 + (int)f);
        else { ncp_sgr_push(38); ncp_sgr_push(5); ncp_sgr_push((int)f); }
        if (b <= 7) ncp_sgr_push(40 + (int)b);
        else { ncp_sgr_push(48); ncp_sgr_push(5); ncp_sgr_push((int)b); }
    }
}

/* Emit the minimum SGR delta needed to move from ncp_prev_vis to c. */
static void ncp_emit_sgr(const Cell *c) {
    uint32_t fg, bg;
    int rgb;
    if (c->color_mode) {
        fg = c->fg; bg = c->bg; rgb = 1;
    } else {
        int pair = PAIR_NUMBER(c->attrs);
        fg = (uint32_t)ncp_pair_fg[pair];
        bg = (uint32_t)ncp_pair_bg[pair];
        rgb = 0;
    }
    if (ncp_prev_vis_valid && ncp_prev_vis.color_mode == c->color_mode &&
        ncp_prev_vis.attrs == c->attrs &&
        ncp_prev_vis.fg == fg && ncp_prev_vis.bg == bg) {
        return; /* no change needed */
    }
    ncp_compose_sgr(c, fg, bg, rgb);
    ncp_sgr_emit();
    ncp_prev_vis.color_mode = c->color_mode;
    ncp_prev_vis.attrs = c->attrs;
    ncp_prev_vis.fg = fg;
    ncp_prev_vis.bg = bg;
    ncp_prev_vis_valid = 1;
}

/* ================================================================== */
/* Window helpers                                                      */
/* ================================================================== */

static Cell *ncp_win_at(WINDOW *win, int y, int x) {
    if (win->parent)
        return &win->parent->cells[(size_t)(win->suby + y) *
                                  win->parent->maxx + (win->subx + x)];
    return &win->cells[(size_t)y * win->maxx + x];
}

/* Linear (row-major) cell access that honours subwindow backing. */
static Cell *ncp_win_cell_i(WINDOW *win, size_t i) {
    if (win->parent) {
        int y = (int)(i / (size_t)win->maxx);
        int x = (int)(i % (size_t)win->maxx);
        return ncp_win_at(win, y, x);
    }
    return &win->cells[i];
}

static void ncp_win_fill_blank(WINDOW *win) {
    size_t n = (size_t)win->maxy * (size_t)win->maxx;
    for (size_t i = 0; i < n; i++)
        ncp_cell_blank(ncp_win_cell_i(win, i));
}

/* ================================================================== */
/* UTF-8 decoding + East Asian width                                   */
/* ================================================================== */

/* Read one UTF-8 continuation byte; returns -1 on error. */
static int ncp_read_byte(int timeout_ms);

/* Decode the UTF-8 sequence beginning with lead byte b. */
static int ncp_decode_utf8(int b) {
    uint32_t cp;
    int need;
    if (b < 0x80) return b;
    if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
    else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
    else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
    else return b; /* stray continuation or invalid lead -> pass through */

    for (int i = 0; i < need; i++) {
        int c = ncp_read_byte(25);
        if (c < 0) return b; /* truncated: emit the lead byte as-is */
        if ((c & 0xC0) != 0x80) {
            /* Not a continuation; push ncp_back is complex, so we accept
             * a slightly lossy result and emit the byte literally. */
            return c;
        }
        cp = (cp << 6) | (c & 0x3F);
    }
    return (int)cp;
}

/* wcwidth approximation: returns 1 or 2 (wide) for a codepoint.
 * Zero-width combining marks return 0 (treated as single here). */
static int ncp_cp_width(uint32_t cp) {
    if (cp == 0) return 0;
    if (cp < 0x1100) return 1;
    if (cp <= 0x115F) return 2;                      /* Hangul Jamo     */
    if (cp == 0x2329 || cp == 0x232A) return 2;
    if (cp >= 0x2E80 && cp <= 0xA4CF) return 2;      /* CJK ...          */
    if (cp >= 0xAC00 && cp <= 0xD7A3) return 2;      /* Hangul syllables */
    if (cp >= 0xF900 && cp <= 0xFAFF) return 2;      /* CJK compat       */
    if (cp >= 0xFE10 && cp <= 0xFE19) return 2;
    if (cp >= 0xFE30 && cp <= 0xFE6F) return 2;      /* CJK compat forms */
    if (cp >= 0xFF00 && cp <= 0xFF60) return 2;      /* Fullwidth forms  */
    if (cp >= 0xFFE0 && cp <= 0xFFE6) return 2;
    /* Emoji / symbols known to be wide */
    if (cp >= 0x1F300 && cp <= 0x1F64F) return 2;
    if (cp >= 0x1F680 && cp <= 0x1F6FF) return 2;
    if (cp >= 0x1F900 && cp <= 0x1F9FF) return 2;
    if (cp >= 0x20000 && cp <= 0x3FFFD) return 2;   /* CJK ext B+      */
    return 1;
}

/* ================================================================== */
/* Input internals                                                     */
/* ================================================================== */

static int ncp_fill_input(int timeout_ms) {
    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int pr;
    do {
        pr = poll(&pfd, 1, timeout_ms);
    } while (pr < 0 && errno == EINTR && !ncp_s_resize && !ncp_s_term);

    if (pr <= 0)
        return 0;
    if (!(pfd.revents & POLLIN))
        return 0;
    if (ncp_ilen >= sizeof ncp_ibuf)
        return 0;
    ssize_t n = read(STDIN_FILENO, ncp_ibuf + ncp_ilen, sizeof ncp_ibuf - ncp_ilen);
    if (n <= 0)
        return 0;
    ncp_ilen += (size_t)n;
    return (int)n;
}

static int ncp_read_byte(int timeout_ms) {
    if (ipos < ncp_ilen)
        return ncp_ibuf[ipos++];
    ncp_ilen = 0;
    ipos = 0;
    if (ncp_fill_input(timeout_ms) == 0)
        return -1;
    if (ipos >= ncp_ilen)
        return -1;
    return ncp_ibuf[ipos++];
}

/* Parse an escape sequence after ESC (0x1B) has been consumed; 'first' is
 * the next byte already read. Returns a KEY_* code or a codepoint. */
static int ncp_parse_escape(int first) {
    /* SS3 section (ESC O ...) or ESC + letter (e.g. ESC O P = F1). */
    if (first == 'O') {
        int c = ncp_read_byte(25);
        if (c < 0) return KEY_ESC;
        switch (c) {
        case 'A': return KEY_UP;
        case 'B': return KEY_DOWN;
        case 'C': return KEY_RIGHT;
        case 'D': return KEY_LEFT;
        case 'H': return KEY_HOME;
        case 'F': return KEY_END;
        case 'P': return KEY_F(1);
        case 'Q': return KEY_F(2);
        case 'R': return KEY_F(3);
        case 'S': return KEY_F(4);
        default:  return c;
        }
    }

    if (first != '[') {
        /* ESC + ordinary char (maybe a function key or a literal). */
        return (first >= 'A' && first <= 'Z') ? (int)first : KEY_ESC;
    }

    /* CSI sequence: read until a final byte (0x40..0x7E). */
    int params[8];
    int nparams = 0;
    int cur = 0;
    int have_param = 0;
    int sgr_mouse = 0;
    int final = -1;

    for (;;) {
        int c = ncp_read_byte(25);
        if (c < 0) return KEY_ESC;
        if (c >= 0x40 && c <= 0x7E) { final = c; break; }
        if (c == '<' && nparams == 0 && cur == 0) { sgr_mouse = 1; continue; }
        if (c >= '0' && c <= '9') {
            cur = cur * 10 + (c - '0');
            have_param = 1;
        } else if (c == ';') {
            if (nparams < 8) params[nparams++] = cur;
            cur = 0;
            have_param = 0;
        } else if (c == '?') {
            /* private mode prefix, ignore */
        }
        /* other intermediates (e.g. ' ' for modify-other-keys) ignored */
    }
    if (have_param && nparams < 8)
        params[nparams++] = cur;

    if (sgr_mouse) {
        /* SGR mouse: ESC [ < b ; x ; y M/m */
        int b = (nparams > 0) ? params[0] : 0;
        int x = (nparams > 1) ? params[1] : 0;
        int y = (nparams > 2) ? params[2] : 0;
        int release = (final == 'm');

        ncp_last_mouse.id = 0;
        ncp_last_mouse.x = x;
        ncp_last_mouse.y = y;
        ncp_last_mouse.z = 0;
        ncp_last_mouse.bstate = 0;

        int btn = b & 0x03;
        int motion = (b & 0x20) != 0;
        int wheel = (b & 0x40) != 0;
        if (wheel) {
            ncp_last_mouse.bstate = (b & 0x01)
                ? 0x00000200L /* wheel up (north) */
                : 0x00000400L; /* wheel down (south) */
        } else if (motion) {
            ncp_last_mouse.bstate = 0x00001000L; /* motion */
        } else if (release) {
            ncp_last_mouse.bstate = (btn == 0) ? BUTTON1_RELEASED
                             : (btn == 1) ? BUTTON2_RELEASED
                                          : BUTTON3_RELEASED;
        } else {
            ncp_last_mouse.bstate = (btn == 0) ? BUTTON1_PRESSED
                             : (btn == 1) ? BUTTON2_PRESSED
                                          : BUTTON3_PRESSED;
        }
        ncp_have_mouse = 1;
        return KEY_MOUSE;
    }

    switch (final) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    case 'H': return KEY_HOME;
    case 'F': return KEY_END;
    case 'Z': return KEY_BTAB;
    case 'I': return KEY_FOCUS_IN;
    case 'O': return KEY_FOCUS_OUT;
    case '~': {
        int p = (nparams > 0) ? params[0] : 0;
        switch (p) {
        case 1: return KEY_HOME;
        case 2: return KEY_IC;
        case 3: return KEY_DC;
        case 4: return KEY_END;
        case 5: return KEY_PPAGE;
        case 6: return KEY_NPAGE;
        case 7: return KEY_HOME;
        case 8: return KEY_END;
        case 11: return KEY_F(1);
        case 12: return KEY_F(2);
        case 13: return KEY_F(3);
        case 14: return KEY_F(4);
        case 15: return KEY_F(5);
        case 17: return KEY_F(6);
        case 18: return KEY_F(7);
        case 19: return KEY_F(8);
        case 20: return KEY_F(9);
        case 21: return KEY_F(10);
        case 23: return KEY_F(11);
        case 24: return KEY_F(12);
        default:  return KEY_ESC;
        }
    }
    default:
        return KEY_ESC;
    }
}

/* Return the next input token: a codepoint or a KEY_* code. */
static int ncp_next_token(void) {
    if (ncp_s_unget_count > 0)
        return ncp_s_unget_stack[--ncp_s_unget_count];
    int b = ncp_read_byte(ncp_input_nodelay ? 0 : ncp_input_delay);
    if (b < 0)
        return ERR;

    if (b == 0x1B) {
        /* Disambiguate: poll briefly for a following byte. */
        int nb = ncp_read_byte(25);
        if (nb < 0)
            return KEY_ESC;
        return ncp_parse_escape(nb);
    }
    if (b == '\r' || b == '\n')
        return KEY_ENTER;
    if (b == 0x7F || b == 0x08)
        return KEY_BACKSPACE;
    return ncp_decode_utf8(b);
}

/* ================================================================== */
/* Resize handling                                                     */
/* ================================================================== */

static int ncp_resize_grid(int nr, int nc) {
    Cell *nf = malloc(sizeof(Cell) * (size_t)nr * (size_t)nc);
    Cell *nb = malloc(sizeof(Cell) * (size_t)nr * (size_t)nc);
    if (!nf || !nb) {
        free(nf); free(nb);
        return ERR;
    }
    for (size_t i = 0; i < (size_t)nr * (size_t)nc; i++) {
        ncp_cell_blank(&nf[i]);
        ncp_cell_blank(&nb[i]);
    }
    free(ncp_front);
    free(ncp_back);
    ncp_front = nf;
    ncp_back = nb;
    LINES = nr;
    COLS = nc;

    if (stdscr) {
        Cell *ncells = malloc(sizeof(Cell) * (size_t)nr * (size_t)nc);
        if (ncells) {
            free(stdscr->cells);
            stdscr->cells = ncells;
            stdscr->maxy = nr;
            stdscr->maxx = nc;
            stdscr->cury = 0;
            stdscr->curx = 0;
            ncp_win_fill_blank(stdscr);
        }
    }
    if (curscr) {
        curscr->maxy = nr; curscr->maxx = nc;
        curscr->scroll_bot = nr - 1;
    }
    if (newscr) {
        newscr->maxy = nr; newscr->maxx = nc;
        newscr->scroll_bot = nr - 1;
    }
    ncp_last_row = 0;
    ncp_last_col = -1;      /* force full redraw */
    ncp_prev_vis_valid = 0;
    return OK;
}

static int ncp_handle_resize(void) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
        ws.ws_row > 0 && ws.ws_col > 0) {
        if (ws.ws_row != LINES || ws.ws_col != COLS)
            ncp_resize_grid(ws.ws_row, ws.ws_col);
    }
    ncp_s_resize = 0;
    return OK;
}

static void ncp_on_sigwinch(int sig) {
    (void)sig;
    ncp_s_resize = 1;
}

/* ================================================================== */
/* Signal + atexit cleanup                                             */
/* ================================================================== */

static void ncp_restore_terminal(void) {
    ncp_flush_out();
    ncp_ob_puts("\x1b[?1049l");   /* leave alternate screen */
    ncp_ob_puts("\x1b[?25h");     /* show cursor            */
    ncp_ob_puts("\x1b[?1006l");   /* disable SGR mouse      */
    ncp_flush_out();
    if (ncp_tio_saved)
        tcsetattr(STDIN_FILENO, TCSANOW, &ncp_orig_tio);
    ncp_tio_saved = 0;
    ncp_started = 0;
    ncp_ended = 1;
}

static void ncp_on_sigterm(int sig) {
    (void)sig;
    ncp_restore_terminal();
    _exit(128 + sig);
}

/* ================================================================== */
/* Lifecycle                                                           */
/* ================================================================== */

WINDOW *initscr(void) {
    if (ncp_started)
        return stdscr;

    if (isatty(STDIN_FILENO) == 0 && isatty(STDOUT_FILENO) == 0)
        return NULL;

    /* Save original termios. */
    if (tcgetattr(STDIN_FILENO, &ncp_orig_tio) == 0)
        ncp_tio_saved = 1;

    /* Query terminal size. */
    struct winsize ws;
    int nr = 24, nc = 80;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
        ws.ws_row > 0 && ws.ws_col > 0) {
        nr = ws.ws_row;
        nc = ws.ws_col;
    }
    LINES = nr;
    COLS = nc;

    /* Switch to alternate screen, hide cursor, enter raw mode. */
    ncp_ob_puts("\x1b[?1049h");
    ncp_ob_puts("\x1b[?25l");
    ncp_flush_out();

    struct termios raw;
    memset(&raw, 0, sizeof raw);
    raw.c_iflag = 0;
    raw.c_oflag = 0;
    raw.c_lflag = 0;
    raw.c_cflag = CS8 | CREAD;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    /* Allocate grids + global window. */
    ncp_front = calloc((size_t)1, sizeof(Cell) * (size_t)nr * (size_t)nc);
    ncp_back = calloc((size_t)1, sizeof(Cell) * (size_t)nr * (size_t)nc);
    if (!ncp_front || !ncp_back)
        return NULL;
    for (size_t i = 0; i < (size_t)nr * (size_t)nc; i++) {
        ncp_cell_blank(&ncp_front[i]);
        ncp_cell_blank(&ncp_back[i]);
    }

    stdscr = calloc(1, sizeof *stdscr);
    if (!stdscr)
        return NULL;
    stdscr->begy = stdscr->begx = 0;
    stdscr->maxy = nr;
    stdscr->maxx = nc;
    stdscr->cury = stdscr->curx = 0;
    stdscr->keypad_on = 0;
    stdscr->delay_ms = -1;
    stdscr->nodelay_on = 0;
    stdscr->attrs = A_NORMAL;
    stdscr->fg = COLOR_WHITE;
    stdscr->bg = COLOR_BLACK;
    stdscr->color_mode = 0;
    stdscr->cells = malloc(sizeof(Cell) * (size_t)nr * (size_t)nc);
    if (!stdscr->cells)
        return NULL;
    ncp_win_fill_blank(stdscr);

    ncp_acs_init();
    if (!ncp_color_rgb_valid[0]) ncp_color_defaults();
    if (!ncp_pairs_initialized) {
        ncp_pair_defaults();
        ncp_pairs_initialized = 1;
    }
    {
        TUI_TermInfo ti = tui_terminal_detect();
        if (ti.color_depth >= 256) COLORS = 256;
        else if (ti.color_depth >= 16) COLORS = 16;
        else COLORS = 8;
        if (COLOR_PAIRS < 1) COLOR_PAIRS = 256;
    }
    curscr = calloc(1, sizeof *curscr);
    newscr = calloc(1, sizeof *newscr);
    if (curscr) {
        curscr->begy = curscr->begx = 0;
        curscr->maxy = nr; curscr->maxx = nc;
        curscr->scroll_bot = nr - 1;
    }
    if (newscr) {
        newscr->begy = newscr->begx = 0;
        newscr->maxy = nr; newscr->maxx = nc;
        newscr->scroll_bot = nr - 1;
        newscr->flags = WIN_LEAVEOK;
    }

    signal(SIGWINCH, ncp_on_sigwinch);
    signal(SIGINT, ncp_on_sigterm);
    signal(SIGTERM, ncp_on_sigterm);

    ncp_started = 1;
    ncp_ended = 0;
    return stdscr;
}

int endwin(void) {
    if (!ncp_started)
        return ERR;
    ncp_restore_terminal();
    return OK;
}

int raw(void) {
    struct termios raw;
    memset(&raw, 0, sizeof raw);
    raw.c_iflag = 0;
    raw.c_oflag = 0;
    raw.c_cflag = CS8 | CREAD;
    raw.c_lflag = 0;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    return tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

int cbreak(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t) != 0)
        return ERR;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_iflag &= ~(ICRNL | INLCR);
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    return tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

int noecho(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t) != 0)
        return ERR;
    t.c_lflag &= ~ECHO;
    return tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

int echo(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t) != 0)
        return ERR;
    t.c_lflag |= ECHO;
    return tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

int keypad(WINDOW *win, bool bf) {
    if (!win) return ERR;
    win->keypad_on = bf ? 1 : 0;
    return OK;
}

int nodelay(WINDOW *win, bool bf) {
    if (!win) return ERR;
    win->nodelay_on = bf ? 1 : 0;
    ncp_input_nodelay = bf ? 1 : 0;
    return OK;
}

void timeout(int delay_ms) {
    ncp_input_delay = delay_ms;
    ncp_input_nodelay = 0;
    if (stdscr) stdscr->delay_ms = delay_ms;
}

void wtimeout(WINDOW *win, int delay_ms) {
    if (!win) return;
    win->delay_ms = delay_ms;
    win->nodelay_on = 0;
    if (win == stdscr) {
        ncp_input_delay = delay_ms;
        ncp_input_nodelay = 0;
    }
}

int curs_set(int visibility) {
    ncp_flush_out();
    if (visibility <= 0)
        ncp_ob_puts("\x1b[?25l");
    else
        ncp_ob_puts("\x1b[?25h");
    ncp_flush_out();
    return OK;
}

/* ================================================================== */
/* Window management                                                   */
/* ================================================================== */

static WINDOW *ncp_win_create(int nlines, int ncols, int begin_y, int begin_x,
                          int overlay, int pad) {
    if (nlines <= 0) nlines = LINES;
    if (ncols <= 0) ncols = COLS;
    if (nlines <= 0 || ncols <= 0)
        return NULL;
    if (!pad) {
        if (begin_y < 0) begin_y = 0;
        if (begin_x < 0) begin_x = 0;
        if (begin_y + nlines > LINES) nlines = LINES - begin_y;
        if (begin_x + ncols > COLS) ncols = COLS - begin_x;
        if (nlines <= 0 || ncols <= 0)
            return NULL;
    } else {
        if (begin_y < 0) begin_y = 0;
        if (begin_x < 0) begin_x = 0;
    }

    WINDOW *w = calloc(1, sizeof *w);
    if (!w)
        return NULL;
    w->cells = malloc(sizeof(Cell) * (size_t)nlines * (size_t)ncols);
    if (!w->cells) {
        free(w);
        return NULL;
    }
    w->begy = begin_y;
    w->begx = begin_x;
    w->pary = 0;
    w->parx = 0;
    w->maxy = nlines;
    w->maxx = ncols;
    w->cury = w->curx = 0;
    w->keypad_on = 0;
    w->delay_ms = -1;
    w->nodelay_on = 0;
    w->attrs = A_NORMAL;
    w->fg = COLOR_WHITE;
    w->bg = COLOR_BLACK;
    w->color_mode = 0;
    w->overlay = overlay;
    w->is_pad = pad;
    w->scroll_top = 0;
    w->scroll_bot = nlines - 1;
    w->flags = 0;
    w->touched = calloc(1, (size_t)nlines);
    ncp_cell_blank(&w->bkgd);
    ncp_win_fill_blank(w);
    return w;
}

WINDOW *newwin(int nlines, int ncols, int begin_y, int begin_x) {
    return ncp_win_create(nlines, ncols, begin_y, begin_x, 0, 0);
}

WINDOW *newwin_overlay(int nlines, int ncols, int begin_y, int begin_x) {
    return ncp_win_create(nlines, ncols, begin_y, begin_x, 1, 0);
}

int wset_transparent(WINDOW *win, bool on) {
    if (!win) return ERR;
    win->overlay = on ? 1 : 0;
    return OK;
}

int delwin(WINDOW *win) {
    if (!win)
        return ERR;
    if (!win->parent)
        free(win->cells);
    free(win->touched);
    free(win);
    return OK;
}

/* ================================================================== */
/* Rendering: composite windows onto the ncp_back grid + diff/flush        */
/* ================================================================== */

static int ncp_wnoutrefresh_win(WINDOW *win) {
    if (!win)
        return ERR;
    if (!ncp_back)
        return OK;   /* screen not initialized (e.g. before initscr) */
    for (int y = 0; y < win->maxy; y++) {
        int sy = win->begy + y;
        if (sy < 0 || sy >= LINES)
            continue;
        for (int x = 0; x < win->maxx; x++) {
            int sx = win->begx + x;
            if (sx < 0 || sx >= COLS)
                continue;
            Cell *c = &win->cells[(size_t)y * win->maxx + x];
            /* Transparent overlay: blank cells let the underlying content
             * show through instead of painting over it. */
            if (win->overlay && c->width == 0 && c->cp == 0)
                continue;
            ncp_back[(size_t)sy * COLS + sx] = *c;
        }
    }
    return OK;
}

int wnoutrefresh(WINDOW *win) {
    return ncp_wnoutrefresh_win(win);
}

static void ncp_draw_diff(void) {
    /* The terminal advanced after the previous frame's last glyph. */
    ncp_last_col = -1;
    for (int r = 0; r < LINES; r++) {
        for (int c = 0; c < COLS; c++) {
            Cell *b = &ncp_back[(size_t)r * COLS + c];
            Cell *f = &ncp_front[(size_t)r * COLS + c];

            if (b->width == CELL_WIDE_LEAD) {
                /* Wide char occupies two columns; skip the right half. */
                if (!ncp_cell_eq(b, f)) {
                    if (ncp_last_row != r || ncp_last_col != c) {
                        ncp_ob_printf("\x1b[%d;%dH", r + 1, c + 1);
                        ncp_last_row = r; ncp_last_col = c;
                    }
                    ncp_emit_sgr(b);
                    ncp_ob_utf8(b->cp);
                    *f = *b;
                    if (c + 1 < COLS) {
                        Cell *b2 = &ncp_back[(size_t)r * COLS + c + 1];
                        Cell *f2 = &ncp_front[(size_t)r * COLS + c + 1];
                        *f2 = *b2;
                    }
                    c++; /* skip continuation cell */
                }
                continue;
            }

            if (b->width == CELL_WIDE_CONT) {
                /* Should have been handled with its lead; just sync. */
                *f = *b;
                continue;
            }

            if (!ncp_cell_eq(b, f)) {
                if (ncp_last_row != r || ncp_last_col != c) {
                    ncp_ob_printf("\x1b[%d;%dH", r + 1, c + 1);
                    ncp_last_row = r; ncp_last_col = c;
                }
                ncp_emit_sgr(b);
                if (b->cp && b->width != 0)
                    ncp_ob_utf8(b->cp);
                else
                    ncp_ob_write(" ", 1);
                *f = *b;
            }
        }
    }
    /* Reset cursor to a neutral state so SGR deltas stay consistent. */
    if (ncp_prev_vis_valid) {
        ncp_compose_sgr(&(Cell){ .attrs = A_NORMAL, .fg = COLOR_WHITE,
                             .bg = COLOR_BLACK, .color_mode = 0 },
                    COLOR_WHITE, COLOR_BLACK, 0);
        ncp_sgr_emit();
        ncp_prev_vis_valid = 0;
    }
}

int doupdate(void) {
    if (!ncp_started)
        return ERR;
    if (ncp_s_resize)
        ncp_handle_resize();
    ncp_draw_diff();
    ncp_flush_out();
    return OK;
}

int wrefresh(WINDOW *win) {
    ncp_wnoutrefresh_win(win);
    return doupdate();
}

int refresh(void) {
    return wrefresh(stdscr);
}

int werase(WINDOW *win) {
    if (!win) return ERR;
    ncp_win_fill_blank(win);
    win->cury = win->curx = 0;
    return OK;
}

int erase(void) { return werase(stdscr); }

int wclear(WINDOW *win) {
    return werase(win);
}

int clear(void) { return wclear(stdscr); }

int wmove(WINDOW *win, int y, int x) {
    if (!win) return ERR;
    if (y < 0 || y >= win->maxy || x < 0 || x >= win->maxx)
        return ERR;
    win->cury = y;
    win->curx = x;
    return OK;
}

int move(int y, int x) { return wmove(stdscr, y, x); }

/* ================================================================== */
/* Drawing                                                             */
/* ================================================================== */

static void ncp_win_touch_line(WINDOW *win, int y) {
    if (win->touched && y >= 0 && y < win->maxy)
        win->touched[y] = 1;
}

int waddch(WINDOW *win, const chtype ch) {
    if (!win) return ERR;

    uint32_t cp = (uint32_t)(ch & A_CHARTEXT);
    if (cp == 0) cp = ' ';
    if (ch & A_ALTCHARSET) {
        if (cp < 128) {
            chtype m = acs_map[cp];
            if (m) cp = (uint32_t)(m & A_CHARTEXT);
        }
    }
    attr_t attrs = win->attrs | (ch & (A_ATTRIBUTES | A_COLOR));
    int w = ncp_cp_width(cp);
    if (w != 2) w = 1;

    /* Wrap at end of line, respecting width. If there is no room on the
     * current row, advance to the next row; if we are already on the last
     * row, the character is discarded (matches terminal behaviour). */
    if (win->curx + w > win->maxx) {
        if (win->cury + 1 >= win->maxy)
            return ERR;
        win->cury++;
        win->curx = 0;
        if (win->curx + w > win->maxx)
            return ERR;
    }

    Cell *lead = ncp_win_at(win, win->cury, win->curx);
    /* If we overwrite a wide char, clear both halves. */
    if (lead->width == CELL_WIDE_LEAD) {
        if (win->curx + 1 < win->maxx)
            ncp_cell_blank(lead + 1);
    }
    /* Also clear the right-half of a pending wide char if any. */
    if (win->curx > 0) {
        Cell *left = ncp_win_at(win, win->cury, win->curx - 1);
        if (left->width == CELL_WIDE_LEAD)
            ncp_cell_blank(left);
    }

    if (w == 2) {
        lead->cp = cp;
        lead->width = CELL_WIDE_LEAD;
        lead->fg = win->fg;
        lead->bg = win->bg;
        lead->attrs = attrs;
        lead->color_mode = win->color_mode;
        if (win->curx + 1 < win->maxx) {
            Cell *cont = lead + 1;
            cont->cp = CELL_CP_WIDE_CONT;
            cont->width = CELL_WIDE_CONT;
            cont->fg = win->fg;
            cont->bg = win->bg;
            cont->attrs = attrs;
            cont->color_mode = win->color_mode;
        }
        win->curx += 2;
    } else {
        lead->cp = cp;
        lead->width = 1;
        lead->fg = win->fg;
        lead->bg = win->bg;
        lead->attrs = attrs;
        lead->color_mode = win->color_mode;
        win->curx++;
    }
    ncp_win_touch_line(win, win->cury);
    return OK;
}

int addch(const chtype ch) { return waddch(stdscr, ch); }
int mvaddch(int y, int x, const chtype ch) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddch(stdscr, ch);
}

int waddstr(WINDOW *win, const char *str) {
    if (!win || !str) return ERR;
    while (*str) {
        unsigned char b = (unsigned char)*str;
        uint32_t cp;
        int need;
        if (b < 0x80) {
            cp = b; need = 0;
        } else if ((b & 0xE0) == 0xC0) {
            cp = b & 0x1F; need = 1;
        } else if ((b & 0xF0) == 0xE0) {
            cp = b & 0x0F; need = 2;
        } else if ((b & 0xF8) == 0xF0) {
            cp = b & 0x07; need = 3;
        } else {
            cp = b; need = 0;
        }
        str++;
        int ok = 1;
        for (int i = 0; i < need; i++) {
            unsigned char c = (unsigned char)*str;
            if (!c || (c & 0xC0) != 0x80) { ok = 0; break; }
            cp = (cp << 6) | (c & 0x3F);
            str++;
        }
        if (!ok)
            return ERR;
        if (waddch(win, cp) != OK)
            return ERR;
    }
    return OK;
}

int addstr(const char *str) { return waddstr(stdscr, str); }
int mvaddstr(int y, int x, const char *str) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddstr(stdscr, str);
}

int wprintw(WINDOW *win, const char *fmt, ...) {
    char ncp_buf[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(ncp_buf, sizeof ncp_buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return ERR;
    return waddstr(win, ncp_buf);
}

int printw(const char *fmt, ...) {
    char ncp_buf[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(ncp_buf, sizeof ncp_buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return ERR;
    return waddstr(stdscr, ncp_buf);
}

int mvprintw(int y, int x, const char *fmt, ...) {
    char ncp_buf[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(ncp_buf, sizeof ncp_buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return ERR;
    if (wmove(stdscr, y, x) != OK)
        return ERR;
    return waddstr(stdscr, ncp_buf);
}

int whline(WINDOW *win, chtype ch, int n) {
    if (!win) return ERR;
    int avail = win->maxx - win->curx;
    if (n > avail) n = avail;
    for (int i = 0; i < n; i++)
        if (waddch(win, ch) != OK)
            return ERR;
    return OK;
}

int wvline(WINDOW *win, chtype ch, int n) {
    if (!win) return ERR;
    int avail = win->maxy - win->cury;
    if (n > avail) n = avail;
    for (int i = 0; i < n; i++) {
        if (waddch(win, ch) != OK)
            return ERR;
        if (i + 1 < n && wmove(win, win->cury + 1, win->curx - 1) != OK)
            return ERR;
    }
    return OK;
}

int box(WINDOW *win, chtype verch, chtype horch) {
    if (!win) return ERR;
    int my = win->maxy, mx = win->maxx;
    if (my < 2 || mx < 2)
        return ERR;
    int saved_y = win->cury, saved_x = win->curx;
    uint32_t v = verch ? (uint32_t)(verch & A_CHARTEXT) : 0x2502; /* │ */
    uint32_t h = horch ? (uint32_t)(horch & A_CHARTEXT) : 0x2500; /* ─ */
    /* corners */
    wmove(win, 0, 0); waddch(win, 0x250C);
    wmove(win, 0, mx - 1); waddch(win, 0x2510);
    wmove(win, my - 1, 0); waddch(win, 0x2514);
    wmove(win, my - 1, mx - 1); waddch(win, 0x2518);
    /* top/bottom */
    wmove(win, 0, 1); whline(win, h, mx - 2);
    wmove(win, my - 1, 1); whline(win, h, mx - 2);
    /* sides */
    for (int i = 1; i < my - 1; i++) {
        wmove(win, i, 0); waddch(win, v);
        wmove(win, i, mx - 1); waddch(win, v);
    }
    wmove(win, saved_y, saved_x);
    return OK;
}

int box_rounded(WINDOW *win) {
    if (!win) return ERR;
    int my = win->maxy, mx = win->maxx;
    if (my < 2 || mx < 2)
        return ERR;
    int saved_y = win->cury, saved_x = win->curx;
    wmove(win, 0, 0); waddch(win, 0x256D); /* ╭ */
    wmove(win, 0, mx - 1); waddch(win, 0x256E); /* ╮ */
    wmove(win, my - 1, 0); waddch(win, 0x2570); /* ╰ */
    wmove(win, my - 1, mx - 1); waddch(win, 0x256F); /* ╯ */
    wmove(win, 0, 1); whline(win, 0x2500, mx - 2);
    wmove(win, my - 1, 1); whline(win, 0x2500, mx - 2);
    for (int i = 1; i < my - 1; i++) {
        wmove(win, i, 0); waddch(win, 0x2502);
        wmove(win, i, mx - 1); waddch(win, 0x2502);
    }
    wmove(win, saved_y, saved_x);
    return OK;
}

/* ================================================================== */
/* Colors & attributes                                                 */
/* ================================================================== */

int start_color(void) {
    ncp_pair_defaults();
    ncp_pairs_initialized = 1;
    return OK;
}

int init_pair(short pair, short fg, short bg) {
    if (pair < 0 || pair >= MAX_PAIRS)
        return ERR;
    ncp_pair_fg[pair] = fg;
    ncp_pair_bg[pair] = bg;
    return OK;
}

int wattron(WINDOW *win, attr_t attrs) {
    if (!win) return ERR;
    win->attrs |= attrs;
    return OK;
}

int wattroff(WINDOW *win, attr_t attrs) {
    if (!win) return ERR;
    win->attrs &= ~(attr_t)attrs;
    return OK;
}

int wattrset(WINDOW *win, attr_t attrs) {
    if (!win) return ERR;
    win->attrs = attrs;
    return OK;
}

int wset_rgb(WINDOW *win, uint32_t fg_rgb, uint32_t bg_rgb) {
    if (!win) return ERR;
    win->fg = fg_rgb;
    win->bg = bg_rgb;
    win->color_mode = 1;
    return OK;
}

/* ================================================================== */
/* Input API                                                           */
/* ================================================================== */

int wgetch(WINDOW *win) {
    (void)win;
    if (!ncp_started)
        return ERR;
    if (ncp_s_resize) {
        ncp_handle_resize();
        return KEY_RESIZE;
    }

    int tok;
    while (1) {
        tok = ncp_next_token();
        if (tok == ERR) {
            if (ncp_s_resize)
                return KEY_RESIZE;
            return ERR;
        }
        if (tok == KEY_MOUSE && ncp_have_mouse)
            return KEY_MOUSE;
        return tok;
    }
}

int getch(void) {
    return wgetch(stdscr);
}

mmask_t mousemask(mmask_t newmask, mmask_t *oldmask) {
    mmask_t old = ncp_mouse_mask;
    if (oldmask)
        *oldmask = old;
    ncp_mouse_mask = newmask;
    if (newmask) {
        ncp_ob_puts("\x1b[?1000h");
        ncp_ob_puts("\x1b[?1006h"); /* SGR mouse mode */
    } else {
        ncp_ob_puts("\x1b[?1006l");
        ncp_ob_puts("\x1b[?1000l");
    }
    ncp_flush_out();
    return old;
}

int getmouse(MEVENT *event) {
    if (!ncp_have_mouse || !event)
        return ERR;
    *event = ncp_last_mouse;
    return OK;
}

/* ================================================================== */
/* Modern extensions                                                   */
/* ================================================================== */

/* ---- color utilities --------------------------------------------- */

uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

uint32_t rgb_lerp(uint32_t a, uint32_t b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    uint8_t ar = (uint8_t)(a >> 16), ag = (uint8_t)(a >> 8), ab = (uint8_t)a;
    uint8_t br = (uint8_t)(b >> 16), bg = (uint8_t)(b >> 8), bb = (uint8_t)b;
    uint8_t r = (uint8_t)(ar + (int)((br - ar) * t));
    uint8_t g = (uint8_t)(ag + (int)((bg - ag) * t));
    uint8_t b2 = (uint8_t)(ab + (int)((bb - ab) * t));
    return rgb(r, g, b2);
}

void rgb_split(uint32_t c, uint8_t *r, uint8_t *g, uint8_t *b) {
    if (r) *r = (uint8_t)(c >> 16);
    if (g) *g = (uint8_t)(c >> 8);
    if (b) *b = (uint8_t)c;
}

int wset_fg_rgb(WINDOW *win, uint32_t fg_rgb) {
    if (!win) return ERR;
    win->fg = fg_rgb;
    win->color_mode = 1;
    return OK;
}

int wset_bg_rgb(WINDOW *win, uint32_t bg_rgb) {
    if (!win) return ERR;
    win->bg = bg_rgb;
    win->color_mode = 1;
    return OK;
}

int wset_pair(WINDOW *win, short pair) {
    if (!win) return ERR;
    win->attrs = A_NORMAL | COLOR_PAIR(pair);
    win->color_mode = 0;
    return OK;
}

/* ---- markup string rendering -------------------------------------- */

static int ncp_color_name_value(const unsigned char *s, int len, uint32_t *ncp_out) {
    static const struct { const char *name; int v; } tab[] = {
        { "black", 0 }, { "red", 1 }, { "green", 2 }, { "yellow", 3 },
        { "blue", 4 }, { "magenta", 5 }, { "cyan", 6 }, { "white", 7 },
        { "default", 7 }
    };
    if (len >= 7 && s[0] == '#') {
        unsigned val = 0;
        for (int i = 1; i < len; i++) {
            unsigned char d = s[i];
            int h;
            if (d >= '0' && d <= '9') h = d - '0';
            else if (d >= 'a' && d <= 'f') h = d - 'a' + 10;
            else if (d >= 'A' && d <= 'F') h = d - 'A' + 10;
            else return 0;
            val = (val << 4) | (unsigned)h;
        }
        *ncp_out = val & 0xFFFFFFu;
        return 1;
    }
    for (size_t i = 0; i < sizeof tab / sizeof tab[0]; i++) {
        size_t n = strlen(tab[i].name);
        if ((size_t)len == n && memcmp(s, tab[i].name, n) == 0) {
            *ncp_out = (uint32_t)tab[i].v;
            return 1;
        }
    }
    return 0;
}

int wprintm(WINDOW *win, const char *str) {
    if (!win || !str) return ERR;
    const unsigned char *p = (const unsigned char *)str;

    while (*p) {
        /* Escape sequences: \[ \{ \\ */
        if (*p == '\\') {
            unsigned char nx = p[1];
            if (nx == '[' || nx == '{' || nx == '\\') {
                if (waddch(win, nx) != OK) return ERR;
                p += 2;
                continue;
            }
            if (waddch(win, '\\') != OK) return ERR;
            p++;
            continue;
        }

        /* Attribute tags: [b][i][u][d][r][x] (letters combine) */
        if (*p == '[') {
            const unsigned char *q = p + 1;
            while (*q && *q != ']') q++;
            if (*q == ']' && q != p + 1) {
                for (const unsigned char *k = p + 1; k < q; k++) {
                    switch (*k) {
                    case 'b': wattron(win, A_BOLD); break;
                    case 'i': wattron(win, A_ITALIC); break;
                    case 'u': wattron(win, A_UNDERLINE); break;
                    case 'd': wattron(win, A_DIM); break;
                    case 'r': wattron(win, A_REVERSE); break;
                    case 'x': wattrset(win, A_NORMAL); break;
                    default: break;
                    }
                }
                p = q + 1;
                continue;
            }
        }

        /* Color tags: {fg:...} {bg:...} {pair:N} {x} */
        if (*p == '{') {
            const unsigned char *q = p + 1;
            while (*q && *q != '}') q++;
            if (*q == '}' && q != p + 1) {
                const unsigned char *inner = p + 1;
                int len = (int)(q - inner);
                const unsigned char *colon = memchr(inner, ':', len);
                if (colon) {
                    int keylen = (int)(colon - inner);
                    int vallen = len - keylen - 1;
                    const unsigned char *val = colon + 1;
                    uint32_t col = 0;
                    if (keylen == 2 && memcmp(inner, "fg", 2) == 0 &&
                        ncp_color_name_value(val, vallen, &col)) {
                        wset_fg_rgb(win, col);
                    } else if (keylen == 2 && memcmp(inner, "bg", 2) == 0 &&
                               ncp_color_name_value(val, vallen, &col)) {
                        wset_bg_rgb(win, col);
                    } else if (keylen == 4 && memcmp(inner, "pair", 4) == 0) {
                        int n = 0;
                        for (int i = 0; i < vallen; i++) {
                            if (val[i] >= '0' && val[i] <= '9')
                                n = n * 10 + (val[i] - '0');
                        }
                        if (n >= 0 && n < MAX_PAIRS) {
                            wattrset(win, A_NORMAL | COLOR_PAIR(n));
                            win->color_mode = 0;
                        }
                    }
                    p = q + 1;
                    continue;
                }
                if (len == 1 && inner[0] == 'x') {
                    /* reset colors to default white-on-black pair */
                    win->fg = COLOR_WHITE;
                    win->bg = COLOR_BLACK;
                    win->color_mode = 0;
                    p = q + 1;
                    continue;
                }
            }
        }

        /* Ordinary text: decode one UTF-8 codepoint and draw it. */
        unsigned char b = *p;
        uint32_t cp;
        int need;
        if (b < 0x80) { cp = b; need = 0; }
        else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
        else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
        else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
        else { cp = b; need = 0; }
        p++;
        int ok = 1;
        for (int i = 0; i < need; i++) {
            if (!*p || (*p & 0xC0) != 0x80) { ok = 0; break; }
            cp = (cp << 6) | (*p & 0x3F);
            p++;
        }
        if (!ok) return ERR;
        if (waddch(win, cp) != OK) return ERR;
    }
    return OK;
}

int printm(const char *str) { return wprintm(stdscr, str); }

int mvprintm(int y, int x, const char *str) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wprintm(stdscr, str);
}

/* ---- gradient text ------------------------------------------------ */

static int ncp_utf8_width_of_str(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    int w = 0;
    while (*p) {
        unsigned char b = *p;
        uint32_t cp; int need;
        if (b < 0x80) { cp = b; need = 0; }
        else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
        else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
        else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
        else { cp = b; need = 0; }
        p++;
        int ok = 1;
        for (int i = 0; i < need; i++) {
            if (!*p || (*p & 0xC0) != 0x80) { ok = 0; break; }
            cp = (cp << 6) | (*p & 0x3F);
            p++;
        }
        if (!ok) break;
        int wch = ncp_cp_width(cp);
        w += (wch == 2) ? 2 : 1;
    }
    return w;
}

int wgradstr(WINDOW *win, const char *str, uint32_t c0, uint32_t c1) {
    if (!win || !str) return ERR;
    int total = ncp_utf8_width_of_str(str);
    if (total <= 0) return OK;
    int col = 0;
    const unsigned char *p = (const unsigned char *)str;
    while (*p) {
        unsigned char b = *p;
        uint32_t cp; int need;
        if (b < 0x80) { cp = b; need = 0; }
        else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
        else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
        else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
        else { cp = b; need = 0; }
        p++;
        int ok = 1;
        for (int i = 0; i < need; i++) {
            if (!*p || (*p & 0xC0) != 0x80) { ok = 0; break; }
            cp = (cp << 6) | (*p & 0x3F);
            p++;
        }
        if (!ok) return ERR;
        int wch = ncp_cp_width(cp);
        if (wch != 2) wch = 1;
        float t = (total <= 1) ? 0.0f : (float)col / (float)(total - 1);
        wset_fg_rgb(win, rgb_lerp(c0, c1, t));
        if (waddch(win, cp) != OK) return ERR;
        col += wch;
    }
    return OK;
}

int gradstr(const char *str, uint32_t c0, uint32_t c1) {
    return wgradstr(stdscr, str, c0, c1);
}

int mvgradstr(int y, int x, const char *str, uint32_t c0, uint32_t c1) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wgradstr(stdscr, str, c0, c1);
}

/* ---- widgets ------------------------------------------------------- */

int wprogressbar(WINDOW *win, int y, int x, int width,
                 float pct, const char *label) {
    if (!win) return ERR;
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;
    if (width < 3) width = 3;
    int inner = width - 2;
    int fill = (int)(pct * inner + 0.5f);
    if (fill > inner) fill = inner;
    if (fill < 0) fill = 0;

    if (wmove(win, y, x) != OK) return ERR;
    waddch(win, '[');

    uint32_t c0 = rgb(0x00, 0xff, 0x66);
    uint32_t c1 = rgb(0x00, 0x66, 0xff);
    for (int i = 0; i < inner; i++) {
        float t = (inner <= 1) ? 0.0f : (float)i / (float)(inner - 1);
        if (i < fill) {
            wset_fg_rgb(win, rgb_lerp(c0, c1, t));
            waddch(win, 0x2588); /* █ */
        } else {
            /* empty track blends toward the (detected) terminal background */
            uint32_t bg = tui_terminal_background();
            uint32_t empty = rgb_lerp(bg, 0x000000, 0.55f);
            wset_rgb(win, 0x777777, empty);
            waddch(win, 0x2591); /* ░ */
        }
    }
    waddch(win, ']');

    if (label) {
        int lw = (int)strlen(label);
        int pos = x + 1 + (inner - lw) / 2;
        if (pos < x + 1) pos = x + 1;
        wset_rgb(win, 0xffffff, 0x000000);
        wmove(win, y, pos);
        waddstr(win, label);
    }

    wset_rgb(win, 0xffffff, 0x000000);
    return OK;
}

/* ---- terminal integration ----------------------------------------- */

static void ncp_ob_b64(const char *in) {
    static const char ncp_tbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t n = strlen(in);
    for (size_t i = 0; i < n; i += 3) {
        unsigned a = (unsigned char)in[i];
        unsigned b2 = (i + 1 < n) ? (unsigned char)in[i + 1] : 0;
        unsigned c = (i + 2 < n) ? (unsigned char)in[i + 2] : 0;
        unsigned enc = (a << 16) | (b2 << 8) | c;
        char o[4];
        o[0] = ncp_tbl[(enc >> 18) & 63];
        o[1] = ncp_tbl[(enc >> 12) & 63];
        o[2] = (i + 1 < n) ? ncp_tbl[(enc >> 6) & 63] : '=';
        o[3] = (i + 2 < n) ? ncp_tbl[enc & 63] : '=';
        ncp_ob_write(o, 4);
    }
}

int tui_title(const char *title) {
    ncp_flush_out();
    ncp_ob_puts("\x1b]0;");
    if (title) ncp_ob_puts(title);
    ncp_ob_puts("\x07");
    ncp_flush_out();
    return OK;
}

int tui_clipboard(const char *text) {
    if (!text) return ERR;
    ncp_flush_out();
    ncp_ob_puts("\x1b]52;c;");
    ncp_ob_b64(text);
    ncp_ob_puts("\x07");
    ncp_flush_out();
    return OK;
}

static int ncp_visual_bell(void) {
    ncp_flush_out();
    ncp_ob_puts("\x1b[?5h\x1b[?5l");
    ncp_flush_out();
    return OK;
}

int tui_bell(void) { return ncp_visual_bell(); }
int tui_flash(void) { return ncp_visual_bell(); }

int tui_link(WINDOW *win, int y, int x, const char *url, const char *label) {
    if (!win || !url || !label) return ERR;
    if (wmove(win, y, x) != OK) return ERR;
    ncp_flush_out();
    ncp_ob_printf("\x1b]8;;%s\x07", url);
    ncp_flush_out();
    waddstr(win, label);
    ncp_flush_out();
    ncp_ob_puts("\x1b]8;;\x07");
    ncp_flush_out();
    return OK;
}

int focusreport(bool on) {
    ncp_flush_out();
    ncp_ob_puts(on ? "\x1b[?1004h" : "\x1b[?1004l");
    ncp_flush_out();
    return OK;
}

/* ================================================================== */
/* Animation subsystem                                                 */
/* ================================================================== */

static double ncp_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* ---- easing functions --------------------------------------------- */

float tui_ease_map(tui_ease_fn fn, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return fn ? fn(t) : t;
}

float tui_ease_linear(float t) { return t; }

float tui_ease_smoothstep(float t) { return t * t * (3.0f - 2.0f * t); }

float tui_ease_oscillate(float t) {
    return 0.5f * (1.0f - (float)cos(6.28318530718f * t));
}

float tui_ease_sine_in(float t) { return 1.0f - (float)cos(t * 1.57079632679f); }
float tui_ease_sine_out(float t) { return (float)sin(t * 1.57079632679f); }
float tui_ease_sine_inout(float t) {
    return -0.5f * ((float)cos(3.14159265359f * t) - 1.0f);
}

float tui_ease_quad_in(float t) { return t * t; }
float tui_ease_quad_out(float t) { return t * (2.0f - t); }
float tui_ease_quad_inout(float t) {
    return (t < 0.5f) ? 2.0f * t * t
                      : -1.0f + (4.0f - 2.0f * t) * t;
}

float tui_ease_cubic_in(float t) { return t * t * t; }
float tui_ease_cubic_out(float t) {
    float f = t - 1.0f;
    return f * f * f + 1.0f;
}
float tui_ease_cubic_inout(float t) {
    return (t < 0.5f) ? 4.0f * t * t * t
                      : 0.5f * ((2.0f * t - 2.0f) *
                                 (2.0f * t - 2.0f) *
                                 (2.0f * t - 2.0f) + 2.0f);
}

float tui_ease_quart_in(float t) { float f=t*t; return f*f; }
float tui_ease_quart_out(float t) {
    float f = t - 1.0f;
    return 1.0f - f * f * f * f;
}
float tui_ease_quart_inout(float t) {
    if (t < 0.5f) { float f=t*t; return 8.0f*f*f; }
    float f = t - 1.0f;
    return 1.0f - 8.0f * f * f * f * f;
}

float tui_ease_quint_in(float t) { float f=t*t; return f*f*t; }
float tui_ease_quint_out(float t) {
    float f = t - 1.0f;
    return f*f*f*f*f + 1.0f;
}
float tui_ease_quint_inout(float t) {
    if (t < 0.5f) { float f=t*t; return 16.0f*f*f*t; }
    float f = t - 1.0f;
    return 1.0f + 16.0f * f*f*f*f*f;
}

float tui_ease_expo_in(float t) {
    return (t <= 0.0f) ? 0.0f : (float)pow(2.0, 10.0 * (t - 1.0));
}
float tui_ease_expo_out(float t) {
    return (t >= 1.0f) ? 1.0f : 1.0f - (float)pow(2.0, -10.0 * t);
}
float tui_ease_expo_inout(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    if (t < 0.5f) return 0.5f * (float)pow(2.0, 20.0 * t - 10.0);
    return 1.0f - 0.5f * (float)pow(2.0, -20.0 * t + 10.0);
}

float tui_ease_circ_in(float t) { return 1.0f - (float)sqrt(1.0 - t*t); }
float tui_ease_circ_out(float t) {
    float f = t - 1.0f;
    return (float)sqrt(1.0 - f*f);
}
float tui_ease_circ_inout(float t) {
    if (t < 0.5f)
        return 0.5f * (1.0f - (float)sqrt(1.0 - 4.0*t*t));
    float f = -2.0f*t + 2.0f;
    return 0.5f * ((float)sqrt(1.0 - f*f) + 1.0f);
}

float tui_ease_back_in(float t) {
    float s = 1.70158f;
    return t*t*((s+1.0f)*t - s);
}
float tui_ease_back_out(float t) {
    float s = 1.70158f;
    float f = t - 1.0f;
    return f*f*((s+1.0f)*f + s) + 1.0f;
}
float tui_ease_back_inout(float t) {
    float s = 1.70158f * 1.525f;
    if (t < 0.5f) {
        float f = 2.0f * t;
        return 0.5f * (f*f*((s+1.0f)*f - s));
    }
    float f = 2.0f*t - 2.0f;
    return 0.5f * (f*f*((s+1.0f)*f + s) + 2.0f);
}

float tui_ease_elastic_in(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float p = 0.3f;
    float s = p / 4.0f;
    float f = t - 1.0f;
    return -((float)pow(2.0, 10.0*f) *
             (float)sin((f - s) * 6.28318530718f / p));
}
float tui_ease_elastic_out(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float p = 0.3f;
    float s = p / 4.0f;
    return (float)pow(2.0, -10.0*t) *
           (float)sin((t - s) * 6.28318530718f / p) + 1.0f;
}
float tui_ease_elastic_inout(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float p = 0.3f * 1.5f;
    float s = p / 4.0f;
    if (t < 0.5f) {
        float f = t * 2.0f - 1.0f;
        return -0.5f * (float)pow(2.0, 10.0*f) *
               (float)sin((f - s) * 6.28318530718f / p);
    }
    float f = t * 2.0f - 1.0f;
    return 0.5f * ((float)pow(2.0, -10.0*f) *
                   (float)sin((f - s) * 6.28318530718f / p)) + 1.0f;
}

float tui_ease_bounce_in(float t) {
    return 1.0f - tui_ease_bounce_out(1.0f - t);
}
float tui_ease_bounce_out(float t) {
    if (t < 1.0f/2.75f) return 7.5625f*t*t;
    if (t < 2.0f/2.75f) {
        float f = t - 1.5f/2.75f;
        return 7.5625f*f*f + 0.75f;
    }
    if (t < 2.5f/2.75f) {
        float f = t - 2.25f/2.75f;
        return 7.5625f*f*f + 0.9375f;
    }
    float f = t - 2.625f/2.75f;
    return 7.5625f*f*f + 0.984375f;
}
float tui_ease_bounce_inout(float t) {
    if (t < 0.5f)
        return tui_ease_bounce_in(t * 2.0f) * 0.5f;
    return tui_ease_bounce_out(t * 2.0f - 1.0f) * 0.5f + 0.5f;
}

/* ---- animator ------------------------------------------------------ */

void tui_animator_init(TUI_Animator *a, double dur_ms, bool loop, bool pingpong) {
    tui_animator_init_eased(a, dur_ms, loop, pingpong, NULL);
}

void tui_animator_init_eased(TUI_Animator *a, double dur_ms,
                             bool loop, bool pingpong, tui_ease_fn ease) {
    if (!a) return;
    a->t0 = ncp_now_ms();
    a->dur = (dur_ms > 0.0) ? dur_ms : 1.0;
    a->loop = loop ? 1 : 0;
    a->pingpong = pingpong ? 1 : 0;
    a->sine = 0;
    a->ease = ease;
}

void tui_animator_init_sine(TUI_Animator *a, double dur_ms) {
    if (!a) return;
    a->t0 = ncp_now_ms();
    a->dur = (dur_ms > 0.0) ? dur_ms : 1.0;
    a->loop = 1;
    a->pingpong = 0;
    a->sine = 1;
    a->ease = NULL;
}

float tui_animator_progress(const TUI_Animator *a) {
    if (!a) return 0.0f;
    double p = (ncp_now_ms() - a->t0) / a->dur;
    if (a->loop) {
        p -= (double)(long)p;   /* fractional part, always >= 0 */
    } else {
        if (p < 0.0) p = 0.0;
        if (p > 1.0) p = 1.0;
    }
    float pf = (float)p;
    if (a->pingpong) {
        if (pf < 0.5f) pf *= 2.0f;
        else pf = (1.0f - pf) * 2.0f;
    }
    if (a->sine)
        pf = tui_ease_oscillate(pf);   /* seamless (1-cos)/2 wave */
    else if (a->ease)
        pf = a->ease(pf);   /* shape the oscillation (e.g. smooth pulse) */
    return pf;
}

/* ---- keyframes ----------------------------------------------------- */

float tui_keyframe_sample(const TUI_Keyframe *kf, int n, float t, int channel) {
    if (!kf || n <= 0 || channel < 0 || channel >= TUI_KEYFRAME_CHANNELS)
        return 0.0f;
    if (t <= kf[0].t) return kf[0].v[channel];
    if (t >= kf[n - 1].t) return kf[n - 1].v[channel];
    for (int i = 0; i < n - 1; i++) {
        if (t >= kf[i].t && t <= kf[i + 1].t) {
            float span = kf[i + 1].t - kf[i].t;
            float u = (span > 0.0f) ? (t - kf[i].t) / span : 0.0f;
            return kf[i].v[channel] +
                   (kf[i + 1].v[channel] - kf[i].v[channel]) * u;
        }
    }
    return kf[n - 1].v[channel];
}

/* ---- tween scheduler ----------------------------------------------- */

#define TUI_MAX_TWEENS 32
typedef struct {
    TUI_Tween tw;
    double t0;
    int used;
} TUI_Slot;

static TUI_Slot ncp_s_slots[TUI_MAX_TWEENS];

int tui_tween_start(const TUI_Tween *tw) {
    if (!tw || tw->nchan < 1 || tw->nchan > TUI_TWEEN_CHANNELS)
        return ERR;
    for (int i = 0; i < TUI_MAX_TWEENS; i++) {
        if (!ncp_s_slots[i].used) {
            ncp_s_slots[i].tw = *tw;
            ncp_s_slots[i].t0 = ncp_now_ms();
            ncp_s_slots[i].used = 1;
            return OK;
        }
    }
    return ERR;
}

int tui_tween_cancel(void *ud) {
    int found = 0;
    for (int i = 0; i < TUI_MAX_TWEENS; i++) {
        if (ncp_s_slots[i].used && ncp_s_slots[i].tw.ud == ud) {
            ncp_s_slots[i].used = 0;
            found = 1;
        }
    }
    return found ? OK : ERR;
}

void tui_tween_cancel_all(void) {
    for (int i = 0; i < TUI_MAX_TWEENS; i++)
        ncp_s_slots[i].used = 0;
}

int tui_tween_active(void) {
    for (int i = 0; i < TUI_MAX_TWEENS; i++)
        if (ncp_s_slots[i].used) return 1;
    return 0;
}

void tui_anim_step(void) {
    double now = ncp_now_ms();
    for (int i = 0; i < TUI_MAX_TWEENS; i++) {
        if (!ncp_s_slots[i].used) continue;
        TUI_Tween *tw = &ncp_s_slots[i].tw;
        double dur = tw->duration_ms;
        double q = (dur > 0.0) ? (now - ncp_s_slots[i].t0) / dur : 1.0;
        int finished = (q >= 1.0 && !tw->loop);

        float t = (float)(finished ? 1.0 : q);
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float e = tw->ease ? tw->ease(t) : t;

        float v[TUI_TWEEN_CHANNELS];
        for (int k = 0; k < tw->nchan; k++)
            v[k] = tw->from[k] + (tw->to[k] - tw->from[k]) * e;

        int cancel = tw->update ? tw->update(tw->ud, t, v) : 0;

        if (finished || cancel) {
            if (finished && tw->done)
                tw->done(tw->ud);
            ncp_s_slots[i].used = 0;
        } else if (tw->loop && q >= 1.0) {
            ncp_s_slots[i].t0 = now;   /* restart the cycle */
        }
    }
}

int tui_wait_anim_or_input(int idle_ms) {
    if (ipos < ncp_ilen)
        return 1;                    /* input already buffered */
    int timeout = idle_ms;
    if (tui_tween_active() && (timeout < 0 || timeout > 16))
        timeout = 16;                /* ~60fps while tweens run */
    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int pr;
    do {
        pr = poll(&pfd, 1, timeout);
    } while (pr < 0 && errno == EINTR && !ncp_s_resize && !ncp_s_term);
    if (pr > 0 && (pfd.revents & POLLIN))
        return 1;
    return 0;
}

int tui_win_move(WINDOW *win, int y, int x) {
    if (!win) return ERR;
    win->begy = y;
    win->begx = x;
    return OK;
}

/* ---- progress-based effects ---------------------------------------- */

static int ncp_next_cp_adv(const unsigned char **pp, uint32_t *cpo) {
    const unsigned char *p = *pp;
    if (!*p) { *cpo = 0; return 0; }
    unsigned char b = *p;
    uint32_t cp; int need;
    if (b < 0x80) { cp = b; need = 0; }
    else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
    else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
    else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
    else { cp = b; need = 0; }
    p++;
    int ok = 1;
    for (int i = 0; i < need; i++) {
        if (!*p || (*p & 0xC0) != 0x80) { ok = 0; break; }
        cp = (cp << 6) | (*p & 0x3F);
        p++;
    }
    *pp = p;
    *cpo = cp;
    if (!ok) return 1;
    int w = ncp_cp_width(cp);
    return (w == 2) ? 2 : 1;
}

int tui_effect_fade_win(WINDOW *win, float p, uint32_t tint_rgb, bool fade_in) {
    if (!win) return ERR;
    if (p <= 0.0f) return OK;
    if (p > 1.0f) p = 1.0f;
    int n = win->maxy * win->maxx;
    for (int i = 0; i < n; i++) {
        Cell *c = ncp_win_cell_i(win, (size_t)i);
        if (!c->color_mode) continue;      /* only RGB cells fade */
        if (fade_in)
            c->bg = rgb_lerp(tint_rgb, c->bg, p);
        else
            c->bg = rgb_lerp(c->bg, tint_rgb, p);
    }
    return OK;
}

int tui_effect_fade_out(WINDOW *win, float p, uint32_t bg_rgb) {
    if (!win) return ERR;
    if (p <= 0.0f) return OK;
    if (p > 1.0f) p = 1.0f;
    int n = win->maxy * win->maxx;
    for (int i = 0; i < n; i++) {
        Cell *c = ncp_win_cell_i(win, (size_t)i);
        if (!c->color_mode) continue;
        c->bg = rgb_lerp(c->bg, bg_rgb, p);
    }
    return OK;
}

int tui_effect_typewriter(WINDOW *win, int y, int x,
                          const char *str, float p) {
    if (!win || !str) return ERR;
    if (y < 0 || y >= win->maxy || x < 0 || x >= win->maxx)
        return ERR;

    /* count codepoints */
    int total = 0;
    const unsigned char *q = (const unsigned char *)str;
    while (*q) { uint32_t cp; ncp_next_cp_adv(&q, &cp); total++; }

    int show = (int)(p * total + 0.5f);
    if (show < 0) show = 0;
    if (show > total) show = total;

    /* clear the row span first */
    int w = ncp_utf8_width_of_str(str);
    int avail = win->maxx - x;
    if (w > avail) w = avail;
    for (int i = 0; i < w; i++)
        ncp_cell_blank(ncp_win_at(win, y, x + i));

    /* write the first `show` codepoints */
    int cur = 0;
    int cx = x;
    q = (const unsigned char *)str;
    while (*q && cur < show) {
        uint32_t cp; int wch;
        wch = ncp_next_cp_adv(&q, &cp);
        if (cx + wch > win->maxx) break;
        Cell *lead = ncp_win_at(win, y, cx);
        lead->cp = cp;
        lead->width = (uint8_t)wch;
        lead->fg = win->fg;
        lead->bg = win->bg;
        lead->attrs = win->attrs;
        lead->color_mode = win->color_mode;
        if (wch == 2 && cx + 1 < win->maxx) {
            Cell *cont = ncp_win_at(win, y, cx + 1);
            cont->cp = CELL_CP_WIDE_CONT;
            cont->width = CELL_WIDE_CONT;
            cont->fg = win->fg;
            cont->bg = win->bg;
            cont->attrs = win->attrs;
            cont->color_mode = win->color_mode;
        }
        cx += wch;
        cur++;
    }
    return OK;
}

int tui_effect_marquee(WINDOW *win, int y, int width,
                       const char *str, float p) {
    if (!win || !str) return ERR;
    if (y < 0 || y >= win->maxy || width <= 0)
        return ERR;
    if (width > win->maxx) width = win->maxx;
    if (p < 0.0f) p = 0.0f;
    if (p > 1.0f) p = 1.0f;

    int tw = ncp_utf8_width_of_str(str);
    int span = width + tw;
    if (span <= 0) span = 1;
    long off = (long)(p * span) % span;
    int x0 = width - (int)off;

    int col = x0;
    const unsigned char *q = (const unsigned char *)str;
    while (*q) {
        uint32_t cp; int wch;
        wch = ncp_next_cp_adv(&q, &cp);
        if (col < 0) { col += wch; continue; }   /* skip hidden head */
        if (col + wch > width) break;             /* clip at right edge  */
        Cell *lead = ncp_win_at(win, y, col);
        lead->cp = cp;
        lead->width = (uint8_t)wch;
        lead->fg = win->fg;
        lead->bg = win->bg;
        lead->attrs = win->attrs;
        lead->color_mode = win->color_mode;
        if (wch == 2 && col + 1 < width) {
            Cell *cont = ncp_win_at(win, y, col + 1);
            cont->cp = CELL_CP_WIDE_CONT;
            cont->width = CELL_WIDE_CONT;
            cont->fg = win->fg;
            cont->bg = win->bg;
            cont->attrs = win->attrs;
            cont->color_mode = win->color_mode;
        }
        col += wch;
    }
    return OK;
}

/* ================================================================== */
/* Terminal profile & background blending                              */
/* ================================================================== */

static TUI_TermInfo ncp_s_prof;
static int ncp_s_prof_init = 0;

static void ncp_xterm_idx_to_rgb(int idx, uint32_t *ncp_out) {
    if (idx < 0) idx = 0;
    if (idx < 16) {
        static const uint32_t ncp_basic[16] = {
            0x000000, 0x800000, 0x008000, 0x808000,
            0x000080, 0x800080, 0x008080, 0xc0c0c0,
            0x808080, 0xff0000, 0x00ff00, 0xffff00,
            0x0000ff, 0xff00ff, 0x00ffff, 0xffffff
        };
        *ncp_out = ncp_basic[idx];
        return;
    }
    if (idx >= 232) {              /* grayscale ramp */
        int v = 8 + (idx - 232) * 10;
        if (v > 255) v = 255;
        *ncp_out = rgb((uint8_t)v, (uint8_t)v, (uint8_t)v);
        return;
    }
    idx -= 16;                     /* 6x6x6 color cube */
    int b = idx % 6, g = (idx / 6) % 6, r = idx / 36;
    uint32_t rr = r ? 55u + (uint32_t)r * 40u : 0u;
    uint32_t gg = g ? 55u + (uint32_t)g * 40u : 0u;
    uint32_t bb = b ? 55u + (uint32_t)b * 40u : 0u;
    *ncp_out = rgb((uint8_t)rr, (uint8_t)gg, (uint8_t)bb);
}

/* COLORFGBG is "<fg>;<bg>" and is exported by xterm, gnome-terminal,
 * konsole, urxvt and others; map the background index to RGB. */
static uint32_t ncp_parse_colorfgbg_bg(void) {
    const char *c = getenv("COLORFGBG");
    if (!c || !*c) return 0;
    const char *sem = strchr(c, ';');
    if (!sem) return 0;
    sem++;
    int bg = 0;
    while (isdigit((unsigned char)*sem)) {
        bg = bg * 10 + (*sem - '0');
        sem++;
    }
    if (bg < 0 || bg > 255) return 0;
    uint32_t ncp_out;
    ncp_xterm_idx_to_rgb(bg, &ncp_out);
    return ncp_out;
}

static void ncp_detect_terminal(void) {
    memset(&ncp_s_prof, 0, sizeof ncp_s_prof);

    const char *term = getenv("TERM");
    const char *tp = getenv("TERM_PROGRAM");
    const char *ct = getenv("COLORTERM");
    const char *kt = getenv("KONSOLE_PROFILE_NAME");
    const char *wc = getenv("WEZTERM_EXECUTABLE");
    const char *gh = getenv("GHOSTTY_RESOURCES_DIR");
    if (!term) term = "";
    if (!tp) tp = "";
    if (!ct) ct = "";
    if (!kt) kt = "";
    if (!wc) wc = "";
    if (!gh) gh = "";

    /* ---- family ---- */
    if (strstr(tp, "Alacritty") || strstr(term, "alacritty"))
        ncp_s_prof.family = "alacritty";
    else if (strstr(tp, "Kitty") || strstr(term, "kitty") ||
             strcmp(term, "xterm-kitty") == 0)
        ncp_s_prof.family = "kitty";
    else if (strstr(wc, "wezterm") || strstr(tp, "WezTerm"))
        ncp_s_prof.family = "wezterm";
    else if (strstr(tp, "iTerm2"))
        ncp_s_prof.family = "iterm2";
    else if (gh && *gh)
        ncp_s_prof.family = "ghostty";
    else if (kt && *kt)
        ncp_s_prof.family = "konsole";
    else if (strncmp(term, "linux", 5) == 0 || strcmp(term, "vga") == 0 ||
             strcmp(term, "vt100") == 0 || strcmp(term, "vt220") == 0)
        ncp_s_prof.family = "vga";
    else if (strncmp(term, "screen", 6) == 0)
        ncp_s_prof.family = "screen";
    else if (strncmp(term, "xterm", 5) == 0)
        ncp_s_prof.family = "xterm";
    else
        ncp_s_prof.family = "unknown";

    /* ---- truecolor capability ---- */
    if (strstr(ct, "truecolor") || strstr(ct, "24bit"))
        ncp_s_prof.supports_rgb = 1;
    else if (strcmp(ncp_s_prof.family, "alacritty") == 0 ||
             strcmp(ncp_s_prof.family, "kitty") == 0 ||
             strcmp(ncp_s_prof.family, "wezterm") == 0 ||
             strcmp(ncp_s_prof.family, "ghostty") == 0 ||
             strcmp(ncp_s_prof.family, "iterm2") == 0 ||
             strcmp(ncp_s_prof.family, "konsole") == 0)
        ncp_s_prof.supports_rgb = 1;
    else
        ncp_s_prof.supports_rgb = 0;

    /* ---- color depth / rgb (VGA/linux overrides any COLORTERM leak) ---- */
    if (strcmp(ncp_s_prof.family, "vga") == 0) {
        ncp_s_prof.supports_rgb = 0;
        ncp_s_prof.color_depth = 8;
    } else if (ncp_s_prof.supports_rgb) {
        ncp_s_prof.color_depth = 16777216;
    } else if (strstr(term, "256color")) {
        ncp_s_prof.color_depth = 256;
    } else {
        ncp_s_prof.color_depth = 16;
    }

    /* ---- default background ---- */
    uint32_t bg = ncp_parse_colorfgbg_bg();
    if (bg) {
        ncp_s_prof.default_bg = bg;
        ncp_s_prof.bg_known = 1;
    } else {
        ncp_s_prof.default_bg = 0x000000;
        ncp_s_prof.bg_known = (strcmp(ncp_s_prof.family, "vga") == 0);
    }
}

TUI_TermInfo tui_terminal_detect(void) {
    ncp_detect_terminal();
    return ncp_s_prof;
}

void tui_terminal_info(TUI_TermInfo *ncp_out) {
    if (!ncp_s_prof_init) {
        ncp_detect_terminal();
        ncp_s_prof_init = 1;
    }
    if (ncp_out)
        *ncp_out = ncp_s_prof;
}

int tui_terminal_rgb_capable(void) {
    tui_terminal_info(NULL);
    return ncp_s_prof.supports_rgb;
}

uint32_t tui_terminal_background(void) {
    tui_terminal_info(NULL);
    return ncp_s_prof.default_bg;
}

void tui_set_terminal_background(uint32_t rgb) {
    ncp_s_prof.default_bg = rgb;
    ncp_s_prof.bg_known = 1;
}

int tui_effect_fade_to_bg(WINDOW *win, float p, bool fade_in) {
    return tui_effect_fade_win(win, p, tui_terminal_background(), fade_in);
}

int tui_effect_glow_to_bg(WINDOW *win, float phase01, uint32_t color) {
    if (!win) return ERR;
    float p = phase01 - (float)(long)phase01;
    if (p < 0.0f) p += 1.0f;
    if (p > 1.0f) p = 1.0f;
    float k = tui_ease_oscillate(p);   /* 0 -> 1 -> 0 across a cycle */
    uint32_t bg = tui_terminal_background();
    int n = win->maxy * win->maxx;
    for (int i = 0; i < n; i++) {
        Cell *c = ncp_win_cell_i(win, (size_t)i);
        if (!c->color_mode) continue;   /* RGB cells only */
        c->bg = rgb_lerp(bg, color, k);
    }
    return OK;
}

/* ================================================================== */
/* Sound: ALSA auto-detected, CPU-synthesized tones                   */
/* ================================================================== */

/* ALSA ABI constants we need (kept local so we never #include alsa). */
#define SND_PCM_STREAM_PLAYBACK       0
#define SND_PCM_ACCESS_RW_INTERLEAVED 3
#define SND_PCM_FORMAT_S16_LE         2
#define TUI_SND_SRATE 44100
#define TUI_SND_BUFFER_FRAMES 256     /* ~5.8ms per write: low latency     */
#define SND_ATTACK_FRAMES  240        /* ~5.4ms fade-in to kill note clicks */
#define SND_RELEASE_FRAMES 420        /* ~9.5ms fade-ncp_out, no pops           */

typedef struct {
    int active;
    int wave;
    float freq;
    float vol;
    float phase;
    int frames_left;       /* <0 = infinite */
    int total_frames;      /* matching0 = infinite; for envelope timing */
} TUI_ToneVoice;

typedef struct {
    const short *samples;
    long nframes;
    double pos;            /* fractional playhead (mixer frames) */
    double step;           /* source_rate / mixer_rate */
    float vol;
    int loop;
    int playing;
} TUI_WavChan;

typedef struct {
    int active;
    void *lib;
    void *pcm;
    int (*pcm_open)(void **, const char *, int, int);
    int (*pcm_set_params)(void *, unsigned, int, int, int, int, unsigned);
    int (*pcm_writei)(void *, const void *, unsigned long);
    int (*pcm_drain)(void *);
    int (*pcm_close)(void *);
    pthread_t thread;
    int running;
    pthread_mutex_t mtx;
    TUI_ToneVoice voices[TUI_MAX_TONES];
    TUI_WavChan wav[TUI_WAV_CHANNELS];
} TUI_Sound;

static TUI_Sound ncp_s_snd;

/* Pure synthesizer: mixes `n` voices into `frames` int16 samples. Runs
 * with the voice lock held so phase state persists across chunks. */
static void ncp_snd_mix_inplace(int frames, short *ncp_out) {
    for (int f = 0; f < frames; f++) {
        float acc = 0.0f;
        for (int v = 0; v < TUI_MAX_TONES; v++) {
            TUI_ToneVoice *t = &ncp_s_snd.voices[v];
            if (!t->active) continue;

            /* Attack/release envelope: smooths note start/end so tone
             * sequences sound musical instead of like random clicks. */
            float env = 1.0f;
            if (t->total_frames > 0) {
                int left = t->frames_left;
                int elapsed = t->total_frames - (left >= 0 ? left : t->total_frames);
                if (elapsed < SND_ATTACK_FRAMES)
                    env = (float)elapsed / (float)SND_ATTACK_FRAMES;
                if (left >= 0 && left < SND_RELEASE_FRAMES)
                    env = (float)left / (float)SND_RELEASE_FRAMES;
            }

            float p = t->phase;
            float x;
            switch (t->wave) {
            case TUI_WAVE_SINE:
                x = (float)sin(6.28318530718 * p);
                break;
            case TUI_WAVE_SQUARE:
                x = (p < 0.5f) ? 1.0f : -1.0f;
                break;
            case TUI_WAVE_TRIANGLE:
                x = 1.0f - 4.0f * fabsf(p - 0.5f);
                break;
            case TUI_WAVE_SAWTOOTH:
                x = 2.0f * p - 1.0f;
                break;
            default:
                x = 0.0f;
                break;
            }
            acc += x * t->vol * env;

            t->phase += t->freq / (float)TUI_SND_SRATE;
            if (t->phase >= 1.0f)
                t->phase -= 1.0f;

            if (t->frames_left > 0) {
                t->frames_left--;
                if (t->frames_left == 0)
                    t->active = 0;
            }
        }
        float mix = acc * 0.33f;          /* master gain for tones */
        for (int c = 0; c < TUI_WAV_CHANNELS; c++) {
            TUI_WavChan *wc = &ncp_s_snd.wav[c];
            if (!wc->playing || !wc->samples || wc->nframes <= 0) continue;
            long idx = (long)wc->pos;
            if (idx < wc->nframes)
                mix += (float)wc->samples[idx] / 32768.0f * wc->vol;
            wc->pos += wc->step;
            if (wc->pos >= wc->nframes) {
                if (wc->loop) wc->pos -= wc->nframes;
                else wc->playing = 0;
            }
        }
        if (mix > 1.0f) mix = 1.0f;
        else if (mix < -1.0f) mix = -1.0f;
        ncp_out[f] = (short)(mix * 32767.0f);
    }
}

static void *ncp_snd_thread(void *arg) {
    (void)arg;
    short ncp_buf[TUI_SND_BUFFER_FRAMES];
    while (ncp_s_snd.running) {
        pthread_mutex_lock(&ncp_s_snd.mtx);
        ncp_snd_mix_inplace(TUI_SND_BUFFER_FRAMES, ncp_buf);
        pthread_mutex_unlock(&ncp_s_snd.mtx);

        if (!ncp_s_snd.pcm || !ncp_s_snd.pcm_writei)
            break;
        int w = ncp_s_snd.pcm_writei(ncp_s_snd.pcm, ncp_buf, TUI_SND_BUFFER_FRAMES);
        if (w <= 0) {
            /* xrun/device hiccup: never busy-spin. Back off briefly so
             * the render/input thread keeps the CPU on a flaky ALSA
             * device (e.g. -EPIPE underruns). */
            struct timespec r = {0, 2L * 1000000L};   /* 2ms */
            nanosleep(&r, NULL);
        }
    }
    return NULL;
}

int tui_sound_init(void) {
    if (ncp_s_snd.active)
        return 1;

    /* auto-detect ALSA by loading it at runtime */
    ncp_s_snd.lib = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!ncp_s_snd.lib)
        ncp_s_snd.lib = dlopen("libasound.so", RTLD_NOW | RTLD_LOCAL);
    if (!ncp_s_snd.lib)
        return 0;

    ncp_s_snd.pcm_open = (int (*)(void **, const char *, int, int))
        dlsym(ncp_s_snd.lib, "snd_pcm_open");
    ncp_s_snd.pcm_set_params = (int (*)(void *, unsigned, int, int, int, int, unsigned))
        dlsym(ncp_s_snd.lib, "snd_pcm_set_params");
    ncp_s_snd.pcm_writei = (int (*)(void *, const void *, unsigned long))
        dlsym(ncp_s_snd.lib, "snd_pcm_writei");
    ncp_s_snd.pcm_drain = (int (*)(void *))
        dlsym(ncp_s_snd.lib, "snd_pcm_drain");
    ncp_s_snd.pcm_close = (int (*)(void *))
        dlsym(ncp_s_snd.lib, "snd_pcm_close");

    if (!ncp_s_snd.pcm_open || !ncp_s_snd.pcm_set_params ||
        !ncp_s_snd.pcm_writei || !ncp_s_snd.pcm_close) {
        dlclose(ncp_s_snd.lib);
        ncp_s_snd.lib = NULL;
        return 0;
    }

    ncp_s_snd.pcm = NULL;
    if (ncp_s_snd.pcm_open(&ncp_s_snd.pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0)
        goto fail;
    if (ncp_s_snd.pcm_set_params(ncp_s_snd.pcm, SND_PCM_FORMAT_S16_LE,
                              SND_PCM_ACCESS_RW_INTERLEAVED, 1,
                              TUI_SND_SRATE, 1, 25000) < 0)
        goto fail;

    pthread_mutex_init(&ncp_s_snd.mtx, NULL);
    memset(ncp_s_snd.voices, 0, sizeof ncp_s_snd.voices);
    ncp_s_snd.running = 1;
    if (pthread_create(&ncp_s_snd.thread, NULL, ncp_snd_thread, NULL) != 0) {
        ncp_s_snd.running = 0;
        pthread_mutex_destroy(&ncp_s_snd.mtx);
        goto fail;
    }

    ncp_s_snd.active = 1;
    return 1;

fail:
    if (ncp_s_snd.pcm && ncp_s_snd.pcm_close)
        ncp_s_snd.pcm_close(ncp_s_snd.pcm);
    ncp_s_snd.pcm = NULL;
    dlclose(ncp_s_snd.lib);
    ncp_s_snd.lib = NULL;
    return 0;
}

int tui_sound_active(void) { return ncp_s_snd.active; }

static void ncp_tone_set(int voice, int wave, float freq, float vol, int frames_left) {
    TUI_ToneVoice *t = &ncp_s_snd.voices[voice];
    t->active = 1;
    t->wave = wave;
    t->freq = freq;
    t->vol = vol;
    t->phase = 0.0f;
    t->frames_left = frames_left;
    t->total_frames = (frames_left >= 0) ? frames_left : 0;
}

int tui_tone_start(int voice, tui_wave_t wave, float freq_hz, float vol) {
    if (!ncp_s_snd.active || voice < 0 || voice >= TUI_MAX_TONES)
        return ERR;
    if (freq_hz < 30.0f) freq_hz = 30.0f;
    if (freq_hz > (float)TUI_SND_SRATE / 2.0f)
        freq_hz = (float)TUI_SND_SRATE / 2.0f;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    pthread_mutex_lock(&ncp_s_snd.mtx);
    ncp_tone_set(voice, wave, freq_hz, vol, -1);
    pthread_mutex_unlock(&ncp_s_snd.mtx);
    return OK;
}

int tui_tone_note(int voice, tui_wave_t wave, float freq_hz, float vol,
                  int duration_ms) {
    if (!ncp_s_snd.active || voice < 0 || voice >= TUI_MAX_TONES)
        return ERR;
    if (duration_ms < 0) duration_ms = 0;
    long frames = ((long)duration_ms * TUI_SND_SRATE) / 1000L;
    if (freq_hz < 30.0f) freq_hz = 30.0f;
    if (freq_hz > (float)TUI_SND_SRATE / 2.0f)
        freq_hz = (float)TUI_SND_SRATE / 2.0f;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    pthread_mutex_lock(&ncp_s_snd.mtx);
    ncp_tone_set(voice, wave, freq_hz, vol, (int)frames);
    pthread_mutex_unlock(&ncp_s_snd.mtx);
    return OK;
}

int tui_tone_stop(int voice) {
    if (voice < 0 || voice >= TUI_MAX_TONES)
        return ERR;
    pthread_mutex_lock(&ncp_s_snd.mtx);
    ncp_s_snd.voices[voice].active = 0;
    pthread_mutex_unlock(&ncp_s_snd.mtx);
    return OK;
}

void tui_tone_all_stop(void) {
    pthread_mutex_lock(&ncp_s_snd.mtx);
    for (int i = 0; i < TUI_MAX_TONES; i++)
        ncp_s_snd.voices[i].active = 0;
    pthread_mutex_unlock(&ncp_s_snd.mtx);
}

int tui_wav_play(int chan, const short *samples, long nframes,
                 int source_rate, int loop, float vol) {
    if (!ncp_s_snd.active) return ERR;
    if (chan < 0 || chan >= TUI_WAV_CHANNELS) return ERR;
    if (!samples || nframes <= 0) return ERR;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    if (source_rate <= 0) source_rate = TUI_SND_SRATE;
    pthread_mutex_lock(&ncp_s_snd.mtx);
    TUI_WavChan *wc = &ncp_s_snd.wav[chan];
    wc->samples = samples;
    wc->nframes = nframes;
    wc->pos = 0.0;
    wc->step = (double)source_rate / (double)TUI_SND_SRATE;
    wc->vol = vol;
    wc->loop = loop ? 1 : 0;
    wc->playing = 1;
    pthread_mutex_unlock(&ncp_s_snd.mtx);
    return OK;
}

void tui_wav_stop(int chan) {
    if (chan < 0 || chan >= TUI_WAV_CHANNELS) return;
    pthread_mutex_lock(&ncp_s_snd.mtx);
    ncp_s_snd.wav[chan].playing = 0;
    pthread_mutex_unlock(&ncp_s_snd.mtx);
}

int tui_wav_active(int chan) {
    if (chan < 0 || chan >= TUI_WAV_CHANNELS) return 0;
    return ncp_s_snd.wav[chan].playing;
}

void tui_sound_shutdown(void) {
    if (!ncp_s_snd.active && !ncp_s_snd.running)
        return;
    tui_song_stop();
    for (int c = 0; c < TUI_WAV_CHANNELS; c++)
        ncp_s_snd.wav[c].playing = 0;
    ncp_s_snd.running = 0;
    if (ncp_s_snd.active)
        pthread_join(ncp_s_snd.thread, NULL);
    pthread_mutex_destroy(&ncp_s_snd.mtx);
    if (ncp_s_snd.pcm) {
        if (ncp_s_snd.pcm_drain)
            ncp_s_snd.pcm_drain(ncp_s_snd.pcm);
        if (ncp_s_snd.pcm_close)
            ncp_s_snd.pcm_close(ncp_s_snd.pcm);
        ncp_s_snd.pcm = NULL;
    }
    if (ncp_s_snd.lib) {
        dlclose(ncp_s_snd.lib);
        ncp_s_snd.lib = NULL;
    }
    ncp_s_snd.active = 0;
}

/* ================================================================== */
/* Song sequencer: queue of waveform notes                             */
/* ================================================================== */

typedef struct {
    TUI_Note notes[TUI_SONG_MAX_NOTES];
    int count;
    double bpm;
    int loop;
    int voice;
    pthread_t thread;
    int running;
} TUI_Song;

static TUI_Song ncp_s_song;

/* Sleep until abs_ms (monotonic), polling `running` so stop is prompt. */
static void ncp_sleep_until_check(double abs_ms) {
    while (ncp_s_song.running) {
        double now = ncp_now_ms();
        if (now >= abs_ms) return;
        double d = abs_ms - now;
        long ns = (long)(d * 1e6);
        if (ns > 10L * 1000000L)
            ns = 10L * 1000000L;
        struct timespec r = {0, ns * 1000L};
        nanosleep(&r, NULL);
    }
}

static void *ncp_song_thread(void *arg) {
    (void)arg;
    double beat_ms = 60000.0 / ncp_s_song.bpm;
    do {
        double next_abs = ncp_now_ms();
        for (int i = 0; i < ncp_s_song.count && ncp_s_song.running; i++) {
            TUI_Note n = ncp_s_song.notes[i];
            double note_ms = n.beats * beat_ms;
            ncp_sleep_until_check(next_abs);
            if (n.f1 > 0.0f) {
                int dur = (int)(note_ms + 0.5);
                tui_tone_note(ncp_s_song.voice, n.wave, n.f1, n.vol, dur);
                if (n.f2 > 0.0f && ncp_s_song.voice + 1 < TUI_MAX_TONES)
                    tui_tone_note(ncp_s_song.voice + 1, n.wave,
                                  n.f2, n.vol, dur);
                if (n.f3 > 0.0f && ncp_s_song.voice + 2 < TUI_MAX_TONES)
                    tui_tone_note(ncp_s_song.voice + 2, n.wave,
                                  n.f3, n.vol, dur);
            }
            next_abs += note_ms;
        }
    } while (ncp_s_song.loop && ncp_s_song.running);
    ncp_s_song.running = 0;
    return NULL;
}

int tui_song_play(const TUI_Note *notes, int count, double bpm,
                  int loop, int voice) {
    if (!ncp_s_snd.active) return ERR;
    if (!notes || count <= 0 || count > TUI_SONG_MAX_NOTES) return ERR;
    if (voice < 0) voice = 0;
    if (voice >= TUI_MAX_TONES) voice = TUI_MAX_TONES - 1;

    tui_song_stop();
    memcpy(ncp_s_song.notes, notes, sizeof(TUI_Note) * (size_t)count);
    ncp_s_song.count = count;
    ncp_s_song.bpm = (bpm > 0.0) ? bpm : 120.0;
    ncp_s_song.loop = loop ? 1 : 0;
    ncp_s_song.voice = voice;
    ncp_s_song.running = 1;
    if (pthread_create(&ncp_s_song.thread, NULL, ncp_song_thread, NULL) != 0) {
        ncp_s_song.running = 0;
        return ERR;
    }
    return OK;
}

void tui_song_stop(void) {
    if (!ncp_s_song.running) return;
    ncp_s_song.running = 0;
    pthread_join(ncp_s_song.thread, NULL);
    tui_tone_all_stop();
}

int tui_song_active(void) { return ncp_s_song.running; }

/* ================================================================== */
/* Extended ncurses-compatible API                                     */
/* ================================================================== */

/* ------------------------------------------------------------------ */
/* Opaque accessors (curs_opaque, curs_legacy)                         */
/* ------------------------------------------------------------------ */

int getcury(const WINDOW *w) { return w ? w->cury : 0; }
int getcurx(const WINDOW *w) { return w ? w->curx : 0; }
int getbegy(const WINDOW *w) { return w ? w->begy : 0; }
int getbegx(const WINDOW *w) { return w ? w->begx : 0; }
int getmaxy(const WINDOW *w) { return w ? w->maxy : 0; }
int getmaxx(const WINDOW *w) { return w ? w->maxx : 0; }
int getpary(const WINDOW *w) { return w ? w->pary : -1; }
int getparx(const WINDOW *w) { return w ? w->parx : -1; }
attr_t getattrs(const WINDOW *w) { return w ? w->attrs : 0; }

bool is_cleared(const WINDOW *w)  { return w ? (w->flags & WIN_CLEAROK) != 0 : FALSE; }
bool is_idcok(const WINDOW *w)    { return w ? (w->flags & WIN_IDCOK) != 0 : FALSE; }
bool is_idlok(const WINDOW *w)    { return w ? (w->flags & WIN_IDLOK) != 0 : FALSE; }
bool is_immedok(const WINDOW *w)  { return w ? (w->flags & WIN_IMMEDOK) != 0 : FALSE; }
bool is_keypad(const WINDOW *w)   { return w ? (w->flags & WIN_KEYPAD) != 0 : FALSE; }
bool is_leaveok(const WINDOW *w)  { return w ? (w->flags & WIN_LEAVEOK) != 0 : FALSE; }
bool is_nodelay(const WINDOW *w)  { return w ? w->nodelay_on != 0 : FALSE; }
bool is_notimeout(const WINDOW *w){ return w ? (w->flags & WIN_NOTIMEOUT) != 0 : FALSE; }
bool is_pad(const WINDOW *w)      { return w ? w->is_pad != 0 : FALSE; }
bool is_scrollok(const WINDOW *w) { return w ? (w->flags & WIN_SCROLLOK) != 0 : FALSE; }
bool is_subwin(const WINDOW *w)   { return w ? w->parent != NULL : FALSE; }
bool is_syncok(const WINDOW *w)   { return w ? (w->flags & WIN_SYNCOK) != 0 : FALSE; }
int wgetdelay(const WINDOW *w)    { return w ? w->delay_ms : -1; }
WINDOW *wgetparent(const WINDOW *w) { return w ? w->parent : NULL; }
int wgetscrreg(const WINDOW *w, int *top, int *bottom) {
    if (!w) return ERR;
    if (top) *top = w->scroll_top;
    if (bottom) *bottom = w->scroll_bot;
    return OK;
}

/* ------------------------------------------------------------------ */
/* Output option flags (curs_outopts)                                  */
/* ------------------------------------------------------------------ */
int clearok(WINDOW *win, bool bf) {
    if (!win) return ERR;
    if (bf) win->flags |= WIN_CLEAROK; else win->flags &= ~WIN_CLEAROK;
    return OK;
}
int idlok(WINDOW *win, bool bf) {
    if (!win) return ERR;
    if (bf) win->flags |= WIN_IDLOK; else win->flags &= ~WIN_IDLOK;
    return OK;
}
void idcok(WINDOW *win, bool bf) {
    if (!win) return;
    if (bf) win->flags |= WIN_IDCOK; else win->flags &= ~WIN_IDCOK;
}
void immedok(WINDOW *win, bool bf) {
    if (!win) return;
    if (bf) win->flags |= WIN_IMMEDOK; else win->flags &= ~WIN_IMMEDOK;
}
int leaveok(WINDOW *win, bool bf) {
    if (!win) return ERR;
    if (bf) win->flags |= WIN_LEAVEOK; else win->flags &= ~WIN_LEAVEOK;
    return OK;
}
int scrollok(WINDOW *win, bool bf) {
    if (!win) return ERR;
    if (bf) win->flags |= WIN_SCROLLOK; else win->flags &= ~WIN_SCROLLOK;
    return OK;
}
int syncok(WINDOW *win, bool bf) {
    if (!win) return ERR;
    if (bf) win->flags |= WIN_SYNCOK; else win->flags &= ~WIN_SYNCOK;
    return OK;
}

/* ------------------------------------------------------------------ */
/* Sub-windows / window moves / duplication / resize                   */
/* ------------------------------------------------------------------ */
WINDOW *derwin(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x) {
    if (!orig) return NULL;
    if (nlines <= 0) nlines = orig->maxy - begin_y;
    if (ncols <= 0) ncols = orig->maxx - begin_x;
    if (nlines <= 0 || ncols <= 0) return NULL;
    if (begin_y < 0 || begin_x < 0 ||
        begin_y + nlines > orig->maxy || begin_x + ncols > orig->maxx)
        return NULL;
    WINDOW *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->parent = orig;
    w->suby = begin_y; w->subx = begin_x;
    w->pary = begin_y; w->parx = begin_x;
    w->begy = orig->begy + begin_y;
    w->begx = orig->begx + begin_x;
    w->maxy = nlines; w->maxx = ncols;
    w->cury = w->curx = 0;
    w->keypad_on = 0; w->delay_ms = -1; w->nodelay_on = 0;
    w->attrs = orig->attrs; w->fg = orig->fg; w->bg = orig->bg;
    w->color_mode = orig->color_mode;
    w->overlay = 0;
    w->is_pad = orig->is_pad;
    w->scroll_top = 0; w->scroll_bot = nlines - 1;
    w->flags = 0;
    w->touched = calloc(1, (size_t)nlines);
    ncp_cell_blank(&w->bkgd);
    return w;
}

WINDOW *subwin(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x) {
    if (!orig) return NULL;
    return derwin(orig, nlines, ncols,
                  begin_y - orig->begy, begin_x - orig->begx);
}

int mvderwin(WINDOW *win, int par_y, int par_x) {
    if (!win || !win->parent) return ERR;
    if (par_y < 0 || par_x < 0 ||
        par_y + win->maxy > win->parent->maxy ||
        par_x + win->maxx > win->parent->maxx)
        return ERR;
    win->suby = par_y; win->subx = par_x;
    win->pary = par_y; win->parx = par_x;
    win->begy = win->parent->begy + par_y;
    win->begx = win->parent->begx + par_x;
    return OK;
}

int mvwin(WINDOW *win, int y, int x) {
    if (!win) return ERR;
    if (win->parent) {
        int dy = y - win->parent->begy;
        int dx = x - win->parent->begx;
        if (dy < 0 || dx < 0 ||
            dy + win->maxy > win->parent->maxy ||
            dx + win->maxx > win->parent->maxx)
            return ERR;
        win->suby = dy; win->subx = dx;
        win->pary = dy; win->parx = dx;
        win->begy = y; win->begx = x;
        return OK;
    }
    if (y < 0 || x < 0 || y + win->maxy > LINES || x + win->maxx > COLS)
        return ERR;
    win->begy = y; win->begx = x;
    return OK;
}

WINDOW *dupwin(WINDOW *win) {
    if (!win) return NULL;
    WINDOW *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    *w = *win;
    w->parent = NULL;
    w->cells = NULL;
    w->touched = NULL;
    if (win->cells) {
        size_t n = (size_t)win->maxy * (size_t)win->maxx;
        w->cells = malloc(sizeof(Cell) * n);
        if (!w->cells) { free(w); return NULL; }
        memcpy(w->cells, win->cells, sizeof(Cell) * n);
    }
    if (win->touched) {
        w->touched = malloc((size_t)win->maxy);
        if (w->touched) memcpy(w->touched, win->touched, (size_t)win->maxy);
    }
    return w;
}

int wresize(WINDOW *win, int nlines, int ncols) {
    if (!win || win->parent) return ERR;
    if (nlines <= 0 || ncols <= 0) return ERR;
    Cell *nc = malloc(sizeof(Cell) * (size_t)nlines * (size_t)ncols);
    if (!nc) return ERR;
    for (int y = 0; y < nlines; y++)
        for (int x = 0; x < ncols; x++) {
            if (y < win->maxy && x < win->maxx)
                nc[(size_t)y * ncols + x] = *ncp_win_at(win, y, x);
            else
                ncp_cell_blank(&nc[(size_t)y * ncols + x]);
        }
    free(win->cells);
    win->cells = nc;
    win->maxy = nlines; win->maxx = ncols;
    if (win->cury >= nlines) win->cury = nlines - 1;
    if (win->curx >= ncols) win->curx = ncols - 1;
    win->scroll_bot = nlines - 1;
    if (win->touched) {
        free(win->touched);
        win->touched = calloc(1, (size_t)nlines);
    }
    return OK;
}

/* ------------------------------------------------------------------ */
/* Touch / redraw                                                      */
/* ------------------------------------------------------------------ */
static void ncp_screen_invalidate_rect(int begy, int begx, int maxy, int maxx) {
    if (!ncp_front) return;
    for (int y = 0; y < maxy; y++) {
        int sy = begy + y;
        if (sy < 0 || sy >= LINES) continue;
        for (int x = 0; x < maxx; x++) {
            int sx = begx + x;
            if (sx < 0 || sx >= COLS) continue;
            ncp_cell_blank(&ncp_front[(size_t)sy * COLS + sx]);
        }
    }
}

int touchwin(WINDOW *win) {
    if (!win) return ERR;
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    ncp_screen_invalidate_rect(win->begy, win->begx, win->maxy, win->maxx);
    return OK;
}

int touchline(WINDOW *win, int start, int count) {
    if (!win) return ERR;
    if (!ncp_front) return OK;
    if (start < 0) start = 0;
    if (count < 0) count = win->maxy;
    int endp = start + count;
    if (endp > win->maxy) endp = win->maxy;
    for (int y = start; y < endp; y++) {
        if (win->touched && y < win->maxy) win->touched[y] = 1;
        int sy = win->begy + y;
        if (sy < 0 || sy >= LINES) continue;
        for (int x = 0; x < win->maxx; x++) {
            int sx = win->begx + x;
            if (sx < 0 || sx >= COLS) continue;
            ncp_cell_blank(&ncp_front[(size_t)sy * COLS + sx]);
        }
    }
    return OK;
}

int untouchwin(WINDOW *win) {
    if (!win) return ERR;
    if (win->touched) memset(win->touched, 0, (size_t)win->maxy);
    return OK;
}

int wtouchln(WINDOW *win, int y, int n, int changed) {
    if (changed) return touchline(win, y, n);
    if (!win) return ERR;
    if (y < 0) y = 0;
    if (n < 0) n = win->maxy;
    int endp = y + n; if (endp > win->maxy) endp = win->maxy;
    for (int i = y; i < endp; i++)
        if (win->touched) win->touched[i] = 0;
    return OK;
}

bool is_linetouched(WINDOW *win, int line) {
    if (!win || !win->touched || line < 0 || line >= win->maxy) return FALSE;
    return win->touched[line] != 0;
}

bool is_wintouched(WINDOW *win) {
    if (!win || !win->touched) return FALSE;
    for (int i = 0; i < win->maxy; i++) if (win->touched[i]) return TRUE;
    return FALSE;
}

int redrawwin(WINDOW *win) { return touchwin(win); }
int wredrawln(WINDOW *win, int beg_line, int num_lines) {
    return touchline(win, beg_line, num_lines);
}

/* ------------------------------------------------------------------ */
/* Clearing / scrolling regions                                        */
/* ------------------------------------------------------------------ */
int wclrtoeol(WINDOW *win) {
    if (!win) return ERR;
    for (int x = win->curx; x < win->maxx; x++)
        ncp_cell_blank(ncp_win_at(win, win->cury, x));
    ncp_win_touch_line(win, win->cury);
    return OK;
}
int clrtoeol(void) { return wclrtoeol(stdscr); }

int wclrtobot(WINDOW *win) {
    if (!win) return ERR;
    for (int x = win->curx; x < win->maxx; x++)
        ncp_cell_blank(ncp_win_at(win, win->cury, x));
    ncp_win_touch_line(win, win->cury);
    for (int y = win->cury + 1; y < win->maxy; y++)
        for (int x = 0; x < win->maxx; x++)
            ncp_cell_blank(ncp_win_at(win, y, x));
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int clrtobot(void) { return wclrtobot(stdscr); }

int wsetscrreg(WINDOW *win, int top, int bot) {
    if (!win) return ERR;
    if (top < 0 || bot >= win->maxy || top > bot) return ERR;
    win->scroll_top = top; win->scroll_bot = bot;
    return OK;
}
int setscrreg(int top, int bot) { return wsetscrreg(stdscr, top, bot); }

int wscrl(WINDOW *win, int n) {
    if (!win) return ERR;
    int top = win->scroll_top, bot = win->scroll_bot;
    if (top < 0) top = 0;
    if (bot >= win->maxy) bot = win->maxy - 1;
    if (bot <= top) return OK;
    int height = bot - top + 1;
    if (n > height) n = height;
    if (n < 0) n = 0;
    if (n == 0) return OK;
    for (int ry = top; ry <= bot - n; ry++)
        for (int cx = 0; cx < win->maxx; cx++)
            *ncp_win_at(win, ry, cx) = *ncp_win_at(win, ry + n, cx);
    for (int ry = bot - n + 1; ry <= bot; ry++)
        for (int cx = 0; cx < win->maxx; cx++)
            ncp_cell_blank(ncp_win_at(win, ry, cx));
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int scroll(WINDOW *win) { return wscrl(win, 1); }
int scrl(int n) { return wscrl(stdscr, n); }

/* ------------------------------------------------------------------ */
/* Sync (subwindows share memory, so this is minimal)                  */
/* ------------------------------------------------------------------ */
void wsyncup(WINDOW *win) {
    WINDOW *p = win ? win->parent : NULL;
    while (p) {
        if (p->touched && win && win->touched)
            for (int i = 0; i < p->maxy && i < win->maxy; i++)
                if (win->touched[i]) p->touched[i] = 1;
        p = p->parent;
    }
}
void wcursyncup(WINDOW *win) {
    for (WINDOW *p = win; p; p = p->parent)
        if (p->parent) {
            p->parent->cury = p->suby + p->cury;
            p->parent->curx = p->subx + p->curx;
        }
}
void wsyncdown(WINDOW *win) {
    (void)win;
}

/* ------------------------------------------------------------------ */
/* Overlay / overwrite / copywin                                       */
/* ------------------------------------------------------------------ */
int copywin(const WINDOW *src, WINDOW *dst, int sminrow, int smincol,
            int dminrow, int dmincol, int dmaxrow, int dmaxcol, int overlay) {
    if (!src || !dst) return ERR;
    int sh = dmaxrow - sminrow + 1, sw = dmaxcol - smincol + 1;
    if (sh <= 0 || sw <= 0) return ERR;
    for (int y = 0; y < sh; y++) {
        int sy = sminrow + y, dy = dminrow + y;
        if (sy < 0 || sy >= src->maxy || dy < 0 || dy >= dst->maxy) continue;
        for (int x = 0; x < sw; x++) {
            int sx = smincol + x, dx = dmincol + x;
            if (sx < 0 || sx >= src->maxx || dx < 0 || dx >= dst->maxx) continue;
            Cell c = *ncp_win_at((WINDOW *)src, sy, sx);
            if (overlay && c.width == 0 && c.cp == 0) continue;
            *ncp_win_at(dst, dy, dx) = c;
        }
    }
    if (dst->touched) memset(dst->touched, 1, (size_t)dst->maxy);
    return OK;
}
int overlay(const WINDOW *s, WINDOW *d) {
    if (!s || !d) return ERR;
    return copywin(s, d, 0, 0, 0, 0, s->maxy - 1, s->maxx - 1, 1);
}
int overwrite(const WINDOW *s, WINDOW *d) {
    if (!s || !d) return ERR;
    return copywin(s, d, 0, 0, 0, 0, s->maxy - 1, s->maxx - 1, 0);
}

/* ------------------------------------------------------------------ */
/* Pads                                                               */
/* ------------------------------------------------------------------ */
WINDOW *newpad(int nlines, int ncols) {
    return ncp_win_create(nlines, ncols, 0, 0, 0, 1);
}
WINDOW *subpad(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x) {
    return derwin(orig, nlines, ncols, begin_y, begin_x);
}

static int ncp_pad_refresh(WINDOW *pad, int pminrow, int pmincol,
                       int sminrow, int smincol, int smaxrow, int smaxcol) {
    if (!pad) return ERR;
    if (!ncp_back) return OK;
    if (sminrow < 0) sminrow = 0;
    if (smincol < 0) smincol = 0;
    int h = smaxrow - sminrow + 1, wid = smaxcol - smincol + 1;
    if (h <= 0 || wid <= 0) return OK;
    for (int y = 0; y < h; y++) {
        int pry = pminrow + y;
        if (pry < 0 || pry >= pad->maxy) continue;
        int sy = sminrow + y;
        if (sy < 0 || sy >= LINES) continue;
        for (int x = 0; x < wid; x++) {
            int prx = pmincol + x;
            if (prx < 0 || prx >= pad->maxx) continue;
            int sx = smincol + x;
            if (sx < 0 || sx >= COLS) continue;
            ncp_back[(size_t)sy * COLS + sx] = *ncp_win_at(pad, pry, prx);
        }
    }
    return OK;
}

int pnoutrefresh(WINDOW *pad, int pminrow, int pmincol,
                 int sminrow, int smincol, int smaxrow, int smaxcol) {
    return ncp_pad_refresh(pad, pminrow, pmincol, sminrow, smincol, smaxrow, smaxcol);
}

int prefresh(WINDOW *pad, int pminrow, int pmincol,
             int sminrow, int smincol, int smaxrow, int smaxcol) {
    if (ncp_pad_refresh(pad, pminrow, pmincol, sminrow, smincol, smaxrow, smaxcol) != OK)
        return ERR;
    return doupdate();
}

int pechochar(WINDOW *pad, chtype ch) {
    if (!pad) return ERR;
    int y = pad->cury, x = pad->curx;
    if (waddch(pad, ch) != OK) return ERR;
    if (ncp_back && y < LINES && x < COLS)
        ncp_back[(size_t)y * COLS + x] = *ncp_win_at(pad, y, x);
    return doupdate();
}

int wechochar(WINDOW *win, const chtype ch) {
    if (!win) return ERR;
    if (waddch(win, ch) != OK) return ERR;
    return wrefresh(win);
}
int echochar(const chtype ch) { return wechochar(stdscr, ch); }

/* ------------------------------------------------------------------ */
/* Character / line insertion and deletion                             */
/* ------------------------------------------------------------------ */
static void ncp_ch_to_cell(chtype ch, Cell *c) {
    ncp_cell_blank(c);
    c->cp = (uint32_t)(ch & A_CHARTEXT);
    if (!c->cp) { c->width = 0; return; }
    c->width = (ncp_cp_width(c->cp) == 2) ? CELL_WIDE_LEAD : 1;
    c->attrs = ch & (A_ATTRIBUTES | A_COLOR);
}

int winsch(WINDOW *win, chtype ch) {
    if (!win) return ERR;
    int y = win->cury, x = win->curx;
    ncp_cell_blank(ncp_win_at(win, y, win->maxx - 1));
    for (int cx = win->maxx - 2; cx >= x; cx--)
        *ncp_win_at(win, y, cx + 1) = *ncp_win_at(win, y, cx);
    ncp_ch_to_cell(ch, ncp_win_at(win, y, x));
    ncp_win_touch_line(win, y);
    return OK;
}
int insch(chtype ch) { return winsch(stdscr, ch); }
int mvinsch(int y, int x, chtype ch) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winsch(stdscr, ch);
}
int mvwinsch(WINDOW *win, int y, int x, chtype ch) {
    if (wmove(win, y, x) != OK) return ERR;
    return winsch(win, ch);
}

int wdelch(WINDOW *win) {
    if (!win) return ERR;
    int y = win->cury, x = win->curx;
    for (int cx = x; cx < win->maxx - 1; cx++)
        *ncp_win_at(win, y, cx) = *ncp_win_at(win, y, cx + 1);
    ncp_cell_blank(ncp_win_at(win, y, win->maxx - 1));
    ncp_win_touch_line(win, y);
    return OK;
}
int delch(void) { return wdelch(stdscr); }
int mvdelch(int y, int x) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wdelch(stdscr);
}
int mvwdelch(WINDOW *win, int y, int x) {
    if (wmove(win, y, x) != OK) return ERR;
    return wdelch(win);
}

int winsertln(WINDOW *win) {
    if (!win) return ERR;
    int y = win->cury;
    for (int ry = win->maxy - 2; ry >= y; ry--)
        for (int cx = 0; cx < win->maxx; cx++)
            *ncp_win_at(win, ry + 1, cx) = *ncp_win_at(win, ry, cx);
    for (int cx = 0; cx < win->maxx; cx++)
        ncp_cell_blank(ncp_win_at(win, y, cx));
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int insertln(void) { return winsertln(stdscr); }

int wdeleteln(WINDOW *win) {
    if (!win) return ERR;
    int y = win->cury;
    for (int ry = y; ry < win->maxy - 1; ry++)
        for (int cx = 0; cx < win->maxx; cx++)
            *ncp_win_at(win, ry, cx) = *ncp_win_at(win, ry + 1, cx);
    for (int cx = 0; cx < win->maxx; cx++)
        ncp_cell_blank(ncp_win_at(win, win->maxy - 1, cx));
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int deleteln(void) { return wdeleteln(stdscr); }

int winsdelln(WINDOW *win, int n) {
    if (!win) return ERR;
    if (n > 0) {
        for (int i = 0; i < n; i++) { if (winsertln(win) != OK) return ERR; }
    } else if (n < 0) {
        for (int i = 0; i < -n; i++) { if (wdeleteln(win) != OK) return ERR; }
    }
    return OK;
}
int insdelln(int n) { return winsdelln(stdscr, n); }

/* ------------------------------------------------------------------ */
/* chstr / nstr output                                                 */
/* ------------------------------------------------------------------ */
int waddchnstr(WINDOW *win, const chtype *chstr, int n) {
    if (!win || !chstr) return ERR;
    int count = 0;
    while (*chstr) {
        if (n >= 0 && count >= n) break;
        if (waddch(win, *chstr) != OK) break;
        chstr++; count++;
    }
    return OK;
}
int addchnstr(const chtype *chstr, int n) { return waddchnstr(stdscr, chstr, n); }
int waddchstr(WINDOW *win, const chtype *chstr) { return waddchnstr(win, chstr, -1); }
int addchstr(const chtype *chstr) { return waddchstr(stdscr, chstr); }
int mvaddchnstr(int y, int x, const chtype *chstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddchnstr(stdscr, chstr, n);
}
int mvaddchstr(int y, int x, const chtype *chstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddchstr(stdscr, chstr);
}
int mvwaddchnstr(WINDOW *win, int y, int x, const chtype *chstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddchnstr(win, chstr, n);
}
int mvwaddchstr(WINDOW *win, int y, int x, const chtype *chstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddchstr(win, chstr);
}

int waddnstr(WINDOW *win, const char *str, int n) {
    if (!win || !str) return ERR;
    int count = 0;
    const unsigned char *p = (const unsigned char *)str;
    while (*p) {
        if (n >= 0 && count >= n) break;
        unsigned char b = *p;
        uint32_t cp; int need;
        if (b < 0x80) { cp = b; need = 0; }
        else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
        else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
        else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
        else { cp = b; need = 0; }
        p++; int ok = 1;
        for (int i = 0; i < need; i++) {
            if (!*p || (*p & 0xC0) != 0x80) { ok = 0; break; }
            cp = (cp << 6) | (*p & 0x3F); p++;
        }
        if (!ok) return ERR;
        if (waddch(win, (chtype)cp) != OK) break;
        count++;
    }
    return OK;
}
int addnstr(const char *str, int n) { return waddnstr(stdscr, str, n); }
int mvaddnstr(int y, int x, const char *str, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddnstr(stdscr, str, n);
}
int mvwaddnstr(WINDOW *win, int y, int x, const char *str, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddnstr(win, str, n);
}

/* ------------------------------------------------------------------ */
/* Reading ncp_back the window                                             */
/* ------------------------------------------------------------------ */
static chtype ncp_cell_to_ch(const Cell *c) {
    return ((chtype)c->cp) | ((chtype)c->attrs);
}

chtype winch(WINDOW *win) {
    if (!win) return 0;
    return ncp_cell_to_ch(ncp_win_at(win, win->cury, win->curx));
}
chtype inch(void) { return winch(stdscr); }
chtype mvinch(int y, int x) {
    if (wmove(stdscr, y, x) != OK) return 0;
    return winch(stdscr);
}
chtype mvwinch(WINDOW *win, int y, int x) {
    if (wmove(win, y, x) != OK) return 0;
    return winch(win);
}

int winchnstr(WINDOW *win, chtype *str, int n) {
    if (!win || !str) return ERR;
    int x = win->curx, count = 0;
    while (x < win->maxx && (n < 0 || count < n)) {
        Cell *c = ncp_win_at(win, win->cury, x);
        if (c->cp == 0) break;
        str[count++] = ncp_cell_to_ch(c);
        if (c->width == CELL_WIDE_LEAD) {
            if (x + 1 >= win->maxx) break;
            x += 2;
        } else x++;
    }
    str[count] = 0;
    return OK;
}
int winchstr(WINDOW *win, chtype *str) { return winchnstr(win, str, -1); }
int inchstr(chtype *str) { return winchstr(stdscr, str); }
int inchnstr(chtype *str, int n) { return winchnstr(stdscr, str, n); }
int mvinchstr(int y, int x, chtype *str) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winchstr(stdscr, str);
}
int mvinchnstr(int y, int x, chtype *str, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winchnstr(stdscr, str, n);
}
int mvwinchstr(WINDOW *win, int y, int x, chtype *str) {
    if (wmove(win, y, x) != OK) return ERR;
    return winchstr(win, str);
}
int mvwinchnstr(WINDOW *win, int y, int x, chtype *str, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return winchnstr(win, str, n);
}

int winnstr(WINDOW *win, char *str, int n) {
    if (!win || !str) return ERR;
    int x = win->curx, count = 0;
    while (x < win->maxx && (n < 0 || count < n)) {
        Cell *c = ncp_win_at(win, win->cury, x);
        if (c->cp == 0) break;
        uint32_t cp = c->cp;
        if (cp < 0x80) {
            str[count++] = (char)cp;
        } else if (cp < 0x800) {
            if (n >= 0 && count + 2 > n) break;
            str[count++] = (char)(0xC0 | (cp >> 6));
            str[count++] = (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            if (n >= 0 && count + 3 > n) break;
            str[count++] = (char)(0xE0 | (cp >> 12));
            str[count++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            str[count++] = (char)(0x80 | (cp & 0x3F));
        } else {
            if (n >= 0 && count + 4 > n) break;
            str[count++] = (char)(0xF0 | (cp >> 18));
            str[count++] = (char)(0x80 | ((cp >> 12) & 0x3F));
            str[count++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            str[count++] = (char)(0x80 | (cp & 0x3F));
        }
        if (c->width == CELL_WIDE_LEAD) {
            if (x + 1 >= win->maxx) break;
            x += 2;
        } else x++;
    }
    str[count] = 0;
    return OK;
}
int winstr(WINDOW *win, char *str) { return winnstr(win, str, -1); }
int instr(char *str) { return winstr(stdscr, str); }
int innstr(char *str, int n) { return winnstr(stdscr, str, n); }
int mvinstr(int y, int x, char *str) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winstr(stdscr, str);
}
int mvinnstr(int y, int x, char *str, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winnstr(stdscr, str, n);
}
int mvwinstr(WINDOW *win, int y, int x, char *str) {
    if (wmove(win, y, x) != OK) return ERR;
    return winstr(win, str);
}
int mvwinnstr(WINDOW *win, int y, int x, char *str, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return winnstr(win, str, n);
}

/* ------------------------------------------------------------------ */
/* chgat                                                              */
/* ------------------------------------------------------------------ */
int wchgat(WINDOW *win, int n, attr_t attrs, short pair, const void *opts) {
    if (!win) return ERR;
    (void)opts;
    int y = win->cury, x = win->curx;
    int end = win->maxx;
    if (n > 0 && x + n < end) end = x + n;
    attr_t a = attrs | COLOR_PAIR(pair);
    for (int cx = x; cx < end; cx++) {
        Cell *c = ncp_win_at(win, y, cx);
        if (c->width == CELL_WIDE_LEAD) {
            c->attrs = a; c->color_mode = 0;
            if (cx + 1 < win->maxx) {
                Cell *c2 = ncp_win_at(win, y, cx + 1);
                c2->attrs = a; c2->color_mode = 0;
            }
            cx++;
        } else if (c->width != CELL_WIDE_CONT) {
            c->attrs = a; c->color_mode = 0;
        }
    }
    ncp_win_touch_line(win, y);
    return OK;
}
int chgat(int n, attr_t attrs, short pair, const void *opts) {
    return wchgat(stdscr, n, attrs, pair, opts);
}
int mvchgat(int y, int x, int n, attr_t attrs, short pair, const void *opts) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wchgat(stdscr, n, attrs, pair, opts);
}
int mvwchgat(WINDOW *win, int y, int x, int n, attr_t attrs, short pair,
             const void *opts) {
    if (wmove(win, y, x) != OK) return ERR;
    return wchgat(win, n, attrs, pair, opts);
}

/* ------------------------------------------------------------------ */
/* Lines and borders                                                  */
/* ------------------------------------------------------------------ */
int mvwhline(WINDOW *win, int y, int x, chtype ch, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return whline(win, ch, n);
}
int hline(chtype ch, int n) { return whline(stdscr, ch, n); }
int mvhline(int y, int x, chtype ch, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return whline(stdscr, ch, n);
}
int mvwvline(WINDOW *win, int y, int x, chtype ch, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return wvline(win, ch, n);
}
int vline(chtype ch, int n) { return wvline(stdscr, ch, n); }
int mvvline(int y, int x, chtype ch, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wvline(stdscr, ch, n);
}

int wborder(WINDOW *win, chtype ls, chtype rs, chtype ts, chtype bs,
            chtype tl, chtype tr, chtype bl, chtype br) {
    if (!win) return ERR;
    int my = win->maxy, mx = win->maxx;
    if (my < 2 || mx < 2) return ERR;
    uint32_t L = ls ? (uint32_t)(ls & A_CHARTEXT) : 0x2502;
    uint32_t R = rs ? (uint32_t)(rs & A_CHARTEXT) : 0x2502;
    uint32_t T = ts ? (uint32_t)(ts & A_CHARTEXT) : 0x2500;
    uint32_t B = bs ? (uint32_t)(bs & A_CHARTEXT) : 0x2500;
    uint32_t TLv = tl ? (uint32_t)(tl & A_CHARTEXT) : 0x250C;
    uint32_t TRv = tr ? (uint32_t)(tr & A_CHARTEXT) : 0x2510;
    uint32_t BLv = bl ? (uint32_t)(bl & A_CHARTEXT) : 0x2514;
    uint32_t BRv = br ? (uint32_t)(br & A_CHARTEXT) : 0x2518;
    int sy = win->cury, sx = win->curx;
    wmove(win, 0, 0); waddch(win, TLv);
    wmove(win, 0, mx - 1); waddch(win, TRv);
    wmove(win, my - 1, 0); waddch(win, BLv);
    wmove(win, my - 1, mx - 1); waddch(win, BRv);
    wmove(win, 0, 1); whline(win, T, mx - 2);
    wmove(win, my - 1, 1); whline(win, B, mx - 2);
    for (int i = 1; i < my - 1; i++) {
        wmove(win, i, 0); waddch(win, L);
        wmove(win, i, mx - 1); waddch(win, R);
    }
    wmove(win, sy, sx);
    return OK;
}
int border(chtype ls, chtype rs, chtype ts, chtype bs,
           chtype tl, chtype tr, chtype bl, chtype br) {
    return wborder(stdscr, ls, rs, ts, bs, tl, tr, bl, br);
}

/* ------------------------------------------------------------------ */
/* Attributes (curs_attr)                                             */
/* ------------------------------------------------------------------ */
int attroff(attr_t attrs) { return wattroff(stdscr, attrs); }
int attron(attr_t attrs) { return wattron(stdscr, attrs); }
int attrset(attr_t attrs) { return wattrset(stdscr, attrs); }

int wstandout(WINDOW *win) { return wattron(win, A_STANDOUT); }
int standout(void) { return wstandout(stdscr); }
int wstandend(WINDOW *win) { return wattroff(win, A_STANDOUT); }
int standend(void) { return wstandend(stdscr); }

int wattr_get(WINDOW *win, attr_t *attrs, short *pair, void *opts) {
    if (!win) return ERR;
    (void)opts;
    if (attrs) *attrs = win->attrs & A_ATTRIBUTES;
    if (pair) *pair = (short)PAIR_NUMBER(win->attrs);
    return OK;
}
int attr_get(attr_t *attrs, short *pair, void *opts) {
    return wattr_get(stdscr, attrs, pair, opts);
}

int wattr_on(WINDOW *win, attr_t attrs, void *opts) {
    (void)opts;
    return wattron(win, attrs & (A_ATTRIBUTES | A_COLOR));
}
int attr_on(attr_t attrs, void *opts) {
    return wattr_on(stdscr, attrs, opts);
}

int wattr_off(WINDOW *win, attr_t attrs, void *opts) {
    (void)opts;
    return wattroff(win, attrs & (A_ATTRIBUTES | A_COLOR));
}
int attr_off(attr_t attrs, void *opts) {
    return wattr_off(stdscr, attrs, opts);
}

int wattr_set(WINDOW *win, attr_t attrs, short pair, void *opts) {
    if (!win) return ERR;
    (void)opts;
    win->attrs = (attrs & A_ATTRIBUTES) | COLOR_PAIR(pair);
    return OK;
}
int attr_set(attr_t attrs, short pair, void *opts) {
    return wattr_set(stdscr, attrs, pair, opts);
}

int wcolor_set(WINDOW *win, short pair, void *opts) {
    if (!win) return ERR;
    (void)opts;
    win->attrs = (win->attrs & A_ATTRIBUTES) | COLOR_PAIR(pair);
    win->color_mode = 0;
    return OK;
}
int color_set(short pair, void *opts) { return wcolor_set(stdscr, pair, opts); }

/* ------------------------------------------------------------------ */
/* Backgrounds (curs_bkgd)                                            */
/* ------------------------------------------------------------------ */
void wbkgdset(WINDOW *win, chtype ch) {
    if (!win) return;
    ncp_ch_to_cell(ch, &win->bkgd);
}
void bkgdset(chtype ch) { wbkgdset(stdscr, ch); }

int wbkgd(WINDOW *win, chtype ch) {
    if (!win) return ERR;
    ncp_ch_to_cell(ch, &win->bkgd);
    size_t n = (size_t)win->maxy * (size_t)win->maxx;
    for (size_t i = 0; i < n; i++) *ncp_win_cell_i(win, i) = win->bkgd;
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int bkgd(chtype ch) { return wbkgd(stdscr, ch); }
chtype getbkgd(WINDOW *win) {
    if (!win) return 0;
    return ncp_cell_to_ch(&win->bkgd);
}

/* ------------------------------------------------------------------ */
/* Colors (curs_color)                                                */
/* ------------------------------------------------------------------ */
bool has_colors(void) { return ncp_pairs_initialized ? TRUE : FALSE; }
bool can_change_color(void) { return TRUE; }

int init_color(short color, short r, short g, short b) {
    if (color < 0 || color >= MAX_COLORS) return ERR;
    ncp_color_rgb[color] = rgb((uint8_t)r, (uint8_t)g, (uint8_t)b);
    ncp_color_rgb_valid[color] = 1;
    return OK;
}

int color_content(short color, short *r, short *g, short *b) {
    if (color < 0 || color >= MAX_COLORS || !ncp_color_rgb_valid[color]) return ERR;
    uint32_t c = ncp_color_rgb[color];
    if (r) *r = (short)((c >> 16) & 0xFF);
    if (g) *g = (short)((c >> 8) & 0xFF);
    if (b) *b = (short)(c & 0xFF);
    return OK;
}

int pair_content(short pair, short *fg, short *bg) {
    if (pair < 0 || pair >= MAX_PAIRS) return ERR;
    if (fg) *fg = ncp_pair_fg[pair];
    if (bg) *bg = ncp_pair_bg[pair];
    return OK;
}

int init_extended_pair(int pair, int fg, int bg) {
    return init_pair((short)pair, (short)fg, (short)bg);
}
int init_extended_color(int color, int r, int g, int b) {
    return init_color((short)color, (short)r, (short)g, (short)b);
}
int extended_color_content(int color, int *r, int *g, int *b) {
    short rr, gg, bb;
    if (color_content((short)color, &rr, &gg, &bb) != OK) return ERR;
    if (r) *r = rr;
    if (g) *g = gg;
    if (b) *b = bb;
    return OK;
}
int extended_pair_content(int pair, int *fg, int *bg) {
    short f, b;
    if (pair_content((short)pair, &f, &b) != OK) return ERR;
    if (fg) *fg = f;
    if (bg) *bg = b;
    return OK;
}

static short ncp_s_pair_used[MAX_PAIRS];

void reset_color_pairs(void) {
    ncp_pair_defaults();
    for (int i = 0; i < MAX_PAIRS; i++) ncp_s_pair_used[i] = 0;
}

static int ncp_s_use_default = 0;
static short ncp_s_def_fg = COLOR_WHITE;
static short ncp_s_def_bg = COLOR_BLACK;

int use_default_colors(void) {
    ncp_s_use_default = 1;
    ncp_s_def_fg = -1;
    ncp_s_def_bg = -1;
    return OK;
}
int assume_default_colors(int fg, int bg) {
    ncp_s_def_fg = (short)fg;
    ncp_s_def_bg = (short)bg;
    ncp_s_use_default = 1;
    return OK;
}

int find_pair(int fg, int bg) {
    for (int i = 1; i < MAX_PAIRS; i++)
        if (ncp_s_pair_used[i] && ncp_pair_fg[i] == fg && ncp_pair_bg[i] == bg)
            return i;
    return -1;
}
int alloc_pair(int fg, int bg) {
    int found = find_pair(fg, bg);
    if (found > 0) return found;
    for (int i = 1; i < MAX_PAIRS; i++)
        if (!ncp_s_pair_used[i]) {
            ncp_pair_fg[i] = (short)fg;
            ncp_pair_bg[i] = (short)bg;
            ncp_s_pair_used[i] = 1;
            return i;
        }
    return -1;
}
int free_pair(int pair) {
    if (pair <= 0 || pair >= MAX_PAIRS) return ERR;
    ncp_s_pair_used[pair] = 0;
    return OK;
}

/* ------------------------------------------------------------------ */
/* Input options & key handling                                        */
/* ------------------------------------------------------------------ */
int ungetch(int ch) {
    if (ncp_s_unget_count >= 64) return ERR;
    ncp_s_unget_stack[ncp_s_unget_count++] = ch;
    return OK;
}

int has_key(int ch) {
    return (ch >= KEY_MIN && ch <= KEY_MAX) ? 1 : 0;
}

int flushinp(void) {
    ncp_ilen = 0; ipos = 0;
    ncp_s_unget_count = 0;
    return OK;
}

int halfdelay(int tenths) {
    if (tenths < 1 || tenths > 255) return ERR;
    ncp_input_delay = tenths * 100;
    ncp_input_nodelay = 0;
    if (stdscr) stdscr->delay_ms = ncp_input_delay;
    return OK;
}

int notimeout(WINDOW *win, bool bf) {
    if (!win) return ERR;
    if (bf) win->flags |= WIN_NOTIMEOUT; else win->flags &= ~WIN_NOTIMEOUT;
    return OK;
}

int typeahead(int fd) { (void)fd; return OK; }
void qiflush(void) { }
void noqiflush(void) { }
int intrflush(WINDOW *win, bool bf) { (void)win; (void)bf; return OK; }
int meta(WINDOW *win, bool bf) { (void)win; (void)bf; return OK; }

int nl(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return ERR;
    t.c_iflag |= ICRNL;
    t.c_oflag |= ONLCR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &t);
}
int nonl(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return ERR;
    t.c_iflag &= ~ICRNL;
    t.c_oflag &= ~ONLCR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &t);
}
int noraw(void) { return cbreak(); }
int nocbreak(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return ERR;
    t.c_lflag |= ICANON | ECHO;
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    return tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

int is_raw(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return FALSE;
    return !(t.c_lflag & ICANON) && !(t.c_lflag & ECHO);
}
int is_cbreak(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return FALSE;
    return !(t.c_lflag & ICANON);
}
int is_echo(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return FALSE;
    return (t.c_lflag & ECHO) != 0;
}
int is_nl(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return TRUE;
    return (t.c_iflag & ICRNL) != 0;
}

/* define_key / key_defined / keyok / keybound (minimal mapping table) */
#define MAX_DEFKEYS 64
static struct { const char *seq; int code; } ncp_s_defkeys[MAX_DEFKEYS];
static int ncp_s_ndefkeys = 0;

int define_key(const char *definition, int keycode) {
    if (!definition) return ERR;
    if (ncp_s_ndefkeys >= MAX_DEFKEYS) return ERR;
    ncp_s_defkeys[ncp_s_ndefkeys].seq = definition;
    ncp_s_defkeys[ncp_s_ndefkeys].code = keycode;
    ncp_s_ndefkeys++;
    return OK;
}
int key_defined(const char *definition) {
    for (int i = 0; i < ncp_s_ndefkeys; i++)
        if (strcmp(ncp_s_defkeys[i].seq, definition) == 0) return ncp_s_defkeys[i].code;
    return -1;
}
int keyok(int keycode, bool enable) { (void)keycode; (void)enable; return OK; }
char *keybound(int keycode, int count) {
    (void)keycode; (void)count;
    return NULL;
}

/* ------------------------------------------------------------------ */
/* String input (getstr / scanw)                                      */
/* ------------------------------------------------------------------ */
int wgetnstr(WINDOW *win, char *str, int n) {
    if (!win || !str) return ERR;
    int count = 0;
    while (1) {
        int c = wgetch(win);
        if (c == ERR) break;
        if (c == '\n' || c == KEY_ENTER) { str[count] = 0; return OK; }
        if (c == KEY_BACKSPACE || c == 127) {
            if (count > 0) count--;
            continue;
        }
        if (c == KEY_LEFT) { if (count > 0) count--; continue; }
        if (c == KEY_RIGHT || c == KEY_HOME || c == KEY_END) continue;
        if (c >= 32 && c < 0x7f) {
            if (n >= 0 && count >= n) continue;
            str[count++] = (char)c;
        }
    }
    str[count] = 0;
    return ERR;
}
int wgetstr(WINDOW *win, char *str) { return wgetnstr(win, str, -1); }
int getstr(char *str) { return wgetstr(stdscr, str); }
int getnstr(char *str, int n) { return wgetnstr(stdscr, str, n); }
int mvgetstr(int y, int x, char *str) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wgetstr(stdscr, str);
}
int mvgetnstr(int y, int x, char *str, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wgetnstr(stdscr, str, n);
}
int mvwgetstr(WINDOW *win, int y, int x, char *str) {
    if (wmove(win, y, x) != OK) return ERR;
    return wgetstr(win, str);
}
int mvwgetnstr(WINDOW *win, int y, int x, char *str, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return wgetnstr(win, str, n);
}

int vwscanw(WINDOW *win, const char *fmt, va_list ap) {
    char ncp_buf[1024];
    if (wgetstr(win, ncp_buf) != OK) return ERR;
    return vsscanf(ncp_buf, fmt, ap);
}
int vw_scanw(WINDOW *win, const char *fmt, va_list ap) {
    return vwscanw(win, fmt, ap);
}
int wscanw(WINDOW *win, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vwscanw(win, fmt, ap);
    va_end(ap);
    return r;
}
int scanw(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vwscanw(stdscr, fmt, ap);
    va_end(ap);
    return r;
}
int mvscanw(int y, int x, const char *fmt, ...) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    va_list ap; va_start(ap, fmt);
    int r = vwscanw(stdscr, fmt, ap);
    va_end(ap);
    return r;
}
int mvwscanw(WINDOW *win, int y, int x, const char *fmt, ...) {
    if (wmove(win, y, x) != OK) return ERR;
    va_list ap; va_start(ap, fmt);
    int r = vwscanw(win, fmt, ap);
    va_end(ap);
    return r;
}

/* ------------------------------------------------------------------ */
/* Mouse helpers                                                       */
/* ------------------------------------------------------------------ */
bool has_mouse(void) { return ncp_mouse_mask != 0; }
int ungetmouse(MEVENT *event) {
    if (!event) return ERR;
    ncp_last_mouse = *event;
    ncp_have_mouse = 1;
    return OK;
}
int mouseinterval(int erval) { (void)erval; return 0; }
bool wenclose(const WINDOW *win, int y, int x) {
    if (!win) return FALSE;
    return y >= win->begy && y < win->begy + win->maxy &&
           x >= win->begx && x < win->begx + win->maxx;
}
bool wmouse_trafo(const WINDOW *win, int *pY, int *pX, bool to_screen) {
    if (!win || !pY || !pX) return FALSE;
    if (to_screen) { *pY += win->begy; *pX += win->begx; }
    else { *pY -= win->begy; *pX -= win->begx; }
    return TRUE;
}
bool mouse_trafo(int *pY, int *pX, bool to_screen) {
    return wmouse_trafo(stdscr, pY, pX, to_screen);
}

/* ------------------------------------------------------------------ */
/* keyname / unctrl                                                    */
/* ------------------------------------------------------------------ */
const char *keyname(int c) {
    switch (c) {
    case KEY_UP: return "KEY_UP";
    case KEY_DOWN: return "KEY_DOWN";
    case KEY_LEFT: return "KEY_LEFT";
    case KEY_RIGHT: return "KEY_RIGHT";
    case KEY_HOME: return "KEY_HOME";
    case KEY_END: return "KEY_END";
    case KEY_PPAGE: return "KEY_PPAGE";
    case KEY_NPAGE: return "KEY_NPAGE";
    case KEY_DC: return "KEY_DC";
    case KEY_IC: return "KEY_IC";
    case KEY_BACKSPACE: return "KEY_BACKSPACE";
    case KEY_ENTER: return "KEY_ENTER";
    case KEY_ESC: return "KEY_ESC";
    case KEY_RESIZE: return "KEY_RESIZE";
    case KEY_MOUSE: return "KEY_MOUSE";
    case KEY_BTAB: return "KEY_BTAB";
    case ' ': return "space";
    }
    if (c >= KEY_F0 && c <= KEY_F0 + 63) {
        static char ncp_fbuf[16];
        snprintf(ncp_fbuf, sizeof ncp_fbuf, "KEY_F(%d)", c - KEY_F0);
        return ncp_fbuf;
    }
    static char ncp_buf[16];
    snprintf(ncp_buf, sizeof ncp_buf, "%d", c);
    return ncp_buf;
}

const char *unctrl(chtype c) {
    static char ncp_buf[16];
    uint32_t cp = (uint32_t)(c & A_CHARTEXT);
    if (cp == 0) return "^@";
    if (cp == 127) return "^?";
    if (cp < 32) {
        ncp_buf[0] = '^';
        ncp_buf[1] = (char)(64 + cp);
        ncp_buf[2] = 0;
        return ncp_buf;
    }
    if (cp < 128) {
        ncp_buf[0] = (char)cp;
        ncp_buf[1] = 0;
        return ncp_buf;
    }
    snprintf(ncp_buf, sizeof ncp_buf, "\\u%04x", cp);
    return ncp_buf;
}

/* ------------------------------------------------------------------ */
/* Terminal & miscellaneous (curs_kernel, curs_util, curs_beep)        */
/* ------------------------------------------------------------------ */
bool isendwin(void) { return ncp_started ? FALSE : TRUE; }

int napms(int ms) {
    if (ms <= 0) return OK;
    struct timespec r = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&r, NULL);
    return OK;
}
int delay_output(int ms) { return napms(ms); }

static struct termios ncp_s_saved_tio;
static int ncp_s_saved_valid = 0;
int savetty(void) {
    if (tcgetattr(STDIN_FILENO, &ncp_s_saved_tio)) return ERR;
    ncp_s_saved_valid = 1;
    return OK;
}
int resetty(void) {
    if (!ncp_s_saved_valid) return ERR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &ncp_s_saved_tio);
}

static struct termios s_prog_tio, ncp_s_shell_tio;
static int ncp_s_prog_valid = 0, s_shell_valid = 0;
int def_prog_mode(void) {
    if (tcgetattr(STDIN_FILENO, &s_prog_tio)) return ERR;
    ncp_s_prog_valid = 1;
    return OK;
}
int def_shell_mode(void) {
    if (tcgetattr(STDIN_FILENO, &ncp_s_shell_tio)) return ERR;
    s_shell_valid = 1;
    return OK;
}
int reset_prog_mode(void) {
    if (!ncp_s_prog_valid) return ERR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &s_prog_tio);
}
int reset_shell_mode(void) {
    if (!s_shell_valid) return ERR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &ncp_s_shell_tio);
}

const char *curses_version(void) { return "ncurses++ 6.5 (termui)"; }
void use_env(bool f) { (void)f; }
void use_tioctl(bool f) { (void)f; }
void filter(void) { }
void nofilter(void) { }

int beep(void) {
    ncp_flush_out();
    ncp_ob_puts("\x07");
    ncp_flush_out();
    return OK;
}
int flash(void) { return tui_flash(); }

int baudrate(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return 0;
    speed_t sp = cfgetospeed(&t);
    switch (sp) {
    case B9600: return 9600;
    case B19200: return 19200;
    case B38400: return 38400;
    case B57600: return 57600;
    case B115200: return 115200;
    default: return (int)sp;
    }
}
char erasechar(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return '\b';
    return t.c_cc[VERASE];
}
char killchar(void) {
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t)) return 0;
    return t.c_cc[VKILL];
}
bool has_ic(void) { return FALSE; }
bool has_il(void) { return FALSE; }
char *longname(void) { static char s[] = "ncurses++ (xterm)"; return s; }
char *termname(void) { static char s[] = "xterm-256color"; return s; }
chtype termattrs(void) {
    return A_BOLD | A_DIM | A_ITALIC | A_UNDERLINE | A_REVERSE |
           A_BLINK | A_STANDOUT | A_ALTCHARSET | A_INVIS | A_COLOR;
}
attr_t term_attrs(void) { return (attr_t)termattrs(); }

int ripoffline(int line, int (*init)(WINDOW *, int)) {
    if (!init) return ERR;
    WINDOW *w = (line < 0) ? newwin(1, COLS, LINES - 1, 0)
                           : newwin(1, COLS, 0, 0);
    if (!w) return ERR;
    init(w, COLS);
    delwin(w);
    return OK;
}

SCREEN *newterm(const char *type, FILE *outf, FILE *inf) {
    (void)type; (void)outf; (void)inf;
    if (!ncp_started) initscr();
    return (SCREEN *)1;
}
SCREEN *set_term(SCREEN *new_screen) {
    (void)new_screen;
    return (SCREEN *)1;
}
void delscreen(SCREEN *sp) { (void)sp; }

int resize_term(int lines, int columns) {
    if (lines <= 0) lines = LINES;
    if (columns <= 0) columns = COLS;
    if (lines == LINES && columns == COLS) return OK;
    return ncp_resize_grid(lines, columns);
}
int resizeterm(int lines, int columns) { return resize_term(lines, columns); }
bool is_term_resized(int lines, int columns) {
    return (lines != LINES || columns != COLS);
}

int set_tabsize(int cols) {
    if (cols <= 0) return ERR;
    TABSIZE = cols;
    return OK;
}
int set_escdelay(int ms) { ESCDELAY = ms; return OK; }
int get_escdelay(void) { return ESCDELAY; }

int use_extended_names(bool enable) { (void)enable; return OK; }
int use_legacy_coding(int level) { (void)level; return OK; }

int use_window(WINDOW *win, NCURSES_WINDOW_CB func, void *data) {
    if (!win || !func) return ERR;
    return func(win, data);
}
int use_screen(SCREEN *scr, NCURSES_SCREEN_CB func, void *data) {
    (void)scr;
    if (!func) return ERR;
    return func(NULL, data);
}

int mcprint(char *data, int len) { (void)data; (void)len; return ERR; }

/* ------------------------------------------------------------------ */
/* Wide-character interfaces (ncursesw)                               */
/* ------------------------------------------------------------------ */
static chtype ncp_cchar_to_ch(const cchar_t *cc) {
    if (!cc || !cc->chars[0]) return 0;
    return ((chtype)cc->chars[0]) |
           ((chtype)(cc->attr & (A_ATTRIBUTES | A_COLOR)));
}

int setcchar(cchar_t *wcval, const wchar_t *wch, attr_t attrs, short pair,
             const void *opts) {
    if (!wcval || !wch) return ERR;
    (void)opts;
    memset(wcval, 0, sizeof *wcval);
    wcval->attr = (attrs & A_ATTRIBUTES) | COLOR_PAIR(pair);
    for (int i = 0; i < CCHARW_MAX && wch[i]; i++) wcval->chars[i] = wch[i];
    if (!wcval->chars[0]) wcval->chars[0] = L' ';
    return OK;
}
int getcchar(const cchar_t *wcval, wchar_t *wch, attr_t *attrs, short *pair,
             void *opts) {
    if (!wcval) return ERR;
    (void)opts;
    if (wch)
        for (int i = 0; i < CCHARW_MAX; i++) wch[i] = wcval->chars[i];
    if (attrs) *attrs = wcval->attr & A_ATTRIBUTES;
    if (pair) *pair = (short)PAIR_NUMBER(wcval->attr);
    return OK;
}

int wadd_wch(WINDOW *win, const cchar_t *wch) {
    if (!win || !wch) return ERR;
    return waddch(win, ncp_cchar_to_ch(wch));
}
int add_wch(const cchar_t *wch) { return wadd_wch(stdscr, wch); }
int mvadd_wch(int y, int x, const cchar_t *wch) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wadd_wch(stdscr, wch);
}
int mvwadd_wch(WINDOW *win, int y, int x, const cchar_t *wch) {
    if (wmove(win, y, x) != OK) return ERR;
    return wadd_wch(win, wch);
}

int wecho_wchar(WINDOW *win, const cchar_t *wch) {
    if (wadd_wch(win, wch) != OK) return ERR;
    return wrefresh(win);
}
int echo_wchar(const cchar_t *wch) { return wecho_wchar(stdscr, wch); }

int wadd_wchnstr(WINDOW *win, const cchar_t *wchstr, int n) {
    if (!win || !wchstr) return ERR;
    int count = 0;
    while (wchstr[count].chars[0]) {
        if (n >= 0 && count >= n) break;
        if (wadd_wch(win, &wchstr[count]) != OK) break;
        count++;
    }
    return OK;
}
int add_wchnstr(const cchar_t *wchstr, int n) { return wadd_wchnstr(stdscr, wchstr, n); }
int wadd_wchstr(WINDOW *win, const cchar_t *wchstr) {
    return wadd_wchnstr(win, wchstr, -1);
}
int add_wchstr(const cchar_t *wchstr) { return wadd_wchstr(stdscr, wchstr); }
int mvadd_wchnstr(int y, int x, const cchar_t *wchstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wadd_wchnstr(stdscr, wchstr, n);
}
int mvadd_wchstr(int y, int x, const cchar_t *wchstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wadd_wchstr(stdscr, wchstr);
}
int mvwadd_wchnstr(WINDOW *win, int y, int x, const cchar_t *wchstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return wadd_wchnstr(win, wchstr, n);
}
int mvwadd_wchstr(WINDOW *win, int y, int x, const cchar_t *wchstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return wadd_wchstr(win, wchstr);
}

int waddnwstr(WINDOW *win, const wchar_t *wstr, int n) {
    if (!win || !wstr) return ERR;
    int count = 0;
    while (*wstr && (n < 0 || count < n)) {
        if (waddch(win, (chtype)*wstr) != OK) break;
        wstr++; count++;
    }
    return OK;
}
int waddwstr(WINDOW *win, const wchar_t *wstr) { return waddnwstr(win, wstr, -1); }
int addwstr(const wchar_t *wstr) { return waddwstr(stdscr, wstr); }
int addnwstr(const wchar_t *wstr, int n) { return waddnwstr(stdscr, wstr, n); }
int mvaddwstr(int y, int x, const wchar_t *wstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddwstr(stdscr, wstr);
}
int mvaddnwstr(int y, int x, const wchar_t *wstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return waddnwstr(stdscr, wstr, n);
}
int mvwaddwstr(WINDOW *win, int y, int x, const wchar_t *wstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddwstr(win, wstr);
}
int mvwaddnwstr(WINDOW *win, int y, int x, const wchar_t *wstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddnwstr(win, wstr, n);
}

int wins_wch(WINDOW *win, const cchar_t *wch) {
    if (!win || !wch) return ERR;
    return winsch(win, ncp_cchar_to_ch(wch));
}
int ins_wch(const cchar_t *wch) { return wins_wch(stdscr, wch); }
int mvins_wch(int y, int x, const cchar_t *wch) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wins_wch(stdscr, wch);
}
int mvwins_wch(WINDOW *win, int y, int x, const cchar_t *wch) {
    if (wmove(win, y, x) != OK) return ERR;
    return wins_wch(win, wch);
}

int wins_nwstr(WINDOW *win, const wchar_t *wstr, int n) {
    if (!win || !wstr) return ERR;
    int count = 0;
    while (*wstr && (n < 0 || count < n)) {
        if (winsch(win, (chtype)*wstr) != OK) break;
        wstr++; count++;
    }
    return OK;
}
int wins_wstr(WINDOW *win, const wchar_t *wstr) { return wins_nwstr(win, wstr, -1); }
int ins_wstr(const wchar_t *wstr) { return wins_wstr(stdscr, wstr); }
int ins_nwstr(const wchar_t *wstr, int n) { return wins_nwstr(stdscr, wstr, n); }
int mvins_wstr(int y, int x, const wchar_t *wstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wins_wstr(stdscr, wstr);
}
int mvins_nwstr(int y, int x, const wchar_t *wstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wins_nwstr(stdscr, wstr, n);
}
int mvwins_wstr(WINDOW *win, int y, int x, const wchar_t *wstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return wins_wstr(win, wstr);
}
int mvwins_nwstr(WINDOW *win, int y, int x, const wchar_t *wstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return wins_nwstr(win, wstr, n);
}

int win_wch(WINDOW *win, cchar_t *wcval) {
    if (!win || !wcval) return ERR;
    Cell *c = ncp_win_at(win, win->cury, win->curx);
    memset(wcval, 0, sizeof *wcval);
    wcval->attr = c->attrs & (A_ATTRIBUTES | A_COLOR);
    wcval->chars[0] = (wchar_t)c->cp;
    if (!wcval->chars[0]) wcval->chars[0] = L' ';
    return OK;
}
int in_wch(cchar_t *wcval) { return win_wch(stdscr, wcval); }
int mvin_wch(int y, int x, cchar_t *wcval) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return win_wch(stdscr, wcval);
}
int mvwin_wch(WINDOW *win, int y, int x, cchar_t *wcval) {
    if (wmove(win, y, x) != OK) return ERR;
    return win_wch(win, wcval);
}

int win_wchnstr(WINDOW *win, cchar_t *wchstr, int n) {
    if (!win || !wchstr) return ERR;
    int x = win->curx, count = 0;
    while (x < win->maxx && (n < 0 || count < n)) {
        Cell *c = ncp_win_at(win, win->cury, x);
        if (c->cp == 0) break;
        memset(&wchstr[count], 0, sizeof wchstr[count]);
        wchstr[count].attr = c->attrs & (A_ATTRIBUTES | A_COLOR);
        wchstr[count].chars[0] = (wchar_t)c->cp;
        count++;
        if (c->width == CELL_WIDE_LEAD) {
            if (x + 1 >= win->maxx) break;
            x += 2;
        } else x++;
    }
    memset(&wchstr[count], 0, sizeof wchstr[count]);
    return OK;
}
int win_wchstr(WINDOW *win, cchar_t *wchstr) { return win_wchnstr(win, wchstr, -1); }
int in_wchstr(cchar_t *wchstr) { return win_wchstr(stdscr, wchstr); }
int in_wchnstr(cchar_t *wchstr, int n) { return win_wchnstr(stdscr, wchstr, n); }
int mvin_wchstr(int y, int x, cchar_t *wchstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return win_wchstr(stdscr, wchstr);
}
int mvin_wchnstr(int y, int x, cchar_t *wchstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return win_wchnstr(stdscr, wchstr, n);
}
int mvwin_wchstr(WINDOW *win, int y, int x, cchar_t *wchstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return win_wchstr(win, wchstr);
}
int mvwin_wchnstr(WINDOW *win, int y, int x, cchar_t *wchstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return win_wchnstr(win, wchstr, n);
}

int winnwstr(WINDOW *win, wchar_t *wstr, int n) {
    if (!win || !wstr) return ERR;
    int x = win->curx, count = 0;
    while (x < win->maxx && (n < 0 || count < n)) {
        Cell *c = ncp_win_at(win, win->cury, x);
        if (c->cp == 0) break;
        wstr[count++] = (wchar_t)c->cp;
        if (c->width == CELL_WIDE_LEAD) {
            if (x + 1 >= win->maxx) break;
            x += 2;
        } else x++;
    }
    wstr[count] = 0;
    return OK;
}
int winwstr(WINDOW *win, wchar_t *wstr) { return winnwstr(win, wstr, -1); }
int inwstr(wchar_t *wstr) { return winwstr(stdscr, wstr); }
int innwstr(wchar_t *wstr, int n) { return winnwstr(stdscr, wstr, n); }
int mvinwstr(int y, int x, wchar_t *wstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winwstr(stdscr, wstr);
}
int mvinnwstr(int y, int x, wchar_t *wstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winnwstr(stdscr, wstr, n);
}
int mvwinwstr(WINDOW *win, int y, int x, wchar_t *wstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return winwstr(win, wstr);
}
int mvwinnwstr(WINDOW *win, int y, int x, wchar_t *wstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return winnwstr(win, wstr, n);
}

int wget_wch(WINDOW *win, wint_t *wch) {
    int c = wgetch(win);
    if (c == ERR) return ERR;
    if (wch) *wch = (wint_t)c;
    return OK;
}
int get_wch(wint_t *wch) { return wget_wch(stdscr, wch); }
int mvget_wch(int y, int x, wint_t *wch) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wget_wch(stdscr, wch);
}
int mvwget_wch(WINDOW *win, int y, int x, wint_t *wch) {
    if (wmove(win, y, x) != OK) return ERR;
    return wget_wch(win, wch);
}
int unget_wch(const wchar_t wch) { return ungetch((int)wch); }

int wgetn_wstr(WINDOW *win, wint_t *wstr, int n) {
    if (!win || !wstr) return ERR;
    int count = 0;
    while (1) {
        int c = wgetch(win);
        if (c == ERR) break;
        if (c == '\n' || c == KEY_ENTER) { wstr[count] = 0; return OK; }
        if (c == KEY_BACKSPACE || c == 127) {
            if (count > 0) count--;
            continue;
        }
        if (c >= 32 && c < 0x7f) {
            if (n >= 0 && count >= n) continue;
            wstr[count++] = (wint_t)c;
        }
    }
    wstr[count] = 0;
    return ERR;
}
int wget_wstr(WINDOW *win, wint_t *wstr) { return wgetn_wstr(win, wstr, -1); }
int get_wstr(wint_t *wstr) { return wget_wstr(stdscr, wstr); }
int getn_wstr(wint_t *wstr, int n) { return wgetn_wstr(stdscr, wstr, n); }
int mvget_wstr(int y, int x, wint_t *wstr) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wget_wstr(stdscr, wstr);
}
int mvgetn_wstr(int y, int x, wint_t *wstr, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wgetn_wstr(stdscr, wstr, n);
}
int mvwget_wstr(WINDOW *win, int y, int x, wint_t *wstr) {
    if (wmove(win, y, x) != OK) return ERR;
    return wget_wstr(win, wstr);
}
int mvwgetn_wstr(WINDOW *win, int y, int x, wint_t *wstr, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return wgetn_wstr(win, wstr, n);
}

int wborder_set(WINDOW *win, const cchar_t *ls, const cchar_t *rs,
                const cchar_t *ts, const cchar_t *bs, const cchar_t *tl,
                const cchar_t *tr, const cchar_t *bl, const cchar_t *br) {
    return wborder(win, ncp_cchar_to_ch(ls), ncp_cchar_to_ch(rs), ncp_cchar_to_ch(ts),
                   ncp_cchar_to_ch(bs), ncp_cchar_to_ch(tl), ncp_cchar_to_ch(tr),
                   ncp_cchar_to_ch(bl), ncp_cchar_to_ch(br));
}
int border_set(const cchar_t *ls, const cchar_t *rs, const cchar_t *ts,
               const cchar_t *bs, const cchar_t *tl, const cchar_t *tr,
               const cchar_t *bl, const cchar_t *br) {
    return wborder_set(stdscr, ls, rs, ts, bs, tl, tr, bl, br);
}
int box_set(WINDOW *win, const cchar_t *verch, const cchar_t *horch) {
    return box(win, ncp_cchar_to_ch(verch), ncp_cchar_to_ch(horch));
}
int whline_set(WINDOW *win, const cchar_t *wch, int n) {
    return whline(win, ncp_cchar_to_ch(wch), n);
}
int hline_set(const cchar_t *wch, int n) { return whline_set(stdscr, wch, n); }
int mvwhline_set(WINDOW *win, int y, int x, const cchar_t *wch, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return whline_set(win, wch, n);
}
int mvhline_set(int y, int x, const cchar_t *wch, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return whline_set(stdscr, wch, n);
}
int wvline_set(WINDOW *win, const cchar_t *wch, int n) {
    return wvline(win, ncp_cchar_to_ch(wch), n);
}
int vline_set(const cchar_t *wch, int n) { return wvline_set(stdscr, wch, n); }
int mvwvline_set(WINDOW *win, int y, int x, const cchar_t *wch, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return wvline_set(win, wch, n);
}
int mvvline_set(int y, int x, const cchar_t *wch, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return wvline_set(stdscr, wch, n);
}

void wbkgrndset(WINDOW *win, const cchar_t *wch) {
    if (!win || !wch) return;
    ncp_ch_to_cell(ncp_cchar_to_ch(wch), &win->bkgd);
}
void bkgrndset(const cchar_t *wch) { wbkgrndset(stdscr, wch); }
int wbkgrnd(WINDOW *win, const cchar_t *wch) {
    if (!win || !wch) return ERR;
    return wbkgd(win, ncp_cchar_to_ch(wch));
}
int bkgrnd(const cchar_t *wch) { return wbkgrnd(stdscr, wch); }
int wgetbkgrnd(WINDOW *win, cchar_t *wch) {
    if (!win || !wch) return ERR;
    memset(wch, 0, sizeof *wch);
    wch->attr = win->bkgd.attrs & (A_ATTRIBUTES | A_COLOR);
    wch->chars[0] = (wchar_t)win->bkgd.cp;
    if (!wch->chars[0]) wch->chars[0] = L' ';
    return OK;
}
int getbkgrnd(cchar_t *wch) { return wgetbkgrnd(stdscr, wch); }

const char *key_name(wchar_t w) { return keyname((int)w); }

wchar_t *wunctrl(cchar_t *c) {
    static wchar_t ncp_buf[8];
    if (!c) { ncp_buf[0] = 0; return ncp_buf; }
    wchar_t w = c->chars[0];
    if (w == 0) { ncp_buf[0] = L'^'; ncp_buf[1] = L'@'; ncp_buf[2] = 0; return ncp_buf; }
    if (w == 127) { ncp_buf[0] = L'^'; ncp_buf[1] = L'?'; ncp_buf[2] = 0; return ncp_buf; }
    if (w < 32) { ncp_buf[0] = L'^'; ncp_buf[1] = 64 + w; ncp_buf[2] = 0; return ncp_buf; }
    ncp_buf[0] = w; ncp_buf[1] = 0;
    return ncp_buf;
}

int erasewchar(wchar_t *ch) {
    if (!ch) return ERR;
    *ch = (wchar_t)erasechar();
    return OK;
}
int killwchar(wchar_t *ch) {
    if (!ch) return ERR;
    *ch = (wchar_t)killchar();
    return OK;
}

/* ------------------------------------------------------------------ */
/* Low-level terminfo / termcap emulation                              */
/* ------------------------------------------------------------------ */
struct TERMINAL {
    char termname[32];
};

static const char *ncp_cap_lookup(const char *cap) {
    static const struct { const char *n; const char *v; } caps[] = {
        { "cup", "\x1b[%i%p1%d;%p2%dH" },
        { "civis", "\x1b[?25l" },
        { "cnorm", "\x1b[?25h" },
        { "smso", "\x1b[7m" },
        { "rmso", "\x1b[27m" },
        { "smul", "\x1b[4m" },
        { "rmul", "\x1b[24m" },
        { "bold", "\x1b[1m" },
        { "rev", "\x1b[7m" },
        { "blink", "\x1b[5m" },
        { "dim", "\x1b[2m" },
        { "clear", "\x1b[2J" },
        { "el", "\x1b[K" },
        { "ed", "\x1b[J" },
        { "home", "\x1b[H" },
        { "cuu1", "\x1b[A" },
        { "cud1", "\x1b[B" },
        { "cuf1", "\x1b[C" },
        { "cub1", "\x1b[D" },
        { "cr", "\r" },
        { "bel", "\a" },
        { "flash", "\x1b[?5h\x1b[?5l" },
        { "sgr0", "\x1b[0m" },
        { "smacs", "\x1b(0" },
        { "rmacs", "\x1b(B" },
    };
    for (size_t i = 0; i < sizeof caps / sizeof caps[0]; i++)
        if (strcmp(caps[i].n, cap) == 0) return caps[i].v;
    return NULL;
}

int setupterm(const char *term, int filedes, int *errret) {
    (void)filedes;
    if (!cur_term) {
        cur_term = calloc(1, sizeof *cur_term);
        if (!cur_term) { if (errret) *errret = -1; return ERR; }
    }
    if (term && *term)
        snprintf(cur_term->termname, sizeof cur_term->termname, "%s", term);
    else
        snprintf(cur_term->termname, sizeof cur_term->termname, "xterm-256color");
    if (errret) *errret = 1;
    return OK;
}
TERMINAL *set_curterm(TERMINAL *nterm) {
    TERMINAL *old = cur_term;
    cur_term = nterm;
    return old;
}
int del_curterm(TERMINAL *oterm) {
    free(oterm);
    if (cur_term == oterm) cur_term = NULL;
    return OK;
}
int restartterm(const char *term, int filedes, int *errret) {
    return setupterm(term, filedes, errret);
}

char *tigetstr(const char *capname) {
    return (char *)ncp_cap_lookup(capname);
}
int tigetnum(const char *capname) {
    if (strcmp(capname, "cols") == 0) return COLS;
    if (strcmp(capname, "lines") == 0) return LINES;
    if (strcmp(capname, "colors") == 0) return COLORS;
    if (strcmp(capname, "pairs") == 0) return COLOR_PAIRS;
    if (strcmp(capname, "it") == 0) return TABSIZE;
    return -1;
}
int tigetflag(const char *capname) { (void)capname; return 0; }

char *tparm(const char *str, ...) {
    static char ncp_out[512];
    va_list ap; va_start(ap, str);
    int q[10] = {0};
    for (int i = 0; i < 9; i++) q[i] = va_arg(ap, int);
    va_end(ap);
    int o = 0, cur = -1;
    for (const char *p = str; *p && o < (int)sizeof ncp_out - 1; p++) {
        if (*p != '%') { ncp_out[o++] = *p; continue; }
        p++;
        if (!*p) break;
        if (*p == '%') { ncp_out[o++] = '%'; continue; }
        if (*p == 'i') continue;
        if (*p == 'p') { p++; if (*p >= '1' && *p <= '9') cur = *p - '1'; continue; }
        if (cur >= 0 && *p == 'd') {
            int l = snprintf(ncp_out + o, sizeof ncp_out - o, "%d", q[cur]);
            if (l > 0) o += l;
            cur = -1; continue;
        }
        if (*p == 'd') {
            int l = snprintf(ncp_out + o, sizeof ncp_out - o, "%d", q[0]);
            if (l > 0) o += l;
            continue;
        }
        if (*p == '{') {
            p++; int val = 0;
            while (*p >= '0' && *p <= '9') { val = val * 10 + (*p - '0'); p++; }
            if (*p == '}') p++;
            if (*p == 'd') {
                int l = snprintf(ncp_out + o, sizeof ncp_out - o, "%d", val);
                if (l > 0) o += l;
            }
            p--; continue;
        }
        ncp_out[o++] = '%'; p--;
    }
    ncp_out[o] = 0;
    return ncp_out;
}
char *tiparm(const char *str, ...) {
    static char ncp_out[512];
    va_list ap; va_start(ap, str);
    int q[10] = {0};
    for (int i = 0; i < 9; i++) q[i] = va_arg(ap, int);
    va_end(ap);
    int o = 0, cur = -1;
    for (const char *p = str; *p && o < (int)sizeof ncp_out - 1; p++) {
        if (*p != '%') { ncp_out[o++] = *p; continue; }
        p++;
        if (!*p) break;
        if (*p == '%') { ncp_out[o++] = '%'; continue; }
        if (*p == 'i') continue;
        if (*p == 'p') { p++; if (*p >= '1' && *p <= '9') cur = *p - '1'; continue; }
        if (cur >= 0 && *p == 'd') {
            int l = snprintf(ncp_out + o, sizeof ncp_out - o, "%d", q[cur]);
            if (l > 0) o += l;
            cur = -1; continue;
        }
        if (*p == 'd') {
            int l = snprintf(ncp_out + o, sizeof ncp_out - o, "%d", q[0]);
            if (l > 0) o += l;
            continue;
        }
        if (*p == '{') {
            p++; int val = 0;
            while (*p >= '0' && *p <= '9') { val = val * 10 + (*p - '0'); p++; }
            if (*p == '}') p++;
            if (*p == 'd') {
                int l = snprintf(ncp_out + o, sizeof ncp_out - o, "%d", val);
                if (l > 0) o += l;
            }
            p--; continue;
        }
        ncp_out[o++] = '%'; p--;
    }
    ncp_out[o] = 0;
    return ncp_out;
}

int tputs(const char *str, int affcnt, int (*putc_fn)(int)) {
    (void)affcnt;
    if (!str || !putc_fn) return ERR;
    for (const char *p = str; *p; p++) putc_fn((unsigned char)*p);
    return OK;
}
int putp(const char *str) {
    if (!str) return ERR;
    ncp_flush_out();
    ncp_ob_puts(str);
    ncp_flush_out();
    return OK;
}

static void ncp_vidcomp(attr_t attrs, short pair, char *ncp_buf, size_t bufsz) {
    int n = snprintf(ncp_buf, bufsz, "\x1b[0");
    if (attrs & A_BOLD) n += snprintf(ncp_buf + n, bufsz - n, ";1");
    if (attrs & A_DIM) n += snprintf(ncp_buf + n, bufsz - n, ";2");
    if (attrs & A_ITALIC) n += snprintf(ncp_buf + n, bufsz - n, ";3");
    if (attrs & A_UNDERLINE) n += snprintf(ncp_buf + n, bufsz - n, ";4");
    if (attrs & A_BLINK) n += snprintf(ncp_buf + n, bufsz - n, ";5");
    if (attrs & A_REVERSE) n += snprintf(ncp_buf + n, bufsz - n, ";7");
    int pr = PAIR_NUMBER((attr_t)(attrs | COLOR_PAIR(pair)));
    int fg = ncp_pair_fg[pr], bg = ncp_pair_bg[pr];
    if (fg <= 7) n += snprintf(ncp_buf + n, bufsz - n, ";%d", 30 + fg);
    else n += snprintf(ncp_buf + n, bufsz - n, ";38;5;%d", fg);
    if (bg <= 7) n += snprintf(ncp_buf + n, bufsz - n, ";%d", 40 + bg);
    else n += snprintf(ncp_buf + n, bufsz - n, ";48;5;%d", bg);
    n += snprintf(ncp_buf + n, bufsz - n, "m");
}

int vidputs(chtype attrs, int (*putc_fn)(int)) {
    char ncp_buf[96];
    ncp_vidcomp(attrs, (short)PAIR_NUMBER(attrs), ncp_buf, sizeof ncp_buf);
    if (putc_fn) for (char *p = ncp_buf; *p; p++) putc_fn((unsigned char)*p);
    return OK;
}
int vidattr(chtype attrs) {
    char ncp_buf[96];
    ncp_vidcomp(attrs, (short)PAIR_NUMBER(attrs), ncp_buf, sizeof ncp_buf);
    ncp_flush_out();
    ncp_ob_puts(ncp_buf);
    ncp_flush_out();
    return OK;
}
int vid_puts(attr_t attrs, short pair, void *opts, int (*putc_fn)(int)) {
    (void)opts;
    char ncp_buf[96];
    ncp_vidcomp(attrs, pair, ncp_buf, sizeof ncp_buf);
    if (putc_fn) for (char *p = ncp_buf; *p; p++) putc_fn((unsigned char)*p);
    return OK;
}
int vid_attr(attr_t attrs, short pair, void *opts) {
    (void)opts;
    char ncp_buf[96];
    ncp_vidcomp(attrs, pair, ncp_buf, sizeof ncp_buf);
    ncp_flush_out();
    ncp_ob_puts(ncp_buf);
    ncp_flush_out();
    return OK;
}

int mvcur(int oldrow, int oldcol, int newrow, int newcol) {
    (void)oldrow; (void)oldcol;
    ncp_flush_out();
    ncp_ob_printf("\x1b[%d;%dH", newrow + 1, newcol + 1);
    ncp_flush_out();
    ncp_last_row = newrow; ncp_last_col = newcol;
    return OK;
}

int tgetent(char *bp, const char *name) {
    if (bp) bp[0] = 0;
    (void)name;
    return 1;
}
int tgetflag(const char *id) { return tigetflag(id); }
int tgetnum(const char *id) { return tigetnum(id); }
char *tgetstr(const char *id, char **area) {
    const char *v = ncp_cap_lookup(id);
    if (!v) return NULL;
    if (area && *area) {
        strcpy(*area, v);
        char *r = *area;
        *area += strlen(v) + 1;
        return r;
    }
    return (char *)v;
}
char *tgoto(const char *cap, int col, int row) {
    static char ncp_buf[64];
    (void)cap;
    snprintf(ncp_buf, sizeof ncp_buf, "\x1b[%d;%dH", row + 1, col + 1);
    return ncp_buf;
}

/* ------------------------------------------------------------------ */
/* Screen / window dump (curs_scr_dump, curs_util)                     */
/* ------------------------------------------------------------------ */
int putwin(WINDOW *win, FILE *filep) {
    if (!win || !filep) return ERR;
    fwrite(&win->begy, sizeof(int), 1, filep);
    fwrite(&win->begx, sizeof(int), 1, filep);
    fwrite(&win->maxy, sizeof(int), 1, filep);
    fwrite(&win->maxx, sizeof(int), 1, filep);
    fwrite(&win->cury, sizeof(int), 1, filep);
    fwrite(&win->curx, sizeof(int), 1, filep);
    size_t n = (size_t)win->maxy * (size_t)win->maxx;
    for (size_t i = 0; i < n; i++) {
        Cell c = *ncp_win_cell_i(win, i);
        if (fwrite(&c, sizeof(Cell), 1, filep) != 1) return ERR;
    }
    return OK;
}
WINDOW *getwin(FILE *filep) {
    if (!filep) return NULL;
    int by, bx, my, mx, cy, cx;
    if (fread(&by, sizeof(int), 1, filep) != 1) return NULL;
    if (fread(&bx, sizeof(int), 1, filep) != 1) return NULL;
    if (fread(&my, sizeof(int), 1, filep) != 1) return NULL;
    if (fread(&mx, sizeof(int), 1, filep) != 1) return NULL;
    if (fread(&cy, sizeof(int), 1, filep) != 1) return NULL;
    if (fread(&cx, sizeof(int), 1, filep) != 1) return NULL;
    if (my <= 0 || mx <= 0) return NULL;
    WINDOW *w = ncp_win_create(my, mx, by, bx, 0, 0);
    if (!w) return NULL;
    w->cury = cy; w->curx = cx;
    for (size_t i = 0; i < (size_t)my * mx; i++) {
        Cell c;
        if (fread(&c, sizeof(Cell), 1, filep) != 1) break;
        *ncp_win_cell_i(w, i) = c;
    }
    return w;
}

int scr_dump(const char *filename) {
    FILE *f = fopen(filename, "wb");
    if (!f) return ERR;
    fwrite(&LINES, sizeof(int), 1, f);
    fwrite(&COLS, sizeof(int), 1, f);
    if (ncp_front)
        fwrite(ncp_front, sizeof(Cell), (size_t)LINES * COLS, f);
    fclose(f);
    return OK;
}
int scr_restore(const char *filename) {
    FILE *f = fopen(filename, "rb");
    if (!f) return ERR;
    int r, c;
    if (fread(&r, sizeof(int), 1, f) != 1) { fclose(f); return ERR; }
    if (fread(&c, sizeof(int), 1, f) != 1) { fclose(f); return ERR; }
    if (r <= 0 || c <= 0) { fclose(f); return ERR; }
    if (r != LINES || c != COLS) {
        if (ncp_resize_grid(r, c) != OK) { fclose(f); return ERR; }
    }
    if (ncp_front && fread(ncp_front, sizeof(Cell), (size_t)LINES * COLS, f) == 1)
        memcpy(ncp_back, ncp_front, sizeof(Cell) * (size_t)LINES * COLS);
    fclose(f);
    return OK;
}
int scr_init(const char *filename) { (void)filename; return OK; }
int scr_set(const char *filename) { return scr_restore(filename); }

/* ------------------------------------------------------------------ */
/* Soft label keys (curs_slk)                                          */
/* ------------------------------------------------------------------ */
#define MAX_SLK 12
static struct { char label[16]; } ncp_s_slk[MAX_SLK];
static int ncp_s_slk_count = 0;

int slk_init(int fmt) {
    if (fmt < 0 || fmt > 3) return ERR;
    ncp_s_slk_count = (fmt == 3) ? 12 : (fmt == 2) ? 8 : 4;
    memset(ncp_s_slk, 0, sizeof ncp_s_slk);
    return OK;
}
int slk_set(int labnum, const char *label, int fmt) {
    if (labnum < 1 || labnum > MAX_SLK || !label) return ERR;
    (void)fmt;
    snprintf(ncp_s_slk[labnum - 1].label, sizeof ncp_s_slk[labnum - 1].label, "%s", label);
    return OK;
}
int slk_wset(int labnum, const wchar_t *label, int fmt) {
    if (labnum < 1 || labnum > MAX_SLK || !label) return ERR;
    (void)fmt;
    wchar_t w = label[0];
    if (w < 128)
        snprintf(ncp_s_slk[labnum - 1].label, sizeof ncp_s_slk[labnum - 1].label,
                 "%c", (char)w);
    else
        snprintf(ncp_s_slk[labnum - 1].label, sizeof ncp_s_slk[labnum - 1].label, "?");
    return OK;
}
char *slk_label(int labnum) {
    if (labnum < 1 || labnum > MAX_SLK) return NULL;
    return ncp_s_slk[labnum - 1].label;
}
int slk_refresh(void) {
    if (!ncp_started) return ERR;
    int y = LINES - 1;
    int cols = (ncp_s_slk_count > 0) ? COLS / ncp_s_slk_count : COLS;
    for (int i = 0; i < ncp_s_slk_count && i < MAX_SLK; i++) {
        wmove(stdscr, y, i * cols);
        wattron(stdscr, A_REVERSE);
        waddstr(stdscr, ncp_s_slk[i].label);
        wattroff(stdscr, A_REVERSE);
    }
    return doupdate();
}
int slk_noutrefresh(void) {
    if (!ncp_started) return ERR;
    int y = LINES - 1;
    int cols = (ncp_s_slk_count > 0) ? COLS / ncp_s_slk_count : COLS;
    for (int i = 0; i < ncp_s_slk_count && i < MAX_SLK; i++) {
        wmove(stdscr, y, i * cols);
        wattron(stdscr, A_REVERSE);
        waddstr(stdscr, ncp_s_slk[i].label);
        wattroff(stdscr, A_REVERSE);
    }
    return wnoutrefresh(stdscr);
}
int slk_clear(void) { memset(ncp_s_slk, 0, sizeof ncp_s_slk); return OK; }
int slk_restore(void) { return OK; }
int slk_touch(void) { return OK; }
int slk_attron(const chtype attrs) { (void)attrs; return OK; }
int slk_attroff(const chtype attrs) { (void)attrs; return OK; }
int slk_attrset(const chtype attrs) { (void)attrs; return OK; }
int slk_attr_on(attr_t attrs, void *opts) { (void)attrs; (void)opts; return OK; }
int slk_attr_off(const attr_t attrs, void *opts) { (void)attrs; (void)opts; return OK; }
int slk_attr_set(const attr_t attrs, short pair, void *opts) {
    (void)attrs; (void)pair; (void)opts; return OK;
}
attr_t slk_attr(void) { return A_NORMAL; }
int slk_color(short pair) { (void)pair; return OK; }
int extended_slk_color(int pair) { (void)pair; return OK; }

/* ------------------------------------------------------------------ */
/* Remaining wrappers / string insertion                              */
/* ------------------------------------------------------------------ */
int winsnstr(WINDOW *win, const char *str, int n) {
    if (!win || !str) return ERR;
    int count = 0;
    const unsigned char *p = (const unsigned char *)str;
    while (*p && (n < 0 || count < n)) {
        unsigned char b = *p;
        uint32_t cp; int need;
        if (b < 0x80) { cp = b; need = 0; }
        else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
        else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
        else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
        else { cp = b; need = 0; }
        p++; int ok = 1;
        for (int i = 0; i < need; i++) {
            if (!*p || (*p & 0xC0) != 0x80) { ok = 0; break; }
            cp = (cp << 6) | (*p & 0x3F); p++;
        }
        if (!ok) return ERR;
        if (winsch(win, (chtype)cp) != OK) break;
        count++;
    }
    return OK;
}
int winsstr(WINDOW *win, const char *str) { return winsnstr(win, str, -1); }
int insstr(const char *str) { return winsstr(stdscr, str); }
int insnstr(const char *str, int n) { return winsnstr(stdscr, str, n); }
int mvinsstr(int y, int x, const char *str) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winsstr(stdscr, str);
}
int mvinsnstr(int y, int x, const char *str, int n) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return winsnstr(stdscr, str, n);
}
int mvwinsstr(WINDOW *win, int y, int x, const char *str) {
    if (wmove(win, y, x) != OK) return ERR;
    return winsstr(win, str);
}
int mvwinsnstr(WINDOW *win, int y, int x, const char *str, int n) {
    if (wmove(win, y, x) != OK) return ERR;
    return winsnstr(win, str, n);
}

int mvgetch(int y, int x) {
    if (wmove(stdscr, y, x) != OK) return ERR;
    return getch();
}
int mvwgetch(WINDOW *win, int y, int x) {
    if (wmove(win, y, x) != OK) return ERR;
    return wgetch(win);
}

int mvwaddch(WINDOW *win, int y, int x, const chtype ch) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddch(win, ch);
}
int mvwaddstr(WINDOW *win, int y, int x, const char *str) {
    if (wmove(win, y, x) != OK) return ERR;
    return waddstr(win, str);
}
int mvwprintw(WINDOW *win, int y, int x, const char *fmt, ...) {
    if (wmove(win, y, x) != OK) return ERR;
    char ncp_buf[8192];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(ncp_buf, sizeof ncp_buf, fmt, ap);
    va_end(ap);
    if (n < 0) return ERR;
    return waddstr(win, ncp_buf);
}

int pecho_wchar(WINDOW *pad, const cchar_t *wch) {
    if (!pad || !wch) return ERR;
    int y = pad->cury, x = pad->curx;
    if (wadd_wch(pad, wch) != OK) return ERR;
    if (ncp_back && y < LINES && x < COLS)
        ncp_back[(size_t)y * COLS + x] = *ncp_win_at(pad, y, x);
    return doupdate();
}

int vwprintw(WINDOW *win, const char *fmt, va_list varglist) {
    char ncp_buf[8192];
    int n = vsnprintf(ncp_buf, sizeof ncp_buf, fmt, varglist);
    if (n < 0) return ERR;
    return waddstr(win, ncp_buf);
}
int vw_printw(WINDOW *win, const char *fmt, va_list varglist) {
    return vwprintw(win, fmt, varglist);
}

/* ---- panel library implementation ---- */

#include <stdlib.h>
static PANEL ncpan_pseudo;              /* stdscr ncpan_pseudo panel (ncpan_bottom)          */
static PANEL *ncpan_deck_top = NULL;    /* topmost panel, NULL = only stdscr     */

static PANEL *ncpan_bottom(void)
{
    ncpan_pseudo.win = stdscr;
    ncpan_pseudo.below = NULL;
    if (ncpan_deck_top == NULL) {
        ncpan_pseudo.above = NULL;
        ncpan_deck_top = &ncpan_pseudo;
    }
    return &ncpan_pseudo;
}

static int ncpan_is_linked(const PANEL *pan)
{
    return pan == &ncpan_pseudo || pan->below != NULL || pan->above != NULL ||
           ncpan_deck_top == pan;
}

/* Compute ncpan_overlap of two windows in screen coordinates. */
static int ncpan_overlap(WINDOW *a, WINDOW *b, int *y0, int *y1, int *x0, int *x1)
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

/* For every line of `src` that is touched inside the ncpan_overlap with `dst`,
 * touch the corresponding line of `dst`. */
static void ncpan_propagate(PANEL *src, PANEL *dst)
{
    int y0, y1, x0, x1, y;
    if (src == dst || !src->win || !dst->win) return;
    if (!ncpan_overlap(src->win, dst->win, &y0, &y1, &x0, &x1)) return;
    for (y = y0; y <= y1; y++) {
        if (is_linetouched(src->win, y - getbegy(src->win)))
            touchline(dst->win, y - getbegy(dst->win), 1);
    }
}

/* Propagate touches of `pan` to all panels of the deck from `start`
 * (NULL = ncpan_bottom) upward. */
static void ncpan_panel_update(PANEL *pan, PANEL *start)
{
    PANEL *p = start ? start : ncpan_bottom();
    for (; p; p = p->above)
        ncpan_propagate(pan, p);
}

static void ncpan_touchpan(PANEL *pan)
{
    if (pan->win) touchwin(pan->win);
}

static void ncpan_unlink_panel(PANEL *pan)
{
    if (pan->above) pan->above->below = pan->below;
    if (pan->below) pan->below->above = pan->above;
    if (ncpan_deck_top == pan) ncpan_deck_top = pan->below;
    pan->above = pan->below = NULL;
}

static void ncpan_hide_linked(PANEL *pan)
{
    if (ncpan_is_linked(pan)) {
        ncpan_touchpan(pan);
        ncpan_panel_update(pan, NULL);
        ncpan_unlink_panel(pan);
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
    ncpan_bottom();
    pan = (PANEL *)calloc(1, sizeof *pan);
    if (!pan) return NULL;
    pan->win = win;
    show_panel(pan);
    return pan;
}

int del_panel(PANEL *pan)
{
    if (!pan || pan == &ncpan_pseudo) return ERR;
    ncpan_bottom();
    ncpan_hide_linked(pan);
    free(pan);
    return OK;
}

int hide_panel(PANEL *pan)
{
    if (!pan || pan == &ncpan_pseudo) return ERR;
    ncpan_bottom();
    if (!ncpan_is_linked(pan)) return ERR;
    ncpan_hide_linked(pan);
    return OK;
}

int panel_hidden(const PANEL *pan)
{
    if (!pan) return ERR;
    ncpan_bottom();
    return ncpan_is_linked(pan) ? FALSE : TRUE;
}

int show_panel(PANEL *pan)
{
    if (!pan || pan == &ncpan_pseudo) return ERR;
    ncpan_bottom();
    if (ncpan_deck_top == pan) return OK;
    ncpan_hide_linked(pan);
    pan->below = ncpan_deck_top;
    pan->above = NULL;
    ncpan_deck_top->above = pan;
    ncpan_deck_top = pan;
    ncpan_touchpan(pan);
    return OK;
}

int top_panel(PANEL *pan)
{
    return show_panel(pan);
}

int bottom_panel(PANEL *pan)
{
    PANEL *b;
    if (!pan || pan == &ncpan_pseudo) return ERR;
    b = ncpan_bottom();
    if (b->above == pan) return OK;
    ncpan_hide_linked(pan);
    pan->below = b;
    pan->above = b->above;
    if (b->above) b->above->below = pan;
    b->above = pan;
    if (ncpan_deck_top == b) ncpan_deck_top = pan;
    ncpan_touchpan(pan);
    return OK;
}

int move_panel(PANEL *pan, int starty, int startx)
{
    int rc;
    if (!pan || pan == &ncpan_pseudo) return ERR;
    ncpan_bottom();
    if (ncpan_is_linked(pan)) {
        ncpan_touchpan(pan);
        ncpan_panel_update(pan, NULL);
    }
    rc = mvwin(pan->win, starty, startx);
    if (rc == OK) touchwin(pan->win);
    return rc;
}

int replace_panel(PANEL *pan, WINDOW *win)
{
    if (!pan || pan == &ncpan_pseudo || !win) return ERR;
    ncpan_bottom();
    if (ncpan_is_linked(pan)) {
        ncpan_touchpan(pan);
        ncpan_panel_update(pan, NULL);
    }
    pan->win = win;
    touchwin(win);
    return OK;
}

PANEL *panel_above(const PANEL *pan)
{
    PANEL *b = ncpan_bottom();
    if (!pan) return b->above;               /* ncpan_bottom-most user panel */
    if (!ncpan_is_linked(pan)) return NULL;
    return pan->above;
}

PANEL *panel_below(const PANEL *pan)
{
    PANEL *b = ncpan_bottom();
    if (!pan) return ncpan_deck_top == b ? NULL : ncpan_deck_top;   /* top panel */
    if (!ncpan_is_linked(pan) || pan->below == b) return NULL;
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
    ncpan_bottom();
    /* Propagate damage upward: anything a lower window changes must be
     * redrawn by the panels covering it. */
    for (p = &ncpan_pseudo; p; p = p->above)
        ncpan_panel_update(p, p->above);
    for (p = &ncpan_pseudo; p; p = p->above)
        if (p->win) wnoutrefresh(p->win);
}

void update_panels_sp(SCREEN *sp)
{
    (void)sp;
    update_panels();
}

/* ---- menu library implementation ---- */

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#define ST_POSTED    0x01
#define ST_IN_DRIVER 0x02

#define ALL_MENU_OPTS (O_ONEVALUE | O_SHOWDESC | O_ROWMAJOR | O_IGNORECASE | \
                       O_SHOWMATCH | O_NONCYCLIC | O_MOUSE_MENU)
#define ALL_ITEM_OPTS (O_SELECTABLE)
#define MAX_SPC_ROWS  3

static char ncmen_default_mark_static[] = "-";

static MENU ncmen_default_menu = {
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
    ncmen_default_mark_static,
    ALL_MENU_OPTS,
    0
};

static ITEM ncmen_default_item = {
    { NULL, 0 }, { NULL, 0 }, NULL, NULL, O_SELECTABLE, 0, 0, 0, FALSE, 0, 0
};

#define NORM_MENU(m) ((m) ? (m) : &ncmen_default_menu)
#define NORM_ITEM(i) ((i) ? (i) : &ncmen_default_item)

/* ------------------------------------------------------------------ */
/* UTF-8 width helpers                                                 */
/* ------------------------------------------------------------------ */
static int ncmen_cp_width(unsigned long c)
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

static int ncmen_u8_width(const char *s, int nbytes)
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
        w += ncmen_cp_width(c);
    }
    return w;
}

/* Printable: no ASCII control characters (UTF-8 bytes allowed). */
static int ncmen_printable_string(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    for (; *p; p++)
        if (*p < 0x80 && !isprint(*p)) return 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Layout                                                               */
/* ------------------------------------------------------------------ */
static void ncmen_call_hook(MENU *m, Menu_Hook h)
{
    if (h) {
        m->status |= ST_IN_DRIVER;
        h(m);
        m->status &= (unsigned short)~ST_IN_DRIVER;
    }
}

static void ncmen_calc_lengths(MENU *m)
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
    m->marklen = (short)(m->mark ? ncmen_u8_width(m->mark, (int)strlen(m->mark)) : 0);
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

static void ncmen_relayout(MENU *m)
{
    int i, n = m->nitems;
    if (n <= 0) {
        m->rows = m->cols = 0;
        m->arows = 0;
        m->toprow = 0;
        m->curitem = NULL;
        ncmen_calc_lengths(m);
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
    ncmen_calc_lengths(m);
}

static ITEM *ncmen_grid_item(const MENU *m, int row, int col)
{
    int idx;
    if (row < 0 || col < 0 || row >= m->rows || col >= m->cols) return NULL;
    idx = (m->opt & O_ROWMAJOR) ? row * m->cols + col : col * m->rows + row;
    return (idx >= 0 && idx < m->nitems) ? m->items[idx] : NULL;
}

static int ncmen_cycles(const MENU *m)
{
    return !(m->opt & O_NONCYCLIC);
}

static ITEM *ncmen_nb_left(const MENU *m, ITEM *it)
{
    int c;
    if (it->x > 0) return ncmen_grid_item(m, it->y, it->x - 1);
    if (!ncmen_cycles(m)) return NULL;
    for (c = m->cols - 1; c >= 0; c--) {
        ITEM *r = ncmen_grid_item(m, it->y, c);
        if (r) return r;
    }
    return NULL;
}

static ITEM *ncmen_nb_right(const MENU *m, ITEM *it)
{
    ITEM *r = ncmen_grid_item(m, it->y, it->x + 1);
    if (r) return r;
    return ncmen_cycles(m) ? ncmen_grid_item(m, it->y, 0) : NULL;
}

static ITEM *ncmen_nb_up(const MENU *m, ITEM *it)
{
    int r;
    if (it->y > 0) return ncmen_grid_item(m, it->y - 1, it->x);
    if (!ncmen_cycles(m)) return NULL;
    for (r = m->rows - 1; r >= 0; r--) {
        ITEM *i = ncmen_grid_item(m, r, it->x);
        if (i) return i;
    }
    return NULL;
}

static ITEM *ncmen_nb_down(const MENU *m, ITEM *it)
{
    ITEM *r = ncmen_grid_item(m, it->y + 1, it->x);
    if (r) return r;
    return ncmen_cycles(m) ? ncmen_grid_item(m, 0, it->x) : NULL;
}

/* Item in `row` closest to column `col` (for scrolling). */
static ITEM *ncmen_row_item(const MENU *m, int row, int col)
{
    for (; col >= 0; col--) {
        ITEM *i = ncmen_grid_item(m, row, col);
        if (i) return i;
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Drawing                                                              */
/* ------------------------------------------------------------------ */
static void ncmen_put_blanks(WINDOW *w, int n, int ch)
{
    while (n-- > 0) waddch(w, (chtype)ch);
}

static int ncmen_is_visible(const MENU *m, const ITEM *it)
{
    return it->y >= m->toprow && it->y < m->toprow + m->arows;
}

static void ncmen_draw_item(MENU *m, ITEM *it)
{
    WINDOW *w = m->sub;
    int y, x, sel, cur, onev;
    chtype a;
    if (!w || !it || !ncmen_is_visible(m, it)) return;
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
            ncmen_put_blanks(w, m->marklen, ' ');
        }
    }
    wattrset(w, a);
    waddnstr(w, it->name.str, it->name.length);
    ncmen_put_blanks(w, m->namelen - it->namewidth, m->pad);
    if (m->desclen > 0) {
        ncmen_put_blanks(w, m->spc_desc, m->pad);
        if (it->description.str)
            waddnstr(w, it->description.str, it->description.length);
        ncmen_put_blanks(w, m->desclen - it->descwidth, ' ');
    }
    wattrset(w, m->back);
}

static void ncmen_show_menu(MENU *m)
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
            if (wmove(w, y + k, 0) != ERR) ncmen_put_blanks(w, m->width, ' ');
        }
        for (c = 0; c < m->cols; c++) {
            ITEM *it = ncmen_grid_item(m, row, c);
            int x = c * (m->itemlen + m->spc_cols);
            if (it) {
                ncmen_draw_item(m, it);
            } else {
                wattrset(w, m->back);
                if (wmove(w, y, x) != ERR) ncmen_put_blanks(w, m->itemlen, ' ');
            }
            if (c + 1 < m->cols) {
                wattrset(w, m->back);
                if (wmove(w, y, x + m->itemlen) != ERR)
                    ncmen_put_blanks(w, m->spc_cols, ' ');
            }
        }
    }
    wattr_set(w, oa, op, NULL);
    if (is_subwin(w)) wsyncup(w);
}

/* Move to new top row / current item, calling the hooks like ncurses. */
static void ncmen_adjust(MENU *m, int top, ITEM *item)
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
        if (ichg) ncmen_call_hook(m, m->itemterm);
        if (mchg) ncmen_call_hook(m, m->menuterm);
        m->curitem = item;
        m->toprow = (short)top;
        if (mchg) {
            ncmen_show_menu(m);
        } else if (ichg) {
            attr_t oa = 0;
            short op = 0;
            wattr_get(m->sub, &oa, &op, NULL);
            ncmen_draw_item(m, old);
            ncmen_draw_item(m, item);
            wattr_set(m->sub, oa, op, NULL);
            if (is_subwin(m->sub)) wsyncup(m->sub);
        }
        if (mchg) ncmen_call_hook(m, m->menuinit);
        if (ichg) ncmen_call_hook(m, m->iteminit);
        pos_menu_cursor(m);
    } else {
        m->curitem = item;
        m->toprow = (short)top;
    }
}

static void ncmen_redraw_one(MENU *m, ITEM *it)
{
    attr_t oa = 0;
    short op = 0;
    if (!(m->status & ST_POSTED)) return;
    wattr_get(m->sub, &oa, &op, NULL);
    ncmen_draw_item(m, it);
    wattr_set(m->sub, oa, op, NULL);
    if (is_subwin(m->sub)) wsyncup(m->sub);
    pos_menu_cursor(m);
}

static void ncmen_redraw_all(MENU *m)
{
    if (m->status & ST_POSTED) {
        ncmen_show_menu(m);
        pos_menu_cursor(m);
    }
}

/* ------------------------------------------------------------------ */
/* Pattern matching                                                     */
/* ------------------------------------------------------------------ */
static int ncmen_name_matches(const MENU *m, const ITEM *it, const char *pat, int len)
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
static ITEM *ncmen_find_match(const MENU *m, const char *pat, int len, int dir)
{
    int n = m->nitems, k, start = m->curitem ? m->curitem->index : 0;
    if (n <= 0) return NULL;
    for (k = (dir == 0 ? 0 : 1); k <= n; k++) {
        int step = dir < 0 ? -k : k;
        int idx = ((start + step) % n + n) % n;
        if (dir == 0 && k == n) break;
        if (ncmen_name_matches(m, m->items[idx], pat, len)) return m->items[idx];
    }
    return NULL;
}

static void ncmen_reset_pattern(MENU *m)
{
    m->pindex = 0;
    if (m->pattern) m->pattern[0] = '\0';
}

static int ncmen_add_pattern_char(MENU *m, int ch, ITEM **item)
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
    found = ncmen_find_match(m, m->pattern, m->pindex + 1, 0);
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
    if (!name || !*name || !ncmen_printable_string(name) ||
        (description && !ncmen_printable_string(description))) {
        errno = E_BAD_ARGUMENT;
        return NULL;
    }
    it = (ITEM *)malloc(sizeof *it);
    if (!it) {
        errno = E_SYSTEM_ERROR;
        return NULL;
    }
    *it = ncmen_default_item;
    it->name.str = name;
    it->name.length = (unsigned short)strlen(name);
    it->namewidth = (short)ncmen_u8_width(name, it->name.length);
    if (description) {
        it->description.str = description;
        it->description.length = (unsigned short)strlen(description);
        it->descwidth = (short)ncmen_u8_width(description, it->description.length);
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
    return item ? item->userptr : ncmen_default_item.userptr;
}

int set_item_opts(ITEM *item, Item_Options opts)
{
    if (opts & ~ALL_ITEM_OPTS) return E_BAD_ARGUMENT;
    if (!item) {
        ncmen_default_item.opt = opts;
        return E_OK;
    }
    if (item->opt != opts) {
        MENU *m = item->imenu;
        item->opt = opts;
        if (!(opts & O_SELECTABLE) && item->value) item->value = FALSE;
        if (m) ncmen_redraw_one(m, item);
    }
    return E_OK;
}

Item_Options item_opts(const ITEM *item)
{
    return item ? item->opt : ncmen_default_item.opt;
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
        ncmen_default_item.value = value ? TRUE : FALSE;
        return E_OK;
    }
    if (!(item->opt & O_SELECTABLE) ||
        (item->imenu && (item->imenu->opt & O_ONEVALUE)))
        return E_REQUEST_DENIED;
    if ((item->value ? 1 : 0) != (value ? 1 : 0)) {
        item->value = value ? TRUE : FALSE;
        if (item->imenu) ncmen_redraw_one(item->imenu, item);
    }
    return E_OK;
}

bool item_value(const ITEM *item)
{
    return item ? item->value : ncmen_default_item.value;
}

bool item_visible(const ITEM *item)
{
    const MENU *m;
    if (!item || !(m = item->imenu) || !(m->status & ST_POSTED)) return FALSE;
    return ncmen_is_visible(m, item) ? TRUE : FALSE;
}

/* ------------------------------------------------------------------ */
/* Menu creation and item connection                                    */
/* ------------------------------------------------------------------ */
static void ncmen_disconnect_items(MENU *m)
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

static int ncmen_connect_items(MENU *m, ITEM **items)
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
    ncmen_reset_pattern(m);
    ncmen_relayout(m);
    return 1;
}

MENU *new_menu(ITEM **items)
{
    MENU *m = (MENU *)malloc(sizeof *m);
    if (!m) {
        errno = E_SYSTEM_ERROR;
        return NULL;
    }
    *m = ncmen_default_menu;
    m->status = 0;
    m->items = NULL;
    m->nitems = 0;
    m->pattern = NULL;
    m->pindex = 0;
    m->win = m->sub = NULL;
    m->mark = NULL;
    if (ncmen_default_menu.mark) {
        m->mark = (char *)malloc(strlen(ncmen_default_menu.mark) + 1);
        if (!m->mark) {
            free(m);
            errno = E_SYSTEM_ERROR;
            return NULL;
        }
        strcpy(m->mark, ncmen_default_menu.mark);
    }
    if (items && *items) {
        if (!ncmen_connect_items(m, items)) {
            free(m->mark);
            free(m);
            errno = E_NOT_CONNECTED;
            return NULL;
        }
    } else {
        ncmen_relayout(m);
    }
    return m;
}

int free_menu(MENU *menu)
{
    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_POSTED) return E_POSTED;
    ncmen_disconnect_items(menu);
    free(menu->pattern);
    free(menu->mark);
    free(menu);
    return E_OK;
}

int set_menu_items(MENU *menu, ITEM **items)
{
    if (!menu || (items && !*items)) return E_BAD_ARGUMENT;
    if (menu->status & ST_POSTED) return E_POSTED;
    ncmen_disconnect_items(menu);
    if (items) {
        if (!ncmen_connect_items(menu, items)) {
            ncmen_relayout(menu);
            return E_CONNECTED;
        }
    } else {
        ncmen_relayout(menu);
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
    ncmen_call_hook(menu, menu->menuinit);
    ncmen_call_hook(menu, menu->iteminit);
    ncmen_show_menu(menu);
    pos_menu_cursor(menu);
    return E_OK;
}

int unpost_menu(MENU *menu)
{
    if (!menu) return E_BAD_ARGUMENT;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    if (!(menu->status & ST_POSTED)) return E_NOT_POSTED;
    ncmen_call_hook(menu, menu->itemterm);
    ncmen_call_hook(menu, menu->menuterm);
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
        x += ncmen_u8_width(menu->pattern, menu->pindex) + menu->marklen - 1;
    wmove(menu->sub, y, x);
    if (menu->sub != menu->win && is_subwin(menu->sub))
        wcursyncup(menu->sub);
    return E_OK;
}

/* ------------------------------------------------------------------ */
/* Driver                                                               */
/* ------------------------------------------------------------------ */
static int ncmen_mouse_request(MENU *m, ITEM **item, int *top)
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
        it = ncmen_grid_item(m, row, col);
        if (!it) return E_REQUEST_DENIED;
        if (ev.bstate & (BUTTON1_CLICKED | BUTTON1_PRESSED |
                         BUTTON1_RELEASED | BUTTON1_DOUBLE_CLICKED |
                         BUTTON1_TRIPLE_CLICKED)) {
            *item = it;
            if (ev.bstate & (BUTTON1_DOUBLE_CLICKED | BUTTON1_TRIPLE_CLICKED)) {
                ncmen_adjust(m, *top, it);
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
            ncmen_reset_pattern(menu);
        switch (c) {
        case REQ_LEFT_ITEM:  { ITEM *n = ncmen_nb_left(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_RIGHT_ITEM: { ITEM *n = ncmen_nb_right(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_UP_ITEM:    { ITEM *n = ncmen_nb_up(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_DOWN_ITEM:  { ITEM *n = ncmen_nb_down(menu, item);
                               if (n) item = n; else rc = E_REQUEST_DENIED; } break;
        case REQ_SCR_ULINE:
            if (top == 0 || item->y == 0) rc = E_REQUEST_DENIED;
            else { top--; item = ncmen_row_item(menu, item->y - 1, item->x); }
            break;
        case REQ_SCR_DLINE:
            if (top + menu->arows >= menu->rows || item->y + 1 >= menu->rows)
                rc = E_REQUEST_DENIED;
            else { top++; item = ncmen_row_item(menu, item->y + 1, item->x); }
            break;
        case REQ_SCR_DPAGE: {
            int rdiff = menu->rows - (menu->arows + top);
            if (rdiff > menu->arows) rdiff = menu->arows;
            if (rdiff <= 0) rc = E_REQUEST_DENIED;
            else {
                int ny = item->y + rdiff;
                if (ny >= menu->rows) ny = menu->rows - 1;
                top += rdiff;
                item = ncmen_row_item(menu, ny, item->x);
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
                item = ncmen_row_item(menu, ny, item->x);
            }
            break;
        }
        case REQ_FIRST_ITEM: item = menu->items[0]; break;
        case REQ_LAST_ITEM:  item = menu->items[menu->nitems - 1]; break;
        case REQ_NEXT_ITEM:
            if (item->index + 1 < menu->nitems) item = menu->items[item->index + 1];
            else if (ncmen_cycles(menu)) item = menu->items[0];
            else rc = E_REQUEST_DENIED;
            break;
        case REQ_PREV_ITEM:
            if (item->index > 0) item = menu->items[item->index - 1];
            else if (ncmen_cycles(menu)) item = menu->items[menu->nitems - 1];
            else rc = E_REQUEST_DENIED;
            break;
        case REQ_TOGGLE_ITEM:
            if (menu->opt & O_ONEVALUE) rc = E_REQUEST_DENIED;
            else if (!(item->opt & O_SELECTABLE)) rc = E_NOT_SELECTABLE;
            else {
                item->value = item->value ? FALSE : TRUE;
                ncmen_redraw_one(menu, item);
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
                ITEM *f = ncmen_find_match(menu, menu->pattern, menu->pindex, dir);
                if (f) item = f; else rc = E_NO_MATCH;
            } else if (dir > 0) {
                if (item->index + 1 < menu->nitems) item = menu->items[item->index + 1];
                else if (ncmen_cycles(menu)) item = menu->items[0];
                else rc = E_REQUEST_DENIED;
            } else {
                if (item->index > 0) item = menu->items[item->index - 1];
                else if (ncmen_cycles(menu)) item = menu->items[menu->nitems - 1];
                else rc = E_REQUEST_DENIED;
            }
            break;
        }
        default:
            rc = E_UNKNOWN_COMMAND;
            break;
        }
    } else if (c >= 0 && c < 256 && isprint(c)) {
        rc = ncmen_add_pattern_char(menu, c, &item);
    } else if (c == KEY_MOUSE) {
        rc = ncmen_mouse_request(menu, &item, &top);
    } else {
        rc = E_UNKNOWN_COMMAND;
    }

    if (rc == E_OK) {
        if (!item) item = menu->curitem;
        ncmen_adjust(menu, top, item);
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
        ncmen_calc_lengths(menu);
    } else {
        ncmen_default_menu.userwin = win;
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
        ncmen_calc_lengths(menu);
    } else {
        ncmen_default_menu.usersub = sub;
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
        ncmen_reset_pattern(menu);
        ncmen_relayout(menu);
    } else {
        if (rows > 0) ncmen_default_menu.frows = (short)rows;
        if (cols > 0) ncmen_default_menu.fcols = (short)cols;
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
        if (!ncmen_printable_string(mark)) return E_BAD_ARGUMENT;
        newlen = ncmen_u8_width(mark, (int)strlen(mark));
        copy = (char *)malloc(strlen(mark) + 1);
        if (!copy) return E_SYSTEM_ERROR;
        strcpy(copy, mark);
    }
    if ((m->status & ST_POSTED) && newlen != m->marklen) {
        free(copy);
        return E_BAD_ARGUMENT;
    }
    if (m->mark != ncmen_default_mark_static) free(m->mark);
    m->mark = copy;
    if (menu) {
        ncmen_calc_lengths(m);
        ncmen_redraw_all(m);
    }
    return E_OK;
}

const char *menu_mark(const MENU *menu)
{
    const MENU *m = NORM_MENU(menu);
    return m->mark ? m->mark : "";
}

static int ncmen_set_attr(MENU *menu, chtype *slot_of_default, int which, chtype attr)
{
    chtype *slot;
    if (attr & ~(A_ATTRIBUTES | A_COLOR)) return E_BAD_ARGUMENT;
    if (!menu) { *slot_of_default = attr; return E_OK; }
    slot = which == 0 ? &menu->fore : which == 1 ? &menu->back : &menu->grey;
    if (*slot != attr) {
        *slot = attr;
        ncmen_redraw_all(menu);
    }
    return E_OK;
}

int set_menu_fore(MENU *menu, chtype attr)
{
    return ncmen_set_attr(menu, &ncmen_default_menu.fore, 0, attr);
}

chtype menu_fore(const MENU *menu)
{
    return NORM_MENU(menu)->fore;
}

int set_menu_back(MENU *menu, chtype attr)
{
    return ncmen_set_attr(menu, &ncmen_default_menu.back, 1, attr);
}

chtype menu_back(const MENU *menu)
{
    return NORM_MENU(menu)->back;
}

int set_menu_grey(MENU *menu, chtype attr)
{
    return ncmen_set_attr(menu, &ncmen_default_menu.grey, 2, attr);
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
    if (menu) ncmen_redraw_all(m);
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
    if (menu) ncmen_calc_lengths(m);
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
        ncmen_default_menu.opt = opts;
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
        ncmen_reset_pattern(menu);
        ncmen_relayout(menu);
    } else if ((old ^ opts) & O_SHOWDESC) {
        if (menu->status & ST_POSTED) {
            /* width changes; keep posted layout consistent */
            menu->opt = old;
            return E_POSTED;
        }
        ncmen_calc_lengths(menu);
    }
    ncmen_redraw_all(menu);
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
        ncmen_reset_pattern(menu);
        ncmen_adjust(menu, menu->toprow, item);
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
        ncmen_reset_pattern(menu);
        ncmen_adjust(menu, row, item);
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
    static char ncmen_empty[] = "";
    if (!menu) return NULL;
    return menu->pattern ? menu->pattern : ncmen_empty;
}

int set_menu_pattern(MENU *menu, const char *p)
{
    ITEM *found;
    int len;
    if (!menu || !p) return E_BAD_ARGUMENT;
    if (!menu->items || menu->nitems <= 0) return E_NOT_CONNECTED;
    if (menu->status & ST_IN_DRIVER) return E_BAD_STATE;
    ncmen_reset_pattern(menu);
    len = (int)strlen(p);
    if (len == 0) {
        ncmen_adjust(menu, menu->toprow, menu->items[0]);
        return E_OK;
    }
    if (!ncmen_printable_string(p)) return E_BAD_ARGUMENT;
    found = ncmen_find_match(menu, p, len, 0);
    if (!found) return E_NO_MATCH;
    memcpy(menu->pattern, p, (size_t)len);   /* fits: len <= name length */
    menu->pattern[len] = '\0';
    menu->pindex = (short)len;
    ncmen_adjust(menu, menu->toprow, found);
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
static const char *const ncmen_request_names[MAX_MENU_COMMAND - MIN_MENU_COMMAND + 1] = {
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
    return ncmen_request_names[request - MIN_MENU_COMMAND];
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
        if (strcmp(ncmen_request_names[i], buf) == 0) return MIN_MENU_COMMAND + i;
    return E_NO_MATCH;
}

/* ---- form library implementation ---- */

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <regex.h>

/* ================================================================== */
/* Internal structures                                                 */
/* ================================================================== */

/* Stored argument for FIELDTYPE (set via set_field_type varargs). */
typedef struct {
    int kind;             /* 1 alpha,2 alnum,3 enum,4 integer,5 numeric,
                              6 regexp,7 ipv4,8 ipv6 */
    int minw, maxw;
    int precision;
    long imin, imax;
    double dmin, dmax;
    const char **enumvals;
    int case_sensitive;
    int must_match;
    char *regexp;
} F_ARG;

struct _FIELD {
    int rows, cols;       /* visible size on screen */
    int frow, fcol;       /* screen origin */
    int nrow, ncol;       /* scroll offset into buffer for display */
    int drows, dcols;     /* dynamic dimensions */
    int maxgrowth;        /* offscreen growth allowance */
    int nbuffers;
    int just;
    attr_t fore, back;
    char pad;
    unsigned opts;
    int status;           /* buffer modified since last set_field_status */
    void *userptr;
    FIELDTYPE *type;
    F_ARG *type_arg;
    char **buf;           /* [nbuffers] */
    int curcol;           /* cursor column (byte offset) inside buffer 0 */
    int index;            /* -1 until attached to a form */
    int page;
    struct _FORM *form;
};

struct _FORM {
    FIELD **field;
    int maxfield;
    int curfield;
    int curpage;
    int npages;
    WINDOW *win, *sub;
    attr_t fore, back;
    char pad;
    unsigned opts;
    int status;
    void *userptr;
    int rows, cols;       /* computed extent (scale_form) */
    int posted;
    int ins_mode;
};

struct _FIELDTYPE { int id; };

static FIELDTYPE ncfor_ft_alpha = {1}, ft_alnum = {2}, ft_enum = {3};
static FIELDTYPE ncfor_ft_integer = {4}, ft_numeric = {5}, ft_regexp = {6};
static FIELDTYPE ncfor_ft_ipv4 = {7}, ft_ipv6 = {8};

FIELDTYPE *TYPE_ALPHA = &ncfor_ft_alpha;
FIELDTYPE *TYPE_ALNUM = &ft_alnum;
FIELDTYPE *TYPE_ENUM = &ft_enum;
FIELDTYPE *TYPE_INTEGER = &ncfor_ft_integer;
FIELDTYPE *TYPE_NUMERIC = &ft_numeric;
FIELDTYPE *TYPE_REGEXP = &ft_regexp;
FIELDTYPE *TYPE_IPV4 = &ncfor_ft_ipv4;
FIELDTYPE *TYPE_IPV6 = &ft_ipv6;

static char *ncfor_xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static int ncfor_strieq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++; b++;
    }
    return *a == *b;
}

/* ================================================================== */
/* Field allocation / free                                             */
/* ================================================================== */

FIELD *new_field(int rows, int cols, int frow, int fcol,
                 int offscreen, int nbuffers) {
    if (rows <= 0 || cols <= 0) return NULL;
    if (offscreen < 0) offscreen = 0;
    if (nbuffers <= 0) nbuffers = 1;
    FIELD *f = calloc(1, sizeof *f);
    if (!f) return NULL;
    f->rows = rows; f->cols = cols;
    f->drows = rows; f->dcols = cols;
    f->frow = frow; f->fcol = fcol;
    f->nrow = f->ncol = 0;
    f->maxgrowth = offscreen;
    f->nbuffers = nbuffers;
    f->just = NO_JUSTIFICATION;
    f->fore = A_NORMAL; f->back = A_NORMAL;
    f->pad = ' ';
    f->opts = O_VISIBLE | O_ACTIVE | O_PUBLIC | O_EDIT |
               O_AUTOSKIP | O_PASSOK | O_STATIC;
    f->status = 0;
    f->index = -1;
    f->page = 0;
    f->buf = calloc((size_t)nbuffers, sizeof(char *));
    if (!f->buf) { free(f); return NULL; }
    for (int i = 0; i < nbuffers; i++) {
        f->buf[i] = calloc(1, 16);
        if (!f->buf[i]) { /* release what we have */ 
            for (int j = 0; j < i; j++) free(f->buf[j]);
            free(f->buf); free(f); return NULL;
        }
        f->buf[i][0] = 0;
    }
    return f;
}

void free_field(FIELD *field) {
    if (!field) return;
    if (field->buf) {
        for (int i = 0; i < field->nbuffers; i++)
            free(field->buf[i]);
        free(field->buf);
    }
    if (field->type_arg) {
        if (field->type_arg->regexp) free(field->type_arg->regexp);
        free(field->type_arg);
    }
    free(field);
}

FIELD *dup_field(FIELD *field, int frow, int fcol) {
    if (!field) return NULL;
    FIELD *f = new_field(field->rows, field->cols, frow, fcol,
                         field->maxgrowth, field->nbuffers);
    if (!f) return NULL;
    f->nrow = field->nrow; f->ncol = field->ncol;
    f->just = field->just;
    f->fore = field->fore; f->back = field->back;
    f->pad = field->pad;
    f->opts = field->opts;
    f->status = field->status;
    f->userptr = field->userptr;
    f->type = field->type;
    if (field->type_arg) {
        f->type_arg = malloc(sizeof(F_ARG));
        if (f->type_arg) {
            *f->type_arg = *field->type_arg;
            if (field->type_arg->regexp) {
                f->type_arg->regexp = ncfor_xstrdup(field->type_arg->regexp);
            }
        }
    }
    for (int i = 0; i < field->nbuffers; i++) {
        free(f->buf[i]);
        f->buf[i] = ncfor_xstrdup(field->buf[i]);
    }
    return f;
}

FIELD *link_field(FIELD *field, int frow, int fcol) {
    /* link_field shares buffers in ncurses; to stay memory-safe we make a
     * deep copy (semantically distinct, but simple and correct). */
    return dup_field(field, frow, fcol);
}

int move_field(FIELD *field, int frow, int fcol) {
    if (!field) return E_BAD_ARGUMENT;
    if (field->form && field->form->posted) return E_POSTED;
    field->frow = frow;
    field->fcol = fcol;
    return E_OK;
}

/* ================================================================== */
/* Field types                                                         */
/* ================================================================== */

int set_field_type(FIELD *field, FIELDTYPE *type, ...) {
    if (!field || !type) return E_BAD_ARGUMENT;
    F_ARG *a = calloc(1, sizeof(F_ARG));
    if (!a) return E_SYSTEM_ERROR;
    va_list ap;
    va_start(ap, type);
    switch (type->id) {
    case 1: case 2:
        a->kind = type->id;
        a->minw = va_arg(ap, int);
        a->maxw = va_arg(ap, int);
        break;
    case 4:
        a->kind = 4;
        a->precision = va_arg(ap, int);
        a->imin = va_arg(ap, long);
        a->imax = va_arg(ap, long);
        break;
    case 5:
        a->kind = 5;
        a->precision = va_arg(ap, int);
        a->dmin = va_arg(ap, double);
        a->dmax = va_arg(ap, double);
        break;
    case 3:
        a->kind = 3;
        a->enumvals = va_arg(ap, const char **);
        a->case_sensitive = va_arg(ap, int);
        a->must_match = va_arg(ap, int);
        break;
    case 6:
        a->kind = 6;
        a->regexp = ncfor_xstrdup(va_arg(ap, const char *));
        break;
    case 7: a->kind = 7; break;
    case 8: a->kind = 8; break;
    default:
        va_end(ap);
        free(a);
        return E_BAD_ARGUMENT;
    }
    va_end(ap);
    if (field->type_arg) {
        if (field->type_arg->regexp) free(field->type_arg->regexp);
        free(field->type_arg);
    }
    field->type = type;
    field->type_arg = a;
    return E_OK;
}

FIELDTYPE *field_type(FIELD *field) {
    return field ? field->type : NULL;
}

void *field_arg(FIELD *field) {
    return field ? (void *)field->type_arg : NULL;
}

static int ncfor_field_matches_enum(const FIELD *f, const char *s, int *which) {
    F_ARG *a = f->type_arg;
    if (!a || a->kind != 3 || !a->enumvals) return 0;
    for (int i = 0; a->enumvals[i]; i++) {
        int eq = a->case_sensitive
                ? strcmp(s, a->enumvals[i]) == 0
                : ncfor_strieq(s, a->enumvals[i]);
        if (eq) { if (which) *which = i; return 1; }
    }
    return 0;
}

static int ncfor_validate_field(const FIELD *f) {
    if (!f || !f->type || !f->type_arg) return 1;
    F_ARG *a = f->type_arg;
    const char *s = f->buf[0];
    if (a->kind == 1 || a->kind == 2) {
        int n = 0;
        for (const char *p = s; *p; p++) {
            int ok = (a->kind == 1) ? isalpha((unsigned char)*p)
                                     : isalnum((unsigned char)*p);
            if (!ok) return 0;
            n++;
        }
        if (a->maxw > 0 && n > a->maxw) return 0;
        if (n < a->minw) return 0;
    } else if (a->kind == 4) {
        char *end = NULL;
        long v = strtol(s, &end, 10);
        if (end == s) return 0;
        if (v < a->imin || v > a->imax) return 0;
    } else if (a->kind == 5) {
        char *end = NULL;
        double v = strtod(s, &end);
        if (end == s) return 0;
        if (v < a->dmin || v > a->dmax) return 0;
    } else if (a->kind == 3) {
        if (!a->must_match) return 1;
        if (!ncfor_field_matches_enum(f, s, NULL)) return 0;
    } else if (a->kind == 6) {
        if (!a->regexp) return 1;
        regex_t re;
        if (regcomp(&re, a->regexp, REG_EXTENDED | REG_NOSUB) != 0) return 0;
        int r = regexec(&re, s, 0, NULL, 0);
        regfree(&re);
        if (r != 0) return 0;
    } else if (a->kind == 7) {
        regex_t re;
        if (regcomp(&re,
                    "^([0-9]{1,3})\\.([0-9]{1,3})\\.([0-9]{1,3})\\.([0-9]{1,3})$",
                    REG_EXTENDED | REG_NOSUB) != 0) return 1;
        int r = regexec(&re, s, 0, NULL, 0);
        regfree(&re);
        if (r != 0) return 0;
    } else if (a->kind == 8) {
        regex_t re;
        if (regcomp(&re,
                    "^([0-9a-fA-F]{0,4}:){2,7}[0-9a-fA-F]{0,4}$",
                    REG_EXTENDED | REG_NOSUB) != 0) return 1;
        int r = regexec(&re, s, 0, NULL, 0);
        regfree(&re);
        if (r != 0) return 0;
    }
    return 1;
}

/* ================================================================== */
/* Field info / attributes / options / buffers                         */
/* ================================================================== */

int field_info(const FIELD *field, int *rows, int *cols,
               int *frow, int *fcol, int *nrow, int *ncol) {
    if (!field) return E_BAD_ARGUMENT;
    if (rows) *rows = field->rows;
    if (cols) *cols = field->cols;
    if (frow) *frow = field->frow;
    if (fcol) *fcol = field->fcol;
    if (nrow) *nrow = field->nrow;
    if (ncol) *ncol = field->ncol;
    return E_OK;
}

int dynamic_field_info(const FIELD *field, int *rows, int *cols, int *max) {
    if (!field) return E_BAD_ARGUMENT;
    if (rows) *rows = field->drows;
    if (cols) *cols = field->dcols;
    if (max) *max = field->maxgrowth;
    return E_OK;
}

int set_max_field(FIELD *field, int max) {
    if (!field) return E_BAD_ARGUMENT;
    if (field->form && field->form->posted) return E_POSTED;
    if (max < 0) max = 0;
    field->maxgrowth = max;
    field->dcols = field->cols + max;
    return E_OK;
}

int field_just(const FIELD *field) { return field ? field->just : NO_JUSTIFICATION; }
int set_field_just(FIELD *field, int just) {
    if (!field) return E_BAD_ARGUMENT;
    if (just < NO_JUSTIFICATION || just > JUSTIFY_RIGHT) return E_BAD_ARGUMENT;
    field->just = just;
    return E_OK;
}

attr_t field_fore(const FIELD *field) { return field ? field->fore : A_NORMAL; }
int set_field_fore(FIELD *field, attr_t fore) {
    if (!field) return E_BAD_ARGUMENT;
    field->fore = fore;
    return E_OK;
}
attr_t field_back(const FIELD *field) { return field ? field->back : A_NORMAL; }
int set_field_back(FIELD *field, attr_t back) {
    if (!field) return E_BAD_ARGUMENT;
    field->back = back;
    return E_OK;
}
char field_pad(const FIELD *field) { return field ? field->pad : ' '; }
int set_field_pad(FIELD *field, char pad) {
    if (!field) return E_BAD_ARGUMENT;
    field->pad = pad;
    return E_OK;
}

unsigned field_opts(const FIELD *field) { return field ? field->opts : 0; }
int set_field_opts(FIELD *field, unsigned opts) {
    if (!field) return E_BAD_ARGUMENT;
    field->opts = opts;
    return E_OK;
}
int field_opts_off(FIELD *field, unsigned opts) {
    if (!field) return E_BAD_ARGUMENT;
    field->opts &= ~opts;
    return E_OK;
}
int field_opts_on(FIELD *field, unsigned opts) {
    if (!field) return E_BAD_ARGUMENT;
    field->opts |= opts;
    return E_OK;
}

bool field_status(const FIELD *field) { return field ? (field->status != 0) : FALSE; }
int set_field_status(FIELD *field, bool status) {
    if (!field) return E_BAD_ARGUMENT;
    field->status = status ? 1 : 0;
    return E_OK;
}
void *field_userptr(const FIELD *field) { return field ? field->userptr : NULL; }
int set_field_userptr(FIELD *field, void *userptr) {
    if (!field) return E_BAD_ARGUMENT;
    field->userptr = userptr;
    return E_OK;
}

char *field_buffer(const FIELD *field, int buffer) {
    if (!field || buffer < 0 || buffer >= field->nbuffers) return NULL;
    return field->buf[buffer];
}

int set_field_buffer(FIELD *field, int buffer, const char *value) {
    if (!field || !value) return E_BAD_ARGUMENT;
    if (buffer < 0 || buffer >= field->nbuffers) return E_BAD_ARGUMENT;
    char *p = ncfor_xstrdup(value);
    if (!p) return E_SYSTEM_ERROR;
    free(field->buf[buffer]);
    field->buf[buffer] = p;
    if (buffer == 0) {
        field->curcol = 0;
        field->status = 1;
    }
    return E_OK;
}

int field_index(const FIELD *field) { return field ? field->index : -1; }

/* ================================================================== */
/* Form management                                                     */
/* ================================================================== */

FORM *new_form(FIELD **fields) {
    FORM *fo = calloc(1, sizeof *fo);
    if (!fo) return NULL;
    fo->fore = A_NORMAL; fo->back = A_NORMAL;
    fo->pad = ' ';
    fo->opts = O_NL_OVERLOAD | O_BS_OVERLOAD;
    fo->curfield = 0; fo->curpage = 0; fo->npages = 1;
    fo->rows = 1; fo->cols = 1;
    if (fields) {
        int n = 0;
        while (fields[n]) n++;
        int nn = 0;
        for (int i = 0; i < n; i++) if (fields[i]) nn++;
        if (nn == 0) { free(fo); return NULL; }
        fo->field = calloc((size_t)(nn + 1), sizeof(FIELD *));
        if (!fo->field) { free(fo); return NULL; }
        int k = 0;
        int maxr = 0, maxc = 0;
        for (int i = 0; i < n; i++) {
            if (!fields[i]) continue;
            fo->field[k++] = fields[i];
        }
        fo->field[k] = NULL;
        fo->maxfield = nn;
        for (int i = 0; i < nn; i++) {
            FIELD *f = fo->field[i];
            f->form = fo;
            f->index = i;
            f->page = 0;
            int br = f->frow + f->rows;
            int bc = f->fcol + f->cols;
            if (br > maxr) maxr = br;
            if (bc > maxc) maxc = bc;
        }
        fo->rows = maxr > 0 ? maxr : 1;
        fo->cols = maxc > 0 ? maxc : 1;
    }
    return fo;
}

void free_form(FORM *form) {
    if (!form) return;
    if (form->field) {
        for (int i = 0; i < form->maxfield; i++) {
            if (form->field[i]) {
                form->field[i]->form = NULL;
                form->field[i]->index = -1;
            }
        }
        free(form->field);
    }
    free(form);
}

FIELD **form_fields(FORM *form) { return form ? form->field : NULL; }

int set_form_fields(FORM *form, FIELD **fields) {
    if (!form) return E_BAD_ARGUMENT;
    if (form->posted) return E_POSTED;
    if (form->field) {
        for (int i = 0; i < form->maxfield; i++)
            if (form->field[i]) {
                form->field[i]->form = NULL;
                form->field[i]->index = -1;
            }
        free(form->field);
        form->field = NULL;
        form->maxfield = 0;
    }
    form->curfield = 0;
    form->rows = 1; form->cols = 1;
    if (fields) {
        int n = 0;
        while (fields[n]) n++;
        int nn = 0;
        for (int i = 0; i < n; i++) if (fields[i]) nn++;
        if (nn == 0) return E_OK;
        form->field = calloc((size_t)(nn + 1), sizeof(FIELD *));
        if (!form->field) return E_SYSTEM_ERROR;
        int k = 0;
        int maxr = 0, maxc = 0;
        for (int i = 0; i < n; i++) if (fields[i]) form->field[k++] = fields[i];
        form->field[k] = NULL;
        form->maxfield = nn;
        for (int i = 0; i < nn; i++) {
            FIELD *f = form->field[i];
            f->form = form; f->index = i; f->page = 0;
            int br = f->frow + f->rows, bc = f->fcol + f->cols;
            if (br > maxr) maxr = br;
            if (bc > maxc) maxc = bc;
        }
        form->rows = maxr > 0 ? maxr : 1;
        form->cols = maxc > 0 ? maxc : 1;
    }
    return E_OK;
}

int field_count(FORM *form) { return form ? form->maxfield : 0; }

int move_form(FORM *form, int frow, int fcol) {
    if (!form) return E_BAD_ARGUMENT;
    if (form->posted) return E_POSTED;
    /* move the whole form is unusual; we just accept and store nothing.
       (ncurses moves the form window on the physical screen). */
    (void)frow; (void)fcol;
    return E_OK;
}

WINDOW *form_win(FORM *form) { return form ? form->win : NULL; }
int set_form_win(FORM *form, WINDOW *win) {
    if (!form) return E_BAD_ARGUMENT;
    if (form->posted) return E_POSTED;
    form->win = win;
    return E_OK;
}
WINDOW *form_sub(FORM *form) { return form ? form->sub : NULL; }
int set_form_sub(FORM *form, WINDOW *sub) {
    if (!form) return E_BAD_ARGUMENT;
    if (form->posted) return E_POSTED;
    form->sub = sub;
    return E_OK;
}

unsigned form_opts(FORM *form) { return form ? form->opts : 0; }
int set_form_opts(FORM *form, unsigned opts) {
    if (!form) return E_BAD_ARGUMENT;
    form->opts = opts;
    return E_OK;
}
int form_opts_off(FORM *form, unsigned opts) {
    if (!form) return E_BAD_ARGUMENT;
    form->opts &= ~opts;
    return E_OK;
}
int form_opts_on(FORM *form, unsigned opts) {
    if (!form) return E_BAD_ARGUMENT;
    form->opts |= opts;
    return E_OK;
}
attr_t form_fore(FORM *form) { return form ? form->fore : A_NORMAL; }
int set_form_fore(FORM *form, attr_t fore) {
    if (!form) return E_BAD_ARGUMENT;
    form->fore = fore; return E_OK;
}
attr_t form_back(FORM *form) { return form ? form->back : A_NORMAL; }
int set_form_back(FORM *form, attr_t back) {
    if (!form) return E_BAD_ARGUMENT;
    form->back = back; return E_OK;
}
char form_pad(FORM *form) { return form ? form->pad : ' '; }
int set_form_pad(FORM *form, char pad) {
    if (!form) return E_BAD_ARGUMENT;
    form->pad = pad; return E_OK;
}

int scale_form(const FORM *form, int *rows, int *cols) {
    if (!form) return E_BAD_ARGUMENT;
    if (!form->field || form->maxfield == 0) return E_NOT_CONNECTED;
    if (rows) *rows = form->rows;
    if (cols) *cols = form->cols;
    return E_OK;
}

bool form_status(FORM *form) { return form ? (form->status != 0) : FALSE; }
int set_form_status(FORM *form, bool status) {
    if (!form) return E_BAD_ARGUMENT;
    form->status = status ? 1 : 0;
    return E_OK;
}
void *form_userptr(FORM *form) { return form ? form->userptr : NULL; }
int set_form_userptr(FORM *form, void *userptr) {
    if (!form) return E_BAD_ARGUMENT;
    form->userptr = userptr;
    return E_OK;
}

int form_page(FORM *form) { return form ? form->curpage : 0; }
int set_form_page(FORM *form, int page) {
    if (!form) return E_BAD_ARGUMENT;
    if (page < 0 || page >= form->npages) return E_BAD_ARGUMENT;
    form->curpage = page;
    return E_OK;
}

FIELD *current_field(FORM *form) {
    if (!form || !form->field || form->curfield < 0 ||
        form->curfield >= form->maxfield)
        return NULL;
    return form->field[form->curfield];
}

int set_current_field(FORM *form, FIELD *field) {
    if (!form || !field) return E_BAD_ARGUMENT;
    for (int i = 0; i < form->maxfield; i++) {
        if (form->field[i] == field) {
            form->curfield = i;
            return E_OK;
        }
    }
    return E_BAD_ARGUMENT;
}

/* ================================================================== */
/* Rendering                                                           */
/* ================================================================== */

static int ncfor_render_field(FORM *fo, FIELD *f) {
    if (!fo || !f || !fo->sub) return E_OK;
    if (!(f->opts & O_VISIBLE)) return E_OK;
    WINDOW *w = fo->sub;
    int y = f->frow, x = f->fcol;
    attr_t a = (f->fore | f->back);
    /* blank the area with the padding character */
    wattron(w, a);
    for (int r = 0; r < f->rows; r++)
        for (int c = 0; c < f->cols; c++)
            mvwaddch(w, y + r, x + c, f->pad);
    wattroff(w, a);
    /* draw buffer 0, wrapping across rows */
    const char *s = f->buf[0];
    int len = (int)strlen(s);
    int pos = 0;
    wattron(w, a);
    for (int r = 0; r < f->rows && pos < len; r++) {
        for (int c = 0; c < f->cols && pos < len; c++, pos++) {
            mvwaddch(w, y + r, x + c, (unsigned char)s[pos]);
        }
    }
    wattroff(w, a);
    return E_OK;
}

/* ================================================================== */
/* Post / unpost                                                       */
/* ================================================================== */

int post_form(FORM *form) {
    if (!form) return E_BAD_ARGUMENT;
    if (form->posted) return E_POSTED;
    if (!form->field || form->maxfield == 0) return E_NOT_CONNECTED;
    if (!form->win) form->win = stdscr;
    if (!form->sub) form->sub = form->win;
    form->posted = 1;
    for (int i = 0; i < form->maxfield; i++)
        if (form->field[i]) ncfor_render_field(form, form->field[i]);
    wnoutrefresh(form->sub);
    doupdate();
    return E_OK;
}

int unpost_form(FORM *form) {
    if (!form) return E_BAD_ARGUMENT;
    if (!form->posted) return E_NOT_POSTED;
    form->posted = 0;
    return E_OK;
}

/* ================================================================== */
/* Buffer editing helpers                                              */
/* ================================================================== */

static void ncfor_buf_insert_byte(FIELD *f, int pos, char ch) {
    size_t len = strlen(f->buf[0]);
    if (pos < 0) pos = 0;
    if (pos > (int)len) pos = (int)len;
    char *b = f->buf[0];
    size_t cap = strlen(b) + 2;
    char *nb = malloc(cap);
    if (!nb) return;
    memcpy(nb, b, (size_t)pos);
    nb[pos] = ch;
    memcpy(nb + pos + 1, b + pos, len - (size_t)pos + 1);
    free(f->buf[0]);
    f->buf[0] = nb;
    f->status = 1;
}

static void ncfor_buf_delete_at(FIELD *f, int pos) {
    size_t len = strlen(f->buf[0]);
    if (pos < 0 || pos >= (int)len) return;
    memmove(f->buf[0] + pos, f->buf[0] + pos + 1, len - (size_t)pos);
    f->status = 1;
}

/* ================================================================== */
/* Driver                                                              */
/* ================================================================== */

static int ncfor_enum_choice_rotate(FIELD *f, int dir) {
    F_ARG *a = f->type_arg;
    if (!a || a->kind != 3 || !a->enumvals) return 0;
    int n = 0;
    while (a->enumvals[n]) n++;
    if (n == 0) return 0;
    int cur = 0;
    ncfor_field_matches_enum(f, f->buf[0], &cur);
    cur = (cur + dir + n) % n;
    set_field_buffer(f, 0, a->enumvals[cur]);
    return 1;
}

int form_driver(FORM *form, int c) {
    if (!form) return E_BAD_ARGUMENT;
    if (!form->posted) return E_NOT_POSTED;
    FIELD *f = current_field(form);
    if (!f) return E_REQUEST_DENIED;

    if (c >= REQ_FIRST) {
        switch (c) {
        case REQ_NEXT_FIELD:
            if (form->curfield + 1 < form->maxfield) form->curfield++;
            else if (form->opts & O_NL_OVERLOAD) form->curfield = 0;
            else return E_REQUEST_DENIED;
            break;
        case REQ_PREV_FIELD:
            if (form->curfield > 0) form->curfield--;
            else if (form->opts & O_NL_OVERLOAD)
                form->curfield = form->maxfield - 1;
            else return E_REQUEST_DENIED;
            break;
        case REQ_FIRST_FIELD: form->curfield = 0; break;
        case REQ_LAST_FIELD: form->curfield = form->maxfield - 1; break;
        case REQ_LEFT_CHAR: if (f->curcol > 0) f->curcol--; break;
        case REQ_RIGHT_CHAR:
            if (f->curcol < (int)strlen(f->buf[0])) f->curcol++;
            break;
        case REQ_NEXT_CHAR:
            if (f->curcol < (int)strlen(f->buf[0])) f->curcol++;
            break;
        case REQ_PREV_CHAR: if (f->curcol > 0) f->curcol--; break;
        case REQ_INS_CHAR:
            if (f->opts & O_EDIT) ncfor_buf_insert_byte(f, f->curcol, ' ');
            break;
        case REQ_DEL_CHAR:
            if (f->opts & O_EDIT) ncfor_buf_delete_at(f, f->curcol);
            break;
        case REQ_DEL_PREV:
            if (f->opts & O_EDIT) {
                if (f->curcol > 0) { f->curcol--; ncfor_buf_delete_at(f, f->curcol); }
            }
            break;
        case REQ_CLR_FIELD:
            f->buf[0][0] = 0;
            f->curcol = 0;
            f->status = 1;
            break;
        case REQ_OVL_MODE: form->ins_mode = 0; break;
        case REQ_INS_MODE: form->ins_mode = 1; break;
        case REQ_NEXT_CHOICE:
            if (!(f->opts & O_ACTIVE)) return E_REQUEST_DENIED;
            ncfor_enum_choice_rotate(f, +1);
            break;
        case REQ_PREV_CHOICE:
            if (!(f->opts & O_ACTIVE)) return E_REQUEST_DENIED;
            ncfor_enum_choice_rotate(f, -1);
            break;
        case REQ_VALIDATION:
            if (!ncfor_validate_field(f)) return E_REQUEST_DENIED;
            break;
        default:
            return E_UNKNOWN_COMMAND;
        }
        ncfor_render_field(form, current_field(form));
        wnoutrefresh(form->sub);
        return E_OK;
    }

    /* ordinary input */
    if (c >= KEY_MIN) {
        switch (c) {
        case KEY_DOWN: case KEY_NPAGE: case KEY_ENTER:
            return form_driver(form, REQ_NEXT_FIELD);
        case KEY_UP: case KEY_PPAGE:
            return form_driver(form, REQ_PREV_FIELD);
        case KEY_BTAB:
            return form_driver(form, REQ_PREV_FIELD);
        case KEY_LEFT:
            return form_driver(form, REQ_LEFT_CHAR);
        case KEY_RIGHT:
            return form_driver(form, REQ_RIGHT_CHAR);
        case KEY_BACKSPACE: case 127:
            return form_driver(form, REQ_DEL_PREV);
        case KEY_DC:
            return form_driver(form, REQ_DEL_CHAR);
        case KEY_IC:
            form->ins_mode = !form->ins_mode;
            break;
        case KEY_F(1): case KEY_F(2): case KEY_F(3): case KEY_F(4):
            return E_REQUEST_DENIED;
        default:
            return E_UNKNOWN_COMMAND;
        }
    } else if (c >= 32 && c < 127) {
        if (!(f->opts & O_EDIT)) return E_REQUEST_DENIED;
        if (!(f->opts & O_PUBLIC) && c >= 32) { /* masked field: no echo */ }
        size_t len = strlen(f->buf[0]);
        if (form->ins_mode) {
            ncfor_buf_insert_byte(f, f->curcol, (char)c);
            f->curcol++;
        } else {
            if (f->curcol < (int)len) {
                f->buf[0][f->curcol] = (char)c;
                f->curcol++;
                f->status = 1;
            } else {
                ncfor_buf_insert_byte(f, f->curcol, (char)c);
                f->curcol++;
            }
        }
    } else if (c == '\n' || c == '\r') {
        return form_driver(form, REQ_NEXT_FIELD);
    } else {
        return E_UNKNOWN_COMMAND;
    }

    ncfor_render_field(form, f);
    wnoutrefresh(form->sub);
    return E_OK;
}

/* ================================================================== */
/* Request names                                                       */
/* ================================================================== */

static const char *ncfor_request_name(int r) {
    switch (r) {
    case REQ_NEXT_FIELD: return "REQ_NEXT_FIELD";
    case REQ_PREV_FIELD: return "REQ_PREV_FIELD";
    case REQ_FIRST_FIELD: return "REQ_FIRST_FIELD";
    case REQ_LAST_FIELD: return "REQ_LAST_FIELD";
    case REQ_NEXT_CHAR: return "REQ_NEXT_CHAR";
    case REQ_PREV_CHAR: return "REQ_PREV_CHAR";
    case REQ_LEFT_CHAR: return "REQ_LEFT_CHAR";
    case REQ_RIGHT_CHAR: return "REQ_RIGHT_CHAR";
    case REQ_UP_CHAR: return "REQ_UP_CHAR";
    case REQ_DOWN_CHAR: return "REQ_DOWN_CHAR";
    case REQ_INS_CHAR: return "REQ_INS_CHAR";
    case REQ_DEL_CHAR: return "REQ_DEL_CHAR";
    case REQ_DEL_PREV: return "REQ_DEL_PREV";
    case REQ_CLR_FIELD: return "REQ_CLR_FIELD";
    case REQ_OVL_MODE: return "REQ_OVL_MODE";
    case REQ_INS_MODE: return "REQ_INS_MODE";
    case REQ_NEXT_CHOICE: return "REQ_NEXT_CHOICE";
    case REQ_PREV_CHOICE: return "REQ_PREV_CHOICE";
    case REQ_VALIDATION: return "REQ_VALIDATION";
    default: return NULL;
    }
}

const char *form_request_name(int request) {
    const char *n = ncfor_request_name(request);
    return n ? n : "UNKNOWN_REQUEST";
}

int form_request_by_name(const char *name) {
    if (!name) return E_BAD_ARGUMENT;
    for (int r = REQ_FIRST + 1; r <= REQ_LAST; r++) {
        const char *n = ncfor_request_name(r);
        if (n && strcmp(n, name) == 0) return r;
    }
    return E_BAD_ARGUMENT;
}

#ifdef __cplusplus
}
#endif
#endif /* NCURSESPP_IMPLEMENTATION */

#endif /* NCURSESPP_H */

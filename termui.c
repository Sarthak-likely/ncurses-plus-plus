/*
 * termui.c - implementation of the termui.h terminal UI library.
 *
 * Pure C11 + POSIX, zero external dependencies. See termui.h for the API
 * contract and build instructions.
 */

#include "termui.h"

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

static void cell_blank(Cell *c) {
    c->cp = CELL_CP_EMPTY;
    c->width = 0;
    c->fg = COLOR_WHITE;
    c->bg = COLOR_BLACK;
    c->attrs = A_NORMAL;
    c->color_mode = 0;
}

static int cell_eq(const Cell *a, const Cell *b) {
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
static int s_acs_init = 0;

static void acs_init(void) {
    if (s_acs_init) return;
    s_acs_init = 1;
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
static uint32_t color_rgb[MAX_COLORS];
static char color_rgb_valid[MAX_COLORS];
static void color_defaults(void) {
    static const uint32_t basic[8] = {
        0x000000, 0x800000, 0x008000, 0x808000,
        0x000080, 0x800080, 0x008080, 0xc0c0c0
    };
    for (int i = 0; i < 8; i++) {
        color_rgb[i] = basic[i];
        color_rgb_valid[i] = 1;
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

static struct termios orig_tio;
static int tio_saved = 0;
static int started = 0;        /* initscr() active                       */
static int ended = 1;          /* endwin() visited                       */

static Cell *front = NULL;     /* what the screen actually shows         */
static Cell *back = NULL;      /* what we want it to show                */

/* ---- output buffer: accumulates one diff, flushed in a single write */
static char obuf[1 << 16];
static size_t olen = 0;

static int last_row = 0;
static int last_col = -1;      /* forces an initial cursor move          */

static Cell prev_vis;          /* last emitted SGR state                 */
static int prev_vis_valid = 0;

/* ---- input state -------------------------------------------------- */
static unsigned char ibuf[512];
static size_t ilen = 0, ipos = 0;
static int input_delay = -1;   /* -1 = block, else ms                    */
static int input_nodelay = 0;
/* ungetch() push-back queue (drained by next_token). */
static int s_unget_stack[64];
static int s_unget_count = 0;

static mmask_t mouse_mask = 0;
static MEVENT last_mouse;
static int have_mouse = 0;

/* ---- signal flags -------------------------------------------------- */
static volatile sig_atomic_t s_resize = 0;
static volatile sig_atomic_t s_term = 0;

/* ================================================================== */
/* Output helpers                                                      */
/* ================================================================== */

static void ob_write(const void *data, size_t n) {
    if (olen + n > sizeof obuf) {
        /* flush if a single buffer is too small for a huge report */
        if (olen) {
            ssize_t wr = write(STDOUT_FILENO, obuf, olen);
            (void)wr;
            olen = 0;
        }
        if (n >= sizeof obuf) {
            ssize_t wr = write(STDOUT_FILENO, data, n);
            (void)wr;
            return;
        }
    }
    memcpy(obuf + olen, data, n);
    olen += n;
}

static void ob_puts(const char *s) {
    ob_write(s, strlen(s));
}

static void ob_printf(const char *fmt, ...) {
    char tmp[64];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0)
        ob_write(tmp, (size_t)n);
}

static void flush_out(void) {
    if (olen) {
        ssize_t wr = write(STDOUT_FILENO, obuf, olen);
        (void)wr;
        olen = 0;
    }
}

static void ob_utf8(uint32_t cp) {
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
    ob_write(b, n);
}

/* ================================================================== */
/* Color pair table                                                    */
/* ================================================================== */

#define MAX_PAIRS 256
static short pair_fg[MAX_PAIRS];
static short pair_bg[MAX_PAIRS];
static int pairs_initialized = 0;

static void pair_defaults(void) {
    for (int i = 0; i < MAX_PAIRS; i++) {
        pair_fg[i] = COLOR_WHITE;
        pair_bg[i] = COLOR_BLACK;
    }
    /* pair 0 is the default white-on-black. */
}

/* ================================================================== */
/* SGR emission                                                        */
/* ================================================================== */

/* Push one integer parameter onto the current SGR list. */
#define SGR_BUF_CAP 32
static int sgr_n;
static int sgr_buf[SGR_BUF_CAP];

static void sgr_reset(void) { sgr_n = 0; }
static void sgr_push(int v) {
    if (sgr_n < SGR_BUF_CAP)
        sgr_buf[sgr_n++] = v;
}
static void sgr_emit(void) {
    if (sgr_n == 0)
        return;
    ob_printf("\x1b[");
    for (int i = 0; i < sgr_n; i++) {
        if (i) ob_write(";", 1);
        ob_printf("%d", sgr_buf[i]);
    }
    ob_write("m", 1);
}

/* Compose the full SGR parameter list for a cell's visual state. */
static void compose_sgr(const Cell *c, uint32_t fg, uint32_t bg,
                        int rgb) {
    sgr_reset();
    sgr_push(0); /* always start from a clean slate */
    if (c->attrs & A_BOLD) sgr_push(1);
    if (c->attrs & A_DIM) sgr_push(2);
    if (c->attrs & A_ITALIC) sgr_push(3);
    if (c->attrs & A_UNDERLINE) sgr_push(4);
    if (c->attrs & A_BLINK) sgr_push(5);
    if (c->attrs & A_REVERSE) sgr_push(7);

    uint32_t f = fg, b = bg;
    if (c->attrs & A_REVERSE) { uint32_t t = f; f = b; b = t; }

    if (rgb) {
        sgr_push(38); sgr_push(2);
        sgr_push((int)((f >> 16) & 0xFF));
        sgr_push((int)((f >> 8) & 0xFF));
        sgr_push((int)(f & 0xFF));
        sgr_push(48); sgr_push(2);
        sgr_push((int)((b >> 16) & 0xFF));
        sgr_push((int)((b >> 8) & 0xFF));
        sgr_push((int)(b & 0xFF));
    } else {
        if (f <= 7) sgr_push(30 + (int)f);
        else { sgr_push(38); sgr_push(5); sgr_push((int)f); }
        if (b <= 7) sgr_push(40 + (int)b);
        else { sgr_push(48); sgr_push(5); sgr_push((int)b); }
    }
}

/* Emit the minimum SGR delta needed to move from prev_vis to c. */
static void emit_sgr(const Cell *c) {
    uint32_t fg, bg;
    int rgb;
    if (c->color_mode) {
        fg = c->fg; bg = c->bg; rgb = 1;
    } else {
        int pair = PAIR_NUMBER(c->attrs);
        fg = (uint32_t)pair_fg[pair];
        bg = (uint32_t)pair_bg[pair];
        rgb = 0;
    }
    if (prev_vis_valid && prev_vis.color_mode == c->color_mode &&
        prev_vis.attrs == c->attrs &&
        prev_vis.fg == fg && prev_vis.bg == bg) {
        return; /* no change needed */
    }
    compose_sgr(c, fg, bg, rgb);
    sgr_emit();
    prev_vis.color_mode = c->color_mode;
    prev_vis.attrs = c->attrs;
    prev_vis.fg = fg;
    prev_vis.bg = bg;
    prev_vis_valid = 1;
}

/* ================================================================== */
/* Window helpers                                                      */
/* ================================================================== */

static Cell *win_at(WINDOW *win, int y, int x) {
    if (win->parent)
        return &win->parent->cells[(size_t)(win->suby + y) *
                                  win->parent->maxx + (win->subx + x)];
    return &win->cells[(size_t)y * win->maxx + x];
}

/* Linear (row-major) cell access that honours subwindow backing. */
static Cell *win_cell_i(WINDOW *win, size_t i) {
    if (win->parent) {
        int y = (int)(i / (size_t)win->maxx);
        int x = (int)(i % (size_t)win->maxx);
        return win_at(win, y, x);
    }
    return &win->cells[i];
}

static void win_fill_blank(WINDOW *win) {
    size_t n = (size_t)win->maxy * (size_t)win->maxx;
    for (size_t i = 0; i < n; i++)
        cell_blank(win_cell_i(win, i));
}

/* ================================================================== */
/* UTF-8 decoding + East Asian width                                   */
/* ================================================================== */

/* Read one UTF-8 continuation byte; returns -1 on error. */
static int read_byte(int timeout_ms);

/* Decode the UTF-8 sequence beginning with lead byte b. */
static int decode_utf8(int b) {
    uint32_t cp;
    int need;
    if (b < 0x80) return b;
    if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; }
    else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; }
    else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; }
    else return b; /* stray continuation or invalid lead -> pass through */

    for (int i = 0; i < need; i++) {
        int c = read_byte(25);
        if (c < 0) return b; /* truncated: emit the lead byte as-is */
        if ((c & 0xC0) != 0x80) {
            /* Not a continuation; push back is complex, so we accept
             * a slightly lossy result and emit the byte literally. */
            return c;
        }
        cp = (cp << 6) | (c & 0x3F);
    }
    return (int)cp;
}

/* wcwidth approximation: returns 1 or 2 (wide) for a codepoint.
 * Zero-width combining marks return 0 (treated as single here). */
static int cp_width(uint32_t cp) {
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

static int fill_input(int timeout_ms) {
    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int pr;
    do {
        pr = poll(&pfd, 1, timeout_ms);
    } while (pr < 0 && errno == EINTR && !s_resize && !s_term);

    if (pr <= 0)
        return 0;
    if (!(pfd.revents & POLLIN))
        return 0;
    if (ilen >= sizeof ibuf)
        return 0;
    ssize_t n = read(STDIN_FILENO, ibuf + ilen, sizeof ibuf - ilen);
    if (n <= 0)
        return 0;
    ilen += (size_t)n;
    return (int)n;
}

static int read_byte(int timeout_ms) {
    if (ipos < ilen)
        return ibuf[ipos++];
    ilen = 0;
    ipos = 0;
    if (fill_input(timeout_ms) == 0)
        return -1;
    if (ipos >= ilen)
        return -1;
    return ibuf[ipos++];
}

/* Parse an escape sequence after ESC (0x1B) has been consumed; 'first' is
 * the next byte already read. Returns a KEY_* code or a codepoint. */
static int parse_escape(int first) {
    /* SS3 section (ESC O ...) or ESC + letter (e.g. ESC O P = F1). */
    if (first == 'O') {
        int c = read_byte(25);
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
        int c = read_byte(25);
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

        last_mouse.id = 0;
        last_mouse.x = x;
        last_mouse.y = y;
        last_mouse.z = 0;
        last_mouse.bstate = 0;

        int btn = b & 0x03;
        int motion = (b & 0x20) != 0;
        int wheel = (b & 0x40) != 0;
        if (wheel) {
            last_mouse.bstate = (b & 0x01)
                ? 0x00000200L /* wheel up (north) */
                : 0x00000400L; /* wheel down (south) */
        } else if (motion) {
            last_mouse.bstate = 0x00001000L; /* motion */
        } else if (release) {
            last_mouse.bstate = (btn == 0) ? BUTTON1_RELEASED
                             : (btn == 1) ? BUTTON2_RELEASED
                                          : BUTTON3_RELEASED;
        } else {
            last_mouse.bstate = (btn == 0) ? BUTTON1_PRESSED
                             : (btn == 1) ? BUTTON2_PRESSED
                                          : BUTTON3_PRESSED;
        }
        have_mouse = 1;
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
static int next_token(void) {
    if (s_unget_count > 0)
        return s_unget_stack[--s_unget_count];
    int b = read_byte(input_nodelay ? 0 : input_delay);
    if (b < 0)
        return ERR;

    if (b == 0x1B) {
        /* Disambiguate: poll briefly for a following byte. */
        int nb = read_byte(25);
        if (nb < 0)
            return KEY_ESC;
        return parse_escape(nb);
    }
    if (b == '\r' || b == '\n')
        return KEY_ENTER;
    if (b == 0x7F || b == 0x08)
        return KEY_BACKSPACE;
    return decode_utf8(b);
}

/* ================================================================== */
/* Resize handling                                                     */
/* ================================================================== */

static int resize_grid(int nr, int nc) {
    Cell *nf = malloc(sizeof(Cell) * (size_t)nr * (size_t)nc);
    Cell *nb = malloc(sizeof(Cell) * (size_t)nr * (size_t)nc);
    if (!nf || !nb) {
        free(nf); free(nb);
        return ERR;
    }
    for (size_t i = 0; i < (size_t)nr * (size_t)nc; i++) {
        cell_blank(&nf[i]);
        cell_blank(&nb[i]);
    }
    free(front);
    free(back);
    front = nf;
    back = nb;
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
            win_fill_blank(stdscr);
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
    last_row = 0;
    last_col = -1;      /* force full redraw */
    prev_vis_valid = 0;
    return OK;
}

static int handle_resize(void) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
        ws.ws_row > 0 && ws.ws_col > 0) {
        if (ws.ws_row != LINES || ws.ws_col != COLS)
            resize_grid(ws.ws_row, ws.ws_col);
    }
    s_resize = 0;
    return OK;
}

static void on_sigwinch(int sig) {
    (void)sig;
    s_resize = 1;
}

/* ================================================================== */
/* Signal + atexit cleanup                                             */
/* ================================================================== */

static void restore_terminal(void) {
    flush_out();
    ob_puts("\x1b[?1049l");   /* leave alternate screen */
    ob_puts("\x1b[?25h");     /* show cursor            */
    ob_puts("\x1b[?1006l");   /* disable SGR mouse      */
    flush_out();
    if (tio_saved)
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_tio);
    tio_saved = 0;
    started = 0;
    ended = 1;
}

static void on_sigterm(int sig) {
    (void)sig;
    restore_terminal();
    _exit(128 + sig);
}

/* ================================================================== */
/* Lifecycle                                                           */
/* ================================================================== */

WINDOW *initscr(void) {
    if (started)
        return stdscr;

    if (isatty(STDIN_FILENO) == 0 && isatty(STDOUT_FILENO) == 0)
        return NULL;

    /* Save original termios. */
    if (tcgetattr(STDIN_FILENO, &orig_tio) == 0)
        tio_saved = 1;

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
    ob_puts("\x1b[?1049h");
    ob_puts("\x1b[?25l");
    flush_out();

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
    front = calloc((size_t)1, sizeof(Cell) * (size_t)nr * (size_t)nc);
    back = calloc((size_t)1, sizeof(Cell) * (size_t)nr * (size_t)nc);
    if (!front || !back)
        return NULL;
    for (size_t i = 0; i < (size_t)nr * (size_t)nc; i++) {
        cell_blank(&front[i]);
        cell_blank(&back[i]);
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
    win_fill_blank(stdscr);

    acs_init();
    if (!color_rgb_valid[0]) color_defaults();
    if (!pairs_initialized) {
        pair_defaults();
        pairs_initialized = 1;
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

    signal(SIGWINCH, on_sigwinch);
    signal(SIGINT, on_sigterm);
    signal(SIGTERM, on_sigterm);

    started = 1;
    ended = 0;
    return stdscr;
}

int endwin(void) {
    if (!started)
        return ERR;
    restore_terminal();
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
    input_nodelay = bf ? 1 : 0;
    return OK;
}

void timeout(int delay_ms) {
    input_delay = delay_ms;
    input_nodelay = 0;
    if (stdscr) stdscr->delay_ms = delay_ms;
}

void wtimeout(WINDOW *win, int delay_ms) {
    if (!win) return;
    win->delay_ms = delay_ms;
    win->nodelay_on = 0;
    if (win == stdscr) {
        input_delay = delay_ms;
        input_nodelay = 0;
    }
}

int curs_set(int visibility) {
    flush_out();
    if (visibility <= 0)
        ob_puts("\x1b[?25l");
    else
        ob_puts("\x1b[?25h");
    flush_out();
    return OK;
}

/* ================================================================== */
/* Window management                                                   */
/* ================================================================== */

static WINDOW *win_create(int nlines, int ncols, int begin_y, int begin_x,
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
    cell_blank(&w->bkgd);
    win_fill_blank(w);
    return w;
}

WINDOW *newwin(int nlines, int ncols, int begin_y, int begin_x) {
    return win_create(nlines, ncols, begin_y, begin_x, 0, 0);
}

WINDOW *newwin_overlay(int nlines, int ncols, int begin_y, int begin_x) {
    return win_create(nlines, ncols, begin_y, begin_x, 1, 0);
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
/* Rendering: composite windows onto the back grid + diff/flush        */
/* ================================================================== */

static int wnoutrefresh_win(WINDOW *win) {
    if (!win)
        return ERR;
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
            back[(size_t)sy * COLS + sx] = *c;
        }
    }
    return OK;
}

int wnoutrefresh(WINDOW *win) {
    return wnoutrefresh_win(win);
}

static void draw_diff(void) {
    /* The terminal advanced after the previous frame's last glyph. */
    last_col = -1;
    for (int r = 0; r < LINES; r++) {
        for (int c = 0; c < COLS; c++) {
            Cell *b = &back[(size_t)r * COLS + c];
            Cell *f = &front[(size_t)r * COLS + c];

            if (b->width == CELL_WIDE_LEAD) {
                /* Wide char occupies two columns; skip the right half. */
                if (!cell_eq(b, f)) {
                    if (last_row != r || last_col != c) {
                        ob_printf("\x1b[%d;%dH", r + 1, c + 1);
                        last_row = r; last_col = c;
                    }
                    emit_sgr(b);
                    ob_utf8(b->cp);
                    *f = *b;
                    if (c + 1 < COLS) {
                        Cell *b2 = &back[(size_t)r * COLS + c + 1];
                        Cell *f2 = &front[(size_t)r * COLS + c + 1];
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

            if (!cell_eq(b, f)) {
                if (last_row != r || last_col != c) {
                    ob_printf("\x1b[%d;%dH", r + 1, c + 1);
                    last_row = r; last_col = c;
                }
                emit_sgr(b);
                if (b->cp && b->width != 0)
                    ob_utf8(b->cp);
                else
                    ob_write(" ", 1);
                *f = *b;
            }
        }
    }
    /* Reset cursor to a neutral state so SGR deltas stay consistent. */
    if (prev_vis_valid) {
        compose_sgr(&(Cell){ .attrs = A_NORMAL, .fg = COLOR_WHITE,
                             .bg = COLOR_BLACK, .color_mode = 0 },
                    COLOR_WHITE, COLOR_BLACK, 0);
        sgr_emit();
        prev_vis_valid = 0;
    }
}

int doupdate(void) {
    if (!started)
        return ERR;
    if (s_resize)
        handle_resize();
    draw_diff();
    flush_out();
    return OK;
}

int wrefresh(WINDOW *win) {
    wnoutrefresh_win(win);
    return doupdate();
}

int refresh(void) {
    return wrefresh(stdscr);
}

int werase(WINDOW *win) {
    if (!win) return ERR;
    win_fill_blank(win);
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

static void win_touch_line(WINDOW *win, int y) {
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
    int w = cp_width(cp);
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

    Cell *lead = win_at(win, win->cury, win->curx);
    /* If we overwrite a wide char, clear both halves. */
    if (lead->width == CELL_WIDE_LEAD) {
        if (win->curx + 1 < win->maxx)
            cell_blank(lead + 1);
    }
    /* Also clear the right-half of a pending wide char if any. */
    if (win->curx > 0) {
        Cell *left = win_at(win, win->cury, win->curx - 1);
        if (left->width == CELL_WIDE_LEAD)
            cell_blank(left);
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
    win_touch_line(win, win->cury);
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
    char buf[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return ERR;
    return waddstr(win, buf);
}

int printw(const char *fmt, ...) {
    char buf[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return ERR;
    return waddstr(stdscr, buf);
}

int mvprintw(int y, int x, const char *fmt, ...) {
    char buf[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return ERR;
    if (wmove(stdscr, y, x) != OK)
        return ERR;
    return waddstr(stdscr, buf);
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
    pair_defaults();
    pairs_initialized = 1;
    return OK;
}

int init_pair(short pair, short fg, short bg) {
    if (pair < 0 || pair >= MAX_PAIRS)
        return ERR;
    pair_fg[pair] = fg;
    pair_bg[pair] = bg;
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
    if (!started)
        return ERR;
    if (s_resize) {
        handle_resize();
        return KEY_RESIZE;
    }

    int tok;
    while (1) {
        tok = next_token();
        if (tok == ERR) {
            if (s_resize)
                return KEY_RESIZE;
            return ERR;
        }
        if (tok == KEY_MOUSE && have_mouse)
            return KEY_MOUSE;
        return tok;
    }
}

int getch(void) {
    return wgetch(stdscr);
}

mmask_t mousemask(mmask_t newmask, mmask_t *oldmask) {
    mmask_t old = mouse_mask;
    if (oldmask)
        *oldmask = old;
    mouse_mask = newmask;
    if (newmask) {
        ob_puts("\x1b[?1000h");
        ob_puts("\x1b[?1006h"); /* SGR mouse mode */
    } else {
        ob_puts("\x1b[?1006l");
        ob_puts("\x1b[?1000l");
    }
    flush_out();
    return old;
}

int getmouse(MEVENT *event) {
    if (!have_mouse || !event)
        return ERR;
    *event = last_mouse;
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

static int color_name_value(const unsigned char *s, int len, uint32_t *out) {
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
        *out = val & 0xFFFFFFu;
        return 1;
    }
    for (size_t i = 0; i < sizeof tab / sizeof tab[0]; i++) {
        size_t n = strlen(tab[i].name);
        if ((size_t)len == n && memcmp(s, tab[i].name, n) == 0) {
            *out = (uint32_t)tab[i].v;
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
                        color_name_value(val, vallen, &col)) {
                        wset_fg_rgb(win, col);
                    } else if (keylen == 2 && memcmp(inner, "bg", 2) == 0 &&
                               color_name_value(val, vallen, &col)) {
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

static int utf8_width_of_str(const char *s) {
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
        int wch = cp_width(cp);
        w += (wch == 2) ? 2 : 1;
    }
    return w;
}

int wgradstr(WINDOW *win, const char *str, uint32_t c0, uint32_t c1) {
    if (!win || !str) return ERR;
    int total = utf8_width_of_str(str);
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
        int wch = cp_width(cp);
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

static void ob_b64(const char *in) {
    static const char tbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t n = strlen(in);
    for (size_t i = 0; i < n; i += 3) {
        unsigned a = (unsigned char)in[i];
        unsigned b2 = (i + 1 < n) ? (unsigned char)in[i + 1] : 0;
        unsigned c = (i + 2 < n) ? (unsigned char)in[i + 2] : 0;
        unsigned enc = (a << 16) | (b2 << 8) | c;
        char o[4];
        o[0] = tbl[(enc >> 18) & 63];
        o[1] = tbl[(enc >> 12) & 63];
        o[2] = (i + 1 < n) ? tbl[(enc >> 6) & 63] : '=';
        o[3] = (i + 2 < n) ? tbl[enc & 63] : '=';
        ob_write(o, 4);
    }
}

int tui_title(const char *title) {
    flush_out();
    ob_puts("\x1b]0;");
    if (title) ob_puts(title);
    ob_puts("\x07");
    flush_out();
    return OK;
}

int tui_clipboard(const char *text) {
    if (!text) return ERR;
    flush_out();
    ob_puts("\x1b]52;c;");
    ob_b64(text);
    ob_puts("\x07");
    flush_out();
    return OK;
}

static int visual_bell(void) {
    flush_out();
    ob_puts("\x1b[?5h\x1b[?5l");
    flush_out();
    return OK;
}

int tui_bell(void) { return visual_bell(); }
int tui_flash(void) { return visual_bell(); }

int tui_link(WINDOW *win, int y, int x, const char *url, const char *label) {
    if (!win || !url || !label) return ERR;
    if (wmove(win, y, x) != OK) return ERR;
    flush_out();
    ob_printf("\x1b]8;;%s\x07", url);
    flush_out();
    waddstr(win, label);
    flush_out();
    ob_puts("\x1b]8;;\x07");
    flush_out();
    return OK;
}

int focusreport(bool on) {
    flush_out();
    ob_puts(on ? "\x1b[?1004h" : "\x1b[?1004l");
    flush_out();
    return OK;
}

/* ================================================================== */
/* Animation subsystem                                                 */
/* ================================================================== */

static double now_ms(void) {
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
    a->t0 = now_ms();
    a->dur = (dur_ms > 0.0) ? dur_ms : 1.0;
    a->loop = loop ? 1 : 0;
    a->pingpong = pingpong ? 1 : 0;
    a->sine = 0;
    a->ease = ease;
}

void tui_animator_init_sine(TUI_Animator *a, double dur_ms) {
    if (!a) return;
    a->t0 = now_ms();
    a->dur = (dur_ms > 0.0) ? dur_ms : 1.0;
    a->loop = 1;
    a->pingpong = 0;
    a->sine = 1;
    a->ease = NULL;
}

float tui_animator_progress(const TUI_Animator *a) {
    if (!a) return 0.0f;
    double p = (now_ms() - a->t0) / a->dur;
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

static TUI_Slot s_slots[TUI_MAX_TWEENS];

int tui_tween_start(const TUI_Tween *tw) {
    if (!tw || tw->nchan < 1 || tw->nchan > TUI_TWEEN_CHANNELS)
        return ERR;
    for (int i = 0; i < TUI_MAX_TWEENS; i++) {
        if (!s_slots[i].used) {
            s_slots[i].tw = *tw;
            s_slots[i].t0 = now_ms();
            s_slots[i].used = 1;
            return OK;
        }
    }
    return ERR;
}

int tui_tween_cancel(void *ud) {
    int found = 0;
    for (int i = 0; i < TUI_MAX_TWEENS; i++) {
        if (s_slots[i].used && s_slots[i].tw.ud == ud) {
            s_slots[i].used = 0;
            found = 1;
        }
    }
    return found ? OK : ERR;
}

void tui_tween_cancel_all(void) {
    for (int i = 0; i < TUI_MAX_TWEENS; i++)
        s_slots[i].used = 0;
}

int tui_tween_active(void) {
    for (int i = 0; i < TUI_MAX_TWEENS; i++)
        if (s_slots[i].used) return 1;
    return 0;
}

void tui_anim_step(void) {
    double now = now_ms();
    for (int i = 0; i < TUI_MAX_TWEENS; i++) {
        if (!s_slots[i].used) continue;
        TUI_Tween *tw = &s_slots[i].tw;
        double dur = tw->duration_ms;
        double q = (dur > 0.0) ? (now - s_slots[i].t0) / dur : 1.0;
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
            s_slots[i].used = 0;
        } else if (tw->loop && q >= 1.0) {
            s_slots[i].t0 = now;   /* restart the cycle */
        }
    }
}

int tui_wait_anim_or_input(int idle_ms) {
    if (ipos < ilen)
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
    } while (pr < 0 && errno == EINTR && !s_resize && !s_term);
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

static int next_cp_adv(const unsigned char **pp, uint32_t *cpo) {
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
    int w = cp_width(cp);
    return (w == 2) ? 2 : 1;
}

int tui_effect_fade_win(WINDOW *win, float p, uint32_t tint_rgb, bool fade_in) {
    if (!win) return ERR;
    if (p <= 0.0f) return OK;
    if (p > 1.0f) p = 1.0f;
    int n = win->maxy * win->maxx;
    for (int i = 0; i < n; i++) {
        Cell *c = win_cell_i(win, (size_t)i);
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
        Cell *c = win_cell_i(win, (size_t)i);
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
    while (*q) { uint32_t cp; next_cp_adv(&q, &cp); total++; }

    int show = (int)(p * total + 0.5f);
    if (show < 0) show = 0;
    if (show > total) show = total;

    /* clear the row span first */
    int w = utf8_width_of_str(str);
    int avail = win->maxx - x;
    if (w > avail) w = avail;
    for (int i = 0; i < w; i++)
        cell_blank(win_at(win, y, x + i));

    /* write the first `show` codepoints */
    int cur = 0;
    int cx = x;
    q = (const unsigned char *)str;
    while (*q && cur < show) {
        uint32_t cp; int wch;
        wch = next_cp_adv(&q, &cp);
        if (cx + wch > win->maxx) break;
        Cell *lead = win_at(win, y, cx);
        lead->cp = cp;
        lead->width = (uint8_t)wch;
        lead->fg = win->fg;
        lead->bg = win->bg;
        lead->attrs = win->attrs;
        lead->color_mode = win->color_mode;
        if (wch == 2 && cx + 1 < win->maxx) {
            Cell *cont = win_at(win, y, cx + 1);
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

    int tw = utf8_width_of_str(str);
    int span = width + tw;
    if (span <= 0) span = 1;
    long off = (long)(p * span) % span;
    int x0 = width - (int)off;

    int col = x0;
    const unsigned char *q = (const unsigned char *)str;
    while (*q) {
        uint32_t cp; int wch;
        wch = next_cp_adv(&q, &cp);
        if (col < 0) { col += wch; continue; }   /* skip hidden head */
        if (col + wch > width) break;             /* clip at right edge  */
        Cell *lead = win_at(win, y, col);
        lead->cp = cp;
        lead->width = (uint8_t)wch;
        lead->fg = win->fg;
        lead->bg = win->bg;
        lead->attrs = win->attrs;
        lead->color_mode = win->color_mode;
        if (wch == 2 && col + 1 < width) {
            Cell *cont = win_at(win, y, col + 1);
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

static TUI_TermInfo s_prof;
static int s_prof_init = 0;

static void xterm_idx_to_rgb(int idx, uint32_t *out) {
    if (idx < 0) idx = 0;
    if (idx < 16) {
        static const uint32_t basic[16] = {
            0x000000, 0x800000, 0x008000, 0x808000,
            0x000080, 0x800080, 0x008080, 0xc0c0c0,
            0x808080, 0xff0000, 0x00ff00, 0xffff00,
            0x0000ff, 0xff00ff, 0x00ffff, 0xffffff
        };
        *out = basic[idx];
        return;
    }
    if (idx >= 232) {              /* grayscale ramp */
        int v = 8 + (idx - 232) * 10;
        if (v > 255) v = 255;
        *out = rgb((uint8_t)v, (uint8_t)v, (uint8_t)v);
        return;
    }
    idx -= 16;                     /* 6x6x6 color cube */
    int b = idx % 6, g = (idx / 6) % 6, r = idx / 36;
    uint32_t rr = r ? 55u + (uint32_t)r * 40u : 0u;
    uint32_t gg = g ? 55u + (uint32_t)g * 40u : 0u;
    uint32_t bb = b ? 55u + (uint32_t)b * 40u : 0u;
    *out = rgb((uint8_t)rr, (uint8_t)gg, (uint8_t)bb);
}

/* COLORFGBG is "<fg>;<bg>" and is exported by xterm, gnome-terminal,
 * konsole, urxvt and others; map the background index to RGB. */
static uint32_t parse_colorfgbg_bg(void) {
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
    uint32_t out;
    xterm_idx_to_rgb(bg, &out);
    return out;
}

static void detect_terminal(void) {
    memset(&s_prof, 0, sizeof s_prof);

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
        s_prof.family = "alacritty";
    else if (strstr(tp, "Kitty") || strstr(term, "kitty") ||
             strcmp(term, "xterm-kitty") == 0)
        s_prof.family = "kitty";
    else if (strstr(wc, "wezterm") || strstr(tp, "WezTerm"))
        s_prof.family = "wezterm";
    else if (strstr(tp, "iTerm2"))
        s_prof.family = "iterm2";
    else if (gh && *gh)
        s_prof.family = "ghostty";
    else if (kt && *kt)
        s_prof.family = "konsole";
    else if (strncmp(term, "linux", 5) == 0 || strcmp(term, "vga") == 0 ||
             strcmp(term, "vt100") == 0 || strcmp(term, "vt220") == 0)
        s_prof.family = "vga";
    else if (strncmp(term, "screen", 6) == 0)
        s_prof.family = "screen";
    else if (strncmp(term, "xterm", 5) == 0)
        s_prof.family = "xterm";
    else
        s_prof.family = "unknown";

    /* ---- truecolor capability ---- */
    if (strstr(ct, "truecolor") || strstr(ct, "24bit"))
        s_prof.supports_rgb = 1;
    else if (strcmp(s_prof.family, "alacritty") == 0 ||
             strcmp(s_prof.family, "kitty") == 0 ||
             strcmp(s_prof.family, "wezterm") == 0 ||
             strcmp(s_prof.family, "ghostty") == 0 ||
             strcmp(s_prof.family, "iterm2") == 0 ||
             strcmp(s_prof.family, "konsole") == 0)
        s_prof.supports_rgb = 1;
    else
        s_prof.supports_rgb = 0;

    /* ---- color depth / rgb (VGA/linux overrides any COLORTERM leak) ---- */
    if (strcmp(s_prof.family, "vga") == 0) {
        s_prof.supports_rgb = 0;
        s_prof.color_depth = 8;
    } else if (s_prof.supports_rgb) {
        s_prof.color_depth = 16777216;
    } else if (strstr(term, "256color")) {
        s_prof.color_depth = 256;
    } else {
        s_prof.color_depth = 16;
    }

    /* ---- default background ---- */
    uint32_t bg = parse_colorfgbg_bg();
    if (bg) {
        s_prof.default_bg = bg;
        s_prof.bg_known = 1;
    } else {
        s_prof.default_bg = 0x000000;
        s_prof.bg_known = (strcmp(s_prof.family, "vga") == 0);
    }
}

TUI_TermInfo tui_terminal_detect(void) {
    detect_terminal();
    return s_prof;
}

void tui_terminal_info(TUI_TermInfo *out) {
    if (!s_prof_init) {
        detect_terminal();
        s_prof_init = 1;
    }
    if (out)
        *out = s_prof;
}

int tui_terminal_rgb_capable(void) {
    tui_terminal_info(NULL);
    return s_prof.supports_rgb;
}

uint32_t tui_terminal_background(void) {
    tui_terminal_info(NULL);
    return s_prof.default_bg;
}

void tui_set_terminal_background(uint32_t rgb) {
    s_prof.default_bg = rgb;
    s_prof.bg_known = 1;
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
        Cell *c = win_cell_i(win, (size_t)i);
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
#define SND_RELEASE_FRAMES 420        /* ~9.5ms fade-out, no pops           */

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

static TUI_Sound s_snd;

/* Pure synthesizer: mixes `n` voices into `frames` int16 samples. Runs
 * with the voice lock held so phase state persists across chunks. */
static void snd_mix_inplace(int frames, short *out) {
    for (int f = 0; f < frames; f++) {
        float acc = 0.0f;
        for (int v = 0; v < TUI_MAX_TONES; v++) {
            TUI_ToneVoice *t = &s_snd.voices[v];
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
            TUI_WavChan *wc = &s_snd.wav[c];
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
        out[f] = (short)(mix * 32767.0f);
    }
}

static void *snd_thread(void *arg) {
    (void)arg;
    short buf[TUI_SND_BUFFER_FRAMES];
    while (s_snd.running) {
        pthread_mutex_lock(&s_snd.mtx);
        snd_mix_inplace(TUI_SND_BUFFER_FRAMES, buf);
        pthread_mutex_unlock(&s_snd.mtx);

        if (!s_snd.pcm || !s_snd.pcm_writei)
            break;
        int w = s_snd.pcm_writei(s_snd.pcm, buf, TUI_SND_BUFFER_FRAMES);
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
    if (s_snd.active)
        return 1;

    /* auto-detect ALSA by loading it at runtime */
    s_snd.lib = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!s_snd.lib)
        s_snd.lib = dlopen("libasound.so", RTLD_NOW | RTLD_LOCAL);
    if (!s_snd.lib)
        return 0;

    s_snd.pcm_open = (int (*)(void **, const char *, int, int))
        dlsym(s_snd.lib, "snd_pcm_open");
    s_snd.pcm_set_params = (int (*)(void *, unsigned, int, int, int, int, unsigned))
        dlsym(s_snd.lib, "snd_pcm_set_params");
    s_snd.pcm_writei = (int (*)(void *, const void *, unsigned long))
        dlsym(s_snd.lib, "snd_pcm_writei");
    s_snd.pcm_drain = (int (*)(void *))
        dlsym(s_snd.lib, "snd_pcm_drain");
    s_snd.pcm_close = (int (*)(void *))
        dlsym(s_snd.lib, "snd_pcm_close");

    if (!s_snd.pcm_open || !s_snd.pcm_set_params ||
        !s_snd.pcm_writei || !s_snd.pcm_close) {
        dlclose(s_snd.lib);
        s_snd.lib = NULL;
        return 0;
    }

    s_snd.pcm = NULL;
    if (s_snd.pcm_open(&s_snd.pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0)
        goto fail;
    if (s_snd.pcm_set_params(s_snd.pcm, SND_PCM_FORMAT_S16_LE,
                              SND_PCM_ACCESS_RW_INTERLEAVED, 1,
                              TUI_SND_SRATE, 1, 25000) < 0)
        goto fail;

    pthread_mutex_init(&s_snd.mtx, NULL);
    memset(s_snd.voices, 0, sizeof s_snd.voices);
    s_snd.running = 1;
    if (pthread_create(&s_snd.thread, NULL, snd_thread, NULL) != 0) {
        s_snd.running = 0;
        pthread_mutex_destroy(&s_snd.mtx);
        goto fail;
    }

    s_snd.active = 1;
    return 1;

fail:
    if (s_snd.pcm && s_snd.pcm_close)
        s_snd.pcm_close(s_snd.pcm);
    s_snd.pcm = NULL;
    dlclose(s_snd.lib);
    s_snd.lib = NULL;
    return 0;
}

int tui_sound_active(void) { return s_snd.active; }

static void tone_set(int voice, int wave, float freq, float vol, int frames_left) {
    TUI_ToneVoice *t = &s_snd.voices[voice];
    t->active = 1;
    t->wave = wave;
    t->freq = freq;
    t->vol = vol;
    t->phase = 0.0f;
    t->frames_left = frames_left;
    t->total_frames = (frames_left >= 0) ? frames_left : 0;
}

int tui_tone_start(int voice, tui_wave_t wave, float freq_hz, float vol) {
    if (!s_snd.active || voice < 0 || voice >= TUI_MAX_TONES)
        return ERR;
    if (freq_hz < 30.0f) freq_hz = 30.0f;
    if (freq_hz > (float)TUI_SND_SRATE / 2.0f)
        freq_hz = (float)TUI_SND_SRATE / 2.0f;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    pthread_mutex_lock(&s_snd.mtx);
    tone_set(voice, wave, freq_hz, vol, -1);
    pthread_mutex_unlock(&s_snd.mtx);
    return OK;
}

int tui_tone_note(int voice, tui_wave_t wave, float freq_hz, float vol,
                  int duration_ms) {
    if (!s_snd.active || voice < 0 || voice >= TUI_MAX_TONES)
        return ERR;
    if (duration_ms < 0) duration_ms = 0;
    long frames = ((long)duration_ms * TUI_SND_SRATE) / 1000L;
    if (freq_hz < 30.0f) freq_hz = 30.0f;
    if (freq_hz > (float)TUI_SND_SRATE / 2.0f)
        freq_hz = (float)TUI_SND_SRATE / 2.0f;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    pthread_mutex_lock(&s_snd.mtx);
    tone_set(voice, wave, freq_hz, vol, (int)frames);
    pthread_mutex_unlock(&s_snd.mtx);
    return OK;
}

int tui_tone_stop(int voice) {
    if (voice < 0 || voice >= TUI_MAX_TONES)
        return ERR;
    pthread_mutex_lock(&s_snd.mtx);
    s_snd.voices[voice].active = 0;
    pthread_mutex_unlock(&s_snd.mtx);
    return OK;
}

void tui_tone_all_stop(void) {
    pthread_mutex_lock(&s_snd.mtx);
    for (int i = 0; i < TUI_MAX_TONES; i++)
        s_snd.voices[i].active = 0;
    pthread_mutex_unlock(&s_snd.mtx);
}

int tui_wav_play(int chan, const short *samples, long nframes,
                 int source_rate, int loop, float vol) {
    if (!s_snd.active) return ERR;
    if (chan < 0 || chan >= TUI_WAV_CHANNELS) return ERR;
    if (!samples || nframes <= 0) return ERR;
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    if (source_rate <= 0) source_rate = TUI_SND_SRATE;
    pthread_mutex_lock(&s_snd.mtx);
    TUI_WavChan *wc = &s_snd.wav[chan];
    wc->samples = samples;
    wc->nframes = nframes;
    wc->pos = 0.0;
    wc->step = (double)source_rate / (double)TUI_SND_SRATE;
    wc->vol = vol;
    wc->loop = loop ? 1 : 0;
    wc->playing = 1;
    pthread_mutex_unlock(&s_snd.mtx);
    return OK;
}

void tui_wav_stop(int chan) {
    if (chan < 0 || chan >= TUI_WAV_CHANNELS) return;
    pthread_mutex_lock(&s_snd.mtx);
    s_snd.wav[chan].playing = 0;
    pthread_mutex_unlock(&s_snd.mtx);
}

int tui_wav_active(int chan) {
    if (chan < 0 || chan >= TUI_WAV_CHANNELS) return 0;
    return s_snd.wav[chan].playing;
}

void tui_sound_shutdown(void) {
    if (!s_snd.active && !s_snd.running)
        return;
    tui_song_stop();
    for (int c = 0; c < TUI_WAV_CHANNELS; c++)
        s_snd.wav[c].playing = 0;
    s_snd.running = 0;
    if (s_snd.active)
        pthread_join(s_snd.thread, NULL);
    pthread_mutex_destroy(&s_snd.mtx);
    if (s_snd.pcm) {
        if (s_snd.pcm_drain)
            s_snd.pcm_drain(s_snd.pcm);
        if (s_snd.pcm_close)
            s_snd.pcm_close(s_snd.pcm);
        s_snd.pcm = NULL;
    }
    if (s_snd.lib) {
        dlclose(s_snd.lib);
        s_snd.lib = NULL;
    }
    s_snd.active = 0;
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

static TUI_Song s_song;

/* Sleep until abs_ms (monotonic), polling `running` so stop is prompt. */
static void sleep_until_check(double abs_ms) {
    while (s_song.running) {
        double now = now_ms();
        if (now >= abs_ms) return;
        double d = abs_ms - now;
        long ns = (long)(d * 1e6);
        if (ns > 10L * 1000000L)
            ns = 10L * 1000000L;
        struct timespec r = {0, ns * 1000L};
        nanosleep(&r, NULL);
    }
}

static void *song_thread(void *arg) {
    (void)arg;
    double beat_ms = 60000.0 / s_song.bpm;
    do {
        double next_abs = now_ms();
        for (int i = 0; i < s_song.count && s_song.running; i++) {
            TUI_Note n = s_song.notes[i];
            double note_ms = n.beats * beat_ms;
            sleep_until_check(next_abs);
            if (n.f1 > 0.0f) {
                int dur = (int)(note_ms + 0.5);
                tui_tone_note(s_song.voice, n.wave, n.f1, n.vol, dur);
                if (n.f2 > 0.0f && s_song.voice + 1 < TUI_MAX_TONES)
                    tui_tone_note(s_song.voice + 1, n.wave,
                                  n.f2, n.vol, dur);
                if (n.f3 > 0.0f && s_song.voice + 2 < TUI_MAX_TONES)
                    tui_tone_note(s_song.voice + 2, n.wave,
                                  n.f3, n.vol, dur);
            }
            next_abs += note_ms;
        }
    } while (s_song.loop && s_song.running);
    s_song.running = 0;
    return NULL;
}

int tui_song_play(const TUI_Note *notes, int count, double bpm,
                  int loop, int voice) {
    if (!s_snd.active) return ERR;
    if (!notes || count <= 0 || count > TUI_SONG_MAX_NOTES) return ERR;
    if (voice < 0) voice = 0;
    if (voice >= TUI_MAX_TONES) voice = TUI_MAX_TONES - 1;

    tui_song_stop();
    memcpy(s_song.notes, notes, sizeof(TUI_Note) * (size_t)count);
    s_song.count = count;
    s_song.bpm = (bpm > 0.0) ? bpm : 120.0;
    s_song.loop = loop ? 1 : 0;
    s_song.voice = voice;
    s_song.running = 1;
    if (pthread_create(&s_song.thread, NULL, song_thread, NULL) != 0) {
        s_song.running = 0;
        return ERR;
    }
    return OK;
}

void tui_song_stop(void) {
    if (!s_song.running) return;
    s_song.running = 0;
    pthread_join(s_song.thread, NULL);
    tui_tone_all_stop();
}

int tui_song_active(void) { return s_song.running; }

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
    cell_blank(&w->bkgd);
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
                nc[(size_t)y * ncols + x] = *win_at(win, y, x);
            else
                cell_blank(&nc[(size_t)y * ncols + x]);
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
static void screen_invalidate_rect(int begy, int begx, int maxy, int maxx) {
    if (!front) return;
    for (int y = 0; y < maxy; y++) {
        int sy = begy + y;
        if (sy < 0 || sy >= LINES) continue;
        for (int x = 0; x < maxx; x++) {
            int sx = begx + x;
            if (sx < 0 || sx >= COLS) continue;
            cell_blank(&front[(size_t)sy * COLS + sx]);
        }
    }
}

int touchwin(WINDOW *win) {
    if (!win) return ERR;
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    screen_invalidate_rect(win->begy, win->begx, win->maxy, win->maxx);
    return OK;
}

int touchline(WINDOW *win, int start, int count) {
    if (!win) return ERR;
    if (!front) return OK;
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
            cell_blank(&front[(size_t)sy * COLS + sx]);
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
        cell_blank(win_at(win, win->cury, x));
    win_touch_line(win, win->cury);
    return OK;
}
int clrtoeol(void) { return wclrtoeol(stdscr); }

int wclrtobot(WINDOW *win) {
    if (!win) return ERR;
    for (int x = win->curx; x < win->maxx; x++)
        cell_blank(win_at(win, win->cury, x));
    win_touch_line(win, win->cury);
    for (int y = win->cury + 1; y < win->maxy; y++)
        for (int x = 0; x < win->maxx; x++)
            cell_blank(win_at(win, y, x));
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
            *win_at(win, ry, cx) = *win_at(win, ry + n, cx);
    for (int ry = bot - n + 1; ry <= bot; ry++)
        for (int cx = 0; cx < win->maxx; cx++)
            cell_blank(win_at(win, ry, cx));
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
            Cell c = *win_at((WINDOW *)src, sy, sx);
            if (overlay && c.width == 0 && c.cp == 0) continue;
            *win_at(dst, dy, dx) = c;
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
    return win_create(nlines, ncols, 0, 0, 0, 1);
}
WINDOW *subpad(WINDOW *orig, int nlines, int ncols, int begin_y, int begin_x) {
    return derwin(orig, nlines, ncols, begin_y, begin_x);
}

static int pad_refresh(WINDOW *pad, int pminrow, int pmincol,
                       int sminrow, int smincol, int smaxrow, int smaxcol) {
    if (!pad) return ERR;
    if (!back) return OK;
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
            back[(size_t)sy * COLS + sx] = *win_at(pad, pry, prx);
        }
    }
    return OK;
}

int pnoutrefresh(WINDOW *pad, int pminrow, int pmincol,
                 int sminrow, int smincol, int smaxrow, int smaxcol) {
    return pad_refresh(pad, pminrow, pmincol, sminrow, smincol, smaxrow, smaxcol);
}

int prefresh(WINDOW *pad, int pminrow, int pmincol,
             int sminrow, int smincol, int smaxrow, int smaxcol) {
    if (pad_refresh(pad, pminrow, pmincol, sminrow, smincol, smaxrow, smaxcol) != OK)
        return ERR;
    return doupdate();
}

int pechochar(WINDOW *pad, chtype ch) {
    if (!pad) return ERR;
    int y = pad->cury, x = pad->curx;
    if (waddch(pad, ch) != OK) return ERR;
    if (back && y < LINES && x < COLS)
        back[(size_t)y * COLS + x] = *win_at(pad, y, x);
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
static void ch_to_cell(chtype ch, Cell *c) {
    cell_blank(c);
    c->cp = (uint32_t)(ch & A_CHARTEXT);
    if (!c->cp) { c->width = 0; return; }
    c->width = (cp_width(c->cp) == 2) ? CELL_WIDE_LEAD : 1;
    c->attrs = ch & (A_ATTRIBUTES | A_COLOR);
}

int winsch(WINDOW *win, chtype ch) {
    if (!win) return ERR;
    int y = win->cury, x = win->curx;
    cell_blank(win_at(win, y, win->maxx - 1));
    for (int cx = win->maxx - 2; cx >= x; cx--)
        *win_at(win, y, cx + 1) = *win_at(win, y, cx);
    ch_to_cell(ch, win_at(win, y, x));
    win_touch_line(win, y);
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
        *win_at(win, y, cx) = *win_at(win, y, cx + 1);
    cell_blank(win_at(win, y, win->maxx - 1));
    win_touch_line(win, y);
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
            *win_at(win, ry + 1, cx) = *win_at(win, ry, cx);
    for (int cx = 0; cx < win->maxx; cx++)
        cell_blank(win_at(win, y, cx));
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int insertln(void) { return winsertln(stdscr); }

int wdeleteln(WINDOW *win) {
    if (!win) return ERR;
    int y = win->cury;
    for (int ry = y; ry < win->maxy - 1; ry++)
        for (int cx = 0; cx < win->maxx; cx++)
            *win_at(win, ry, cx) = *win_at(win, ry + 1, cx);
    for (int cx = 0; cx < win->maxx; cx++)
        cell_blank(win_at(win, win->maxy - 1, cx));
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
/* Reading back the window                                             */
/* ------------------------------------------------------------------ */
static chtype cell_to_ch(const Cell *c) {
    return ((chtype)c->cp) | ((chtype)c->attrs);
}

chtype winch(WINDOW *win) {
    if (!win) return 0;
    return cell_to_ch(win_at(win, win->cury, win->curx));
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
        Cell *c = win_at(win, win->cury, x);
        if (c->cp == 0) break;
        str[count++] = cell_to_ch(c);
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
        Cell *c = win_at(win, win->cury, x);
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
        Cell *c = win_at(win, y, cx);
        if (c->width == CELL_WIDE_LEAD) {
            c->attrs = a; c->color_mode = 0;
            if (cx + 1 < win->maxx) {
                Cell *c2 = win_at(win, y, cx + 1);
                c2->attrs = a; c2->color_mode = 0;
            }
            cx++;
        } else if (c->width != CELL_WIDE_CONT) {
            c->attrs = a; c->color_mode = 0;
        }
    }
    win_touch_line(win, y);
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
    ch_to_cell(ch, &win->bkgd);
}
void bkgdset(chtype ch) { wbkgdset(stdscr, ch); }

int wbkgd(WINDOW *win, chtype ch) {
    if (!win) return ERR;
    ch_to_cell(ch, &win->bkgd);
    size_t n = (size_t)win->maxy * (size_t)win->maxx;
    for (size_t i = 0; i < n; i++) *win_cell_i(win, i) = win->bkgd;
    if (win->touched) memset(win->touched, 1, (size_t)win->maxy);
    return OK;
}
int bkgd(chtype ch) { return wbkgd(stdscr, ch); }
chtype getbkgd(WINDOW *win) {
    if (!win) return 0;
    return cell_to_ch(&win->bkgd);
}

/* ------------------------------------------------------------------ */
/* Colors (curs_color)                                                */
/* ------------------------------------------------------------------ */
bool has_colors(void) { return pairs_initialized ? TRUE : FALSE; }
bool can_change_color(void) { return TRUE; }

int init_color(short color, short r, short g, short b) {
    if (color < 0 || color >= MAX_COLORS) return ERR;
    color_rgb[color] = rgb((uint8_t)r, (uint8_t)g, (uint8_t)b);
    color_rgb_valid[color] = 1;
    return OK;
}

int color_content(short color, short *r, short *g, short *b) {
    if (color < 0 || color >= MAX_COLORS || !color_rgb_valid[color]) return ERR;
    uint32_t c = color_rgb[color];
    if (r) *r = (short)((c >> 16) & 0xFF);
    if (g) *g = (short)((c >> 8) & 0xFF);
    if (b) *b = (short)(c & 0xFF);
    return OK;
}

int pair_content(short pair, short *fg, short *bg) {
    if (pair < 0 || pair >= MAX_PAIRS) return ERR;
    if (fg) *fg = pair_fg[pair];
    if (bg) *bg = pair_bg[pair];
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

static short s_pair_used[MAX_PAIRS];

void reset_color_pairs(void) {
    pair_defaults();
    for (int i = 0; i < MAX_PAIRS; i++) s_pair_used[i] = 0;
}

static int s_use_default = 0;
static short s_def_fg = COLOR_WHITE;
static short s_def_bg = COLOR_BLACK;

int use_default_colors(void) {
    s_use_default = 1;
    s_def_fg = -1;
    s_def_bg = -1;
    return OK;
}
int assume_default_colors(int fg, int bg) {
    s_def_fg = (short)fg;
    s_def_bg = (short)bg;
    s_use_default = 1;
    return OK;
}

int find_pair(int fg, int bg) {
    for (int i = 1; i < MAX_PAIRS; i++)
        if (s_pair_used[i] && pair_fg[i] == fg && pair_bg[i] == bg)
            return i;
    return -1;
}
int alloc_pair(int fg, int bg) {
    int found = find_pair(fg, bg);
    if (found > 0) return found;
    for (int i = 1; i < MAX_PAIRS; i++)
        if (!s_pair_used[i]) {
            pair_fg[i] = (short)fg;
            pair_bg[i] = (short)bg;
            s_pair_used[i] = 1;
            return i;
        }
    return -1;
}
int free_pair(int pair) {
    if (pair <= 0 || pair >= MAX_PAIRS) return ERR;
    s_pair_used[pair] = 0;
    return OK;
}

/* ------------------------------------------------------------------ */
/* Input options & key handling                                        */
/* ------------------------------------------------------------------ */
int ungetch(int ch) {
    if (s_unget_count >= 64) return ERR;
    s_unget_stack[s_unget_count++] = ch;
    return OK;
}

int has_key(int ch) {
    return (ch >= KEY_MIN && ch <= KEY_MAX) ? 1 : 0;
}

int flushinp(void) {
    ilen = 0; ipos = 0;
    s_unget_count = 0;
    return OK;
}

int halfdelay(int tenths) {
    if (tenths < 1 || tenths > 255) return ERR;
    input_delay = tenths * 100;
    input_nodelay = 0;
    if (stdscr) stdscr->delay_ms = input_delay;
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
static struct { const char *seq; int code; } s_defkeys[MAX_DEFKEYS];
static int s_ndefkeys = 0;

int define_key(const char *definition, int keycode) {
    if (!definition) return ERR;
    if (s_ndefkeys >= MAX_DEFKEYS) return ERR;
    s_defkeys[s_ndefkeys].seq = definition;
    s_defkeys[s_ndefkeys].code = keycode;
    s_ndefkeys++;
    return OK;
}
int key_defined(const char *definition) {
    for (int i = 0; i < s_ndefkeys; i++)
        if (strcmp(s_defkeys[i].seq, definition) == 0) return s_defkeys[i].code;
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
    char buf[1024];
    if (wgetstr(win, buf) != OK) return ERR;
    return vsscanf(buf, fmt, ap);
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
bool has_mouse(void) { return mouse_mask != 0; }
int ungetmouse(MEVENT *event) {
    if (!event) return ERR;
    last_mouse = *event;
    have_mouse = 1;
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
        static char fbuf[16];
        snprintf(fbuf, sizeof fbuf, "KEY_F(%d)", c - KEY_F0);
        return fbuf;
    }
    static char buf[16];
    snprintf(buf, sizeof buf, "%d", c);
    return buf;
}

const char *unctrl(chtype c) {
    static char buf[16];
    uint32_t cp = (uint32_t)(c & A_CHARTEXT);
    if (cp == 0) return "^@";
    if (cp == 127) return "^?";
    if (cp < 32) {
        buf[0] = '^';
        buf[1] = (char)(64 + cp);
        buf[2] = 0;
        return buf;
    }
    if (cp < 128) {
        buf[0] = (char)cp;
        buf[1] = 0;
        return buf;
    }
    snprintf(buf, sizeof buf, "\\u%04x", cp);
    return buf;
}

/* ------------------------------------------------------------------ */
/* Terminal & miscellaneous (curs_kernel, curs_util, curs_beep)        */
/* ------------------------------------------------------------------ */
bool isendwin(void) { return started ? FALSE : TRUE; }

int napms(int ms) {
    if (ms <= 0) return OK;
    struct timespec r = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&r, NULL);
    return OK;
}
int delay_output(int ms) { return napms(ms); }

static struct termios s_saved_tio;
static int s_saved_valid = 0;
int savetty(void) {
    if (tcgetattr(STDIN_FILENO, &s_saved_tio)) return ERR;
    s_saved_valid = 1;
    return OK;
}
int resetty(void) {
    if (!s_saved_valid) return ERR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &s_saved_tio);
}

static struct termios s_prog_tio, s_shell_tio;
static int s_prog_valid = 0, s_shell_valid = 0;
int def_prog_mode(void) {
    if (tcgetattr(STDIN_FILENO, &s_prog_tio)) return ERR;
    s_prog_valid = 1;
    return OK;
}
int def_shell_mode(void) {
    if (tcgetattr(STDIN_FILENO, &s_shell_tio)) return ERR;
    s_shell_valid = 1;
    return OK;
}
int reset_prog_mode(void) {
    if (!s_prog_valid) return ERR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &s_prog_tio);
}
int reset_shell_mode(void) {
    if (!s_shell_valid) return ERR;
    return tcsetattr(STDIN_FILENO, TCSANOW, &s_shell_tio);
}

const char *curses_version(void) { return "ncurses++ 6.5 (termui)"; }
void use_env(bool f) { (void)f; }
void use_tioctl(bool f) { (void)f; }
void filter(void) { }
void nofilter(void) { }

int beep(void) {
    flush_out();
    ob_puts("\x07");
    flush_out();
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
    if (!started) initscr();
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
    return resize_grid(lines, columns);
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
static chtype cchar_to_ch(const cchar_t *cc) {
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
    return waddch(win, cchar_to_ch(wch));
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
    return winsch(win, cchar_to_ch(wch));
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
    Cell *c = win_at(win, win->cury, win->curx);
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
        Cell *c = win_at(win, win->cury, x);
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
        Cell *c = win_at(win, win->cury, x);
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
    return wborder(win, cchar_to_ch(ls), cchar_to_ch(rs), cchar_to_ch(ts),
                   cchar_to_ch(bs), cchar_to_ch(tl), cchar_to_ch(tr),
                   cchar_to_ch(bl), cchar_to_ch(br));
}
int border_set(const cchar_t *ls, const cchar_t *rs, const cchar_t *ts,
               const cchar_t *bs, const cchar_t *tl, const cchar_t *tr,
               const cchar_t *bl, const cchar_t *br) {
    return wborder_set(stdscr, ls, rs, ts, bs, tl, tr, bl, br);
}
int box_set(WINDOW *win, const cchar_t *verch, const cchar_t *horch) {
    return box(win, cchar_to_ch(verch), cchar_to_ch(horch));
}
int whline_set(WINDOW *win, const cchar_t *wch, int n) {
    return whline(win, cchar_to_ch(wch), n);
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
    return wvline(win, cchar_to_ch(wch), n);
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
    ch_to_cell(cchar_to_ch(wch), &win->bkgd);
}
void bkgrndset(const cchar_t *wch) { wbkgrndset(stdscr, wch); }
int wbkgrnd(WINDOW *win, const cchar_t *wch) {
    if (!win || !wch) return ERR;
    return wbkgd(win, cchar_to_ch(wch));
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
    static wchar_t buf[8];
    if (!c) { buf[0] = 0; return buf; }
    wchar_t w = c->chars[0];
    if (w == 0) { buf[0] = L'^'; buf[1] = L'@'; buf[2] = 0; return buf; }
    if (w == 127) { buf[0] = L'^'; buf[1] = L'?'; buf[2] = 0; return buf; }
    if (w < 32) { buf[0] = L'^'; buf[1] = 64 + w; buf[2] = 0; return buf; }
    buf[0] = w; buf[1] = 0;
    return buf;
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

static const char *cap_lookup(const char *cap) {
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
    return (char *)cap_lookup(capname);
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
    static char out[512];
    va_list ap; va_start(ap, str);
    int q[10] = {0};
    for (int i = 0; i < 9; i++) q[i] = va_arg(ap, int);
    va_end(ap);
    int o = 0, cur = -1;
    for (const char *p = str; *p && o < (int)sizeof out - 1; p++) {
        if (*p != '%') { out[o++] = *p; continue; }
        p++;
        if (!*p) break;
        if (*p == '%') { out[o++] = '%'; continue; }
        if (*p == 'i') continue;
        if (*p == 'p') { p++; if (*p >= '1' && *p <= '9') cur = *p - '1'; continue; }
        if (cur >= 0 && *p == 'd') {
            int l = snprintf(out + o, sizeof out - o, "%d", q[cur]);
            if (l > 0) o += l;
            cur = -1; continue;
        }
        if (*p == 'd') {
            int l = snprintf(out + o, sizeof out - o, "%d", q[0]);
            if (l > 0) o += l;
            continue;
        }
        if (*p == '{') {
            p++; int val = 0;
            while (*p >= '0' && *p <= '9') { val = val * 10 + (*p - '0'); p++; }
            if (*p == '}') p++;
            if (*p == 'd') {
                int l = snprintf(out + o, sizeof out - o, "%d", val);
                if (l > 0) o += l;
            }
            p--; continue;
        }
        out[o++] = '%'; p--;
    }
    out[o] = 0;
    return out;
}
char *tiparm(const char *str, ...) {
    static char out[512];
    va_list ap; va_start(ap, str);
    int q[10] = {0};
    for (int i = 0; i < 9; i++) q[i] = va_arg(ap, int);
    va_end(ap);
    int o = 0, cur = -1;
    for (const char *p = str; *p && o < (int)sizeof out - 1; p++) {
        if (*p != '%') { out[o++] = *p; continue; }
        p++;
        if (!*p) break;
        if (*p == '%') { out[o++] = '%'; continue; }
        if (*p == 'i') continue;
        if (*p == 'p') { p++; if (*p >= '1' && *p <= '9') cur = *p - '1'; continue; }
        if (cur >= 0 && *p == 'd') {
            int l = snprintf(out + o, sizeof out - o, "%d", q[cur]);
            if (l > 0) o += l;
            cur = -1; continue;
        }
        if (*p == 'd') {
            int l = snprintf(out + o, sizeof out - o, "%d", q[0]);
            if (l > 0) o += l;
            continue;
        }
        if (*p == '{') {
            p++; int val = 0;
            while (*p >= '0' && *p <= '9') { val = val * 10 + (*p - '0'); p++; }
            if (*p == '}') p++;
            if (*p == 'd') {
                int l = snprintf(out + o, sizeof out - o, "%d", val);
                if (l > 0) o += l;
            }
            p--; continue;
        }
        out[o++] = '%'; p--;
    }
    out[o] = 0;
    return out;
}

int tputs(const char *str, int affcnt, int (*putc_fn)(int)) {
    (void)affcnt;
    if (!str || !putc_fn) return ERR;
    for (const char *p = str; *p; p++) putc_fn((unsigned char)*p);
    return OK;
}
int putp(const char *str) {
    if (!str) return ERR;
    flush_out();
    ob_puts(str);
    flush_out();
    return OK;
}

static void vidcomp(attr_t attrs, short pair, char *buf, size_t bufsz) {
    int n = snprintf(buf, bufsz, "\x1b[0");
    if (attrs & A_BOLD) n += snprintf(buf + n, bufsz - n, ";1");
    if (attrs & A_DIM) n += snprintf(buf + n, bufsz - n, ";2");
    if (attrs & A_ITALIC) n += snprintf(buf + n, bufsz - n, ";3");
    if (attrs & A_UNDERLINE) n += snprintf(buf + n, bufsz - n, ";4");
    if (attrs & A_BLINK) n += snprintf(buf + n, bufsz - n, ";5");
    if (attrs & A_REVERSE) n += snprintf(buf + n, bufsz - n, ";7");
    int pr = PAIR_NUMBER((attr_t)(attrs | COLOR_PAIR(pair)));
    int fg = pair_fg[pr], bg = pair_bg[pr];
    if (fg <= 7) n += snprintf(buf + n, bufsz - n, ";%d", 30 + fg);
    else n += snprintf(buf + n, bufsz - n, ";38;5;%d", fg);
    if (bg <= 7) n += snprintf(buf + n, bufsz - n, ";%d", 40 + bg);
    else n += snprintf(buf + n, bufsz - n, ";48;5;%d", bg);
    n += snprintf(buf + n, bufsz - n, "m");
}

int vidputs(chtype attrs, int (*putc_fn)(int)) {
    char buf[96];
    vidcomp(attrs, (short)PAIR_NUMBER(attrs), buf, sizeof buf);
    if (putc_fn) for (char *p = buf; *p; p++) putc_fn((unsigned char)*p);
    return OK;
}
int vidattr(chtype attrs) {
    char buf[96];
    vidcomp(attrs, (short)PAIR_NUMBER(attrs), buf, sizeof buf);
    flush_out();
    ob_puts(buf);
    flush_out();
    return OK;
}
int vid_puts(attr_t attrs, short pair, void *opts, int (*putc_fn)(int)) {
    (void)opts;
    char buf[96];
    vidcomp(attrs, pair, buf, sizeof buf);
    if (putc_fn) for (char *p = buf; *p; p++) putc_fn((unsigned char)*p);
    return OK;
}
int vid_attr(attr_t attrs, short pair, void *opts) {
    (void)opts;
    char buf[96];
    vidcomp(attrs, pair, buf, sizeof buf);
    flush_out();
    ob_puts(buf);
    flush_out();
    return OK;
}

int mvcur(int oldrow, int oldcol, int newrow, int newcol) {
    (void)oldrow; (void)oldcol;
    flush_out();
    ob_printf("\x1b[%d;%dH", newrow + 1, newcol + 1);
    flush_out();
    last_row = newrow; last_col = newcol;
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
    const char *v = cap_lookup(id);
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
    static char buf[64];
    (void)cap;
    snprintf(buf, sizeof buf, "\x1b[%d;%dH", row + 1, col + 1);
    return buf;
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
        Cell c = *win_cell_i(win, i);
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
    WINDOW *w = win_create(my, mx, by, bx, 0, 0);
    if (!w) return NULL;
    w->cury = cy; w->curx = cx;
    for (size_t i = 0; i < (size_t)my * mx; i++) {
        Cell c;
        if (fread(&c, sizeof(Cell), 1, filep) != 1) break;
        *win_cell_i(w, i) = c;
    }
    return w;
}

int scr_dump(const char *filename) {
    FILE *f = fopen(filename, "wb");
    if (!f) return ERR;
    fwrite(&LINES, sizeof(int), 1, f);
    fwrite(&COLS, sizeof(int), 1, f);
    if (front)
        fwrite(front, sizeof(Cell), (size_t)LINES * COLS, f);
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
        if (resize_grid(r, c) != OK) { fclose(f); return ERR; }
    }
    if (front && fread(front, sizeof(Cell), (size_t)LINES * COLS, f) == 1)
        memcpy(back, front, sizeof(Cell) * (size_t)LINES * COLS);
    fclose(f);
    return OK;
}
int scr_init(const char *filename) { (void)filename; return OK; }
int scr_set(const char *filename) { return scr_restore(filename); }

/* ------------------------------------------------------------------ */
/* Soft label keys (curs_slk)                                          */
/* ------------------------------------------------------------------ */
#define MAX_SLK 12
static struct { char label[16]; } s_slk[MAX_SLK];
static int s_slk_count = 0;

int slk_init(int fmt) {
    if (fmt < 0 || fmt > 3) return ERR;
    s_slk_count = (fmt == 3) ? 12 : (fmt == 2) ? 8 : 4;
    memset(s_slk, 0, sizeof s_slk);
    return OK;
}
int slk_set(int labnum, const char *label, int fmt) {
    if (labnum < 1 || labnum > MAX_SLK || !label) return ERR;
    (void)fmt;
    snprintf(s_slk[labnum - 1].label, sizeof s_slk[labnum - 1].label, "%s", label);
    return OK;
}
int slk_wset(int labnum, const wchar_t *label, int fmt) {
    if (labnum < 1 || labnum > MAX_SLK || !label) return ERR;
    (void)fmt;
    wchar_t w = label[0];
    if (w < 128)
        snprintf(s_slk[labnum - 1].label, sizeof s_slk[labnum - 1].label,
                 "%c", (char)w);
    else
        snprintf(s_slk[labnum - 1].label, sizeof s_slk[labnum - 1].label, "?");
    return OK;
}
char *slk_label(int labnum) {
    if (labnum < 1 || labnum > MAX_SLK) return NULL;
    return s_slk[labnum - 1].label;
}
int slk_refresh(void) {
    if (!started) return ERR;
    int y = LINES - 1;
    int cols = (s_slk_count > 0) ? COLS / s_slk_count : COLS;
    for (int i = 0; i < s_slk_count && i < MAX_SLK; i++) {
        wmove(stdscr, y, i * cols);
        wattron(stdscr, A_REVERSE);
        waddstr(stdscr, s_slk[i].label);
        wattroff(stdscr, A_REVERSE);
    }
    return doupdate();
}
int slk_noutrefresh(void) {
    if (!started) return ERR;
    int y = LINES - 1;
    int cols = (s_slk_count > 0) ? COLS / s_slk_count : COLS;
    for (int i = 0; i < s_slk_count && i < MAX_SLK; i++) {
        wmove(stdscr, y, i * cols);
        wattron(stdscr, A_REVERSE);
        waddstr(stdscr, s_slk[i].label);
        wattroff(stdscr, A_REVERSE);
    }
    return wnoutrefresh(stdscr);
}
int slk_clear(void) { memset(s_slk, 0, sizeof s_slk); return OK; }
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
    char buf[8192];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return ERR;
    return waddstr(win, buf);
}

int pecho_wchar(WINDOW *pad, const cchar_t *wch) {
    if (!pad || !wch) return ERR;
    int y = pad->cury, x = pad->curx;
    if (wadd_wch(pad, wch) != OK) return ERR;
    if (back && y < LINES && x < COLS)
        back[(size_t)y * COLS + x] = *win_at(pad, y, x);
    return doupdate();
}

int vwprintw(WINDOW *win, const char *fmt, va_list varglist) {
    char buf[8192];
    int n = vsnprintf(buf, sizeof buf, fmt, varglist);
    if (n < 0) return ERR;
    return waddstr(win, buf);
}
int vw_printw(WINDOW *win, const char *fmt, va_list varglist) {
    return vwprintw(win, fmt, varglist);
}

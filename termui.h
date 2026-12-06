/*
 * termui.h - a lightweight, zero-external-dependency C11 terminal UI library.
 *
 * A modern drop-in replacement for a useful subset of ncurses(3), built on:
 *   - POSIX <termios.h>, <sys/ioctl.h>, <poll.h>
 *   - VT100 / xterm ANSI escape sequences (no terminfo, no libncurses)
 *
 * Everything is implemented in termui.c with no external linkage beyond libc.
 *
 * Build (terminal demo):
 *   gcc -std=gnu11 -O2 -Wall -Wextra -o demo demo.c termui.c
 *   tcc -std=gnu11 -O2 -Wall -Wextra -o demo demo.c termui.c
 *
 * Design highlights
 * ----------------
 *  - Each WINDOW owns an independent cell buffer; drawing only touches memory.
 *  - doupdate() composites windows onto a virtual "back" grid, diffs it
 *    against the "front" grid, emits minimal cursor positioning + SGR deltas
 *    into one dynamic byte buffer and flushes it in a single write() syscall.
 *  - Raw input is parsed by a UTF-8 + escape-sequence state machine; a lone
 *    ESC is disambiguated from CSI/SS3 sequences with a short poll() timeout.
 *  - SIGWINCH sets a sig_atomic_t flag; the next wgetch()/doupdate()
 *    re-queries TIOCGWINSZ, reallocates the grids, forces a full redraw and
 *    returns KEY_RESIZE.
 *  - Terminal state (primary screen, cursor, termios) is restored on normal
 *    exit via atexit() and on SIGINT/SIGTERM via signal handlers.
 *
 * The KEY_* constants occupy a reserved range [0x100, 0x400). Decoded UTF-8
 * codepoints greater than or equal to 0x100 are returned verbatim; because
 * KEY_* values are intentionally small this is unambiguous for typical input.
 */

#ifndef TERMUI_H
#define TERMUI_H

#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Basic constants / return values                                     */
/* ------------------------------------------------------------------ */
#define OK    0
#define ERR   (-1)

/* ------------------------------------------------------------------ */
/* Attributes (packed into the high byte of the cell attrs field).     */
/* ------------------------------------------------------------------ */
#define A_NORMAL       0x0000u
#define A_BOLD         0x0001u
#define A_DIM          0x0002u
#define A_ITALIC       0x0004u
#define A_UNDERLINE    0x0008u
#define A_REVERSE      0x0010u
#define A_BLINK        0x0020u
#define A_STANDOUT     A_REVERSE

/* Color-pair number is stored in the high byte of attrs.             */
#define COLOR_PAIR(n)   (((uint16_t)(n) << 8) & 0xFF00u)
#define PAIR_NUMBER(a)  (((uint16_t)(a) >> 8) & 0x00FFu)

/* 8 basic palette indices (also used as classic pair colors).        */
#define COLOR_BLACK     0
#define COLOR_RED       1
#define COLOR_GREEN     2
#define COLOR_YELLOW    3
#define COLOR_BLUE      4
#define COLOR_MAGENTA   5
#define COLOR_CYAN      6
#define COLOR_WHITE     7

/* ------------------------------------------------------------------ */
/* KEY_* codes (reserved range, ncurses-compatible values).            */
/* ------------------------------------------------------------------ */
#define KEY_ESC        27
#define KEY_CODE_YES   0x100
#define KEY_BREAK      0x101
#define KEY_DOWN       0x102
#define KEY_UP         0x103
#define KEY_LEFT       0x104
#define KEY_RIGHT      0x105
#define KEY_HOME       0x106
#define KEY_BACKSPACE  0x107
#define KEY_F0         0x108
#define KEY_F(n)       (KEY_F0 + (n))
#define KEY_DL         0x148
#define KEY_IL         0x149
#define KEY_DC         0x14a
#define KEY_IC         0x14b
#define KEY_EIC        0x14c
#define KEY_CLEAR      0x14d
#define KEY_EOS        0x14e
#define KEY_EOL        0x14f
#define KEY_SF         0x150
#define KEY_SR         0x151
#define KEY_NPAGE      0x152
#define KEY_PPAGE      0x153
#define KEY_STAB       0x154
#define KEY_CTAB       0x155
#define KEY_CATAB      0x156
#define KEY_ENTER      0x157
#define KEY_PRINT      0x15a
#define KEY_LL         0x15b
#define KEY_A1         0x15c
#define KEY_A3         0x15d
#define KEY_B2         0x15e
#define KEY_C1         0x15f
#define KEY_C3         0x160
#define KEY_BTAB       0x161
#define KEY_BEG        0x162
#define KEY_CANCEL     0x163
#define KEY_CLOSE      0x164
#define KEY_COMMAND    0x165
#define KEY_COPY       0x166
#define KEY_CREATE     0x167
#define KEY_END        0x168
#define KEY_EXIT       0x169
#define KEY_FIND       0x16a
#define KEY_HELP       0x16b
#define KEY_MARK       0x16c
#define KEY_MESSAGE    0x16d
#define KEY_MOVE       0x16e
#define KEY_NEXT       0x16f
#define KEY_OPEN       0x170
#define KEY_OPTIONS    0x171
#define KEY_PREVIOUS   0x172
#define KEY_REDO       0x173
#define KEY_REFERENCE  0x174
#define KEY_REFRESH    0x175
#define KEY_REPLACE    0x176
#define KEY_RESTART    0x177
#define KEY_RESUME     0x178
#define KEY_SAVE       0x179
#define KEY_SBEG       0x17a
#define KEY_SCANCEL    0x17b
#define KEY_SCOMMAND   0x17c
#define KEY_SCOPY      0x17d
#define KEY_SCREATE    0x17e
#define KEY_SDC        0x17f
#define KEY_SDL        0x180
#define KEY_SELECT     0x181
#define KEY_SEND       0x182
#define KEY_SEOL       0x183
#define KEY_SEXIT      0x184
#define KEY_SFIND      0x185
#define KEY_SHELP      0x186
#define KEY_SHOME      0x187
#define KEY_SIC        0x188
#define KEY_SLEFT      0x189
#define KEY_SMESSAGE   0x18a
#define KEY_SMOVE      0x18b
#define KEY_SNEXT      0x18c
#define KEY_SOPTIONS   0x18d
#define KEY_SPREVIOUS  0x18e
#define KEY_SPRINT     0x18f
#define KEY_SREDO      0x190
#define KEY_SREPLACE   0x191
#define KEY_SRIGHT     0x192
#define KEY_SRSUME     0x193
#define KEY_SSAVE      0x194
#define KEY_SSUSPEND   0x195
#define KEY_SUNDO      0x196
#define KEY_SUSPEND    0x197
#define KEY_UNDO       0x198
#define KEY_RESIZE     0x199
#define KEY_MOUSE      0x19a
#define KEY_FOCUS_IN   0x19b   /* terminal focus gained (CSI ?1004h) */
#define KEY_FOCUS_OUT  0x19c   /* terminal focus lost                */

/* ------------------------------------------------------------------ */
/* Mouse (SGR reporting) event + mask types.                           */
/* ------------------------------------------------------------------ */
typedef unsigned long mmask_t;

typedef struct MEVENT {
    short id;        /* unused (always 0)                              */
    int x, y;        /* cell coordinates (1-based in the SGR protocol)  */
    int z;           /* unused (always 0)                              */
    mmask_t bstate;  /* button/action bitmask                          */
} MEVENT;

#define BUTTON1_PRESSED         0x00000002L
#define BUTTON1_RELEASED        0x00000004L
#define BUTTON2_PRESSED         0x00000008L
#define BUTTON2_RELEASED        0x00000010L
#define BUTTON3_PRESSED         0x00000020L
#define BUTTON3_RELEASED        0x00000040L
#define BUTTON4_PRESSED         0x00000080L
#define BUTTON4_RELEASED        0x00000100L
#define BUTTON1_CLICKED         0x00000400L
#define BUTTON2_CLICKED         0x00000800L
#define BUTTON3_CLICKED         0x00001000L
#define REPORT_MOUSE_POSITION   0x00010000L
#define ALL_MOUSE_EVENTS        0xFFFFFFFFL

/* ------------------------------------------------------------------ */
/* Opaque window type.                                                 */
/* ------------------------------------------------------------------ */
typedef struct WINDOW WINDOW;

/* Global state exposed to the application.                           */
extern WINDOW *stdscr;
extern int LINES;          /* number of rows on the terminal            */
extern int COLS;           /* number of columns on the terminal         */

/* ------------------------------------------------------------------ */
/* Lifecycle & terminal mode                                           */
/* ------------------------------------------------------------------ */
WINDOW *initscr(void);
int endwin(void);
int raw(void);
int cbreak(void);
int noecho(void);
int echo(void);
int keypad(WINDOW *win, bool bf);
int nodelay(WINDOW *win, bool bf);
int timeout(int delay_ms);
int curs_set(int visibility);

/* ------------------------------------------------------------------ */
/* Windows & sub-windows                                               */
/* ------------------------------------------------------------------ */
WINDOW *newwin(int nlines, int ncols, int begin_y, int begin_x);
int delwin(WINDOW *win);
int wrefresh(WINDOW *win);
int refresh(void);
int wnoutrefresh(WINDOW *win);
int doupdate(void);
int werase(WINDOW *win);
int erase(void);
int wclear(WINDOW *win);
int clear(void);
int wmove(WINDOW *win, int y, int x);
int move(int y, int x);

/* ------------------------------------------------------------------ */
/* Drawing & text output (UTF-8 aware)                                 */
/* ------------------------------------------------------------------ */
int waddch(WINDOW *win, uint32_t ch);
int addch(uint32_t ch);
int mvaddch(int y, int x, uint32_t ch);
int waddstr(WINDOW *win, const char *str);
int addstr(const char *str);
int mvaddstr(int y, int x, const char *str);
int wprintw(WINDOW *win, const char *fmt, ...);
int printw(const char *fmt, ...);
int mvprintw(int y, int x, const char *fmt, ...);
int box(WINDOW *win, uint32_t verch, uint32_t horch);
int box_rounded(WINDOW *win);
int whline(WINDOW *win, uint32_t ch, int n);
int wvline(WINDOW *win, uint32_t ch, int n);

/* ------------------------------------------------------------------ */
/* Color & attributes                                                  */
/* ------------------------------------------------------------------ */
int start_color(void);
int init_pair(short pair, short fg, short bg);
int wattron(WINDOW *win, int attrs);
int wattroff(WINDOW *win, int attrs);
int wattrset(WINDOW *win, int attrs);
int wset_rgb(WINDOW *win, uint32_t fg_rgb, uint32_t bg_rgb);

/* ------------------------------------------------------------------ */
/* Keyboard & mouse input                                              */
/* ------------------------------------------------------------------ */
int getch(void);
int wgetch(WINDOW *win);
mmask_t mousemask(mmask_t newmask, mmask_t *oldmask);
int getmouse(MEVENT *event);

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

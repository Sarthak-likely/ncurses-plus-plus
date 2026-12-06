/*
 * demo.c - interactive TUI demo for the termui terminal UI library.
 *
 * Features demonstrated:
 *   - multiple bordered windows (classic + rounded Unicode borders)
 *   - 24-bit RGB gradient rendering (wset_rgb)
 *   - live keyboard + mouse click coordinate tracking (mousemask/getmouse)
 *   - a scrollable list with keyboard and mouse navigation
 *   - dynamic terminal resize handling (KEY_RESIZE)
 *
 * Build:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -o demo demo.c termui.c
 *   tcc -std=gnu11 -O2 -Wall -Wextra -o demo demo.c termui.c
 */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* ------------------------------------------------------------------ */
/* Demo state                                                          */
/* ------------------------------------------------------------------ */

#define NITEMS 32

static const char *items[NITEMS] = {
    "termui.c - core renderer",
    "termui.h - public API",
    "Double-buffered cell grid",
    "UTF-8 / wide CJK support",
    "ESC / CSI / SS3 parser",
    "SGR mouse reporting",
    "SIGWINCH resize handling",
    "24-bit RGB truecolor",
    "Rounded Unicode borders",
    "Single-write() diff flush",
    "atexit + signal cleanup",
    "No external dependencies",
    "tcc & gcc clean builds",
    "valgrind / ASan clean",
    "POSIX termios raw mode",
    "poll() lone-ESC disambiguation",
    "minimal SGR deltas",
    "zero heap leaks",
    "KEY_* key constants",
    "newwin / delwin",
    "wprintw variadic output",
    "box / box_rounded",
    "whline / wvline",
    "init_pair classic colors",
    "wset_rgb truecolor",
    "nodelay / timeout",
    "curs_set visibility",
    "keypad / noecho",
    "alternate screen buffer",
    "front vs back grid",
    "cursor positioning",
    "flush everything once"
};

static int sel = 0;          /* selected item index                      */
static int list_offset = 0;  /* first visible item                       */
static int last_mx = -1, last_my = -1;
static int last_mbtn = 0;
static int clicks = 0;
static int focus_state = 1;   /* terminal focus (CSI ?1004h) */
static int s_wave = TUI_WAVE_SINE;
static int s_sound_on = 0;
static int s_song_on = 0;
static int s_mute = 0;

/* A short looping "song": a C-major arpeggio with light chords. */
static const TUI_Note s_demo_song[] = {
    { TUI_WAVE_SINE,     261.63f, 0.0f, 0.0f, 0.20f, 0.5 }, /* C4  */
    { TUI_WAVE_SINE,     329.63f, 0.0f, 0.0f, 0.20f, 0.5 }, /* E4  */
    { TUI_WAVE_SINE,     392.00f, 0.0f, 0.0f, 0.20f, 0.5 }, /* G4  */
    { TUI_WAVE_SINE,     523.25f, 0.0f, 0.0f, 0.20f, 1.0 }, /* C5  */
    { TUI_WAVE_SINE,     329.63f, 392.00f, 523.25f, 0.15f, 1.0 }, /* C  */
    { TUI_WAVE_SINE,     293.66f, 369.99f, 440.00f, 0.15f, 1.0 }, /* Dm */
    { TUI_WAVE_SINE,     261.63f, 329.63f, 392.00f, 0.15f, 1.0 }, /* C  */
    { TUI_WAVE_SINE,     220.00f, 293.66f, 349.23f, 0.15f, 1.0 }, /* Am */
};

/* --- animation state --- */
static TUI_Animator g_slide, g_tw, g_pulse, g_marq;
static float g_slide_p = 0.0f;   /* eased progress for pane slide-in */
static float g_tw_p = 0.0f;      /* headline typewriter progress      */
static float g_pulse_k = 0.0f;   /* selection highlight pulse 0..1   */
static float g_marq_p = 0.0f;    /* marquee ticker cycle              */

/* ------------------------------------------------------------------ */
/* Drawing helpers                                                     */
/* ------------------------------------------------------------------ */

/* Draw a 24-bit vertical gradient inside a window using wset_rgb. */
static void draw_gradient(WINDOW *win, int h, int w) {
    for (int y = 0; y < h; y++) {
        float t = (h <= 1) ? 0.0f : (float)y / (float)(h - 1);
        uint32_t r = (uint32_t)(30 + 200 * t);
        uint32_t g = (uint32_t)(80 + 140 * (1.0f - t));
        uint32_t b = (uint32_t)(120 + 120 * t);
        uint32_t rgb = (r << 16) | (g << 8) | b;
        wset_rgb(win, 0xffffff, rgb);
        wmove(win, y, 0);
        for (int x = 0; x < w; x++)
            waddch(win, ' ');
    }
    wset_rgb(win, 0xffffff, 0x000000); /* restore default */
}

/* Draw the scrollable list window. Content is inset from the border so the
 * perimeter (drawn afterwards by the caller) is not overwritten. */
static void draw_list(WINDOW *win, int h, int w) {
    werase(win);

    int inner_h = h - 2;               /* rows 1 .. h-2 */
    if (inner_h < 1) inner_h = 1;
    int inner_w = w - 2;               /* cols 1 .. w-2 */

    /* Make sure selection is visible. */
    if (sel < list_offset)
        list_offset = sel;
    if (sel >= list_offset + inner_h)
        list_offset = sel - inner_h + 1;
    if (list_offset < 0)
        list_offset = 0;

    for (int i = 0; i < inner_h; i++) {
        int idx = list_offset + i;
        if (idx >= NITEMS)
            break;
        if (idx == sel) {
            /* pulsing highlight: lerp between cyan and a warm white */
            uint32_t pul = rgb_lerp(0x11a8c8, 0xfff6e0, g_pulse_k);
            wset_rgb(win, 0x000000, pul);
        } else {
            wset_pair(win, 2);
        }
        wmove(win, i + 1, 1);
        char line[256];
        snprintf(line, sizeof line, "%2d %s", idx + 1, items[idx]);
        int len = (int)strlen(line);
        if (len > inner_w) len = inner_w;
        waddstr(win, line);
        for (int j = len; j < inner_w; j++)
            waddch(win, ' ');
    }

    /* scrollbar (just inside the right border) */
    if (NITEMS > inner_h) {
        int thumb_start = (int)((long)list_offset * (inner_h - 1) /
                                (NITEMS > 1 ? NITEMS - 1 : 1));
        wset_rgb(win, 0xd0d0d0, 0x333333);
        for (int i = 0; i < inner_h; i++) {
            wmove(win, i + 1, w - 2);
            waddch(win, (i == thumb_start) ? '|' : ' ');
        }
        wset_rgb(win, 0xffffff, 0x000000);
    }
}

/* Draw the status / mouse-tracking window (two lines). */
static void draw_status(WINDOW *win, int w) {
    werase(win);

    wattron(win, COLOR_PAIR(2));
    if (last_mx >= 0 && last_my >= 0) {
        char buf[160];
        const char *btn = last_mbtn == 0 ? "L" :
                          last_mbtn == 1 ? "M" :
                          last_mbtn == 2 ? "R" : "?";
        snprintf(buf, sizeof buf, "mouse @(%d,%d) %s button   clicks=%d",
                 last_mx, last_my, btn, clicks);
        wmove(win, 0, 1);
        waddstr(win, buf);
        int len = (int)strlen(buf);
        for (int i = len; i < w - 2; i++)
            waddch(win, ' ');
    } else {
        const char *msg =
            "mouse | /PgUp/PgDn/Home/End | c=copy 1-4 wave Sp note p song s mute q quit";
        wmove(win, 0, 1);
        waddstr(win, msg);
        int len = (int)strlen(msg);
        for (int i = len; i < w - 2; i++)
            waddch(win, ' ');
    }
    wattroff(win, COLOR_PAIR(2));

    /* second line: focus state + a clickable hyperlink */
    wattron(win, COLOR_PAIR(3));
    wmove(win, 1, 1);
    waddstr(win, focus_state ? "focus: gained" : "focus: LOST");
    wattroff(win, COLOR_PAIR(3));
    tui_link(win, 1, w - 18, "https://example.com", "example.com");

    /* third line: detected terminal profile (QoL) + sound status */
    {
        TUI_TermInfo ti;
        tui_terminal_info(&ti);
        char buf[192];
        int pn = snprintf(buf, sizeof buf,
                          "term: %s  colors: %d  rgb:%s  bg:#%06x%s",
                          ti.family, ti.color_depth,
                          ti.supports_rgb ? "yes" : "no",
                          (unsigned)ti.default_bg,
                          ti.bg_known ? "" : " (guess)");
        if (!s_sound_on) {
            if (pn > 0 && (size_t)pn < sizeof buf)
                snprintf(buf + pn, sizeof buf - (size_t)pn, "  | snd:off");
        } else {
            const char *wv = (s_wave == TUI_WAVE_SINE) ? "sine" :
                             (s_wave == TUI_WAVE_SQUARE) ? "square" :
                             (s_wave == TUI_WAVE_TRIANGLE) ? "triangle" :
                             "saw";
            const char *song = s_song_on ? " song:on" : "";
            const char *muted = s_mute ? " MUTED" : "";
            if (pn > 0 && (size_t)pn < sizeof buf)
                snprintf(buf + pn, sizeof buf - (size_t)pn,
                         "  | snd:on [%s]%s%s", wv, song, muted);
        }
        wattron(win, COLOR_PAIR(3));
        wmove(win, 2, 1);
        waddstr(win, buf);
        wattroff(win, COLOR_PAIR(3));
    }
}

/* Draw everything. Called on startup and after every resize. */
static void redraw_all(void) {
    int maxw = COLS;
    int maxh = LINES;

    int listw = (int)(maxw * 0.55);
    int gradw = maxw - listw;
    int listh = maxh - 8;          /* rows 1 .. maxh-8 */
    int gradh = listh;

    if (listw < 8) listw = 8;
    if (gradw < 8) gradw = 8;
    if (listh < 2) listh = 2;
    if (gradh < 2) gradh = 2;

    /* Clear whole screen first (avoids residue from a larger layout). */
    erase();

    /* Headline: animated typewriter reveal. */
    wattron(stdscr, A_BOLD | COLOR_PAIR(3));
    tui_effect_typewriter(stdscr, 0, 0, " ncurses++ | termui ", g_tw_p);
    if (maxw > 30 && g_tw_p >= 0.6f)
        mvaddstr(0, maxw - 22, " 24-bit RGB TUI demo ");
    wattroff(stdscr, A_BOLD | COLOR_PAIR(3));
    /* Composite the stdscr base (blank + title) onto the back grid. */
    wnoutrefresh(stdscr);

    /* Gradient pane slides in from the right (eased). */
    float s = tui_ease_map(tui_ease_cubic_out, g_slide_p);
    int gx = listw + (int)((1.0f - s) * gradw);

    WINDOW *list = newwin(listh, listw, 1, 0);
    WINDOW *grad = newwin(gradh, gradw, 1, gx);
    WINDOW *show = newwin(4, maxw, maxh - 8, 0);
    WINDOW *status = newwin(3, maxw, maxh - 3, 0);

    if (list) {
        draw_list(list, listh, listw);
        box_rounded(list);   /* border on top of the inset content */
    }
    if (grad) {
        draw_gradient(grad, gradh, gradw);
        box(grad, 0, 0);    /* border overwrites the gradient perimeter */
        wattron(grad, COLOR_PAIR(2));
        wmove(grad, 0, 2);
        waddstr(grad, "RGB gradient");
        wattroff(grad, COLOR_PAIR(2));
    }

    /* ---- modern feature showcase band (4 rows) ---- */
    if (show) {
        werase(show);
        wmove(show, 0, 1);
        wprintm(show,
            "[b]modern[x] [u]markup[x] {fg:#ffcc00}wprintm{x} "
            "{fg:red}[r]{x} {fg:cyan}truecolor{x} {pair:2}pairs{x}");
        wmove(show, 1, 1);
        wgradstr(show, "Gradient text: per-column 24-bit truecolor",
                 rgb(255, 0, 102), rgb(0, 204, 255));

        /* looping marquee ticker */
        wset_pair(show, 3);
        tui_effect_marquee(show, 2, maxw - 2,
            " termui animation - easing - tweens - keyframes - effects - "
            "transparent overlays - progress bars - hyperlinks - "
            "24-bit gradients - focus events ", g_marq_p);
        wset_rgb(show, 0xffffff, 0x000000);

        float pct = (float)(sel + 1) / (float)NITEMS;
        char lbl[32];
        snprintf(lbl, sizeof lbl, "item %d/%d", sel + 1, NITEMS);
        wprogressbar(show, 3, 1, 30, pct, lbl);
        tui_link(show, 3, 36, "https://example.com", "example.com");
    }
    if (status) draw_status(status, maxw);

    /* Composite every window into the back grid WITHOUT flushing. Doing all
     * compositing first, then a single doupdate() at the end of the frame,
     * produces exactly one atomic write() per frame. Flushing per-window
     * (as wrefresh does) would expose intermediate blank/partial states to
     * the terminal and cause visible flicker. */
    if (list) wnoutrefresh(list);
    if (grad) wnoutrefresh(grad);

    /* Transparent overlay floating over the gradient pane, with a
     * tween-driven fade-in. */
    if (grad) {
        WINDOW *ovl = newwin_overlay(4, 24, 2, gx + 6);
        if (ovl) {
            box_rounded(ovl);
            wset_rgb(ovl, 0xffffff, 0x000000);
            wattron(ovl, A_BOLD);
            wmove(ovl, 1, 1);
            waddstr(ovl, "OVERLAY");
            wattroff(ovl, A_BOLD);
            wmove(ovl, 2, 1);
            waddstr(ovl, "see-through pane");
            /* neon "glow" that breathes into the terminal background */
            tui_effect_glow_to_bg(ovl, g_pulse_k, rgb(0x22, 0xcc, 0xff));
            wnoutrefresh(ovl);
            delwin(ovl);
        }
    }

    if (show) wnoutrefresh(show);
    if (status) wnoutrefresh(status);

    doupdate();   /* one flush for the whole frame */

    if (list) delwin(list);
    if (grad) delwin(grad);
    if (show) delwin(show);
    if (status) delwin(status);
}

/* Map a mouse cell position to a list item index (or -1). */
static int mouse_to_item(int x, int y) {
    int listw = (int)(COLS * 0.55);
    int listh = LINES - 9;
    if (listw < 8) listw = 8;
    if (listh < 2) listh = 2;
    if (x < 1 || x >= listw - 1)
        return -1;
    if (y < 1 || y > listh)
        return -1;
    int idx = (y - 1) + list_offset;
    if (idx < 0) idx = 0;
    if (idx >= NITEMS) idx = NITEMS - 1;
    return idx;
}

/* ------------------------------------------------------------------ */
/* Main                                                               */
/* ------------------------------------------------------------------ */

int main(void) {
    if (initscr() == NULL)
        return 1;
    start_color();
    noecho();
    cbreak();
    curs_set(0);
    keypad(stdscr, true);

    init_pair(1, COLOR_BLACK, COLOR_CYAN);   /* selected item  */
    init_pair(2, COLOR_WHITE, COLOR_BLUE);   /* normal rows     */
    init_pair(3, COLOR_YELLOW, COLOR_BLACK); /* title           */

    mousemask(ALL_MOUSE_EVENTS, NULL);
    focusreport(true);
    tui_title("ncurses++ - termui demo");

    s_sound_on = tui_sound_init();   /* ALSA auto-detected; may be off */

    /* ---- animation setup ---- */
    tui_animator_init(&g_slide, 900, false, false);   /* slide pane in */
    tui_animator_init(&g_tw, 1200, false, false);     /* headline reveal */
    /* loop: true sine oscillation for a seamless, corner-free pulse */
    tui_animator_init_sine(&g_pulse, 2200);
    tui_animator_init(&g_marq, 4000, true, false);    /* loop: marquee */

    redraw_all();

    MEVENT ev;
    int running = 1;
    while (running) {
        /* Blend animation with input: wait up to 16ms (a frame) so tweens
         * and animators keep running even when the terminal is idle. */
        int r = tui_wait_anim_or_input(16);
        tui_anim_step();

        /* sample progress for this frame */
        g_slide_p = tui_animator_progress(&g_slide);
        g_tw_p = tui_animator_progress(&g_tw);
        g_pulse_k = tui_animator_progress(&g_pulse);
        g_marq_p = tui_animator_progress(&g_marq);

        if (r == 1) {
            int ch = getch();   /* input is available; will not stall */
            switch (ch) {
            case 'q':
            case 'Q':
            case KEY_ESC:
                running = 0;
                break;
            case 'c':
            case 'C':
                tui_clipboard(items[sel]);
                tui_bell();
                break;
            case '1':
                s_wave = TUI_WAVE_SINE;
                break;
            case '2':
                s_wave = TUI_WAVE_SQUARE;
                break;
            case '3':
                s_wave = TUI_WAVE_TRIANGLE;
                break;
            case '4':
                s_wave = TUI_WAVE_SAWTOOTH;
                break;
            case ' ':
                if (s_sound_on && !s_mute && sel >= 0) {
                    float base = 220.0f *
                        powf(2.0f, (float)(sel % 12) / 12.0f);
                    tui_tone_note(0, s_wave, base, 0.25f, 300);
                    tui_tone_note(1, s_wave, base * 1.25f, 0.18f, 300);
                    tui_tone_note(2, s_wave, base * 1.5f, 0.18f, 300);
                    /* NOTE: no tui_bell() here — the visual bell triggers a
                     * full terminal flash/repaint that reads as scene lag. */
                }
                break;
            case 'm':
            case 'M':
                tui_tone_all_stop();
                tui_song_stop();
                s_song_on = 0;
                break;
            case 's':
            case 'S':
                s_mute = !s_mute;
                if (s_mute) {
                    tui_tone_all_stop();
                    tui_song_stop();
                    s_song_on = 0;
                }
                break;
            case 'p':
            case 'P':
                if (s_sound_on) {
                    if (s_song_on) {
                        tui_song_stop();
                        s_song_on = 0;
                    } else {
                        int n = (int)(sizeof s_demo_song / sizeof s_demo_song[0]);
                        if (tui_song_play(s_demo_song, n, 96.0, 1, 6) == OK)
                            s_song_on = 1;
                    }
                }
                break;
            case KEY_FOCUS_IN:
                focus_state = 1;
                break;
            case KEY_FOCUS_OUT:
                focus_state = 0;
                break;
            case KEY_RESIZE:
                break;   /* geometry refresh happens in redraw_all() */
            case KEY_UP:
                if (sel > 0) sel--;
                break;
            case KEY_DOWN:
                if (sel < NITEMS - 1) sel++;
                break;
            case KEY_PPAGE:
                sel -= 10; if (sel < 0) sel = 0;
                break;
            case KEY_NPAGE:
                sel += 10; if (sel > NITEMS - 1) sel = NITEMS - 1;
                break;
            case KEY_HOME:
                sel = 0;
                break;
            case KEY_END:
                sel = NITEMS - 1;
                break;
            case KEY_MOUSE:
                if (getmouse(&ev) == OK) {
                    last_mx = ev.x;
                    last_my = ev.y;
                    /* Count a "click" only on an actual button press. */
                    if (ev.bstate & (BUTTON1_PRESSED)) {
                        last_mbtn = 0;
                        clicks++;
                        int idx = mouse_to_item(ev.x, ev.y);
                        if (idx >= 0) sel = idx;
                    } else if (ev.bstate & (BUTTON2_PRESSED)) {
                        last_mbtn = 1;
                        clicks++;
                    } else if (ev.bstate & (BUTTON3_PRESSED)) {
                        last_mbtn = 2;
                        clicks++;
                    } else if (ev.bstate & 0x00000200L) { /* wheel up */
                        if (sel > 0) sel--;
                        last_mbtn = 0;
                    } else if (ev.bstate & 0x00000400L) { /* wheel down */
                        if (sel < NITEMS - 1) sel++;
                        last_mbtn = 0;
                    }
                }
                break;
            default:
                break;
            }
        }

        redraw_all();   /* every frame, animated */
    }

    tui_tween_cancel_all();
    tui_sound_shutdown();

    /* Clean shutdown: endwin() restores the terminal; delwin(stdscr)
     * releases the last remaining heap allocation so valgrind/ASan are
     * clean. */
    endwin();
    delwin(stdscr);
    return 0;
}

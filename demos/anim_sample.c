/*
 * anim_sample.c - showcase of the termui animation subsystem.
 *
 * Demonstrates:
 *   tui_ease_*            easing curves (linear … bounce)
 *   TUI_Animator          looping / ping-pong normalized clock
 *   TUI_Keyframe          piecewise-linear channel sampling (motion path)
 *   TUI_Tween             scheduled channel animation with an update callback
 *   tui_wait_anim_or_input ~60fps frame pacing blended with input
 *   tui_effect_typewriter / tui_effect_marquee / tui_effect_fade_win
 *   wgradstr / wprogressbar / wprintm markup
 *
 * Build:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -lm -o anim_sample anim_sample.c termui.c
 *   tcc -std=gnu11 -O2 -Wall -Wextra -lm -o anim_sample anim_sample.c termui.c
 */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Animation state                                                    */
/* ------------------------------------------------------------------ */

static TUI_Animator g_title, g_slide, g_pulse, g_bounce, g_marq, g_overlay;
static float g_title_p, g_slide_p, g_pulse_p, g_bounce_p, g_marq_p, g_overlay_p;

/* Bouncing marker x-position, driven by a looping tween. */
static float g_box_x = 2.0f;

static int box_update(void *ud, float t, const float *v) {
    (void)ud;
    (void)t;
    g_box_x = v[0];
    return 0;
}

/* ------------------------------------------------------------------ */
/* Keyframe path: a dot that travels a looped route                   */
/* ------------------------------------------------------------------ */

#define N_KEYFRAMES 4
static TUI_Keyframe g_kf[N_KEYFRAMES] = {
    { 0.00f, { 10.0f,  8.0f, 0.0f, 0.0f } },
    { 0.33f, { 62.0f,  4.0f, 0.0f, 0.0f } },
    { 0.66f, { 22.0f, 13.0f, 0.0f, 0.0f } },
    { 1.00f, { 40.0f,  8.0f, 0.0f, 0.0f } },
};

/* ------------------------------------------------------------------ */
/* Drawing                                                            */
/* ------------------------------------------------------------------ */

static void draw_title(int maxw) {
    wattron(stdscr, A_BOLD | COLOR_PAIR(3));
    tui_effect_typewriter(stdscr, 0, 0,
        " ncurses++ | animation sample ", g_title_p);
    if (maxw > 40 && g_title_p >= 0.7f)
        mvaddstr(0, maxw - 26, "  easing · tween · keyframe · fade ");
    wattroff(stdscr, A_BOLD | COLOR_PAIR(3));

    wattron(stdscr, COLOR_PAIR(2));
    mvaddstr(2, 2, "q/Esc quit   ·   resize redraws   ·   terminal focus tracked");
    wattroff(stdscr, COLOR_PAIR(2));
}

static void draw_keyframe_dot(int maxw, int maxh) {
    float kx = tui_keyframe_sample(g_kf, N_KEYFRAMES, g_bounce_p, 0);
    float ky = tui_keyframe_sample(g_kf, N_KEYFRAMES, g_bounce_p, 1);
    int x = (int)kx;
    int y = (int)ky;
    if (x < 1) x = 1;
    if (x > maxw - 2) x = maxw - 2;
    if (y < 4) y = 4;
    if (y > maxh - 5) y = maxh - 5;

    wattron(stdscr, A_BOLD | COLOR_PAIR(1));
    mvaddch(y, x, 0x25CFu); /* ● */
    wattroff(stdscr, A_BOLD | COLOR_PAIR(1));

    wattron(stdscr, COLOR_PAIR(2));
    mvaddstr(y, x + 2, "keyframe path");
    wattroff(stdscr, COLOR_PAIR(2));
}

static void draw_slide_pane(int maxw, int maxh) {
    int pw = maxw / 3;
    if (pw < 12) pw = 12;
    int ph = maxh - 6;
    if (ph < 4) ph = 4;
    float s = tui_ease_map(tui_ease_cubic_out, g_slide_p);
    int px = maxw - pw + (int)((1.0f - s) * (float)pw);
    int py = 4;

    WINDOW *pane = newwin(ph, pw, py, px);
    if (!pane)
        return;

    for (int y = 0; y < ph; y++) {
        float t = (ph <= 1) ? 0.0f : (float)y / (float)(ph - 1);
        uint32_t r = (uint32_t)(15 + (int)(45 * t));
        uint32_t g = (uint32_t)(26 + (int)(80 * t));
        uint32_t b = (uint32_t)(46 + (int)(130 * t));
        wset_rgb(pane, 0xffffff, (r << 16) | (g << 8) | b);
        wmove(pane, y, 0);
        for (int x = 0; x < pw; x++)
            waddch(pane, ' ');
    }
    wset_rgb(pane, 0xffffff, 0x000000);
    box_rounded(pane);
    wattron(pane, A_BOLD | COLOR_PAIR(3));
    wmove(pane, 0, 2);
    waddstr(pane, " eased slide-in ");
    wattroff(pane, A_BOLD | COLOR_PAIR(3));
    wset_rgb(pane, 0xe0e0e0, 0x000000);
    wmove(pane, 2, 1);
    wprintm(pane, "[b]TUI_Animator[.] cubic-out easing[x]");
    wmove(pane, 3, 1);
    waddstr(pane, "pane slides in from the right");
    wset_rgb(pane, 0xffffff, 0x000000);
    wnoutrefresh(pane);
    delwin(pane);
}

static void draw_pulse_box(int maxw, int maxh) {
    int bw = maxw - 4;
    int bh = 8;
    int bx = 2;
    int by = 13;
    if (bw < 20) bw = 20;
    if (by < 4) by = 4;
    if (by + bh > maxh) by = maxh - bh;

    /* Pulsing border colour between cool cyan and warm yellow. */
    uint32_t pc = rgb_lerp(rgb(0x00, 0xaa, 0xaa), rgb(0xaa, 0xaa, 0x00),
                           g_pulse_p);

    WINDOW *boxwin = newwin(bh, bw, by, bx);
    if (!boxwin)
        return;

    wset_rgb(boxwin, pc, 0x000000);
    box_rounded(boxwin);
    wset_rgb(boxwin, 0xffffff, 0x000000);

    wmove(boxwin, 1, 2);
    wprintm(boxwin, "[b]Pulsing border[.] ping-pong animator[x]");

    /* Bouncing marker (tween-driven), clamped into the box. */
    int mx = (int)g_box_x;
    if (mx < 2) mx = 2;
    if (mx > bw - 6) mx = bw - 6;
    wmove(boxwin, 4, mx);
    waddstr(boxwin, "◆ tween ◆");

    wmove(boxwin, 6, 2);
    waddstr(boxwin, "loops with cubic-in-out easing");
    wnoutrefresh(boxwin);
    delwin(boxwin);
}

static void draw_show_band(int maxw, int maxh) {
    int y = maxh - 7;
    int h = 5;
    if (y < 4)
        return;

    WINDOW *band = newwin(h, maxw, y, 0);
    if (!band)
        return;
    werase(band);

    wattron(band, A_BOLD | COLOR_PAIR(3));
    wmove(band, 0, 1);
    waddstr(band, " showcase ");
    wattroff(band, A_BOLD | COLOR_PAIR(3));

    wmove(band, 1, 1);
    wgradstr(band, "per-column 24-bit truecolor gradient",
             rgb(255, 0, 102), rgb(0, 204, 255));

    wset_pair(band, 2);
    tui_effect_marquee(band, 2, maxw - 2,
        " transparent overlays  ·  progress bars  ·  OSC-8 hyperlinks  ·  "
        "SIGWINCH resize  ·  SGR mouse reporting  ·  zero terminfo ",
        g_marq_p);
    wset_rgb(band, 0xffffff, 0x000000);

    float pct = (g_title_p + g_slide_p + g_pulse_p) / 3.0f;
    char lbl[32];
    snprintf(lbl, sizeof lbl, "frame progress %.0f%%", pct * 100.0f);
    wprogressbar(band, 4, 1, 34, pct, lbl);

    wnoutrefresh(band);
    delwin(band);
}

static void draw_overlay(int maxw, int maxh) {
    int ow = 26, oh = 5;
    int ox = maxw - ow - 2;
    int oy = 6;
    if (ox < 2) ox = 2;
    if (oy + oh > maxh - 7) oy = maxh - 7 - oh;

    WINDOW *ovl = newwin_overlay(oh, ow, oy, ox);
    if (!ovl)
        return;

    /* Give cells color_mode = 1 so the fade effect visibly tints them. */
    wset_rgb(ovl, 0xffffff, 0x1a1a1a);
    box_rounded(ovl);
    wattron(ovl, A_BOLD);
    wmove(ovl, 1, 2);
    waddstr(ovl, "OVERLAY");
    wattroff(ovl, A_BOLD);
    wmove(ovl, 2, 2);
    waddstr(ovl, "see-through pane");
    wmove(ovl, 3, 2);
    waddstr(ovl, "blank cells show");
    wmove(ovl, 4, 2);
    waddstr(ovl, "what's beneath");

    /* fade in/out driven by the overlay animator (breathes). */
    tui_effect_fade_win(ovl, g_overlay_p, 0x000000, true);
    wnoutrefresh(ovl);
    delwin(ovl);
}

static void redraw_all(int maxw, int maxh) {
    erase();

    draw_title(maxw);
    draw_keyframe_dot(maxw, maxh);
    wnoutrefresh(stdscr);

    draw_slide_pane(maxw, maxh);
    draw_pulse_box(maxw, maxh);
    draw_show_band(maxw, maxh);
    draw_overlay(maxw, maxh);

    doupdate(); /* exactly one write() for the whole frame */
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
    mousemask(ALL_MOUSE_EVENTS, NULL);
    focusreport(true);
    tui_title("ncurses++ - animation sample");

    init_pair(1, COLOR_BLACK, COLOR_CYAN);   /* keyframe dot */
    init_pair(2, COLOR_WHITE, COLOR_BLUE);   /* normal rows  */
    init_pair(3, COLOR_YELLOW, COLOR_BLACK); /* titles       */

    /* Animators ------------------------------------------------------- */
    tui_animator_init(&g_title, 1400, false, false);   /* typewriter   */
    tui_animator_init(&g_slide, 1000, false, false);   /* pane slide   */
    tui_animator_init(&g_pulse, 2400, true, true);     /* ping-pong    */
    tui_animator_init(&g_bounce, 3600, true, false);   /* keyframe path*/
    tui_animator_init(&g_marq, 4000, true, false);     /* marquee ticker*/
    tui_animator_init(&g_overlay, 3000, true, true);   /* overlay fade */

    /* Looping tween that drives the bouncing marker x-position.      */
    {
        int bw = COLS - 4;
        if (bw < 24) bw = 24;
        TUI_Tween tw;
        memset(&tw, 0, sizeof tw);
        tw.duration_ms = 2600;
        tw.ease = tui_ease_cubic_inout;
        tw.nchan = 1;
        tw.from[0] = 2.0f;
        tw.to[0] = (float)(bw - 6);
        tw.loop = 1;
        tw.update = box_update;
        tui_tween_start(&tw);
    }

    redraw_all(COLS, LINES);

    int running = 1;
    while (running) {
        /* Wait for input, pacing the frame at ~60fps while tweens run. */
        int r = tui_wait_anim_or_input(16);
        tui_anim_step();

        g_title_p = tui_animator_progress(&g_title);
        g_slide_p = tui_animator_progress(&g_slide);
        g_pulse_p = tui_animator_progress(&g_pulse);
        g_bounce_p = tui_animator_progress(&g_bounce);
        g_marq_p = tui_animator_progress(&g_marq);
        g_overlay_p = tui_animator_progress(&g_overlay);

        if (r == 1) {
            int ch = getch();
            switch (ch) {
            case 'q':
            case 'Q':
            case KEY_ESC:
                running = 0;
                break;
            case KEY_RESIZE:
                /* geometry recomputed in redraw_all() from COLS/LINES */
                break;
            }
        }

        redraw_all(COLS, LINES);
    }

    endwin();
    return 0;
}

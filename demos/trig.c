/*
 * trig.c - animated trigonometry explainer built on ncurses++ (termui.h).
 *
 * Left : the unit circle. A point P = (cos θ, sin θ) rotates around it;
 *        the cosine (horizontal) and sine (vertical) legs are drawn, plus
 *        the tangent segment on the line x = 1.
 * Right: sin θ and cos θ plotted against θ, traced live as θ advances.
 *
 * Keys: SPACE pause · +/- speed · t toggle tangent · r reset · q quit
 *
 * Build:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -o trig trig.c termui.c -lm
 */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define PI 3.14159265358979323846

#define C_AXIS   0x4a5568u
#define C_CIRCLE 0x63b3edu
#define C_SIN    0xf56565u
#define C_COS    0x48bb78u
#define C_TAN    0xecc94bu
#define C_RAD    0xe2e8f0u
#define C_TEXT   0xcbd5e0u
#define C_BG     0x000000u

static void put(int y, int x, uint32_t ch, uint32_t rgb) {
    if (y < 0 || x < 0 || y >= LINES || x >= COLS) return;
    wset_fg_rgb(stdscr, rgb);
    mvaddch(y, x, ch);
}

/* Bresenham line between two cell coordinates. */
static void line(int y0, int x0, int y1, int x1, uint32_t ch, uint32_t rgb) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(y0, x0, ch, rgb);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void text(int y, int x, uint32_t rgb, const char *s) {
    if (y < 0 || y >= LINES || x >= COLS) return;
    wset_fg_rgb(stdscr, rgb);
    mvaddstr(y, x, s);
}

int main(void) {
    initscr();
    noecho();
    cbreak();
    keypad(stdscr, true);
    curs_set(0);
    timeout(16);
    tui_title("ncurses++ | trigonometry");

    double theta = 0.0, speed = 0.8; /* rad per second */
    int paused = 0, show_tan = 1;

    for (;;) {
        int ch = getch();
        if (ch == 'q' || ch == 'Q' || ch == KEY_ESC) break;
        if (ch == ' ') paused = !paused;
        if (ch == '+' || ch == '=') speed *= 1.25;
        if (ch == '-' || ch == '_') speed /= 1.25;
        if (ch == 't') show_tan = !show_tan;
        if (ch == 'r') theta = 0.0;
        if (!paused) theta += speed * 0.016;
        if (theta >= 2 * PI) theta -= 2 * PI;

        werase(stdscr);
        wset_rgb(stdscr, C_TEXT, C_BG);

        /* ---------- layout ---------- */
        int top = 3, bottom = LINES - 4;
        int h = bottom - top;
        int R = h / 2 - 1;                 /* radius in rows */
        if (R > 12) R = 12;
        if (R < 3) R = 3;
        int cy = top + h / 2;
        int cx = 2 * R + 4;                /* circle centre column */
        double s = sin(theta), c = cos(theta);

        /* title */
        wattron(stdscr, A_BOLD);
        mvgradstr(0, 2, "Trigonometry: the unit circle & its waves",
                  C_CIRCLE, C_SIN);
        wattroff(stdscr, A_BOLD);

        /* ---------- unit circle ---------- */
        line(cy, cx - 2 * R - 3, cy, cx + 2 * R + 3, 0x2500, C_AXIS);
        line(cy - R - 1, cx, cy + R + 1, cx, 0x2502, C_AXIS);
        put(cy, cx, 0x253c, C_AXIS);
        for (int i = 0; i < 360; i += 2) {
            double a = i * PI / 180.0;
            put(cy - (int)lround(R * sin(a)), cx + (int)lround(2 * R * cos(a)),
                0x00b7, C_CIRCLE);
        }
        /* swept angle arc */
        for (double a = 0; a <= theta; a += 0.05) {
            put(cy - (int)lround(R * 0.35 * sin(a)),
                cx + (int)lround(2 * R * 0.35 * cos(a)), 0x2219, C_TAN);
        }

        int px = cx + (int)lround(2 * R * c);
        int py = cy - (int)lround(R * s);

        /* tangent: from origin through P to the line x = 1 */
        if (show_tan && fabs(c) > 0.15) {
            double t = s / c;
            int tx = cx + 2 * R, ty = cy - (int)lround(R * t);
            if (abs(ty - cy) <= R * 2) {
                line(top - 1 > 0 ? top - 1 : 0, tx, bottom, tx, 0x2506, C_AXIS);
                line(cy, tx, ty, tx, 0x2503, C_TAN);
                line(cy, cx, ty, tx, 0x00b7, C_TAN);
                put(ty, tx, 0x25c6, C_TAN);
            }
        }
        line(cy, px, py, px, 0x2503, C_SIN);      /* sin leg */
        line(cy, cx, cy, px, 0x2501, C_COS);      /* cos leg */
        line(cy, cx, py, px, 0x2022, C_RAD);      /* radius */
        wattron(stdscr, A_BOLD);
        put(py, px, 0x25cf, 0xffffffu);
        text(py + (s >= 0 ? -1 : 1), px + 1, C_RAD, "P");
        wattroff(stdscr, A_BOLD);
        text(cy + R + 2, cx - 9, C_AXIS, "x\u00b2 + y\u00b2 = 1");

        /* ---------- wave plot ---------- */
        int gx0 = cx + 2 * R + 8;
        int gw = COLS - gx0 - 3;
        if (gw > 12) {
            line(cy, gx0, cy, gx0 + gw, 0x2500, C_AXIS);
            line(cy - R, gx0, cy + R, gx0, 0x2502, C_AXIS);
            text(cy - R - 1, gx0 - 2, C_AXIS, "+1");
            text(cy + R + 1, gx0 - 2, C_AXIS, "-1");
            const char *lab[] = { "0", "\u03c0/2", "\u03c0", "3\u03c0/2", "2\u03c0" };
            for (int k = 0; k <= 4; k++) {
                int x = gx0 + k * gw / 4;
                put(cy, x, 0x253c, C_AXIS);
                text(cy + R + 2, x - 1, C_AXIS, lab[k]);
            }
            /* faint full period, bright traced part */
            for (int i = 0; i <= gw; i++) {
                double a = 2 * PI * i / gw;
                int done = a <= theta;
                uint32_t cs = done ? C_SIN : 0x3b2020u;
                uint32_t cc = done ? C_COS : 0x1f3326u;
                put(cy - (int)lround(R * cos(a)), gx0 + i, done ? 0x2588 : 0x00b7, cc);
                put(cy - (int)lround(R * sin(a)), gx0 + i, done ? 0x2588 : 0x00b7, cs);
            }
            /* projection line from P to the sine curve */
            int wx = gx0 + (int)lround(gw * theta / (2 * PI));
            for (int x = px + 1; x < wx; x += 2) put(py, x, 0x2504, 0x7a3a3au);
            line(cy - R, wx, cy + R, wx, 0x250a, C_AXIS);
            put(py, wx, 0x25cf, 0xffffffu);
            put(cy - (int)lround(R * c), wx, 0x25cf, 0xffffffu);
        }

        /* ---------- readouts ---------- */
        char buf[128];
        int ry = LINES - 3;
        snprintf(buf, sizeof buf, "\u03b8 = %6.1f\u00b0  (%5.3f rad)",
                 theta * 180.0 / PI, theta);
        text(1, 2, C_TEXT, buf);
        snprintf(buf, sizeof buf, "sin \u03b8 = %+6.3f", s);
        text(ry, 2, C_SIN, buf);
        snprintf(buf, sizeof buf, "cos \u03b8 = %+6.3f", c);
        text(ry, 20, C_COS, buf);
        if (fabs(c) > 1e-3) snprintf(buf, sizeof buf, "tan \u03b8 = %+7.3f", s / c);
        else snprintf(buf, sizeof buf, "tan \u03b8 = undefined");
        text(ry, 38, C_TAN, buf);
        snprintf(buf, sizeof buf, "sin\u00b2\u03b8 + cos\u00b2\u03b8 = %.3f", s * s + c * c);
        text(ry, 58, C_CIRCLE, buf);
        snprintf(buf, sizeof buf,
                 "SPACE %s   +/- speed (%.2f rad/s)   t tangent   r reset   q quit",
                 paused ? "resume" : "pause ", speed);
        text(LINES - 1, 2, C_AXIS, buf);

        refresh();
    }

    endwin();
    return 0;
}

/* story.c — "The Moth and the Fallen Star", a tiny animated story
 * rendered with ncurses++ (termui).  Every run picks a random hero name
 * and a random sky.
 *
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -lm -o story story.c termui.c
 * Keys : →/Space/Enter next scene, ← previous, q/Esc quit.
 */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NSCENES 5
#define NSTARS  90

static WINDOW *art, *txt;
static int AH, AW;                      /* art height / width */
static const char *hero;
static struct { int x, y; float ph; } stars[NSTARS];

static double now_s(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void put(int y, int x, uint32_t cp, uint32_t fg, uint32_t bg) {
    if (y < 0 || x < 0 || y >= AH || x >= AW) return;
    if (y == AH - 1 && x == AW - 1) return;     /* avoid last-cell wrap */
    wset_rgb(art, fg, bg);
    wmove(art, y, x);
    waddch(art, cp);
}

static void puts_at(int y, int x, const char *s, uint32_t fg, uint32_t bg) {
    for (; *s; s++, x++) put(y, x, (unsigned char)*s, fg, bg);
}

/* ---------- reusable scenery ---------- */
static uint32_t sky_col(int y, uint32_t top, uint32_t bot, int horizon) {
    return rgb_lerp(top, bot, horizon > 1 ? (float)y / (horizon - 1) : 0);
}

static void draw_sky(double t, int horizon, uint32_t top, uint32_t bot, float star_vis) {
    for (int y = 0; y < horizon; y++)
        for (int x = 0; x < AW; x++)
            put(y, x, ' ', 0xffffff, sky_col(y, top, bot, horizon));
    if (star_vis <= 0) return;
    for (int i = 0; i < NSTARS; i++) {
        int y = stars[i].y % (horizon > 1 ? horizon - 1 : 1);
        int x = stars[i].x % AW;
        float b = (0.55f + 0.45f * sinf((float)t * 2.3f + stars[i].ph)) * star_vis;
        uint32_t bg = sky_col(y, top, bot, horizon);
        put(y, x, b > 0.75f ? '*' : '.', rgb_lerp(bg, 0xfff6d0, b), bg);
    }
}

static void draw_sea(double t, int horizon, uint32_t deep, uint32_t light) {
    for (int y = horizon; y < AH; y++)
        for (int x = 0; x < AW; x++) {
            float w = sinf(x * 0.35f + (float)t * 2.0f + y * 0.9f);
            uint32_t bg = rgb_lerp(light, deep, (float)(y - horizon) / (AH - horizon + 1));
            uint32_t ch = w > 0.82f ? '~' : (w < -0.9f ? '-' : ' ');
            put(y, x, ch, rgb_lerp(bg, 0xcfe8ff, 0.6f), bg);
        }
}

static void draw_lighthouse(double t, int horizon, int lx, bool beam) {
    int top = horizon - 14 > 1 ? horizon - 14 : 1;
    /* rock */
    for (int x = lx - 6; x <= lx + 6; x++) put(horizon, x, ' ', 0, 0x3a3a44);
    for (int x = lx - 4; x <= lx + 4; x++) put(horizon - 1, x, ' ', 0, 0x4a4a55);
    /* tower with red/white stripes */
    for (int y = top + 3; y < horizon - 1; y++) {
        int half = 1 + (y - top) / 5;
        uint32_t c = ((y - top) / 2) % 2 ? 0xd23b3b : 0xf2f2f2;
        for (int x = lx - half; x <= lx + half; x++) put(y, x, ' ', 0, c);
    }
    /* lamp room */
    float pulse = 0.6f + 0.4f * sinf((float)t * 6);
    puts_at(top + 1, lx - 2, "[   ]", 0x222222, 0x222222);
    for (int x = lx - 1; x <= lx + 1; x++) put(top + 1, x, ' ', 0, rgb_lerp(0xffaa00, 0xfff2a0, pulse));
    puts_at(top, lx - 2, "/^^^\\", 0xd23b3b, rgb_lerp(0x0b1030, 0x101a44, 0.5f));
    puts_at(top + 2, lx - 3, "=======", 0x888888, 0x333333);
    if (!beam) return;
    /* sweeping beam */
    float ang = (float)fmod(t * 0.8, 2 * M_PI);
    float dir = cosf(ang);                       /* -1..1 left/right */
    float strength = fabsf(dir);
    for (int d = 3; d < AW; d++) {
        int x = lx + (int)(dir > 0 ? d : -d);
        for (int dy = -d / 10; dy <= d / 10; dy++) {
            int y = top + 1 + dy;
            if (y < 0 || y >= horizon - 1 || x < 0 || x >= AW) continue;
            float k = strength * (1.0f - (float)d / AW) * 0.55f;
            uint32_t bg = sky_col(y, 0x05081c, 0x1b2a5c, horizon);
            put(y, x, ' ', 0, rgb_lerp(bg, 0xfff3b0, k));
        }
    }
}

static void draw_moth(int y, int x, double t, uint32_t bg) {
    bool up = fmod(t * 8, 2) < 1;
    put(y, x - 1, up ? '\\' : '/', 0xe8d9b0, bg);
    put(y, x, 'o', 0xfff1c8, bg);
    put(y, x + 1, up ? '/' : '\\', 0xe8d9b0, bg);
}

static void draw_glow(int y, int x, float r, uint32_t base_bg_top, uint32_t base_bg_bot, int horizon) {
    for (int dy = -(int)r; dy <= (int)r; dy++)
        for (int dx = -(int)(r * 2); dx <= (int)(r * 2); dx++) {
            float d = sqrtf(dx * dx / 4.0f + dy * dy) / r;
            if (d > 1) continue;
            int yy = y + dy, xx = x + dx;
            uint32_t bg = yy < horizon ? sky_col(yy, base_bg_top, base_bg_bot, horizon) : 0x0a2a4a;
            put(yy, xx, ' ', 0, rgb_lerp(0xfff4b0, bg, d * d));
        }
    put(y, x, '*', 0xffffff, 0xfffbe0);
}

/* ---------- scenes ---------- */
static void scene0(double t) {            /* the lighthouse */
    int hz = AH * 2 / 3;
    draw_sky(t, hz, 0x05081c, 0x1b2a5c, 1);
    draw_sea(t, hz, 0x020a1a, 0x0d2950);
    int lx = AW / 3;
    draw_lighthouse(t, hz, lx, true);
    int my = hz - 16 + (int)(2 * sinf((float)t * 1.5f));
    int mx = lx + 8 + (int)(4 * cosf((float)t));
    if (my < 1) my = 1;
    draw_moth(my, mx, t, sky_col(my, 0x05081c, 0x1b2a5c, hz));
}

static void scene1(double t) {            /* a star falls */
    int hz = AH * 2 / 3;
    draw_sky(t, hz, 0x05081c, 0x1b2a5c, 1);
    draw_sea(t, hz, 0x020a1a, 0x0d2950);
    draw_lighthouse(t, hz, AW / 6, false);
    double p = fmod(t, 5.0) / 3.0;
    int sx0 = AW - 4, sy0 = 1, sx1 = AW * 2 / 3, sy1 = hz;
    if (p <= 1) {
        float e = (float)(p * p);
        int x = sx0 + (int)((sx1 - sx0) * e), y = sy0 + (int)((sy1 - sy0) * e);
        for (int k = 1; k < 14; k++) {          /* tail */
            float q = e - k * 0.015f; if (q < 0) break;
            int tx = sx0 + (int)((sx1 - sx0) * q), ty = sy0 + (int)((sy1 - sy0) * q);
            uint32_t bg = sky_col(ty, 0x05081c, 0x1b2a5c, hz);
            put(ty, tx, '.', rgb_lerp(0xffe9a0, bg, k / 14.0f), rgb_lerp(0xffd060, bg, 0.5f + k / 28.0f));
        }
        draw_glow(y, x, 1.5f, 0x05081c, 0x1b2a5c, hz);
    } else {                                    /* splash rings */
        float s = (float)(p - 1) * 6;
        for (int dx = -(int)(s * 2); dx <= (int)(s * 2); dx++) {
            put(hz, sx1 + dx, '~', 0xffffff, rgb_lerp(0xfff0a0, 0x0d2950, (float)abs(dx) / (s * 2 + 1)));
        }
        if (s < 3) for (int k = 0; k < 6; k++)
            put(hz - (int)(s * (1 + k % 3)), sx1 - 5 + k * 2, '\'', 0xbfe4ff, sky_col(hz - 1, 0x05081c, 0x1b2a5c, hz));
    }
}

static void scene2(double t) {            /* under the sea */
    for (int y = 0; y < AH; y++)
        for (int x = 0; x < AW; x++)
            put(y, x, ' ', 0, rgb_lerp(0x0f4a7a, 0x020818, (float)y / AH));
    for (int x = 0; x < AW; x++) {        /* light rays at the surface */
        float r = sinf(x * 0.2f + (float)t);
        if (r > 0.7f) for (int y = 0; y < AH / 3; y++)
            put(y, x, ' ', 0, rgb_lerp(rgb_lerp(0x0f4a7a, 0x020818, (float)y / AH), 0x4fa8d8, 0.3f * (1 - 3.0f * y / AH)));
    }
    for (int x = 0; x < AW; x++) {        /* seaweed & sand */
        put(AH - 1, x, ' ', 0, 0x5a4a2a);
        if (x % 7 == 3) for (int h = 0; h < 4 + x % 5; h++)
            put(AH - 2 - h, x + (int)(sinf((float)t * 2 + h * 0.7f + x) * 1.2f), '(', 0x2f9a4f,
                rgb_lerp(0x0f4a7a, 0x020818, (float)(AH - 2 - h) / AH));
    }
    for (int i = 0; i < 4; i++) {         /* fish */
        int fy = 4 + i * (AH / 5);
        int fx = (int)fmod(t * (6 + i * 3) + i * 37, AW + 10) - 5;
        if (i % 2) fx = AW - fx;
        uint32_t bg = rgb_lerp(0x0f4a7a, 0x020818, (float)fy / AH);
        puts_at(fy, fx, i % 2 ? "<'((><" : "><))'>", (const uint32_t[]){0xff9a3c, 0xffd23c, 0xff5c8a, 0x7cf0c0}[i], bg);
    }
    int gy = AH * 3 / 4, gx = AW / 2;
    draw_glow(gy, gx, 3, 0, 0, -1);
    double sink = fmod(t, 6.0) / 6.0;
    int my = (int)(2 + (gy - 4) * sink);
    draw_moth(my, gx + (int)(sin(t * 3) * 3), t, rgb_lerp(0x0f4a7a, 0x020818, (float)my / AH));
    for (int b = 0; b < 8; b++) {          /* bubbles */
        int by = AH - 1 - (int)fmod(t * 5 + b * 7, AH);
        put(by, gx - 10 + b * 3, 'o', 0xbfe8ff, rgb_lerp(0x0f4a7a, 0x020818, (float)by / AH));
    }
}

static void scene3(double t) {            /* carrying the star home */
    int hz = AH * 3 / 4;
    draw_sky(t, hz, 0x05081c, 0x24306a, 1);
    draw_sea(t, hz, 0x020a1a, 0x0d2950);
    draw_lighthouse(t, hz, AW / 5, true);
    double p = fmod(t, 7.0) / 6.0; if (p > 1) p = 1;
    float e = tui_ease_sine_inout((float)p);
    int x = AW * 2 / 3 + (int)(sinf((float)t * 2) * 3);
    int y = hz - (int)((hz - 2) * e);
    draw_glow(y, x, 2, 0x05081c, 0x24306a, hz);
    draw_moth(y - 2, x, t, y - 2 < hz ? sky_col(y - 2, 0x05081c, 0x24306a, hz) : 0x0d2950);
    for (int k = 1; k < 10; k++) {          /* sparkle trail */
        int ty = y + k * 2;
        if (ty >= hz) break;
        put(ty, x + (int)(sinf((float)t * 5 + k) * 2), (k % 2) ? '+' : '.', 0xfff0b0, sky_col(ty, 0x05081c, 0x24306a, hz));
    }
}

static void scene4(double t) {            /* dawn, the end */
    int hz = AH * 2 / 3;
    float d = (float)fmin(t / 6.0, 1.0);
    uint32_t top = rgb_lerp(0x05081c, 0x2a3c7a, d), bot = rgb_lerp(0x1b2a5c, 0xff9a6a, d);
    draw_sky(t, hz, top, bot, 1 - d * 0.8f);
    /* rising sun */
    int sy = hz - (int)(d * 5), sx = AW * 3 / 4;
    for (int dy = -4; dy <= 4; dy++) for (int dx = -8; dx <= 8; dx++)
        if (dx * dx / 4.0f + dy * dy <= 16 && sy + dy < hz)
            put(sy + dy, sx + dx, ' ', 0, 0xffcf5a);
    draw_sea(t, hz, 0x0a1a3a, rgb_lerp(0x0d2950, 0xd87a5a, d));
    draw_lighthouse(t, hz, AW / 4, false);
    /* the special star, blinking at the lighthouse */
    bool on = fmod(t, 1.2) < 0.6;
    put(2, AW / 4 + 10, on ? '*' : '+', on ? 0xffffff : 0xfff0a0, sky_col(2, top, bot, hz));
    draw_moth(hz - 16 > 1 ? hz - 16 : 1, AW / 4 + 4, t, sky_col(hz - 16 > 1 ? hz - 16 : 1, top, bot, hz));
    const char *end = "~ The End ~";
    wset_rgb(art, 0, 0);
    wmove(art, 1, (AW - (int)strlen(end)) / 2);
    wgradstr(art, end, 0xffe08a, 0xff7ab0);
}

static void (*scenes[NSCENES])(double) = { scene0, scene1, scene2, scene3, scene4 };
static char lines[NSCENES][256];

static void make_story(void) {
    snprintf(lines[0], 256, "On the windy island of Kell stood an old lighthouse, and in its lamp room "
             "lived a small moth named %s, who loved the light more than anything.", hero);
    snprintf(lines[1], 256, "One quiet night, a star lost its grip on the sky. It tumbled down, "
             "streaking gold, and fell - plop! - into the cold black sea.");
    snprintf(lines[2], 256, "%s did not hesitate. Down through the waves the moth went, past "
             "curious fish and swaying weeds, following the star's soft glow.", hero);
    snprintf(lines[3], 256, "Hugging the star with tiny wings, %s flew up and up, past the "
             "lighthouse beam, higher than any moth had ever flown.", hero);
    snprintf(lines[4], 256, "By dawn the star was home. And ever since, one star in the sky over Kell "
             "blinks twice each night - a thank-you to the little moth below.");
}

static void layout(void) {
    if (art) delwin(art);
    if (txt) delwin(txt);
    AH = LINES - 6; if (AH < 5) AH = 5;
    AW = COLS;
    art = newwin(AH, AW, 0, 0);
    txt = newwin(LINES - AH, COLS, AH, 0);
}

/* word-wrapped typewriter output of the first n chars */
static void draw_text(int scene, int n) {
    werase(txt);
    wset_rgb(txt, 0x8a7cff, 0x0c0c16);
    box_rounded(txt);
    int H = LINES - AH, W = COLS - 4, y = 1, x = 2;
    const char *s = lines[scene];
    int len = (int)strlen(s);
    if (n > len) n = len;
    wset_rgb(txt, 0xece6ff, 0x0c0c16);
    for (int i = 0; i < n && y < H - 1;) {
        int j = i; while (j < len && s[j] != ' ') j++;
        int wl = j - i;
        if (x + wl > W + 2 && x > 2) { y++; x = 2; if (y >= H - 1) break; }
        wmove(txt, y, x);
        for (int k = i; k < j && k < n; k++) { waddch(txt, (unsigned char)s[k]); x++; }
        if (j < n) { waddch(txt, ' '); x++; }
        i = j + 1;
    }
    char hdr[64];
    snprintf(hdr, sizeof hdr, " Page %d/%d ", scene + 1, NSCENES);
    wset_rgb(txt, 0xffd27a, 0x0c0c16);
    wmove(txt, 0, 3); waddstr(txt, hdr);
    const char *help = " <- prev  -> next  q quit ";
    wset_rgb(txt, 0x6a6a8a, 0x0c0c16);
    wmove(txt, H - 1, COLS - (int)strlen(help) - 3); waddstr(txt, help);
}

int main(void) {
    static const char *names[] = { "Pip", "Luma", "Fennel", "Tilly", "Moss", "Wren", "Bram", "Juniper" };
    srand((unsigned)time(NULL));
    hero = names[rand() % 8];
    for (int i = 0; i < NSTARS; i++) {
        stars[i].x = rand() % 400; stars[i].y = rand() % 200; stars[i].ph = (rand() % 628) / 100.0f;
    }
    make_story();

    initscr(); raw(); noecho(); curs_set(0);
    keypad(stdscr, true); start_color(); timeout(33);
    tui_title("The Moth and the Fallen Star");
    layout();

    int scene = 0; double start = now_s();
    for (;;) {
        double t = now_s() - start;
        int len = (int)strlen(lines[scene]);
        int shown = (int)(t * 40);
        werase(art);
        scenes[scene](t);
        draw_text(scene, shown);
        wnoutrefresh(art); wnoutrefresh(txt); doupdate();

        int ch = wgetch(stdscr);
        int next = scene;
        if (ch == 'q' || ch == 'Q' || ch == KEY_ESC) break;
        if (ch == KEY_RESIZE) layout();
        else if (ch == KEY_RIGHT || ch == ' ' || ch == KEY_ENTER || ch == '\n' || ch == '\r') {
            if (shown < len) start -= len / 40.0;    /* finish the text first */
            else next = scene + 1 < NSCENES ? scene + 1 : scene;
        } else if (ch == KEY_LEFT && scene > 0) next = scene - 1;
        else if (ch == ERR && scene < NSCENES - 1 && t > len / 40.0 + 9.0) next = scene + 1;
        if (next != scene) { scene = next; start = now_s(); }
    }
    delwin(art); delwin(txt);
    endwin();
    return 0;
}

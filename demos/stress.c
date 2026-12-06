/*
 * stress.c - ncurses++ (termui) stress test: RGB + animation + effects.
 *
 * Ten escalating levels hammer every hot path of the library at once:
 *
 *   RGB        full-screen 24-bit backgrounds (static gradient -> flowing hue
 *              -> plasma -> half-block "▀" plasma with 2 colours per cell),
 *              thousands of per-cell coloured particles, gradient text.
 *   Animation  chained TUI_Tween movers cycling through all 31 easings,
 *              TUI_Animator clocks (loop / ping-pong / eased / sine),
 *              TUI_Keyframe sprite swarms with fading trails, tui_win_move.
 *   Effects    tui_effect_fade_win / fade_out / fade_to_bg / glow_to_bg,
 *              typewriter, marquee, wprintm markup, wprogressbar, transparent
 *              overlay compositing, SGR attribute churn, wide-glyph (CJK /
 *              emoji) collisions, window shake, OSC title updates.
 *
 * Every level runs for a fixed time with a deterministic seed, measures
 * frame cost (build = drawing into buffers, flush = doupdate diff + write),
 * and the run ends with a results table (also printed to stdout on exit).
 *
 * Build:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -o stress stress.c termui.c -lm
 *   tcc -std=gnu11 -O2 -Wall -Wextra -o stress stress.c termui.c -lm
 *
 * Usage:
 *   ./stress              run levels 1..10 (6 s each), then show results
 *   ./stress -l 7         run only level 7
 *   ./stress -s 3 -e 8    run levels 3..8
 *   ./stress -d 10        seconds per level (0 = until 'n' is pressed)
 *   ./stress -c           cap at ~60 fps (default: uncapped, max throughput)
 *
 * Keys: q/Esc quit · n/Space/→ next level · c toggle 60 fps cap
 */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ */
/* Level table                                                        */
/* ------------------------------------------------------------------ */

#define NLEVELS      10
#define MAX_MOVERS   40
#define MAX_SPRITES  128
#define SPRITE_KF    6
#define TRAIL        4
#define MAX_TEXT     10
#define MAX_BARS     10

enum {
    FX_FADE      = 1 << 0,   /* tui_effect_fade_win breathing panels      */
    FX_GLOW      = 1 << 1,   /* tui_effect_glow_to_bg                     */
    FX_FADEBG    = 1 << 2,   /* tui_effect_fade_to_bg                     */
    FX_FADEOUT   = 1 << 3,   /* tui_effect_fade_out toward a moving tint  */
    FX_EASEGRAPH = 1 << 4,   /* live easing-curve plotter                 */
    FX_ATTRS     = 1 << 5,   /* SGR attribute churn on text + particles   */
    FX_TITLE     = 1 << 6    /* OSC 0 title updates with live fps         */
};
#define FX_ALL 0x7F

typedef struct {
    const char *name;
    const char *desc;
    int bg_mode;     /* 0 static grad, 1 hue flow, 2 plasma, 3 half-block  */
    int particles;
    int panels;      /* opaque RGB panels (effects applied)                */
    int overlays;    /* transparent floating overlays                      */
    int tweens;      /* concurrent chained tweens (library has 32 slots)   */
    int sprites;     /* keyframe-path sprites with trails                  */
    int text_rows;   /* gradient / marquee / typewriter / markup rows      */
    int bars;        /* eased progress bars                                */
    int wide;        /* CJK / emoji particles                              */
    int shake;       /* window shake amplitude (cells)                     */
    int fx;
} Level;

static const Level LEVELS[NLEVELS] = {
    { "Warm-up",           "static RGB gradient, a couple of tweened windows",
      0,   40,  1,  1,  2,   2,  1,  1, 0, 0, FX_FADE },
    { "Flowing Gradient",  "full-screen hue flow, more particles and tweens",
      1,  120,  2,  2,  4,   4,  2,  2, 0, 0, FX_FADE },
    { "Plasma",            "every cell changes its RGB colour every frame",
      2,  250,  3,  3,  6,   8,  3,  3, 0, 0, FX_FADE | FX_GLOW },
    { "Overlay Stack",     "transparent overlays composited over plasma",
      2,  400,  3,  8, 10,  12,  4,  4, 0, 0, FX_FADE | FX_GLOW | FX_FADEBG },
    { "Tween Storm",       "18 chained tweens cycling all 31 easings",
      2,  600,  5,  9, 18,  16,  5,  5, 0, 0,
      FX_FADE | FX_GLOW | FX_FADEBG | FX_EASEGRAPH },
    { "Keyframe Swarm",    "40 keyframe sprites with trails + SGR attr churn",
      2,  800,  6, 10, 22,  40,  6,  6, 0, 0,
      FX_FADE | FX_GLOW | FX_FADEBG | FX_EASEGRAPH | FX_ATTRS },
    { "Glow & Fade",       "fade, fade-out, glow and fade-to-bg all at once",
      2, 1000,  8, 12, 24,  56,  7,  7, 0, 0, FX_ALL },
    { "Half-Block Hi-Res", "two RGB colours per cell (upper half block)",
      3, 1300,  9, 14, 26,  72,  8,  8, 0, 0, FX_ALL },
    { "Wide-Glyph Chaos",  "CJK + emoji particles colliding, shaking windows",
      3, 1700, 10, 16, 28,  96,  9,  9, 1, 1, FX_ALL },
    { "Meltdown",          "everything at once, maxed out",
      3, 2500, 12, 20, 30, 128, 10, 10, 1, 2, FX_ALL },
};

/* ------------------------------------------------------------------ */
/* Easing table (all 31 library easings)                              */
/* ------------------------------------------------------------------ */

typedef struct { const char *name; tui_ease_fn fn; } Ease;

static const Ease EASES[] = {
    { "linear",        tui_ease_linear },
    { "smoothstep",    tui_ease_smoothstep },
    { "oscillate",     tui_ease_oscillate },
    { "sine_in",       tui_ease_sine_in },
    { "sine_out",      tui_ease_sine_out },
    { "sine_inout",    tui_ease_sine_inout },
    { "quad_in",       tui_ease_quad_in },
    { "quad_out",      tui_ease_quad_out },
    { "quad_inout",    tui_ease_quad_inout },
    { "cubic_in",      tui_ease_cubic_in },
    { "cubic_out",     tui_ease_cubic_out },
    { "cubic_inout",   tui_ease_cubic_inout },
    { "quart_in",      tui_ease_quart_in },
    { "quart_out",     tui_ease_quart_out },
    { "quart_inout",   tui_ease_quart_inout },
    { "quint_in",      tui_ease_quint_in },
    { "quint_out",     tui_ease_quint_out },
    { "quint_inout",   tui_ease_quint_inout },
    { "expo_in",       tui_ease_expo_in },
    { "expo_out",      tui_ease_expo_out },
    { "expo_inout",    tui_ease_expo_inout },
    { "circ_in",       tui_ease_circ_in },
    { "circ_out",      tui_ease_circ_out },
    { "circ_inout",    tui_ease_circ_inout },
    { "back_in",       tui_ease_back_in },
    { "back_out",      tui_ease_back_out },
    { "back_inout",    tui_ease_back_inout },
    { "elastic_in",    tui_ease_elastic_in },
    { "elastic_out",   tui_ease_elastic_out },
    { "elastic_inout", tui_ease_elastic_inout },
    { "bounce_in",     tui_ease_bounce_in },
    { "bounce_out",    tui_ease_bounce_out },
    { "bounce_inout",  tui_ease_bounce_inout },
};
#define NEASES ((int)(sizeof EASES / sizeof EASES[0]))

/* ------------------------------------------------------------------ */
/* Scene state                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    WINDOW *win;
    int h, w;
    int overlay;        /* transparent overlay vs opaque panel            */
    int idx;
    float x, y, hue;    /* position (tween- or lissajous-driven) + hue    */
    int tweened;
    int retarget;       /* set by the tween's done() callback             */
    int ease;
    float ph, fx, fy;   /* lissajous parameters                           */
    TUI_Animator anim;  /* per-window effect clock                        */
} Mover;

typedef struct {
    TUI_Keyframe kf[SPRITE_KF];
    TUI_Animator an;
    uint32_t glyph;
} Sprite;

typedef struct {
    float x, y, vx, vy, life, ttl, hue;
    uint32_t glyph;
    int wide;
    int attr;
} Particle;

typedef struct {
    int ran, partial;
    long frames;
    double secs;
    double build_sum, flush_sum, worst;
    double cells_sum;
    double *ft;          /* per-frame cost (ms) for percentile stats      */
    long ftn, ftcap;
} Stat;

static const Level *L;
static int g_level;
static int SW, SH;                 /* cached screen size                 */
static uint32_t *g_bg;             /* background colour per cell         */
static long g_cells;               /* explicit cell writes this frame    */
static double g_t;                 /* seconds into the current level     */
static float g_intro, g_outro;     /* level transition progress          */

static Mover g_mov[MAX_MOVERS];
static int g_nmov;
static Sprite g_spr[MAX_SPRITES];
static int g_nspr;
static Particle *g_part;
static int g_npart;

static TUI_Animator g_an_marq, g_an_type, g_an_graph, g_an_bars[MAX_BARS];
static WINDOW *w_hud, *w_foot, *w_bars, *w_graph, *w_banner;
static int bars_h, bars_w, graph_h, graph_w, ban_h, ban_w;

static Stat g_stats[NLEVELS];
static int g_cap;                  /* 60 fps cap                          */
static double g_dur = 6.0;         /* seconds per level (0 = manual)      */
static double g_fps_disp, g_ms_disp, g_build_disp, g_flush_disp, g_worst_disp;

/* ------------------------------------------------------------------ */
/* Helpers                                                            */
/* ------------------------------------------------------------------ */

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static uint32_t rng_state = 1;
static uint32_t rnd(void) {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state = x;
}
static float frand(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
static float frange(float a, float b) { return a + (b - a) * frand(); }

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static uint8_t c8(float v) { return (uint8_t)(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

static uint32_t hsv(float h, float s, float v) {
    h -= floorf(h);
    float hh = h * 6.0f;
    int i = (int)hh;
    float f = hh - (float)i;
    float p = v * (1.0f - s), q = v * (1.0f - s * f), t = v * (1.0f - s * (1.0f - f));
    float r, g, b;
    switch (i % 6) {
    case 0:  r = v; g = t; b = p; break;
    case 1:  r = q; g = v; b = p; break;
    case 2:  r = p; g = v; b = t; break;
    case 3:  r = p; g = q; b = v; break;
    case 4:  r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return rgb(c8(r), c8(g), c8(b));
}

static int iround(float v) { return (int)floorf(v + 0.5f); }

static uint32_t bg_at(int y, int x) {
    if (!g_bg || y < 0 || x < 0 || y >= SH || x >= SW) return 0;
    return g_bg[(size_t)y * SW + x];
}

/* Single cell on stdscr, RGB fg/bg, bounds-checked (wide-glyph aware). */
static void sput(int y, int x, uint32_t cp, uint32_t fg, uint32_t bg, int wide) {
    if (y < 0 || x < 0 || y >= SH || x >= SW) return;
    if (wide && x + 1 >= SW) return;
    wset_rgb(stdscr, fg, bg);
    if (wmove(stdscr, y, x) == OK && waddch(stdscr, cp) == OK)
        g_cells += wide ? 2 : 1;
}

/* Copy at most `cols` codepoints of a UTF-8 string (narrow glyphs only). */
static void fit(char *dst, size_t cap, const char *src, int cols) {
    size_t n = 0;
    int c = 0;
    while (src[n] && n + 4 < cap) {
        if (((unsigned char)src[n] & 0xC0) != 0x80) {
            if (c == cols) break;
            c++;
        }
        n++;
    }
    while (src[n] && ((unsigned char)src[n] & 0xC0) == 0x80 && n + 1 < cap)
        n++;   /* never split a multi-byte sequence */
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static void segf(WINDOW *w, uint32_t fg, uint32_t bg, int attrs,
                 const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    wattrset(w, attrs);
    wset_rgb(w, fg, bg);
    waddstr(w, buf);
    wattrset(w, A_NORMAL);
}

/* Level transition: eased fade in from black, fade out at the end. */
static void transition(WINDOW *w) {
    if (g_intro < 1.0f)
        tui_effect_fade_win(w, g_intro < 0.001f ? 0.001f : g_intro, 0x000000, true);
    if (g_outro > 0.0f)
        tui_effect_fade_out(w, g_outro, 0x000000);
}

/* ------------------------------------------------------------------ */
/* Background                                                         */
/* ------------------------------------------------------------------ */

static uint32_t plasma(float x, float y, float t) {
    float cx = (float)SW * (0.5f + 0.3f * sinf(t * 0.37f));
    float cy = (float)SH * (1.0f + 0.6f * cosf(t * 0.29f));
    float dx = x - cx, dy = y - cy;
    float v = sinf(x * 0.11f + t * 1.1f)
            + sinf(y * 0.13f - t * 0.9f)
            + sinf((x + y) * 0.07f + t * 0.6f)
            + sinf(sqrtf(dx * dx + dy * dy) * 0.15f - t * 1.7f);
    return hsv(v * 0.12f + t * 0.04f, 0.78f, 0.40f + 0.14f * sinf(v * 1.6f + t));
}

static void draw_background(void) {
    float t = (float)g_t;
    float fw = SW > 1 ? (float)(SW - 1) : 1.0f;
    float fh = SH > 1 ? (float)(SH - 1) : 1.0f;
    wattrset(stdscr, A_NORMAL);
    for (int y = 0; y < SH; y++) {
        wmove(stdscr, y, 0);
        for (int x = 0; x < SW; x++) {
            uint32_t top, bot;
            uint32_t cp = ' ';
            switch (L->bg_mode) {
            case 0:
                bot = rgb_lerp(rgb_lerp(0x141a3a, 0x3a1438, (float)x / fw),
                               0x05060c, (float)y / fh);
                top = bot;
                break;
            case 1: {
                float h = ((float)x + (float)y * 2.0f) / (fw + fh * 2.0f) * 0.6f
                          + t * 0.08f;
                bot = hsv(h, 0.65f,
                          0.30f + 0.10f * sinf((float)x * 0.08f - t * 2.0f));
                top = bot;
                break;
            }
            case 2:
                bot = plasma((float)x, (float)y * 2.0f, t);
                top = bot;
                break;
            default:
                top = plasma((float)x, (float)y * 2.0f, t);
                bot = plasma((float)x, (float)y * 2.0f + 1.0f, t);
                cp = 0x2580;   /* ▀ : fg = upper pixel, bg = lower pixel */
                break;
            }
            g_bg[(size_t)y * SW + x] = bot;
            wset_rgb(stdscr, top, bot);
            waddch(stdscr, cp);
        }
    }
    g_cells += (long)SW * SH;
}

/* ------------------------------------------------------------------ */
/* Movers (panels + overlays) driven by chained tweens                */
/* ------------------------------------------------------------------ */

static int mover_update(void *ud, float t, const float *v) {
    (void)t;
    Mover *m = ud;
    m->x = v[0];
    m->y = v[1];
    m->hue = v[2];
    return 0;
}

static void mover_done(void *ud) {
    ((Mover *)ud)->retarget = 1;   /* re-chain from the main loop */
}

static void mover_retarget(Mover *m) {
    TUI_Tween tw;
    memset(&tw, 0, sizeof tw);
    tw.duration_ms = frange(700.0f, 2200.0f) / (1.0f + 0.08f * (float)g_level);
    tw.ease = EASES[m->ease].fn;
    tw.nchan = 3;
    tw.from[0] = m->x;
    tw.from[1] = m->y;
    tw.from[2] = m->hue;
    tw.to[0] = frange(-(float)m->w / 3.0f, (float)SW - (float)m->w * 2.0f / 3.0f);
    tw.to[1] = frange(1.0f - (float)m->h / 3.0f, (float)SH - 1.0f - (float)m->h * 2.0f / 3.0f);
    tw.to[2] = m->hue + frange(0.1f, 0.4f);
    tw.ud = m;
    tw.update = mover_update;
    tw.done = mover_done;
    if (tui_tween_start(&tw) == OK) {
        m->retarget = 0;
        m->ease = (m->ease + 1 + (int)(rnd() % 3)) % NEASES;
    }
}

static void mover_place(Mover *m) {
    if (!m->tweened) {
        float t = (float)g_t;
        float cx = ((float)SW - (float)m->w) * 0.5f;
        float cy = ((float)SH - (float)m->h) * 0.5f;
        m->x = cx + cx * sinf(t * m->fx + m->ph);
        m->y = cy + cy * sinf(t * m->fy + m->ph * 1.7f);
        m->hue += 0.002f;
    }
    int sx = 0, sy = 0;
    if (L->shake) {
        int s = L->shake;
        sx = (int)(rnd() % (unsigned)(2 * s + 1)) - s;
        sy = (int)(rnd() % (unsigned)(2 * s + 1)) - s;
    }
    tui_win_move(m->win, iround(m->y) + sy, iround(m->x) + sx);
}

static void draw_panel(Mover *m) {
    static const uint32_t SPARK[8] = {
        0x2581, 0x2582, 0x2583, 0x2584, 0x2585, 0x2586, 0x2587, 0x2588
    };
    WINDOW *w = m->win;
    float t = (float)g_t;
    uint32_t c0 = hsv(m->hue + t * 0.1f, 0.70f, 0.38f);
    uint32_t c1 = hsv(m->hue + 0.3f + t * 0.1f, 0.85f, 0.16f);
    float span = (float)(m->w + m->h);

    wattrset(w, A_NORMAL);
    for (int y = 0; y < m->h; y++) {
        wmove(w, y, 0);
        for (int x = 0; x < m->w; x++) {
            wset_rgb(w, 0xffffff, rgb_lerp(c0, c1, (float)(x + y) / span));
            waddch(w, ' ');
        }
    }
    g_cells += (long)m->w * m->h;

    wset_rgb(w, hsv(m->hue + t * 0.3f, 0.45f, 1.0f), c0);
    box_rounded(w);

    char title[48];
    snprintf(title, sizeof title, " PANEL %02d ", m->idx);
    wmove(w, 0, 2);
    wattrset(w, A_BOLD);
    wset_bg_rgb(w, c0);
    wgradstr(w, title, hsv(m->hue + t * 0.5f, 0.6f, 1.0f),
             hsv(m->hue + 0.5f + t * 0.5f, 0.6f, 1.0f));
    wattrset(w, A_NORMAL);

    const char *fxname = "none";
    int kind = m->idx % 4;
    if (m->h > 3) {
        wmove(w, 1, 2);
        segf(w, 0xdde6ff, c0, A_NORMAL, "%s", m->tweened ? EASES[m->ease].name
                                                          : "lissajous");
    }
    if (m->h > 4) {
        wmove(w, 2, 2);
        for (int x = 2; x < m->w - 2; x++) {
            float v = 0.5f + 0.5f * sinf((float)x * 0.45f + t * 4.0f + m->ph);
            int k = (int)(v * 7.99f);
            wset_rgb(w, hsv(m->hue + v * 0.3f, 0.8f, 1.0f),
                     rgb_lerp(c0, c1, (float)(x + 2) / span));
            waddch(w, SPARK[k]);
        }
    }

    float p = tui_animator_progress(&m->anim);
    if (kind == 1 && (L->fx & FX_GLOW)) {
        tui_effect_glow_to_bg(w, p, hsv(m->hue, 0.9f, 0.55f));
        fxname = "glow_to_bg";
    } else if (kind == 2 && (L->fx & FX_FADEBG)) {
        tui_effect_fade_to_bg(w, 0.15f + 0.7f * p, false);
        fxname = "fade_to_bg";
    } else if (kind == 3 && (L->fx & FX_FADEOUT)) {
        tui_effect_fade_out(w, 0.6f * p, hsv(m->hue + 0.5f, 1.0f, 0.6f));
        fxname = "fade_out";
    } else if (L->fx & FX_FADE) {
        tui_effect_fade_win(w, 0.25f + 0.75f * p, 0x000000, true);
        fxname = "fade_win";
    }
    if (m->h > 5) {
        wmove(w, m->h - 2, 2);
        wattrset(w, A_ITALIC);
        wset_fg_rgb(w, 0xffffff);
        wprintw(w, "fx:%s", fxname);
        wattrset(w, A_NORMAL);
    }
    transition(w);
    wnoutrefresh(w);
}

static void draw_overlay(Mover *m) {
    WINDOW *w = m->win;
    float t = (float)g_t;
    werase(w);   /* blank cells stay transparent */

    uint32_t edge = hsv(m->hue + t * 0.2f, 0.85f, 1.0f);
    wattrset(w, A_BOLD);
    wset_rgb(w, edge, rgb_lerp(edge, 0x000000, 0.8f));
    box_rounded(w);
    wattrset(w, A_NORMAL);

    char mk[160];
    snprintf(mk, sizeof mk, "[b]{fg:#%06x} OVL %02d [x]{fg:#ffffff}",
             (unsigned)hsv(m->hue + 0.5f, 0.5f, 1.0f), m->idx);
    wmove(w, 0, 2);
    wprintm(w, mk);

    /* A diagonal of glyphs crossing the see-through interior. */
    int inner_h = m->h - 2, inner_w = m->w - 2;
    if (inner_h > 0 && inner_w > 0) {
        int off = (int)(t * 8.0f) % (inner_w > 0 ? inner_w : 1);
        for (int y = 0; y < inner_h; y++) {
            int x = 1 + (off + y * 2) % inner_w;
            wset_rgb(w, hsv(m->hue + (float)y * 0.07f, 0.9f, 1.0f), 0x101018);
            wmove(w, y + 1, x);
            waddch(w, 0x25C6);   /* ◆ */
        }
        if (m->h > 2) {
            wmove(w, m->h - 1, 2);
            segf(w, 0x000000, edge, A_NORMAL, " %s ",
                 m->tweened ? EASES[m->ease].name : "lissajous");
        }
    }
    g_cells += 2L * (m->w + m->h) + inner_h;

    if (L->fx & FX_FADE)
        tui_effect_fade_win(w, 0.3f + 0.7f * tui_animator_progress(&m->anim),
                            0x000000, true);
    transition(w);
    wnoutrefresh(w);
}

/* ------------------------------------------------------------------ */
/* Sprites (keyframe paths) and particles                              */
/* ------------------------------------------------------------------ */

static void draw_sprites(void) {
    for (int i = 0; i < g_nspr; i++) {
        Sprite *s = &g_spr[i];
        float p = tui_animator_progress(&s->an);
        for (int k = TRAIL; k >= 0; k--) {
            float tp = p - (float)k * 0.012f;
            if (tp < 0.0f) tp += 1.0f;
            float kx = tui_keyframe_sample(s->kf, SPRITE_KF, tp, 0);
            float ky = tui_keyframe_sample(s->kf, SPRITE_KF, tp, 1);
            float kh = tui_keyframe_sample(s->kf, SPRITE_KF, tp, 2);
            int x = iround(kx * (float)(SW - 1));
            int y = 1 + iround(ky * (float)(SH - 3));
            uint32_t bg = bg_at(y, x);
            uint32_t fg = rgb_lerp(hsv(kh + (float)g_t * 0.2f, 0.9f, 1.0f), bg,
                                   (float)k / (float)(TRAIL + 1));
            if (k == 0) wattrset(stdscr, A_BOLD);
            sput(y, x, k == 0 ? s->glyph : 0x2022 /* • */, fg, bg, 0);
            wattrset(stdscr, A_NORMAL);
        }
    }
}

static const uint32_t NARROW_GLYPHS[] = {
    '*', '+', 0x00B7, 0x2022, 0x2726, 0x2727, 0x2219, 0x00B0
};
static const uint32_t WIDE_GLYPHS[] = {
    0x706B /* 火 */, 0x5149 /* 光 */, 0x661F /* 星 */, 0x82B1 /* 花 */,
    0x96F7 /* 雷 */, 0xD55C /* 한 */, 0x1F525 /* 🔥 */, 0x1F4A5 /* 💥 */,
    0x1F31F /* 🌟 */, 0x1F680 /* 🚀 */
};
static const int ATTR_CYCLE[] = {
    A_NORMAL, A_BOLD, A_ITALIC, A_UNDERLINE, A_REVERSE, A_DIM,
    A_BOLD | A_UNDERLINE, A_BOLD | A_ITALIC
};
#define NATTR ((int)(sizeof ATTR_CYCLE / sizeof ATTR_CYCLE[0]))

static int n_emitters(void) { return 1 + L->particles / 300; }

static void particle_spawn(Particle *p) {
    int ne = n_emitters();
    int k = (int)(rnd() % (unsigned)ne);
    float scale = (float)SH / 30.0f;
    p->x = (float)SW * ((float)k + 0.5f) / (float)ne
         + sinf((float)g_t * 0.8f + (float)k) * (float)SW / (float)(ne * 3);
    p->y = (float)SH - 2.0f;
    p->vx = frange(-14.0f, 14.0f);
    p->vy = frange(-28.0f, -12.0f) * scale;
    p->ttl = frange(1.2f, 3.0f);
    p->life = 0.0f;
    p->hue = (float)k / (float)ne + frange(0.0f, 0.12f);
    p->wide = L->wide && rnd() % 10 < 3;
    if (p->wide)
        p->glyph = WIDE_GLYPHS[rnd() % (sizeof WIDE_GLYPHS / sizeof WIDE_GLYPHS[0])];
    else
        p->glyph = NARROW_GLYPHS[rnd() % (sizeof NARROW_GLYPHS / sizeof NARROW_GLYPHS[0])];
    p->attr = (L->fx & FX_ATTRS) ? ATTR_CYCLE[rnd() % NATTR] : (int)A_NORMAL;
}

static void update_particles(float dt) {
    float grav = 18.0f * (float)SH / 30.0f;
    for (int i = 0; i < g_npart; i++) {
        Particle *p = &g_part[i];
        p->life += dt;
        p->vy += grav * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt * 0.5f;
        if (p->x < 0.0f) { p->x = 0.0f; p->vx = -p->vx; }
        if (p->x > (float)(SW - 1)) { p->x = (float)(SW - 1); p->vx = -p->vx; }
        if (p->y > (float)(SH - 2) && p->vy > 0.0f) {
            p->y = (float)(SH - 2);
            p->vy *= -0.55f;
        }
        if (p->life >= p->ttl || p->y < 1.0f)
            particle_spawn(p);
    }
}

static void draw_particles(void) {
    for (int i = 0; i < g_npart; i++) {
        Particle *p = &g_part[i];
        int x = (int)p->x, y = (int)p->y;
        if (y < 1 || y >= SH - 1) continue;
        float k = clampf(p->life / p->ttl, 0.0f, 1.0f);
        uint32_t bg = bg_at(y, x);
        uint32_t fg = rgb_lerp(hsv(p->hue + k * 0.3f, 0.85f, 1.0f), bg, k * k);
        wattrset(stdscr, p->attr);
        sput(y, x, p->glyph, fg, bg, p->wide);
    }
    wattrset(stdscr, A_NORMAL);
}

/* ------------------------------------------------------------------ */
/* Text rows (gradient, marquee, typewriter, markup, wide gradient)    */
/* ------------------------------------------------------------------ */

static const char *MARQ =
    " >> ncurses++ stress <<  24-bit truecolor  *  one write() per frame  *  "
    "diff renderer  *  transparent overlays  *  chained tweens  *  keyframes  "
    "*  fade / glow effects  *  wide glyphs 漢字 한글  ";
static const char *TYPE =
    "typewriter: every glyph revealed on an eased ping-pong clock...";
static const char *GRAD =
    ">> truecolor gradient text sliding across the screen <<";
static const char *WIDE =
    "彩虹渐变 * 한국어 텍스트 * ｆｕｌｌｗｉｄｔｈ * 日本語のテキスト";

static void draw_text_rows(void) {
    float t = (float)g_t;
    int rows = L->text_rows;
    for (int i = 0; i < rows; i++) {
        int y = 2 + (i * (SH - 5)) / (rows > 0 ? rows : 1);
        if (y >= SH - 1) break;
        int attr = (L->fx & FX_ATTRS)
                       ? ATTR_CYCLE[((int)(t * 4.0f) + i) % NATTR]
                       : (int)A_NORMAL;
        uint32_t c0 = hsv(t * 0.2f + (float)i * 0.13f, 0.8f, 1.0f);
        uint32_t c1 = hsv(t * 0.2f + (float)i * 0.13f + 0.5f, 0.8f, 1.0f);
        wattrset(stdscr, attr);
        switch (i % 5) {
        case 0: {   /* sliding gradient string */
            int len = (int)strlen(GRAD);
            int x = (SW - len) / 2 + iround(sinf(t * 1.3f + (float)i) * (float)(SW - len) * 0.45f);
            if (x < 0) x = 0;
            wset_bg_rgb(stdscr, rgb_lerp(bg_at(y, x), 0x000000, 0.6f));
            if (wmove(stdscr, y, x) == OK)
                wgradstr(stdscr, GRAD, c0, c1);
            g_cells += len;
            break;
        }
        case 1:     /* marquee across the full width */
            wset_rgb(stdscr, c0, rgb_lerp(bg_at(y, 0), 0x000000, 0.65f));
            tui_effect_marquee(stdscr, y, SW, MARQ,
                               fmodf(tui_animator_progress(&g_an_marq) + (float)i * 0.17f, 1.0f));
            g_cells += SW;
            break;
        case 2: {   /* typewriter */
            int x = 2 + (i * 7) % 11;
            wset_rgb(stdscr, c1, rgb_lerp(bg_at(y, x), 0x000000, 0.7f));
            tui_effect_typewriter(stdscr, y, x, TYPE,
                                  tui_animator_progress(&g_an_type));
            g_cells += (long)strlen(TYPE);
            break;
        }
        case 3: {   /* markup DSL */
            char mk[400];
            snprintf(mk, sizeof mk,
                     "{bg:#%06x}[b]{fg:#%06x}BOLD[x] [i]{fg:#%06x}italic[x] "
                     "[u]{fg:#%06x}underline[x] [r]{fg:#%06x}reverse[x] "
                     "[d]{fg:#ffffff}dim[x] {bg:#%06x}{fg:#000000} bg-tag "
                     "{x} \\[escaped\\] \\{braces\\}",
                     (unsigned)rgb_lerp(bg_at(y, 3), 0x000000, 0.6f),
                     (unsigned)c0, (unsigned)c1,
                     (unsigned)hsv(t * 0.3f, 0.7f, 1.0f),
                     (unsigned)hsv(t * 0.3f + 0.33f, 0.7f, 1.0f),
                     (unsigned)hsv(t * 0.3f + 0.66f, 0.6f, 1.0f));
            int x = 3 + iround((1.0f + sinf(t * 0.7f + (float)i)) * 4.0f);
            if (wmove(stdscr, y, x) == OK)
                wprintm(stdscr, mk);
            g_cells += 70;
            break;
        }
        default: {  /* wide-glyph gradient */
            int x = SW - 70 + iround(sinf(t + (float)i) * 6.0f);
            if (x < 0) x = 0;
            wset_bg_rgb(stdscr, rgb_lerp(bg_at(y, x), 0x000000, 0.6f));
            if (wmove(stdscr, y, x) == OK)
                wgradstr(stdscr, WIDE, c1, c0);
            g_cells += 60;
            break;
        }
        }
        wattrset(stdscr, A_NORMAL);
    }
}

/* ------------------------------------------------------------------ */
/* Widgets: progress bars, easing graph, banner, HUD, footer          */
/* ------------------------------------------------------------------ */

static void draw_bars(void) {
    if (!w_bars) return;
    WINDOW *w = w_bars;
    float t = (float)g_t;
    uint32_t c0 = 0x0c1022, c1 = 0x1a0c26;
    for (int y = 0; y < bars_h; y++) {
        wmove(w, y, 0);
        for (int x = 0; x < bars_w; x++) {
            wset_rgb(w, 0xffffff, rgb_lerp(c0, c1, (float)x / (float)bars_w));
            waddch(w, ' ');
        }
    }
    wset_rgb(w, hsv(t * 0.1f, 0.6f, 1.0f), c0);
    box_rounded(w);
    wmove(w, 0, 2);
    segf(w, 0xffe08a, c0, A_BOLD, " eased progress bars ");
    for (int i = 0; i < L->bars && i < bars_h - 2; i++) {
        const Ease *e = &EASES[(i * 3 + g_level * 5) % NEASES];
        float pct = tui_ease_map(e->fn, tui_animator_progress(&g_an_bars[i]));
        char lbl[48];
        snprintf(lbl, sizeof lbl, "%s %3.0f%%", e->name, (double)(clampf(pct, 0.0f, 1.0f) * 100.0f));
        wprogressbar(w, i + 1, 1, bars_w - 2, pct, lbl);
    }
    g_cells += (long)bars_w * bars_h;
    transition(w);
    wnoutrefresh(w);
}

static void draw_graph(void) {
    if (!w_graph) return;
    WINDOW *w = w_graph;
    float t = (float)g_t;
    int ei = (int)(t / 1.2f) % NEASES;
    const Ease *e = &EASES[ei];
    int ih = graph_h - 2, iw = graph_w - 2;
    uint32_t base = 0x080c18;

    for (int y = 0; y < graph_h; y++) {
        wmove(w, y, 0);
        for (int x = 0; x < graph_w; x++) {
            wset_rgb(w, 0xffffff, base);
            waddch(w, ' ');
        }
    }
    wset_rgb(w, 0x6fa8ff, base);
    box_rounded(w);
    wmove(w, 0, 2);
    segf(w, 0xffffff, base, A_BOLD, " ease: %s ", e->name);

    /* value range [-0.4, 1.4] mapped onto the inner rows */
    #define GRAPH_ROW(v) (1 + (ih - 1) - iround((((v) + 0.4f) / 1.8f) * (float)(ih - 1)))
    int r0 = GRAPH_ROW(0.0f), r1 = GRAPH_ROW(1.0f);
    for (int x = 1; x <= iw; x++) {
        wset_rgb(w, 0x2a3350, base);
        if (wmove(w, r0, x) == OK) waddch(w, 0x2504);   /* ┄ */
        if (wmove(w, r1, x) == OK) waddch(w, 0x2504);
    }
    for (int x = 0; x < iw; x++) {
        float tt = iw > 1 ? (float)x / (float)(iw - 1) : 0.0f;
        int r = GRAPH_ROW(e->fn(tt));
        if (r < 1) r = 1;
        if (r > ih) r = ih;
        wset_rgb(w, hsv(0.55f + tt * 0.4f, 0.7f, 1.0f), base);
        if (wmove(w, r, x + 1) == OK) waddch(w, 0x2022);
    }
    float pt = tui_animator_progress(&g_an_graph);
    int dx = 1 + iround(pt * (float)(iw - 1));
    int dr = GRAPH_ROW(e->fn(pt));
    if (dr < 1) dr = 1;
    if (dr > ih) dr = ih;
    wattrset(w, A_BOLD);
    wset_rgb(w, 0xffe14d, base);
    if (wmove(w, dr, dx) == OK) waddch(w, 0x25CF);   /* ● */
    wattrset(w, A_NORMAL);
    #undef GRAPH_ROW
    g_cells += (long)graph_w * graph_h;
    transition(w);
    wnoutrefresh(w);
}

static void draw_banner(void) {
    if (!w_banner || g_t > 2.2) return;
    WINDOW *w = w_banner;
    float t = (float)g_t;
    float target = (float)((SH - ban_h) / 2), start = (float)-ban_h - 1.0f;
    float y = t < 1.6f
        ? start + (target - start) * tui_ease_map(tui_ease_elastic_out, t / 0.9f)
        : target + (start - target) * tui_ease_map(tui_ease_back_in, (t - 1.6f) / 0.6f);
    tui_win_move(w, iround(y), (SW - ban_w) / 2);

    float hue = (float)g_level / (float)NLEVELS;
    for (int r = 0; r < ban_h; r++) {
        wmove(w, r, 0);
        for (int x = 0; x < ban_w; x++) {
            wset_rgb(w, 0xffffff, hsv(hue + (float)x * 0.004f, 0.75f,
                                      0.30f - (float)r * 0.03f));
            waddch(w, ' ');
        }
    }
    uint32_t base = hsv(hue, 0.75f, 0.30f);
    wattrset(w, A_BOLD);
    wset_rgb(w, hsv(hue + t * 0.4f, 0.4f, 1.0f), base);
    box_rounded(w);

    char head[64];
    snprintf(head, sizeof head, "  LEVEL %02d / %02d  ", g_level + 1, NLEVELS);
    int hl = (int)strlen(head);
    wmove(w, 1, (ban_w - hl) / 2 > 0 ? (ban_w - hl) / 2 : 1);
    wgradstr(w, head, hsv(hue + t, 0.6f, 1.0f), hsv(hue + t + 0.5f, 0.6f, 1.0f));
    wattrset(w, A_NORMAL);

    if (ban_h > 3) {
        int nl = (int)strlen(L->name);
        wset_rgb(w, 0xffffff, base);
        tui_effect_typewriter(w, 2, (ban_w - nl) / 2 > 0 ? (ban_w - nl) / 2 : 1,
                              L->name, t / 0.7f);
    }
    if (ban_h > 4) {
        char d[128];
        fit(d, sizeof d, L->desc, ban_w - 4);
        int dl = (int)strlen(d);
        wmove(w, 3, (ban_w - dl) / 2 > 0 ? (ban_w - dl) / 2 : 1);
        segf(w, 0xd8e2ff, base, A_ITALIC, "%s", d);
    }
    if (ban_h > 5) {
        char s[128];
        snprintf(s, sizeof s, "%d particles  %d windows  %d tweens  %d sprites",
                 L->particles, L->panels + L->overlays,
                 L->tweens, L->sprites);
        char d[128];
        fit(d, sizeof d, s, ban_w - 4);
        int dl = (int)strlen(d);
        wmove(w, 4, (ban_w - dl) / 2 > 0 ? (ban_w - dl) / 2 : 1);
        segf(w, 0xfff0a0, base, A_NORMAL, "%s", d);
    }
    /* white flash pulse that settles */
    float flash = 1.0f - clampf(t / 0.5f, 0.0f, 1.0f);
    tui_effect_fade_win(w, 1.0f - 0.6f * flash + 0.0001f, 0xffffff, true);
    wnoutrefresh(w);
}

static void draw_hud(void) {
    WINDOW *w = w_hud;
    for (int x = 0; x < SW; x++) {
        wset_rgb(w, 0xffffff, rgb_lerp(0x1b1030, 0x06142a, (float)x / (float)SW));
        wmove(w, 0, x);
        waddch(w, ' ');
    }
    uint32_t bg = 0x14122e;
    wmove(w, 0, 1);
    wattrset(w, A_BOLD);
    wset_bg_rgb(w, bg);
    wgradstr(w, "STRESS", 0xff4f8b, 0xffd24f);
    wattrset(w, A_NORMAL);
    segf(w, 0xffffff, bg, A_BOLD, " L%02d/%02d ", g_level + 1, NLEVELS);
    segf(w, 0x9fd0ff, bg, A_NORMAL, "%s", L->name);
    segf(w, 0x55607a, bg, A_NORMAL, " | ");
    uint32_t fc = g_fps_disp >= 55.0 ? 0x5dff8a : (g_fps_disp >= 30.0 ? 0xffd24f : 0xff5d5d);
    segf(w, fc, bg, A_BOLD, "%.0f fps", g_fps_disp);
    segf(w, 0x55607a, bg, A_NORMAL, " | ");
    segf(w, 0xe0e0e0, bg, A_NORMAL, "%.2fms (b %.2f f %.2f) worst %.1f",
         g_ms_disp, g_build_disp, g_flush_disp, g_worst_disp);
    segf(w, 0x55607a, bg, A_NORMAL, " | ");
    int ntw = 0;
    for (int i = 0; i < g_nmov; i++) ntw += g_mov[i].tweened;
    segf(w, 0xc9a0ff, bg, A_NORMAL, "%.1fk cells %dw %dt %dp %ds",
         (double)g_cells / 1000.0, g_nmov + 5, ntw, g_npart, g_nspr);
    if (g_dur > 0.0 && SW >= 140) {   /* only where it can't cover the stats */
        float pct = (float)(g_t / g_dur);
        wprogressbar(w, 0, SW - 18, 17, pct, NULL);
    }
    wnoutrefresh(w);
}

static void draw_footer(void) {
    WINDOW *w = w_foot;
    uint32_t bg = 0x0b0e18;
    for (int x = 0; x < SW; x++) {
        wset_rgb(w, 0xffffff, bg);
        wmove(w, 0, x);
        waddch(w, ' ');
    }
    wmove(w, 0, 1);
    segf(w, 0xffd24f, bg, A_BOLD, "q");
    segf(w, 0x8892aa, bg, A_NORMAL, "/Esc quit  ");
    segf(w, 0xffd24f, bg, A_BOLD, "n");
    segf(w, 0x8892aa, bg, A_NORMAL, "/Space next level  ");
    segf(w, 0xffd24f, bg, A_BOLD, "c");
    segf(w, 0x8892aa, bg, A_NORMAL, " fps cap: ");
    segf(w, g_cap ? 0x5dff8a : 0xff8a5d, bg, A_BOLD, "%s", g_cap ? "60" : "OFF");
    segf(w, 0x8892aa, bg, A_NORMAL, "   %dx%d  bg mode %d  fx 0x%02x",
         SW, SH, L->bg_mode, L->fx);
    wnoutrefresh(w);
}

/* ------------------------------------------------------------------ */
/* Level build / teardown                                             */
/* ------------------------------------------------------------------ */

static void level_destroy(void) {
    tui_tween_cancel_all();
    for (int i = 0; i < g_nmov; i++) {
        delwin(g_mov[i].win);
        g_mov[i].win = NULL;
    }
    g_nmov = 0;
    delwin(w_hud);   w_hud = NULL;
    delwin(w_foot);  w_foot = NULL;
    delwin(w_bars);  w_bars = NULL;
    delwin(w_graph); w_graph = NULL;
    delwin(w_banner); w_banner = NULL;
    free(g_part);
    g_part = NULL;
    g_npart = 0;
    g_nspr = 0;
}

static void level_build(void) {
    SW = COLS;
    SH = LINES;
    free(g_bg);
    g_bg = calloc((size_t)SW * (size_t)SH, sizeof *g_bg);

    rng_state = 0x9E3779B9u ^ ((uint32_t)(g_level + 1) * 2654435761u);
    if (!rng_state) rng_state = 1;

    w_hud = newwin(1, SW, 0, 0);
    w_foot = newwin(1, SW, SH - 1, 0);

    /* panels + overlays */
    int want = L->panels + L->overlays;
    if (want > MAX_MOVERS) want = MAX_MOVERS;
    int ntw = L->tweens < want ? L->tweens : want;
    g_nmov = 0;
    for (int i = 0; i < want; i++) {
        Mover *m = &g_mov[g_nmov];
        memset(m, 0, sizeof *m);
        m->overlay = i >= L->panels;
        m->idx = i;
        m->h = m->overlay ? 5 + (int)(rnd() % 5) : 6 + (int)(rnd() % 5);
        m->w = m->overlay ? 18 + (int)(rnd() % 13) : 22 + (int)(rnd() % 13);
        if (m->h > SH - 2) m->h = SH - 2;
        if (m->w > SW) m->w = SW;
        if (m->h < 3 || m->w < 6) continue;
        m->win = m->overlay ? newwin_overlay(m->h, m->w, 0, 0)
                            : newwin(m->h, m->w, 0, 0);
        if (!m->win) continue;
        m->x = frange(0.0f, (float)(SW - m->w));
        m->y = frange(1.0f, (float)(SH - 1 - m->h));
        m->hue = frand();
        m->ease = (int)(rnd() % (unsigned)NEASES);
        m->ph = frange(0.0f, 2.0f * (float)M_PI);
        m->fx = frange(0.2f, 0.7f);
        m->fy = frange(0.25f, 0.8f);
        tui_animator_init_sine(&m->anim, frange(900.0f, 2600.0f));
        g_nmov++;
    }
    /* interleave panels and overlays so the z-order mixes them */
    for (int i = g_nmov - 1; i > 0; i--) {
        int j = (int)(rnd() % (unsigned)(i + 1));
        Mover tmp = g_mov[i];
        g_mov[i] = g_mov[j];
        g_mov[j] = tmp;
    }
    for (int i = 0; i < g_nmov && i < ntw; i++) {
        g_mov[i].tweened = 1;
        mover_retarget(&g_mov[i]);
    }

    /* progress bars (bottom-left) */
    if (L->bars > 0) {
        bars_h = L->bars + 2;
        if (bars_h > SH - 3) bars_h = SH - 3;
        bars_w = SW < 46 ? SW : 46;
        if (bars_h >= 3)
            w_bars = newwin(bars_h, bars_w, SH - 1 - bars_h, 0);
        for (int i = 0; i < L->bars; i++)
            tui_animator_init(&g_an_bars[i], 1200.0 + 230.0 * i, true, true);
    }

    /* easing graph (bottom-right) */
    if (L->fx & FX_EASEGRAPH) {
        graph_h = SH >= 24 ? 12 : SH / 2;
        graph_w = SW >= 80 ? 30 : SW / 3;
        if (graph_h >= 5 && graph_w >= 12)
            w_graph = newwin(graph_h, graph_w, SH - 1 - graph_h, SW - graph_w);
        tui_animator_init(&g_an_graph, 1200.0, true, false);
    }

    /* level banner */
    ban_h = SH >= 10 ? 6 : 3;
    ban_w = SW < 60 ? SW : 60;
    w_banner = newwin(ban_h, ban_w, 0, 0);

    tui_animator_init(&g_an_marq, 9000.0, true, false);
    tui_animator_init_eased(&g_an_type, 2600.0, true, true, tui_ease_quad_inout);

    /* keyframe sprites: closed loops (last keyframe == first) */
    g_nspr = L->sprites < MAX_SPRITES ? L->sprites : MAX_SPRITES;
    for (int i = 0; i < g_nspr; i++) {
        Sprite *s = &g_spr[i];
        for (int k = 0; k < SPRITE_KF; k++) {
            s->kf[k].t = (float)k / (float)(SPRITE_KF - 1);
            s->kf[k].v[0] = frand();
            s->kf[k].v[1] = frand();
            s->kf[k].v[2] = frand();
            s->kf[k].v[3] = 0.0f;
        }
        s->kf[SPRITE_KF - 1] = s->kf[0];
        s->kf[SPRITE_KF - 1].t = 1.0f;
        tui_animator_init_eased(&s->an, frange(3000.0f, 8000.0f), true, false,
                                EASES[(int)(rnd() % (unsigned)NEASES)].fn);
        static const uint32_t SG[] = { 0x25C6, 0x25CF, 0x2605, 0x25B2, 0x25A0, '@' };
        s->glyph = SG[rnd() % (sizeof SG / sizeof SG[0])];
    }

    /* particles */
    g_npart = L->particles;
    g_part = calloc((size_t)g_npart, sizeof *g_part);
    if (!g_part) g_npart = 0;
    for (int i = 0; i < g_npart; i++) {
        particle_spawn(&g_part[i]);
        g_part[i].life = frange(0.0f, g_part[i].ttl);   /* stagger */
        g_part[i].y = frange(2.0f, (float)(SH - 2));
    }
}

/* ------------------------------------------------------------------ */
/* Frame + level loop                                                 */
/* ------------------------------------------------------------------ */

static void render_frame(void) {
    /* stdscr layer: background, sprites, particles, text */
    draw_background();
    draw_sprites();
    draw_particles();
    draw_text_rows();
    transition(stdscr);
    wnoutrefresh(stdscr);

    /* floating windows */
    for (int i = 0; i < g_nmov; i++) {
        Mover *m = &g_mov[i];
        mover_place(m);
        if (m->overlay) draw_overlay(m);
        else            draw_panel(m);
    }

    draw_bars();
    draw_graph();
    draw_banner();
    draw_hud();
    draw_footer();
}

static void stat_push(Stat *st, double ms) {
    if (st->ftn == st->ftcap) {
        long nc = st->ftcap ? st->ftcap * 2 : 1024;
        double *nf = realloc(st->ft, (size_t)nc * sizeof *nf);
        if (!nf) return;
        st->ft = nf;
        st->ftcap = nc;
    }
    st->ft[st->ftn++] = ms;
}

/* Returns 1 if the user asked to quit. */
static int run_level(int lv) {
    g_level = lv;
    L = &LEVELS[lv];
    Stat *st = &g_stats[lv];
    st->ran = 1;
    st->partial = 0;
    level_build();

    double t0 = now_s(), prev = t0;
    double win_t0 = t0, win_build = 0, win_flush = 0, win_worst = 0, title_t = -1;
    long win_frames = 0;
    g_fps_disp = g_ms_disp = g_build_disp = g_flush_disp = g_worst_disp = 0;
    int quit = 0, done = 0;

    while (!done) {
        double f0 = now_s();

        while (tui_wait_anim_or_input(0) == 1) {
            int ch = getch();
            if (ch == ERR) break;
            if (ch == 'q' || ch == 'Q' || ch == KEY_ESC) { quit = 1; done = 1; }
            else if (ch == 'n' || ch == 'N' || ch == ' ' || ch == KEY_RIGHT) done = 1;
            else if (ch == 'c' || ch == 'C') g_cap = !g_cap;
        }
        if (done) {
            if (g_dur > 0.0 && f0 - t0 < g_dur) st->partial = 1;
            break;
        }

        if (COLS != SW || LINES != SH) {   /* terminal resized: rebuild */
            level_destroy();
            level_build();
        }

        g_t = f0 - t0;
        if (g_dur > 0.0 && g_t >= g_dur) break;
        float dt = (float)(f0 - prev);
        prev = f0;
        if (dt > 0.1f) dt = 0.1f;

        g_intro = tui_ease_map(tui_ease_cubic_out, (float)(g_t / 0.45));
        g_outro = g_dur > 0.0
            ? tui_ease_map(tui_ease_quad_in, (float)((g_t - (g_dur - 0.35)) / 0.35))
            : 0.0f;

        tui_anim_step();
        for (int i = 0; i < g_nmov; i++)
            if (g_mov[i].tweened && g_mov[i].retarget)
                mover_retarget(&g_mov[i]);
        update_particles(dt);

        g_cells = 0;
        render_frame();
        double f1 = now_s();
        doupdate();               /* one diff + one write() per frame */
        double f2 = now_s();

        double build = (f1 - f0) * 1000.0, flush = (f2 - f1) * 1000.0;
        double cost = build + flush;
        st->frames++;
        st->build_sum += build;
        st->flush_sum += flush;
        st->cells_sum += (double)g_cells;
        if (cost > st->worst) st->worst = cost;
        stat_push(st, cost);

        win_frames++;
        win_build += build;
        win_flush += flush;
        if (cost > win_worst) win_worst = cost;
        if (f2 - win_t0 >= 0.5) {
            g_fps_disp = (double)win_frames / (f2 - win_t0);
            g_build_disp = win_build / (double)win_frames;
            g_flush_disp = win_flush / (double)win_frames;
            g_ms_disp = g_build_disp + g_flush_disp;
            g_worst_disp = win_worst;
            win_t0 = f2;
            win_frames = 0;
            win_build = win_flush = win_worst = 0;
        }
        if ((L->fx & FX_TITLE) && f2 - title_t >= 0.25) {
            char tb[96];
            snprintf(tb, sizeof tb, "ncurses++ stress - L%d %s - %.0f fps",
                     lv + 1, L->name, g_fps_disp);
            tui_title(tb);
            title_t = f2;
        }

        if (g_cap) {
            double left = 1.0 / 60.0 - (now_s() - f0);
            if (left > 0.0)
                tui_wait_anim_or_input((int)(left * 1000.0));
        }
    }

    st->secs += now_s() - t0;
    level_destroy();
    return quit;
}

/* ------------------------------------------------------------------ */
/* Results                                                            */
/* ------------------------------------------------------------------ */

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double stat_p99(Stat *st) {
    if (st->ftn <= 0) return 0.0;
    qsort(st->ft, (size_t)st->ftn, sizeof *st->ft, cmp_double);
    long i = (long)((double)st->ftn * 0.99);
    if (i >= st->ftn) i = st->ftn - 1;
    return st->ft[i];
}

static double stat_fps(const Stat *st) {
    return st->secs > 0.0 ? (double)st->frames / st->secs : 0.0;
}

/* 0..100: share of a 60 fps target reached, weighted by level number. */
static double smooth_score(void) {
    double num = 0.0, den = 0.0;
    for (int i = 0; i < NLEVELS; i++) {
        if (!g_stats[i].ran || g_stats[i].frames == 0) continue;
        double f = stat_fps(&g_stats[i]);
        if (f > 60.0) f = 60.0;
        num += (double)(i + 1) * f / 60.0;
        den += (double)(i + 1);
    }
    return den > 0.0 ? 100.0 * num / den : 0.0;
}

static void show_results(void) {
    double p99[NLEVELS];
    double maxfps = 1.0;
    for (int i = 0; i < NLEVELS; i++) {
        p99[i] = g_stats[i].ran ? stat_p99(&g_stats[i]) : 0.0;
        if (stat_fps(&g_stats[i]) > maxfps) maxfps = stat_fps(&g_stats[i]);
    }
    nodelay(stdscr, false);
    TUI_Animator grow;
    tui_animator_init_eased(&grow, 1200.0, false, false, tui_ease_cubic_out);
    double t0 = now_s();
    tui_title("ncurses++ stress - results");

    for (;;) {
        int W = COLS, H = LINES;
        float t = (float)(now_s() - t0);
        float gp = tui_animator_progress(&grow);
        WINDOW *w = newwin(H, W, 0, 0);
        if (!w) break;
        for (int y = 0; y < H; y++) {
            wmove(w, y, 0);
            for (int x = 0; x < W; x++) {
                wset_rgb(w, 0xffffff, rgb_lerp(0x0d0b1e, 0x02040a, (float)y / (float)H));
                waddch(w, ' ');
            }
        }
        wset_rgb(w, hsv(t * 0.1f, 0.6f, 1.0f), 0x0d0b1e);
        box_rounded(w);
        wmove(w, 1, 3);
        wattrset(w, A_BOLD);
        wset_bg_rgb(w, 0x0d0b1e);
        wgradstr(w, "ncurses++ STRESS TEST - RESULTS",
                 hsv(t * 0.2f, 0.7f, 1.0f), hsv(t * 0.2f + 0.5f, 0.7f, 1.0f));
        wattrset(w, A_NORMAL);
        wmove(w, 2, 3);
        segf(w, 0x8892aa, 0x0d0b1e, A_NORMAL,
             "%dx%d terminal, %s, cost = build (draw into buffers) + flush (doupdate)",
             W, H, g_cap ? "60 fps cap" : "uncapped");

        wmove(w, 4, 3);
        segf(w, 0xffd24f, 0x0d0b1e, A_BOLD | A_UNDERLINE,
             "%-3s %-18s %7s %8s %8s %8s %8s %8s %9s",
             "Lv", "Name", "frames", "avg fps", "avg ms", "p99 ms", "worst",
             "flush", "cells/f");
        int bx = 3 + 3 + 1 + 18 + 7 + 6 * 9 + 10 + 2;
        int bw = W - bx - 3;
        for (int i = 0; i < NLEVELS; i++) {
            Stat *st = &g_stats[i];
            int y = 5 + i;
            if (y >= H - 4) break;
            wmove(w, y, 3);
            if (!st->ran || st->frames == 0) {
                segf(w, 0x55607a, 0x02040a, A_DIM, "%-3d %-18s %7s", i + 1,
                     LEVELS[i].name, "-");
                continue;
            }
            double fps = stat_fps(st);
            double avg = (st->build_sum + st->flush_sum) / (double)st->frames;
            uint32_t fc = fps >= 55.0 ? 0x5dff8a : (fps >= 30.0 ? 0xffd24f : 0xff5d5d);
            segf(w, 0xe0e0e0, 0x02040a, A_NORMAL, "%-3d %-18s %7ld ", i + 1,
                 LEVELS[i].name, st->frames);
            segf(w, fc, 0x02040a, A_BOLD, "%8.1f ", fps);
            segf(w, 0xe0e0e0, 0x02040a, A_NORMAL, "%8.2f %8.2f %8.2f %8.2f %8.0fk%s",
                 avg, p99[i], st->worst, st->flush_sum / (double)st->frames,
                 st->cells_sum / (double)st->frames / 1000.0,
                 st->partial ? "*" : " ");
            if (bw > 4) {
                int fill = (int)((float)(fps / maxfps) * gp * (float)bw);
                wmove(w, y, bx);
                for (int x = 0; x < bw; x++) {
                    float k = (float)x / (float)bw;
                    if (x < fill) {
                        wset_rgb(w, rgb_lerp(0xff5d5d, 0x5dff8a, (float)(fps / 60.0) * 0.5f + k * 0.5f),
                                 0x02040a);
                        waddch(w, 0x2588);
                    } else {
                        wset_rgb(w, 0x1c2033, 0x02040a);
                        waddch(w, 0x2591);
                    }
                }
            }
        }
        if (H > 8) {
            wmove(w, H - 3, 3);
            double sc = smooth_score();
            segf(w, 0xffffff, 0x0d0b1e, A_BOLD, "smoothness score: ");
            segf(w, sc >= 90 ? 0x5dff8a : (sc >= 50 ? 0xffd24f : 0xff5d5d),
                 0x0d0b1e, A_BOLD, "%.1f / 100", sc);
            segf(w, 0x8892aa, 0x0d0b1e, A_NORMAL,
                 "  (60 fps target, weighted by level)  * = skipped early");
            wmove(w, H - 2, 3);
            segf(w, 0xffd24f, 0x02040a, A_BOLD, "press any key to exit");
        }
        tui_effect_fade_win(w, tui_ease_map(tui_ease_sine_out, t / 0.6f) + 0.001f,
                            0x000000, true);
        wnoutrefresh(w);
        doupdate();
        delwin(w);

        if (tui_wait_anim_or_input(gp < 1.0f ? 16 : 250) == 1) {
            int ch = getch();
            if (ch != KEY_RESIZE && ch != ERR) break;
        }
    }
}

static void print_results(void) {
    int any = 0;
    for (int i = 0; i < NLEVELS; i++) any |= g_stats[i].ran;
    if (!any) return;
    printf("ncurses++ stress test results (%s)\n", g_cap ? "60 fps cap" : "uncapped");
    printf("%-3s %-18s %7s %8s %8s %8s %8s %8s %8s %9s\n", "Lv", "Name", "frames",
           "avg fps", "avg ms", "p99 ms", "worst", "build", "flush", "cells/f");
    for (int i = 0; i < NLEVELS; i++) {
        Stat *st = &g_stats[i];
        if (!st->ran || st->frames == 0) continue;
        double n = (double)st->frames;
        printf("%-3d %-18s %7ld %8.1f %8.2f %8.2f %8.2f %8.2f %8.2f %8.0fk%s\n",
               i + 1, LEVELS[i].name, st->frames, stat_fps(st),
               (st->build_sum + st->flush_sum) / n, stat_p99(st), st->worst,
               st->build_sum / n, st->flush_sum / n, st->cells_sum / n / 1000.0,
               st->partial ? " (skipped early)" : "");
    }
    printf("smoothness score: %.1f / 100 (60 fps target, weighted by level)\n",
           smooth_score());
}

/* ------------------------------------------------------------------ */
/* Main                                                               */
/* ------------------------------------------------------------------ */

static void usage(const char *argv0) {
    fprintf(stderr,
            "usage: %s [-l level] [-s start] [-e end] [-d seconds] [-c]\n"
            "  -l N   run only level N (1-%d)\n"
            "  -s N   first level (default 1)\n"
            "  -e N   last level (default %d)\n"
            "  -d S   seconds per level (default 6, 0 = until 'n')\n"
            "  -c     cap at ~60 fps (default uncapped)\n",
            argv0, NLEVELS, NLEVELS);
}

int main(int argc, char **argv) {
    int start = 1, end = NLEVELS, opt;
    while ((opt = getopt(argc, argv, "l:s:e:d:ch")) != -1) {
        switch (opt) {
        case 'l': start = end = atoi(optarg); break;
        case 's': start = atoi(optarg); break;
        case 'e': end = atoi(optarg); break;
        case 'd': g_dur = atof(optarg); break;
        case 'c': g_cap = 1; break;
        default: usage(argv[0]); return opt == 'h' ? 0 : 2;
        }
    }
    if (start < 1 || start > NLEVELS || end < start || end > NLEVELS || g_dur < 0.0) {
        usage(argv[0]);
        return 2;
    }

    if (initscr() == NULL)
        return 1;
    start_color();
    noecho();
    cbreak();
    curs_set(0);
    keypad(stdscr, true);
    nodelay(stdscr, true);
    tui_title("ncurses++ stress");

    int quit = 0;
    for (int lv = start - 1; lv < end && !quit; lv++)
        quit = run_level(lv);
    if (!quit)
        show_results();

    endwin();
    print_results();

    free(g_bg);
    for (int i = 0; i < NLEVELS; i++)
        free(g_stats[i].ft);
    return 0;
}

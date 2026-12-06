/* christmas.c — Merry Christmas, built on ncurses++ (termui) and its
 * animation system: an aurora-lit winter sky with shooting stars, layered
 * parallax snowfall that piles up into drifts, kaleidoscopic snowflakes, a
 * snowy village with chimney smoke, a growing Christmas tree, a bouncing
 * snowman, a keyframed Santa sleigh, a scrolling candy-cane frame, chasing
 * fairy lights, tween-driven fireworks, a marquee ticker, an animated
 * window title, and an extended closing blizzard with swirling snow, sheet
 * lightning, a star reveal and a farewell before the fade to black.
 *
 * Build:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -o christmas christmas.c termui.c -lm
 *   tcc -std=gnu11 -O2 -Wall -Wextra -o christmas christmas.c termui.c -lm
 * Run:   ./christmas [--scene N] [--seed S] [--duration T]
 * Keys:  q/Esc quit · space pause · n/→ next scene · p/← previous scene
 */
#define _POSIX_C_SOURCE 200809L
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include "christmas_wav.h"   /* embedded carol WAV (8000 Hz) */
#include "outro_noise_wav.h" /* embedded outro pink noise WAV (8000 Hz) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <time.h>
#include <getopt.h>
#include <math.h>

#define FPS             60
#define MAX_SLOTS       64
#define MAXP          8192     /* firework particles                   */
#define MAXG          1024     /* smoke / sleigh dust / rocket trails  */
#define MAXF          2400     /* snowflakes                           */
#define NUM_FLAKES       6
#define NUM_TRAD_CARDS   7
#define NUM_INTERLUDES   4

#define FLAKE_DT       4.5
#define VILLAGE_DT    12.5
#define TREE_DT       13.0
#define SNOWMAN_DT    11.0
#define FINALE_DT     18.0
#define GLOBE_DT      28.0
#define PRE_FINALE_DT  1.5

#define CARD_BASE_SEC  1.4
#define CARD_SEC_CHAR  0.045
#define CARD_MIN_SEC   3.0
#define CARD_MAX_SEC   5.0

#define INT_BASE_SEC   1.5
#define INT_SEC_CHAR   0.045
#define INT_MIN_SEC    3.0
#define INT_MAX_SEC    6.0

#define FADE_SEC       0.45    /* scene fade in / out                  */
#define XFADE_SEC      0.60    /* cross-fade from the previous scene   */

#define PI_F 3.14159265f

typedef struct { uint8_t r, g, b; } rgb_t;
#define RGB(r,g,b) ((rgb_t){(uint8_t)(r),(uint8_t)(g),(uint8_t)(b)})

#define C_WHITE   ((rgb_t){255, 255, 255})
#define C_SNOW    ((rgb_t){235, 242, 255})
#define C_ICE     ((rgb_t){150, 200, 255})
#define C_FROST   ((rgb_t){ 90, 140, 220})
#define C_RED     ((rgb_t){225,  40,  55})
#define C_CRIMSON ((rgb_t){150,  20,  35})
#define C_GREEN   ((rgb_t){ 40, 190,  90})
#define C_PINE    ((rgb_t){ 18, 100,  50})
#define C_GOLD    ((rgb_t){255, 215,  90})
#define C_ORANGE  ((rgb_t){255, 140,  40})
#define C_BLUE    ((rgb_t){ 80, 150, 255})
#define C_PURPLE  ((rgb_t){180, 110, 255})
#define C_SILVER  ((rgb_t){200, 210, 225})
#define C_WARM    ((rgb_t){255, 190, 100})
#define C_BROWN   ((rgb_t){120,  72,  35})
#define C_PEACH   ((rgb_t){255, 200, 160})

#define GLYPH_BLOCK   0x2588u   /* █ */
#define GLYPH_LOWHALF 0x2584u   /* ▄ — snow caps on the banner        */
#define GLYPH_DOT     0x2022u   /* • */

static int g_w = 100, g_h = 30;
static int g_paused = 0;
static int g_frames = 0;
static float g_wind = 0.0f;

/* ------------------------------------------------------------------ */
/* Animation-system state (ncurses++ TUI_Animator / TUI_Keyframe)      */
/* ------------------------------------------------------------------ */
static TUI_Animator a_glow;      /* sine oscillator: star / nose glow     */
static TUI_Animator a_wind;      /* slow sine: wind gusts for the snow    */
static TUI_Animator a_cane;      /* looping: candy-cane stripe scroll     */
static TUI_Animator a_chase;     /* looping: fairy-light chase            */
static TUI_Animator a_sleigh;    /* looping clock for the sleigh path     */
static TUI_Animator a_gallop;    /* fast ping-pong: reindeer legs         */
static TUI_Animator a_marquee;   /* looping ticker on the top row         */
static TUI_Animator a_shimmer;   /* looping colour sweep over the banner  */
static TUI_Animator a_intro;     /* one-shot: title typewriter            */

/* Santa's route across the sky, in screen fractions (x, y). */
#define N_SLEIGH_KF 6
static const TUI_Keyframe SLEIGH_KF[N_SLEIGH_KF] = {
    { 0.00f, { -0.35f, 0.34f, 0.0f, 0.0f } },
    { 0.20f, {  0.05f, 0.22f, 0.0f, 0.0f } },
    { 0.45f, {  0.40f, 0.30f, 0.0f, 0.0f } },
    { 0.70f, {  0.75f, 0.16f, 0.0f, 0.0f } },
    { 0.85f, {  0.95f, 0.24f, 0.0f, 0.0f } },
    { 1.00f, {  1.30f, 0.12f, 0.0f, 0.0f } },
};

/* ------------------------------------------------------------------ */
/* Off-screen framebuffer, presented through ncurses++ each frame      */
/* ------------------------------------------------------------------ */
typedef struct { uint32_t ch; rgb_t fg, bg; } cell;
static cell  *fb;
static cell  *ghost;
static float *drift;          /* snow-drift height (rows) per column */
static int    fb_n;

static float drift_base(int x){
    return 1.1f + 0.45f * sinf((float)x * 0.09f) + 0.3f * sinf((float)x * 0.23f + 1.3f);
}
static int fb_alloc(void){
    free(fb); free(ghost); free(drift);
    fb = ghost = NULL; drift = NULL;
    if (g_w <= 0 || g_h <= 0) return -1;
    fb_n  = g_w * g_h;
    fb    = calloc((size_t)fb_n, sizeof *fb);
    ghost = calloc((size_t)fb_n, sizeof *ghost);
    drift = calloc((size_t)g_w, sizeof *drift);
    if (!fb || !ghost || !drift) return -1;
    for (int x = 0; x < g_w; x++) drift[x] = drift_base(x);
    return 0;
}
static void fb_clear(void){ if (fb) memset(fb, 0, (size_t)fb_n * sizeof *fb); }
static void fb_to_ghost(void){
    if (fb && ghost) memcpy(ghost, fb, (size_t)fb_n * sizeof *fb);
}
static void fb_put(int x, int y, uint32_t ch, rgb_t c){
    if (x < 0 || y < 0 || x >= g_w || y >= g_h) return;
    cell *p = &fb[y * g_w + x];
    p->ch = ch; p->fg = c;
}
static void fb_bg(int x, int y, rgb_t c){
    if (x < 0 || y < 0 || x >= g_w || y >= g_h) return;
    fb[y * g_w + x].bg = c;
}
/* Solid cell: blank glyph over a background colour (hides what is behind). */
static void fb_fill(int x, int y, rgb_t c){
    if (x < 0 || y < 0 || x >= g_w || y >= g_h) return;
    cell *p = &fb[y * g_w + x];
    p->ch = ' '; p->fg = c; p->bg = c;
}
static rgb_t fb_bg_at(int x, int y){
    if (x < 0 || y < 0 || x >= g_w || y >= g_h) return RGB(0, 0, 0);
    return fb[y * g_w + x].bg;
}
static uint8_t mix8(uint8_t a, uint8_t b, float k){
    return (uint8_t)((float)a * k + (float)b * (1.0f - k));
}
/* mixc(a, b, k) = a*k + b*(1-k) */
static rgb_t mixc(rgb_t a, rgb_t b, float k){
    if (k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    return RGB(mix8(a.r,b.r,k), mix8(a.g,b.g,k), mix8(a.b,b.b,k));
}
static rgb_t scalec(rgb_t c, float k){
    if (k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    return RGB(c.r*k, c.g*k, c.b*k);
}
static void fb_glow(int x, int y, rgb_t c, float k){
    fb_bg(x, y, mixc(c, fb_bg_at(x, y), k));
}
static void fb_crossfade(float k){
    if (k <= 0.0f || !ghost) return;
    if (k > 1.0f) k = 1.0f;
    for (int i = 0; i < fb_n; i++){
        fb[i].fg = mixc(fb[i].fg, ghost[i].fg, k);
        fb[i].bg = mixc(fb[i].bg, ghost[i].bg, k);
        if (k < 0.5f && ghost[i].ch && !fb[i].ch) fb[i].ch = ghost[i].ch;
    }
}
static void apply_fade(float k){
    if (k <= 0.0f) return;
    if (k > 1.0f) k = 1.0f;
    for (int i = 0; i < fb_n; i++){
        fb[i].fg = scalec(fb[i].fg, 1.0f - k);
        fb[i].bg = scalec(fb[i].bg, 1.0f - k);
    }
}
static uint32_t to_u32(rgb_t c){ return rgb(c.r, c.g, c.b); }

/* Copy the framebuffer onto stdscr (no flush — caller does doupdate()). */
static void fb_present(void){
    for (int y = 0; y < g_h && y < LINES; y++){
        for (int x = 0; x < g_w && x < COLS; x++){
            const cell *c = &fb[y * g_w + x];
            wset_rgb(stdscr, to_u32(c->fg), to_u32(c->bg));
            mvaddch(y, x, c->ch ? c->ch : ' ');
        }
    }
}

static float clamp01(float t){ return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
static float smoothstep(float t){ t = clamp01(t); return t*t*(3.0f - 2.0f*t); }
static float frand(void){ return (float)rand()/(float)RAND_MAX; }
static float frange(float a, float b){ return a + (b-a)*frand(); }
static float fracf(float v){ return v - floorf(v); }

static uint32_t hash2(int x, int y, int s){
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)s * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}
static float h01(uint32_t h){ return (float)(h & 0xffffu) / 65535.0f; }

/* Minimal UTF-8 decoder for the few non-ASCII glyphs in our strings. */
static uint32_t utf8_next(const unsigned char **pp){
    const unsigned char *u = *pp;
    uint32_t cp = *u++;
    if (cp >= 0xF0 && u[0] && u[1] && u[2]){
        cp = ((cp & 0x07u) << 18) | ((u[0] & 0x3Fu) << 12) | ((u[1] & 0x3Fu) << 6) | (u[2] & 0x3Fu);
        u += 3;
    } else if (cp >= 0xE0 && u[0] && u[1]){
        cp = ((cp & 0x0Fu) << 12) | ((u[0] & 0x3Fu) << 6) | (u[1] & 0x3Fu);
        u += 2;
    } else if (cp >= 0xC0 && u[0]){
        cp = ((cp & 0x1Fu) << 6) | (u[0] & 0x3Fu);
        u += 1;
    }
    *pp = u;
    return cp;
}
static int utf8_cols(const char *s){
    int n = 0;
    for (const unsigned char *u = (const unsigned char *)s; *u; u++)
        if ((*u & 0xC0) != 0x80) n++;
    return n;
}
static int draw_text(int x, int y, const char *s, rgb_t c){
    const unsigned char *u = (const unsigned char *)s;
    int col = 0;
    while (*u){ fb_put(x + col, y, utf8_next(&u), c); col++; }
    return col;
}

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */
#define FRAME_TOP    2
#define FRAME_BOTTOM (g_h - 2)
#define FRAME_LEFT   1
#define FRAME_RIGHT  (g_w - 2)
#define IS_IN_FRAME(x,y) ((x) > FRAME_LEFT && (x) < FRAME_RIGHT && (y) > FRAME_TOP && (y) < FRAME_BOTTOM)

static int has_garland(void){ return g_h >= 20 && g_w >= 30; }
/* First row available to scene content (below the fairy-light garland). */
static int content_top(void){ return FRAME_TOP + (has_garland() ? 5 : 1); }

/* ------------------------------------------------------------------ */
/* Particles: firework sparks (gravity + drag)                         */
/* ------------------------------------------------------------------ */
typedef struct {
    float x, y, vx, vy, life, maxlife;
    uint8_t r, g, b, ch, active;
} particle;
static particle P[MAXP];

static void p_spawn(float x, float y, float vx, float vy, float life, rgb_t c, uint8_t ch){
    for (int i = 0; i < MAXP; i++) if (!P[i].active){
        P[i].x = x; P[i].y = y; P[i].vx = vx; P[i].vy = vy;
        P[i].life = 0; P[i].maxlife = life;
        P[i].r = c.r; P[i].g = c.g; P[i].b = c.b; P[i].ch = ch; P[i].active = 1;
        return;
    }
}

typedef enum {
    BURST_PEONY, BURST_WILLOW, BURST_RING, BURST_SNOWFLAKE,
    BURST_STAR, BURST_CROSSETTE, BURST_CHRYS, BURST_PALM, BURST_KINDS
} burst_kind_t;

static void p_burst_pattern(float cx, float cy, burst_kind_t kind){
    static const rgb_t pal[] = { C_RED, C_GREEN, C_GOLD, C_WHITE, C_SILVER, C_ICE, C_BLUE };
    const int npal = (int)(sizeof pal / sizeof pal[0]);
    rgb_t base = pal[rand() % npal];
    rgb_t alt  = pal[rand() % npal];
    switch (kind){
    case BURST_PEONY:
        for (int i = 0; i < 120; i++){
            float a = frand()*2.0f*PI_F, s = frange(3.0f, 9.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.2f, 2.0f), (i & 1) ? base : alt, '*');
        }
        break;
    case BURST_WILLOW:
        for (int i = 0; i < 80; i++){
            float a = frand()*2.0f*PI_F, s = frange(1.0f, 4.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.4f, frange(2.0f, 2.8f), C_GOLD, '.');
        }
        break;
    case BURST_RING:
        for (int i = 0; i < 100; i++){
            float a = (float)i / 100.0f * 2.0f*PI_F;
            p_spawn(cx, cy, cosf(a)*7.0f, sinf(a)*3.5f, 1.4f, base, 'o');
        }
        break;
    case BURST_SNOWFLAKE:
        /* six arms, each with a pair of side branches */
        for (int k = 0; k < 6; k++){
            float a = (float)k * PI_F / 3.0f;
            for (int j = 1; j <= 12; j++){
                float s = (float)j * 0.75f;
                p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, 1.7f, C_SNOW, '*');
                if (j == 6 || j == 9){
                    for (int sd = -1; sd <= 1; sd += 2){
                        float b = a + (float)sd * PI_F / 3.0f;
                        for (int m = 1; m <= 3; m++){
                            float bs = (float)m * 0.7f;
                            p_spawn(cx, cy, cosf(a)*s + cosf(b)*bs, (sinf(a)*s + sinf(b)*bs)*0.5f,
                                    1.6f, C_ICE, '+');
                        }
                    }
                }
            }
        }
        break;
    case BURST_STAR:
        for (int i = 0; i < 160; i++){
            float a = (float)i / 160.0f * 2.0f*PI_F;
            float s = 2.5f + 7.0f * powf(fabsf(cosf(2.5f * a)), 3.0f);
            p_spawn(cx, cy, cosf(a - PI_F/2.0f)*s, sinf(a - PI_F/2.0f)*s*0.5f, 1.5f, C_GOLD, '*');
        }
        break;
    case BURST_CROSSETTE:
        for (int i = 0; i < 8; i++){
            float a = (float)i / 8.0f * 2.0f*PI_F;
            for (int j = 0; j < 12; j++){
                float s = frange(2.0f, 8.0f);
                p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.0f, 1.6f),
                        (j & 1) ? C_RED : C_GREEN, (j & 1) ? '*' : '+');
            }
        }
        break;
    case BURST_CHRYS:
        for (int i = 0; i < 160; i++){
            float a = frand()*2.0f*PI_F, s = frange(2.0f, 11.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(0.8f, 1.6f), base, (i & 3) ? '.' : '*');
        }
        break;
    case BURST_PALM:
    default:
        for (int i = 0; i < 14; i++){
            float a = (float)i / 14.0f * 2.0f*PI_F;
            for (int j = 0; j < 10; j++){
                float s = frange(4.0f, 9.0f);
                p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.4f, 2.2f), C_GREEN, '*');
            }
        }
        break;
    }
    for (int i = 0; i < 12; i++){
        float a = frand()*2.0f*PI_F;
        p_spawn(cx, cy, cosf(a)*frange(0.5f, 2.0f), sinf(a)*frange(0.3f, 1.0f), 0.5f, C_WHITE, '@');
    }
}
static void p_update(float dt){
    for (int i = 0; i < MAXP; i++){
        if (!P[i].active) continue;
        P[i].life += dt;
        if (P[i].life >= P[i].maxlife){ P[i].active = 0; continue; }
        P[i].vy += 9.0f*dt;
        P[i].vx *= (1.0f - 1.2f*dt);
        P[i].vy *= (1.0f - 0.9f*dt);
        P[i].x  += P[i].vx*dt;
        P[i].y  += P[i].vy*dt;
    }
}
static void p_draw(void){
    for (int i = 0; i < MAXP; i++){
        if (!P[i].active) continue;
        float t = P[i].life / P[i].maxlife;
        rgb_t c = { P[i].r, P[i].g, P[i].b };
        if (t > 0.7f) c = scalec(c, 0.5f);
        /* a little twinkle as the spark dies */
        if (t > 0.5f && ((i + g_frames) & 7) == 0) c = C_WHITE;
        fb_put((int)P[i].x, (int)P[i].y, P[i].ch, c);
    }
}

/* ------------------------------------------------------------------ */
/* Drifting sparks: chimney smoke, sleigh dust, rocket trails          */
/* ------------------------------------------------------------------ */
typedef struct {
    float x, y, vx, vy, life, maxlife;
    uint8_t r, g, b, ch, active;
} gspark_t;
static gspark_t G[MAXG];

static void g_spawn(float x, float y, float vx, float vy, float life, rgb_t c, uint8_t ch){
    for (int i = 0; i < MAXG; i++) if (!G[i].active){
        G[i].x = x; G[i].y = y; G[i].vx = vx; G[i].vy = vy;
        G[i].life = 0; G[i].maxlife = life;
        G[i].r = c.r; G[i].g = c.g; G[i].b = c.b; G[i].ch = ch; G[i].active = 1;
        return;
    }
}
static void g_update(float dt){
    for (int i = 0; i < MAXG; i++){
        if (!G[i].active) continue;
        G[i].life += dt;
        if (G[i].life >= G[i].maxlife){ G[i].active = 0; continue; }
        G[i].x += G[i].vx * dt;
        G[i].y += G[i].vy * dt;
    }
}
static void g_draw(void){
    for (int i = 0; i < MAXG; i++){
        if (!G[i].active) continue;
        float fade = 1.0f - G[i].life / G[i].maxlife;
        rgb_t c = { G[i].r, G[i].g, G[i].b };
        int x = (int)G[i].x, y = (int)G[i].y;
        if (!IS_IN_FRAME(x, y)) continue;
        fb_put(x, y, G[i].ch, mixc(c, fb_bg_at(x, y), fade));
    }
}

/* ------------------------------------------------------------------ */
/* Snowfall: three parallax layers; the front layers pile up in drifts */
/* ------------------------------------------------------------------ */
typedef struct {
    float x, y, vy, ph, freq, amp, stop;
    uint8_t layer, active;
} flake_t;
static flake_t F[MAXF];

static void flake_spawn(float x, float y){
    for (int i = 0; i < MAXF; i++) if (!F[i].active){
        flake_t *f = &F[i];
        float r = frand();
        f->layer = (uint8_t)(r < 0.45f ? 0 : (r < 0.80f ? 1 : 2));
        f->x = x; f->y = y;
        f->vy   = f->layer == 0 ? frange(1.2f, 2.2f)
                : f->layer == 1 ? frange(2.4f, 3.6f) : frange(4.0f, 6.0f);
        f->ph   = frand() * 2.0f * PI_F;
        f->freq = frange(0.8f, 2.0f);
        f->amp  = frange(0.3f, 1.2f) * (1.0f + 0.5f * (float)f->layer);
        /* distant flakes melt into the haze before they reach the ground */
        f->stop = f->layer == 0 ? (float)FRAME_BOTTOM - frange(3.0f, 7.0f) : 1e9f;
        f->active = 1;
        return;
    }
}
static int snow_target(float intensity){
    int span = FRAME_RIGHT - FRAME_LEFT - 2;
    int rows = FRAME_BOTTOM - FRAME_TOP - 2;
    if (span < 1 || rows < 1) return 0;
    int t = (int)(intensity * (float)(span * rows) / 22.0f);
    return t > MAXF ? MAXF : t;
}
static void snow_seed(float intensity){
    int target = snow_target(intensity);
    for (int i = 0; i < target; i++)
        flake_spawn(frange((float)FRAME_LEFT + 1, (float)FRAME_RIGHT - 1),
                    frange((float)FRAME_TOP + 1, (float)FRAME_BOTTOM - 3));
}
static void snow_update(float dt, float intensity, float wind){
    int L = FRAME_LEFT + 1, Rr = FRAME_RIGHT - 1, T = FRAME_TOP + 1;
    float span = (float)(Rr - L);
    if (span < 4.0f || FRAME_BOTTOM - T < 4 || !drift) return;

    int target = snow_target(intensity), count = 0;
    for (int i = 0; i < MAXF; i++) count += F[i].active;
    int budget = target / 50 + 1;
    while (count < target && budget-- > 0){
        flake_spawn(frange((float)L, (float)Rr), (float)T - frand());
        count++;
    }
    for (int i = 0; i < MAXF; i++){
        flake_t *f = &F[i];
        if (!f->active) continue;
        f->ph += dt * f->freq;
        f->x  += (wind * (0.45f + 0.35f * (float)f->layer) + sinf(f->ph) * f->amp) * dt;
        f->y  += f->vy * dt;
        if (f->x < (float)L || f->x >= (float)Rr){
            float rel = fmodf(f->x - (float)L, span);
            if (rel < 0.0f) rel += span;
            f->x = (float)L + rel;
        }
        if (f->y >= f->stop){ f->active = 0; continue; }
        int ix = (int)f->x;
        if (ix < 0) ix = 0;
        if (ix >= g_w) ix = g_w - 1;
        float ground = (float)FRAME_BOTTOM - drift[ix];
        if (f->y >= ground){
            if (drift[ix] < drift_base(ix) + 1.5f)
                drift[ix] += f->layer == 2 ? 0.10f : 0.06f;
            f->active = 0;
        }
    }
    /* let the drifts settle into smooth banks */
    for (int x = L + 1; x < Rr - 1; x++){
        float avg = (drift[x-1] + drift[x] + drift[x+1]) / 3.0f;
        drift[x] += (avg - drift[x]) * 0.05f;
    }
}
static void snow_draw(int lmin, int lmax){
    static const rgb_t    col[3] = { {105, 120, 160}, {175, 190, 225}, {245, 250, 255} };
    static const uint32_t gl[3]  = { '.', GLYPH_DOT, '*' };
    for (int i = 0; i < MAXF; i++){
        const flake_t *f = &F[i];
        if (!f->active || f->layer < lmin || f->layer > lmax) continue;
        int x = (int)f->x, y = (int)f->y;
        if (!IS_IN_FRAME(x, y)) continue;
        fb_put(x, y, gl[f->layer], col[f->layer]);
    }
}
/* Snow banks along the bottom, with sub-cell heights via ▁▂▃▄▅▆▇. */
static void draw_drift(void){
    if (!drift) return;
    int yb = FRAME_BOTTOM - 1;
    for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
        float h = drift[x];
        if (h < 0.0f) h = 0.0f;
        int full = (int)h;
        float frac = h - (float)full;
        for (int k = 0; k < full; k++){
            int y = yb - k;
            if (y <= FRAME_TOP) break;
            float t = (float)(k + 1) / (float)full;
            fb_fill(x, y, mixc(C_SNOW, RGB(140, 160, 210), 0.35f + 0.65f * t));
            if (k == full - 1 && hash2(x, full, g_frames / 8) % 61u == 0)
                fb_put(x, y, '*', C_WHITE);           /* glint */
        }
        int p = (int)(frac * 8.0f);
        if (p > 0 && yb - full > FRAME_TOP)
            fb_put(x, yb - full, 0x2580u + (uint32_t)p, C_SNOW);
    }
}

/* ------------------------------------------------------------------ */
/* Mini 5x5 bitmap font (used for big lettering)                       */
/* ------------------------------------------------------------------ */
#define MINI_ROWS 5
#define MINI_COLS 5
typedef char glyph5[MINI_ROWS][MINI_COLS + 1];

static const glyph5 GLYPH_A = {" ### ","#   #","#####","#   #","#   #"};
static const glyph5 GLYPH_B = {"#### ","#   #","#### ","#   #","#### "};
static const glyph5 GLYPH_C = {" ####","#    ","#    ","#    "," ####"};
static const glyph5 GLYPH_D = {"#### ","#   #","#   #","#   #","#### "};
static const glyph5 GLYPH_E = {"#####","#    ","#### ","#    ","#####"};
static const glyph5 GLYPH_F = {"#####","#    ","#### ","#    ","#    "};
static const glyph5 GLYPH_G = {" ####","#    ","#  ##","#   #"," ### "};
static const glyph5 GLYPH_H = {"#   #","#   #","#####","#   #","#   #"};
static const glyph5 GLYPH_I = {" ### ","  #  ","  #  ","  #  "," ### "};
static const glyph5 GLYPH_J = {"  ###","   # ","   # ","#  # "," ##  "};
static const glyph5 GLYPH_K = {"#   #","#  # ","###  ","#  # ","#   #"};
static const glyph5 GLYPH_L = {"#    ","#    ","#    ","#    ","#####"};
static const glyph5 GLYPH_M = {"#   #","## ##","# # #","#   #","#   #"};
static const glyph5 GLYPH_N = {"#   #","##  #","# # #","#  ##","#   #"};
static const glyph5 GLYPH_O = {" ### ","#   #","#   #","#   #"," ### "};
static const glyph5 GLYPH_P = {"#### ","#   #","#### ","#    ","#    "};
static const glyph5 GLYPH_Q = {" ### ","#   #","# # #","#  # "," ## #"};
static const glyph5 GLYPH_R = {"#### ","#   #","#### ","#  # ","#   #"};
static const glyph5 GLYPH_S = {" ####","#    "," ### ","    #","#### "};
static const glyph5 GLYPH_T = {"#####","  #  ","  #  ","  #  ","  #  "};
static const glyph5 GLYPH_U = {"#   #","#   #","#   #","#   #"," ### "};
static const glyph5 GLYPH_V = {"#   #","#   #","#   #"," # # ","  #  "};
static const glyph5 GLYPH_W = {"#   #","#   #","# # #","## ##","#   #"};
static const glyph5 GLYPH_X = {"#   #"," # # ","  #  "," # # ","#   #"};
static const glyph5 GLYPH_Y = {"#   #"," # # ","  #  ","  #  ","  #  "};
static const glyph5 GLYPH_Z = {"#####","   # ","  #  "," #   ","#####"};
static const glyph5 GLYPH_1 = {"  #  "," ##  ","  #  ","  #  "," ### "};
static const glyph5 GLYPH_2 = {" ### ","#   #","  ## "," #   ","#####"};
static const glyph5 GLYPH_3 = {"#### ","    #"," ### ","    #","#### "};
static const glyph5 GLYPH_SP = {"     ","     ","     ","     ","     "};

static const glyph5 *glyph_for(char c){
    switch (c){
    case 'A': return &GLYPH_A; case 'B': return &GLYPH_B; case 'C': return &GLYPH_C;
    case 'D': return &GLYPH_D; case 'E': return &GLYPH_E; case 'F': return &GLYPH_F;
    case 'G': return &GLYPH_G; case 'H': return &GLYPH_H; case 'I': return &GLYPH_I;
    case 'J': return &GLYPH_J; case 'K': return &GLYPH_K; case 'L': return &GLYPH_L;
    case 'M': return &GLYPH_M; case 'N': return &GLYPH_N; case 'O': return &GLYPH_O;
    case 'P': return &GLYPH_P; case 'Q': return &GLYPH_Q; case 'R': return &GLYPH_R;
    case 'S': return &GLYPH_S; case 'T': return &GLYPH_T; case 'U': return &GLYPH_U;
    case 'V': return &GLYPH_V; case 'W': return &GLYPH_W; case 'X': return &GLYPH_X;
    case 'Y': return &GLYPH_Y; case 'Z': return &GLYPH_Z;
    case '1': return &GLYPH_1; case '2': return &GLYPH_2; case '3': return &GLYPH_3;
    default:  return &GLYPH_SP;
    }
}
static int mini_width(const char *s){ return (int)strlen(s) * (MINI_COLS + 1); }

static void draw_big_glyph(int ox, int oy, char ch, int scale, rgb_t col){
    const glyph5 *g = glyph_for(ch);
    for (int r = 0; r < MINI_ROWS; r++)
        for (int c = 0; c < MINI_COLS; c++)
            if ((*g)[r][c] == '#')
                for (int dy = 0; dy < scale; dy++)
                    for (int dx = 0; dx < scale; dx++)
                        fb_put(ox + c*scale + dx, oy + r*scale + dy, GLYPH_BLOCK, col);
}

/* ------------------------------------------------------------------ */
/* Backdrop: sky, vignette, stars, moon                                */
/* ------------------------------------------------------------------ */
static void draw_gradient_sky(rgb_t top, rgb_t bot){
    for (int y = 0; y < g_h; y++){
        float t = (g_h > 1) ? (float)y / (float)(g_h - 1) : 0.0f;
        rgb_t c = mixc(bot, top, t);
        for (int x = 0; x < g_w; x++) fb_bg(x, y, c);
    }
}
static void draw_vignette(void){
    for (int y = 0; y < g_h; y++){
        for (int x = 0; x < g_w; x++){
            float dx = (float)(x - g_w/2) / (float)(g_w/2 ? g_w/2 : 1);
            float dy = (float)(y - g_h/2) / (float)(g_h/2 ? g_h/2 : 1);
            float d  = sqrtf(dx*dx + dy*dy);
            if (d > 0.75f){
                cell *p = &fb[y*g_w + x];
                float k = 1.0f - 0.6f * (d - 0.75f) / 0.75f;
                if (k < 0.4f) k = 0.4f;
                p->bg = scalec(p->bg, k);
                p->fg = scalec(p->fg, k + (1.0f - k) * 0.5f);
            }
        }
    }
}
/* A soft, slowly undulating aurora: a few folded ribbons of green, cyan
 * and violet haze that live in the upper sky. Additive glow keeps it
 * subtle enough to sit behind the scenes without stealing focus. */
static void draw_aurora(double now, float scale){
    int top = content_top() + 1;
    int bot = FRAME_BOTTOM - 2;
    if (bot <= top + 6 || g_w < 24) return;
    bot = top + (bot - top) * 3 / 5;
    float t = (float)now;
    const int bands = 3;
    for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
        float u = (float)(x - FRAME_LEFT) / (float)(FRAME_RIGHT - FRAME_LEFT);
        for (int b = 0; b < bands; b++){
            float sp = 1.0f + (float)b * 0.9f;
            float ph = (float)b * 2.1f;
            /* the ribbon's centre and vertical thickness wander with x + time */
            float yc = (float)top + (float)(bot - top) *
                       (0.34f + 0.20f * sinf(u * 6.0f * sp + t * 0.33f * sp + ph)
                              + 0.09f * sinf(u * 15.0f * sp - t * 0.47f + ph));
            float thick = 1.4f + 0.9f * sinf(u * 11.0f * sp + t * 0.41f + ph);
            if (thick < 0.5f) thick = 0.5f;
            for (int y = top; y < bot; y++){
                float d = fabsf((float)y - yc);
                float a = clamp01(1.0f - d / (thick * 3.2f));
                if (a < 0.03f) continue;
                a *= a;
                /* vertical green -> cyan -> violet ramp */
                float rel = clamp01(((float)y - (yc - thick * 3.0f)) / (thick * 6.0f));
                rgb_t c = rel < 0.5f
                        ? mixc(RGB(40, 235, 150), RGB(70, 205, 255), rel * 2.0f)
                        : mixc(RGB(70, 205, 255), RGB(195, 115, 255), (rel - 0.5f) * 2.0f);
                /* vertical rays + slow shimmer */
                float rays = 0.55f + 0.45f * sinf(u * 70.0f + t * 1.7f + (float)y * 0.7f);
                float k = a * rays * (b == 0 ? 0.20f : 0.13f) * scale;
                fb_glow(x, y, c, k);
            }
        }
    }
}
/* A shooting star every few seconds, scheduled from hashed time slots so it
 * streaks across the sky without any persistent state. */
static void draw_shooting_star(double now){
    const double period = 6.5, life = 1.1;
    double slot = floor(now / period);
    double ph = (now - slot * period) / life;
    if (ph < 0.0 || ph > 1.0 || g_w < 40) return;
    uint32_t h = hash2((int)slot, 91, 3);
    int top = content_top() + 1;
    int band = g_h / 2 - top;
    if (band < 4) return;
    float sx = (float)(FRAME_LEFT + 4 + (int)(h01(h) * (uint32_t)(g_w - 18)));
    float sy = (float)(top + (int)(h01(h >> 10) * (uint32_t)(band - 3)));
    float x = sx + (float)ph * 30.0f;
    float y = sy + (float)ph * 10.0f;
    float fade = sinf((float)ph * PI_F);
    for (int i = 0; i < 12; i++){
        float tk = (float)i / 12.0f;
        int xx = (int)(x - (float)i * 1.4f);
        int yy = (int)(y - (float)i * 0.48f);
        if (!IS_IN_FRAME(xx, yy)) continue;
        uint32_t ch = i == 0 ? '*' : (i < 4 ? '+' : '.');
        fb_put(xx, yy, ch, scalec(mixc(C_WHITE, C_ICE, tk), (1.0f - tk) * fade));
    }
    if (fade > 0.5f && IS_IN_FRAME((int)x, (int)y))
        fb_glow((int)x, (int)y, C_ICE, 0.55f * fade);
}
/* Warm glow and a handful of distant town lights along the horizon. */
static void draw_horizon(double now){
    int yb = FRAME_BOTTOM - 2;
    int top = yb - 5;
    if (top <= FRAME_TOP || g_w < 24) return;
    float t = (float)now;
    for (int y = top; y <= yb; y++){
        float d = (float)(yb - y) / 5.0f;
        float a = (1.0f - d) * (1.0f - d) * 0.10f;
        for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
            float u = (float)(x - FRAME_LEFT) / (float)(FRAME_RIGHT - FRAME_LEFT);
            float k = a * (0.7f + 0.3f * sinf(u * 9.0f + t * 0.7f));
            fb_glow(x, y, RGB(90, 45, 30), k);
        }
    }
    /* tiny warm windows shimmering on the distant horizon */
    int n = (FRAME_RIGHT - FRAME_LEFT) / 9;
    for (int i = 0; i < n; i++){
        uint32_t h = hash2(i, 41, 7);
        int x = FRAME_LEFT + 3 + (int)(h01(h) * (uint32_t)(g_w - 8));
        float on = tui_ease_oscillate(fracf(t * 0.4f + h01(h >> 9)));
        if (on < 0.45f) continue;
        rgb_t c = scalec(mixc(C_GOLD, C_ORANGE, h01(h >> 3)), 0.25f + 0.55f * on);
        fb_put(x, yb, '.', c);
        if (on > 0.85f) fb_glow(x, yb, C_WARM, 0.20f);
    }
}
/* Twinkling stars: each star brightens on its own sine phase, with a
 * sprinkling of ice-blue, gold and lilac stars among the white ones. */
static void draw_stars(double now){
    static const rgb_t starpal[5] = {
        {205, 212, 255}, {150, 200, 255}, {255, 240, 200}, {255, 190, 145}, {215, 180, 255}
    };
    int n = (g_w * g_h) / 100;
    int ytop = content_top();
    int band = g_h / 2 - ytop + FRAME_TOP;
    if (band < 2 || g_w < 6) return;
    for (int i = 0; i < n; i++){
        uint32_t h = (uint32_t)i * 2654435761u;
        int x = FRAME_LEFT + 1 + (int)(h % (uint32_t)(g_w - 4));
        int y = ytop + (int)((h >> 12) % (uint32_t)band);
        float ph = (float)((h >> 5) & 1023) / 1023.0f;
        float tw = tui_ease_oscillate((float)fmod(now * 0.35 + ph, 1.0));
        rgb_t base = starpal[(h >> 23) % 5u];
        rgb_t c = scalec(base, 0.22f + 0.78f * tw);
        fb_put(x, y, tw > 0.92f ? '+' : (tw > 0.7f ? '*' : '.'), c);
        if (tw > 0.9f) fb_glow(x, y, base, 0.22f * tw);
    }
}
/* A crescent moon with a soft halo, craters and a faint outer ring, top right. */
static void draw_moon(void){
    if (g_w < 60 || g_h < 20) return;
    int mx = FRAME_RIGHT - 14, my = FRAME_TOP + 7;
    const float R = 2.6f;
    float g = tui_animator_progress(&a_glow);
    for (int y = my - 9; y <= my + 9; y++){
        for (int x = mx - 17; x <= mx + 17; x++){
            if (!IS_IN_FRAME(x, y)) continue;
            float dx = (float)(x - mx) / 2.0f, dy = (float)(y - my);
            float d = sqrtf(dx*dx + dy*dy);
            if (d < R * 3.1f){
                float k = clamp01(1.0f - d / (R * 3.1f));
                fb_glow(x, y, RGB(110, 125, 180), k * k * (0.28f + 0.08f * g));
                /* a thin atmospheric ring just outside the disc */
                float ring = fabsf(d - R * 1.55f);
                if (ring < 0.45f)
                    fb_glow(x, y, RGB(150, 170, 230), (1.0f - ring / 0.45f) * 0.10f);
            }
            if (d <= R){
                float ex = dx - 1.1f, ey = dy + 0.3f;   /* shadow disc */
                if (sqrtf(ex*ex + ey*ey) > R * 0.92f){
                    rgb_t c = mixc(RGB(255, 250, 215), RGB(215, 210, 165),
                                   clamp01(-dx / R * 0.5f + 0.5f));
                    uint32_t hh = hash2(x, y, 5);
                    if ((hh & 31u) == 0)          /* crater */
                        c = mixc(c, RGB(175, 172, 145), 0.55f);
                    else if ((hh & 63u) == 7)     /* bright highland */
                        c = mixc(c, RGB(255, 255, 238), 0.45f);
                    /* sunlit rim catches a little extra light */
                    if (d > R * 0.80f) c = mixc(c, C_WHITE, 0.18f);
                    fb_fill(x, y, c);
                }
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Chrome: candy-cane frame, title bar, fairy-light garland            */
/* ------------------------------------------------------------------ */
static int cane_shift(void){ return (int)(tui_animator_progress(&a_cane) * 6.0f) % 6; }
static rgb_t cane_col(int x, int y, int sh){
    float g = 0.82f + 0.18f * tui_animator_progress(&a_glow);
    return ((((x + 2*y + sh) / 3) & 1) ? scalec(C_RED, g) : scalec(RGB(240, 240, 240), g));
}
static void draw_frame(void){
    int sh = cane_shift();
    for (int x = FRAME_LEFT; x <= FRAME_RIGHT; x++){
        fb_put(x, FRAME_TOP,    0x2501u, cane_col(x, FRAME_TOP, sh));     /* ━ */
        fb_put(x, FRAME_BOTTOM, 0x2501u, cane_col(x, FRAME_BOTTOM, sh));
    }
    for (int y = FRAME_TOP; y <= FRAME_BOTTOM; y++){
        fb_put(FRAME_LEFT,  y, 0x2503u, cane_col(FRAME_LEFT, y, sh));     /* ┃ */
        fb_put(FRAME_RIGHT, y, 0x2503u, cane_col(FRAME_RIGHT, y, sh));
    }
    fb_put(FRAME_LEFT,  FRAME_TOP,    0x250Fu, cane_col(FRAME_LEFT,  FRAME_TOP, sh));    /* ┏ */
    fb_put(FRAME_RIGHT, FRAME_TOP,    0x2513u, cane_col(FRAME_RIGHT, FRAME_TOP, sh));    /* ┓ */
    fb_put(FRAME_LEFT,  FRAME_BOTTOM, 0x2517u, cane_col(FRAME_LEFT,  FRAME_BOTTOM, sh)); /* ┗ */
    fb_put(FRAME_RIGHT, FRAME_BOTTOM, 0x251Bu, cane_col(FRAME_RIGHT, FRAME_BOTTOM, sh)); /* ┛ */
}
static void draw_title_bar(double now, double total){
    if (g_h < 4) return;
    char timebuf[80];
    int secs = (int)now, tsecs = (int)total;
    snprintf(timebuf, sizeof timebuf, " MERRY CHRISTMAS  %02d:%02d / %02d:%02d%s ",
             secs/60, secs%60, tsecs/60, tsecs%60, g_paused ? "  [PAUSED]" : "");
    int tw = (int)strlen(timebuf);
    /* typewriter reveal on start-up, eased by a one-shot animator */
    int shown = (int)(tui_ease_map(tui_ease_cubic_out,
                                   tui_animator_progress(&a_intro)) * (float)tw + 0.5f);
    int tx = (g_w - tw) / 2;
    if (tx < FRAME_LEFT + 2) tx = FRAME_LEFT + 2;
    for (int i = 0; i < shown && tx + i < FRAME_RIGHT; i++){
        rgb_t c = (i < 17) ? ((i & 1) ? C_GREEN : C_RED) : C_GOLD;
        if (timebuf[i] == ' ') c = C_GOLD;
        fb_put(tx + i, FRAME_TOP, (uint8_t)timebuf[i], mixc(c, C_WHITE, 0.85f));
        fb_bg(tx + i, FRAME_TOP, RGB(24, 10, 16));
    }

    /* progress bar on the bottom edge, filled with scrolling cane stripes */
    int inner = FRAME_RIGHT - FRAME_LEFT - 3;
    if (inner < 8) return;
    float prog = clamp01((float)(now / total));
    float fill = prog * (float)inner;
    int filled = (int)fill;
    int sh = cane_shift();
    static const uint32_t partial[8] = {
        ' ', 0x258Fu, 0x258Eu, 0x258Du, 0x258Cu, 0x258Bu, 0x258Au, 0x2589u
    };
    for (int i = 0; i < inner; i++){
        int x = FRAME_LEFT + 2 + i;
        rgb_t stripe = (((i + sh) / 3) & 1) ? C_RED : RGB(240, 240, 240);
        if (i < filled){
            fb_put(x, FRAME_BOTTOM, GLYPH_BLOCK, stripe);
        } else if (i == filled){
            int sub = (int)((fill - (float)filled) * 8.0f);
            fb_put(x, FRAME_BOTTOM, sub ? partial[sub] : 0x2501u, sub ? stripe : RGB(70, 40, 45));
        } else {
            fb_put(x, FRAME_BOTTOM, 0x2501u, RGB(70, 40, 45));
        }
    }
    char progbuf[8];
    snprintf(progbuf, sizeof progbuf, " %d%% ", (int)(prog*100.0f));
    int pw = (int)strlen(progbuf);
    int px = (g_w - pw) / 2;
    for (int i = 0; i < pw; i++){
        fb_put(px + i, FRAME_BOTTOM, (uint8_t)progbuf[i], C_WHITE);
        fb_bg(px + i, FRAME_BOTTOM, RGB(20, 60, 30));
    }
}
/* A drooping string of bulbs under the top edge; a chase animator runs
 * a wave of brightness along it. */
static void draw_garland(void){
    if (!has_garland()) return;
    static const rgb_t pal[5] = { C_RED, C_GREEN, C_GOLD, C_BLUE, C_PURPLE };
    const int seg = 16;
    int L = FRAME_LEFT + 1, R = FRAME_RIGHT - 1, y0 = FRAME_TOP + 1;
    float chase = tui_animator_progress(&a_chase);
    #define SAG_Y(lx) (y0 + (int)(2.2f * 4.0f * ((float)((lx) % seg) / (float)seg) \
                        * (1.0f - (float)((lx) % seg) / (float)seg) + 0.5f))
    for (int x = L; x <= R; x++){
        int lx = x - L;
        int y  = SAG_Y(lx);
        int yr = SAG_Y(lx + 1);
        int yl = lx > 0 ? SAG_Y(lx - 1) : y;
        uint32_t ch = (yr > y) ? '\\' : (yl > y) ? '/' : '-';
        if (lx % seg == 0){
            fb_put(x, y, '*', C_GOLD);           /* hook */
        } else {
            fb_put(x, y, ch, RGB(40, 110, 55));
        }
        if (lx % 4 == 2){
            int b = lx / 4;
            float on = 0.2f + 0.8f * tui_ease_oscillate(fracf(chase * 2.0f - (float)b * 0.125f));
            if ((hash2(b, 3, g_frames / 6) & 31u) == 0) on = 1.0f;   /* random sparkle */
            rgb_t c = scalec(pal[b % 5], 0.3f + 0.7f * on);
            fb_put(x, y + 1, on > 0.8f ? 'O' : 'o', c);
            fb_glow(x, y + 1, pal[b % 5], on * 0.45f);
            fb_glow(x - 1, y + 1, pal[b % 5], on * 0.18f);
            fb_glow(x + 1, y + 1, pal[b % 5], on * 0.18f);
        }
    }
    #undef SAG_Y
}

/* ------------------------------------------------------------------ */
/* Santa's sleigh                                                      */
/* ------------------------------------------------------------------ */
static const char *SLEIGH_ART[2] = {
    "  ,@,          Y   Y   Y",
    "\\_[##]_/~~~~~~(o)~(o)~(o)*",
};
static rgb_t sleigh_color(int r, int c, char ch, float gl){
    if (r == 0){
        if (ch == '@') return C_PEACH;
        if (ch == 'Y') return RGB(190, 150, 100);
        return C_RED;
    }
    if (c <= 7){
        if (ch == '[' || ch == ']') return C_GOLD;
        if (ch == '#') return C_GREEN;
        return C_RED;
    }
    if (ch == '~') return RGB(200, 170, 80);
    if (ch == '*') return scalec(RGB(255, 60, 60), 0.7f + 0.3f * gl);
    if (ch == 'o') return RGB(110, 70, 35);
    return RGB(160, 105, 55);
}
/* p in (0,1) is the position along SLEIGH_KF. */
static void draw_sleigh(float p){
    if (p <= 0.0f || p >= 1.0f || g_h < 16) return;
    float fx = tui_keyframe_sample(SLEIGH_KF, N_SLEIGH_KF, p, 0);
    float fy = tui_keyframe_sample(SLEIGH_KF, N_SLEIGH_KF, p, 1);
    float bob = tui_ease_oscillate(fracf(p * 8.0f));
    int x = (int)(fx * (float)g_w);
    int y = (int)(fy * (float)g_h + bob * 1.2f);
    if (y < content_top()) y = content_top();
    if (y + 2 >= FRAME_BOTTOM - 3) return;
    int gallop = tui_animator_progress(&a_gallop) > 0.5f;
    float gl = tui_animator_progress(&a_glow);

    for (int r = 0; r < 2; r++){
        const char *row = SLEIGH_ART[r];
        for (int c = 0; row[c]; c++){
            char ch = row[c];
            if (ch == ' ') continue;
            int xx = x + c, yy = y + r;
            if (!IS_IN_FRAME(xx, yy)) continue;
            fb_put(xx, yy, (uint32_t)(unsigned char)ch, sleigh_color(r, c, ch, gl));
            if (ch == '*'){            /* Rudolph's nose */
                for (int d = -2; d <= 2; d++)
                    if (IS_IN_FRAME(xx + d, yy))
                        fb_glow(xx + d, yy, RGB(150, 20, 20), (0.25f + 0.25f * gl) * (1.0f - (float)abs(d) / 3.0f));
            }
        }
    }
    /* runner + galloping legs */
    for (int c = 1; c <= 6; c++)
        if (IS_IN_FRAME(x + c, y + 2))
            fb_put(x + c, y + 2, (c == 1 || c == 6) ? '\'' : '-', C_GOLD);
    for (int k = 0; k < 3; k++){
        int c = 14 + 4 * k;
        if (IS_IN_FRAME(x + c, y + 2))
            fb_put(x + c,     y + 2, gallop ? '/' : '\\', RGB(150, 95, 50));
        if (IS_IN_FRAME(x + c + 2, y + 2))
            fb_put(x + c + 2, y + 2, gallop ? '\\' : '/', RGB(150, 95, 50));
    }
    /* magic dust trailing from the sleigh */
    if (!g_paused && frand() < 0.8f)
        g_spawn((float)x - 1.0f + frange(-0.5f, 0.5f), (float)y + 1.0f + frange(-0.5f, 0.8f),
                frange(-3.0f, -1.0f), frange(0.2f, 1.0f), frange(0.5f, 1.1f),
                frand() < 0.5f ? C_GOLD : C_WHITE, frand() < 0.5f ? '*' : '.');
}

/* ------------------------------------------------------------------ */
/* Scene: kaleidoscopic snowflakes (six-fold mirrored symmetry)        */
/* ------------------------------------------------------------------ */
typedef struct {
    int   nb;                   /* side branches per arm                  */
    float b0, bstep;            /* first branch position / spacing (×R)   */
    float blen, bshrink;        /* branch length and per-branch shrink    */
    float ang;                  /* branch angle in degrees                */
    float plate;                /* filled hexagonal plate radius (×R)     */
    float ring1, ring2;         /* hexagonal ring radii (×R, 0 = none)    */
    float spin;                 /* rotation speed (rad/s)                 */
} flake_spec_t;

static const flake_spec_t FLAKES[NUM_FLAKES] = {
    { 3, 0.30f, 0.22f, 0.34f, 0.08f, 60.0f, 0.00f, 0.00f, 0.00f,  0.15f },  /* stellar dendrite */
    { 2, 0.48f, 0.24f, 0.22f, 0.04f, 60.0f, 0.28f, 0.50f, 0.00f, -0.10f },  /* sectored plate   */
    { 6, 0.16f, 0.12f, 0.24f, 0.03f, 50.0f, 0.00f, 0.00f, 0.00f,  0.20f },  /* fern             */
    { 1, 0.62f, 0.00f, 0.26f, 0.00f, 60.0f, 0.12f, 0.32f, 0.82f, -0.18f },  /* hex rings        */
    { 2, 0.50f, 0.22f, 0.32f, 0.10f, 30.0f, 0.00f, 0.00f, 0.00f,  0.60f },  /* spinning star    */
    { 4, 0.25f, 0.17f, 0.20f, 0.02f, 90.0f, 0.18f, 0.92f, 0.00f, -0.25f },  /* crystal          */
};

static void draw_snowflake(int variant, double el, double now){
    if (variant < 0) variant = 0;
    if (variant >= NUM_FLAKES) variant = NUM_FLAKES - 1;
    const flake_spec_t *s = &FLAKES[variant];
    int top = content_top();
    int cx = g_w / 2, cy = (top + FRAME_BOTTOM - 2) / 2;
    float R = (float)(FRAME_BOTTOM - 2 - top) / 2.0f - 0.5f;   /* in rows */
    float Rw = (float)(FRAME_RIGHT - FRAME_LEFT) / 4.0f - 1.0f;   /* cols/2  */
    if (R > Rw) R = Rw;
    if (R < 3.0f) R = 3.0f;
    float grow = tui_ease_map(tui_ease_back_out, (float)(el / 1.6));
    float lim  = R * grow;
    float rot  = s->spin * (float)now;
    float ca = cosf(s->ang * PI_F / 180.0f), sa = sinf(s->ang * PI_F / 180.0f);
    float wave = fmodf((float)now * 0.7f, 1.4f);
    const float c30 = cosf(PI_F / 6.0f);

    for (int y = top; y < FRAME_BOTTOM - 1; y++){
        for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
            float dx = (float)(x - cx) / 2.0f, dy = (float)(y - cy);
            float r = sqrtf(dx*dx + dy*dy);
            if (r > lim * 1.2f + 0.5f) continue;
            float rn = r / R;
            /* soft icy aura */
            float ak = 1.0f - r / (lim * 1.2f + 0.5f);
            fb_glow(x, y, RGB(40, 70, 130), ak * ak * 0.35f);
            if (r > lim + 0.5f) continue;

            /* fold the angle into one 30° wedge */
            float a = atan2f(dy, dx) + rot;
            float a6 = fmodf(a, PI_F / 3.0f);
            if (a6 < 0.0f) a6 += PI_F / 3.0f;
            if (a6 > PI_F / 6.0f) a6 = PI_F / 3.0f - a6;
            float px = r * cosf(a6), py = r * sinf(a6);

            int hit = 0;          /* 1 arm, 2 branch, 3 ring, 4 plate */
            if (py < 0.45f) hit = 1;
            for (int b = 0; !hit && b < s->nb; b++){
                float bp = (s->b0 + s->bstep * (float)b) * R;
                float bl = (s->blen - s->bshrink * (float)b) * R;
                float qx = px - bp, qy = py;
                float t = qx * ca + qy * sa;
                float d = fabsf(-qx * sa + qy * ca);
                if (t > 0.0f && t < bl && d < 0.45f) hit = 2;
            }
            float hexn = r * cosf(PI_F / 6.0f - a6) / c30;
            if (!hit && s->ring1 > 0.0f && fabsf(hexn - s->ring1 * R) < 0.45f) hit = 3;
            if (!hit && s->ring2 > 0.0f && fabsf(hexn - s->ring2 * R) < 0.45f) hit = 3;
            if (!hit && s->plate > 0.0f && hexn < s->plate * R) hit = 4;
            if (!hit) continue;

            uint32_t ch; rgb_t c;
            switch (hit){
            case 1:  ch = '*'; c = mixc(C_ICE, C_WHITE, rn);            break;
            case 2:  ch = '*'; c = mixc(C_FROST, C_SNOW, rn);           break;
            case 3:  ch = 'o'; c = C_ICE;                               break;
            default: ch = '.'; c = RGB(120, 170, 240);                  break;
            }
            if (fabsf(rn - wave) < 0.07f){ c = C_WHITE; fb_glow(x, y, C_ICE, 0.35f); }
            if ((hash2(x, y, g_frames / 5) & 127u) == 0){ ch = '+'; c = C_WHITE; }
            if (r < 0.8f){ ch = '*'; c = C_WHITE; }
            fb_put(x, y, ch, c);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Scene: snowy village (houses bounce in, windows light up one by one) */
/* ------------------------------------------------------------------ */
static void draw_pine(int cx, int base, int h, float k){
    for (int r = 0; r < h; r++){
        int y = base - h + r;
        for (int dx = -r; dx <= r; dx++){
            int edge = (abs(dx) == r);
            rgb_t c = (edge && (r & 1) == 0) ? C_SNOW : mixc(RGB(40, 150, 70), C_PINE, (float)(r & 1));
            fb_put(cx + dx, y, edge && (r & 1) == 0 ? '*' : '^', scalec(c, k));
        }
    }
    fb_put(cx, base, '|', scalec(C_BROWN, k));
}
static void draw_village(double el, double now){
    int L = FRAME_LEFT + 2, R = FRAME_RIGHT - 2;
    int span = R - L;
    int base = FRAME_BOTTOM - 2;
    int top_lim = content_top();
    if (span < 24 || base - top_lim < 8) return;
    int n = span / 20;
    if (n < 2) n = 2;
    if (n > 7) n = 7;
    int cellw = span / n;
    static const rgb_t walls[3] = { {120, 48, 42}, {72, 56, 98}, {44, 82, 66} };

    for (int i = 0; i < n; i++){
        int hw = 11 + (i * 7) % 5;
        if (hw > cellw - 2) hw = cellw - 2;
        if (hw < 7) continue;
        int wh = 4 + (i * 5) % 3;
        int rh = (hw + 2) / 4;
        if (wh + rh + 2 > base - top_lim){
            wh = base - top_lim - rh - 2;
            if (wh < 3) continue;
        }
        int x0 = L + i * cellw + (cellw - hw) / 2;

        float t = (float)((el - 0.2 - (double)i * 0.22) / 0.9);
        if (t <= 0.0f) continue;
        float e = tui_ease_map(tui_ease_bounce_out, t);
        float a = clamp01(t * 2.5f);
        int b   = base - (int)((1.0f - e) * 6.0f);
        int top = b - wh + 1;
        rgb_t wall = walls[i % 3];

        /* walls with faint siding */
        for (int y = top; y <= b; y++)
            for (int x = x0; x < x0 + hw; x++)
                fb_fill(x, y, scalec(wall, a * (((y - top) & 1) ? 0.88f : 1.0f)));
        /* icicles under the eaves */
        for (int x = x0; x < x0 + hw; x++)
            if (((x + i) & 1) == 0) fb_put(x, top, '\'', scalec(C_ICE, a));

        /* door with a wreath */
        int dxd = x0 + hw / 2 - 1;
        for (int y = b - 1; y <= b; y++){
            fb_fill(dxd, y, scalec(RGB(60, 32, 18), a));
            fb_fill(dxd + 1, y, scalec(RGB(60, 32, 18), a));
        }
        fb_put(dxd, b - 1, 'O', scalec(C_GREEN, a));
        fb_put(dxd + 1, b, '.', scalec(C_GOLD, a));

        /* windows: each one switches on in turn, then flickers warmly */
        int w = 0;
        for (int wy = top + 1; wy < b - 1 || (wy == top + 1); wy += 2){
            for (int wx = x0 + 1; wx + 1 < x0 + hw - 1; wx += 4){
                if (wy >= b - 1 && wx + 1 >= dxd && wx <= dxd + 1) continue;
                double lt = 1.0 + (double)i * 0.35 + (double)w * 0.2;
                float on = tui_ease_map(tui_ease_quad_out, (float)((el - lt) / 0.4));
                float fl = 0.85f + 0.15f * tui_ease_oscillate(
                    fracf((float)now * 0.6f + h01(hash2(i, w, 7))));
                rgb_t glass = mixc(scalec(C_WARM, fl), RGB(25, 25, 45), on);
                fb_fill(wx,     wy, scalec(glass, a));
                fb_fill(wx + 1, wy, scalec(glass, a));
                if (on > 0.5f) fb_put(wx, wy, '+', scalec(RGB(150, 90, 40), a));
                w++;
            }
            if (wy + 2 >= b - 1) break;
        }

        /* snow-covered roof */
        for (int k = 0; ; k++){
            int y  = top - 1 - k;
            int xl = x0 - 1 + 2 * k, xr = x0 + hw - 2 * k;
            if (xr - xl < 1 || y <= top_lim - 1) break;
            for (int x = xl + 1; x < xr; x++)
                fb_fill(x, y, scalec(k == 0 ? RGB(200, 212, 235) : C_SNOW, a));
            fb_put(xl, y, '/',  scalec(C_SNOW, a));
            fb_put(xr, y, '\\', scalec(C_SNOW, a));
        }

        /* chimney + smoke */
        int xc = x0 + hw - 4;
        int ytop = top - rh - 1;
        if (ytop > top_lim){
            for (int y = ytop; y <= top - 2; y++){
                fb_fill(xc,     y, scalec(y == ytop ? C_SNOW : RGB(120, 45, 35), a));
                fb_fill(xc + 1, y, scalec(y == ytop ? C_SNOW : RGB(105, 38, 30), a));
            }
            if (!g_paused && e > 0.95f && frand() < 0.3f){
                static const uint8_t puff[3] = { 'o', '.', '~' };
                g_spawn((float)xc + 0.5f + frange(-0.3f, 0.3f), (float)ytop - 1.0f,
                        g_wind * 0.5f + frange(-0.3f, 0.3f), -frange(0.8f, 1.6f),
                        frange(1.6f, 2.8f), RGB(165, 165, 180), puff[rand() % 3]);
            }
        }

        /* pines between houses */
        if (i < n - 1 && cellw - hw >= 8)
            draw_pine(L + (i + 1) * cellw, base, 3 + (i & 1), a);
    }
}

/* ------------------------------------------------------------------ */
/* Scene: the Christmas tree grows, is trimmed and gets its star       */
/* ------------------------------------------------------------------ */
static void draw_tree(double el, double now){
    static const rgb_t pal[5] = { C_RED, C_GOLD, C_BLUE, C_SILVER, C_PURPLE };
    int base = FRAME_BOTTOM - 2;
    int cx = g_w / 2;
    int top_lim = content_top() + 2;
    int H = base - 2 - top_lim;
    if (H > 24) H = 24;
    H -= H % 3;
    if (H < 6) return;
    int tier_h = H / 3;
    int trunk_top = base - 1;

    float grow = tui_ease_map(tui_ease_back_out, (float)(el / 2.4));
    if (grow <= 0.02f) return;
    if (grow > 1.05f) grow = 1.05f;
    int Hs = (int)(grow * (float)H + 0.5f);
    if (Hs < 1) Hs = 1;
    int ytop = trunk_top - Hs;
    float wscale = grow < 1.0f ? grow : 1.0f;
    int trimmed = grow >= 0.98f && el > 2.4;

    /* trunk */
    int tw = grow > 0.3f ? 2 : 1;
    for (int y = trunk_top; y <= base; y++)
        for (int dx = -tw; dx <= tw; dx++){
            fb_fill(cx + dx, y, RGB(95, 58, 28));
            if (dx == -1 || dx == 1) fb_put(cx + dx, y, '|', RGB(65, 38, 16));
        }

    /* glow behind the tree once lit */
    if (el > 4.8){
        float k = clamp01((float)(el - 4.8) / 1.0f) * (0.6f + 0.4f * tui_animator_progress(&a_glow));
        int hwmax = 1 + 6 + 2 * (tier_h - 1);
        for (int y = ytop - 2; y <= base; y++)
            for (int x = cx - hwmax - 6; x <= cx + hwmax + 6; x++){
                if (!IS_IN_FRAME(x, y)) continue;
                float ddx = (float)(x - cx) / (float)(hwmax + 6);
                float ddy = (float)(y - (ytop + base) / 2) / (float)(Hs / 2 + 3);
                float d = sqrtf(ddx*ddx + ddy*ddy);
                if (d < 1.0f) fb_glow(x, y, RGB(70, 50, 20), (1.0f - d) * (1.0f - d) * 0.45f * k);
            }
    }

    for (int dr = 0; dr < Hs; dr++){
        int r = (int)((float)dr * (float)H / (float)Hs);
        if (r >= H) r = H - 1;
        int tier = r / tier_h, q = r - tier * tier_h;
        int hwmax = 1 + tier * 3 + (tier_h - 1) * 2;
        int hw = (int)((1.0f + (float)tier * 3.0f + (float)q * 2.0f) * wscale + 0.5f);
        int y = ytop + dr;
        for (int dx = -hw; dx <= hw; dx++){
            int x = cx + dx;
            uint32_t h = hash2(dx, r, 99);
            float sh = h01(h);
            float side = (float)abs(dx) / (float)(hw + 1);
            rgb_t c = mixc(RGB(55, 175, 85), C_PINE, clamp01(side * 0.7f + sh * 0.3f));
            uint32_t ch = (h & 3u) ? '^' : (dx < 0 ? '/' : '\\');
            if (q == tier_h - 1 && (abs(dx) >= hw - 1 || h % 5u == 0)){ ch = '~'; c = C_SNOW; }
            fb_put(x, y, ch, c);
            fb_bg(x, y, scalec(C_PINE, 0.35f));

            if (!trimmed) continue;
            /* tinsel drapes, revealed left to right */
            int qt = (tier_h * 2) / 3 - (int)((float)(dx * dx) / (float)(hwmax * hwmax) * (float)(tier_h / 2));
            int reveal = (int)((el - 2.6) * 30.0);
            if (q == qt && dx + hwmax < reveal && abs(dx) < hw){
                fb_put(x, y, '~', mixc(C_WHITE, C_GOLD, tui_ease_oscillate(fracf((float)now * 0.8f + (float)dx * 0.05f)) * 0.5f));
                continue;
            }
            /* ornaments pop in */
            if (h % 13u == 0 && abs(dx) < hw){
                double tp = 3.2 + (double)h01(h >> 3) * 2.0;
                if (el > tp){
                    rgb_t oc = pal[(h >> 7) % 5u];
                    if (el < tp + 0.15){ fb_put(x, y, 'O', C_WHITE); fb_glow(x, y, C_WHITE, 0.4f); }
                    else fb_put(x, y, 'o', oc);
                }
                continue;
            }
            /* twinkling lights */
            if (h % 9u == 4 && el > 4.8){
                float on = tui_ease_oscillate(fracf((float)now * 0.9f + h01(h >> 5)));
                rgb_t lc = scalec(pal[(h >> 9) % 5u], 0.35f + 0.65f * on);
                fb_put(x, y, on > 0.6f ? '*' : '.', lc);
                fb_glow(x, y, lc, on * 0.4f);
            }
        }
    }

    /* the star on top pops in with an elastic overshoot */
    if (trimmed){
        float pop = tui_ease_map(tui_ease_elastic_out, (float)((el - 2.4) / 0.9));
        int sy = ytop - 1;
        float gl = tui_animator_progress(&a_glow);
        rgb_t sc = mixc(C_WHITE, C_GOLD, gl * 0.5f);
        for (int dy = -2; dy <= 2; dy++)
            for (int dx = -7; dx <= 7; dx++){
                float d = sqrtf((float)(dx*dx) / 4.0f + (float)(dy*dy));
                float k = clamp01(1.0f - d / 3.2f) * clamp01(pop) * (0.35f + 0.25f * gl);
                if (IS_IN_FRAME(cx + dx, sy + dy)) fb_glow(cx + dx, sy + dy, RGB(130, 100, 25), k);
            }
        int len = (int)(pop * 2.0f + 0.5f);
        for (int k = 1; k <= len * 2; k++){
            rgb_t rc = scalec(sc, 1.0f - (float)k / (float)(len * 2 + 1));
            fb_put(cx - k, sy, '-', rc);
            fb_put(cx + k, sy, '-', rc);
        }
        if (len >= 1){
            fb_put(cx, sy - 1, '|', sc);
            if (gl > 0.5f){
                fb_put(cx - 1, sy - 1, '\\', scalec(sc, 0.7f));
                fb_put(cx + 1, sy - 1, '/',  scalec(sc, 0.7f));
            }
        }
        fb_put(cx, sy, '*', sc);
    }

    /* presents tumble down under the tree */
    static const struct { int dx, w, h; rgb_t box, rib; } GIFTS[] = {
        { -17, 6, 3, C_RED,    C_GOLD   },
        {  -9, 5, 2, C_BLUE,   C_SILVER },
        {   8, 5, 3, C_GREEN,  C_RED    },
        {  15, 6, 2, C_PURPLE, C_GOLD   },
        {  21, 4, 2, C_GOLD,   C_RED    },
    };
    for (int i = 0; i < (int)(sizeof GIFTS / sizeof GIFTS[0]); i++){
        float t = (float)((el - 5.6 - (double)i * 0.35) / 0.8);
        if (t <= 0.0f) continue;
        float e = tui_ease_map(tui_ease_bounce_out, t);
        int gt = base - GIFTS[i].h + 1;
        int yt = gt - (int)((1.0f - e) * (float)(gt - content_top()));
        int x0 = cx + GIFTS[i].dx - GIFTS[i].w / 2;
        int mid = x0 + GIFTS[i].w / 2;
        if (x0 <= FRAME_LEFT || x0 + GIFTS[i].w >= FRAME_RIGHT) continue;
        for (int y = yt; y < yt + GIFTS[i].h; y++)
            for (int x = x0; x < x0 + GIFTS[i].w; x++)
                fb_fill(x, y, (x == mid || (GIFTS[i].h >= 3 && y == yt + 1)) ? GIFTS[i].rib : GIFTS[i].box);
        fb_put(mid - 1, yt - 1, '\\', GIFTS[i].rib);
        fb_put(mid,     yt - 1, 'o',  GIFTS[i].rib);
        fb_put(mid + 1, yt - 1, '/',  GIFTS[i].rib);
    }
}

/* ------------------------------------------------------------------ */
/* Scene: building a snowman                                           */
/* ------------------------------------------------------------------ */
static void draw_ball(float cx, float cy, float r){
    int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    int x0 = (int)floorf(cx - 2.0f * r) - 1, x1 = (int)ceilf(cx + 2.0f * r) + 1;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++){
            float dx = ((float)x - cx) / 2.0f, dy = (float)y - cy;
            if (dx*dx + dy*dy > r*r) continue;
            if (!IS_IN_FRAME(x, y)) continue;
            float l = clamp01((-dx - dy) / (r * 1.6f) * 0.5f + 0.5f);   /* lit from top-left */
            fb_fill(x, y, mixc(C_WHITE, RGB(145, 165, 210), l));
        }
}
static void draw_snowman(double el, double now){
    int base = FRAME_BOTTOM - 2;
    int top = content_top();
    float avail = (float)(base - top - 3);
    float r1 = avail / 4.6f;
    if (r1 > 7.0f) r1 = 7.0f;
    if (r1 < 2.0f) return;
    float r2 = r1 * 0.72f, r3 = r1 * 0.5f;
    if (r3 < 1.4f) r3 = 1.4f;
    float cx = (float)(g_w / 2);
    float cy[3], rr[3] = { r1, r2, r3 };
    cy[0] = (float)base - r1 + 0.3f;
    cy[1] = cy[0] - r1 - r2 + 0.8f;
    cy[2] = cy[1] - r2 - r3 + 0.6f;

    /* the three snowballs drop in turn and bounce into place */
    for (int i = 0; i < 3; i++){
        float t = (float)((el - 0.3 - (double)i * 0.8) / 0.9);
        if (t <= 0.0f) continue;
        float e = tui_ease_map(tui_ease_bounce_out, t);
        float start = (float)top - 2.0f * rr[i];
        draw_ball(cx, start + (cy[i] - start) * e, rr[i]);
    }
    int icx = (int)cx;
    rgb_t coal = RGB(25, 25, 35);

    /* face: eyes blink now and then, carrot nose, little smile */
    if (el > 3.0){
        int ey = (int)roundf(cy[2] - r3 * 0.3f);
        int eo = (int)roundf(r3 * 0.8f);
        int blink = fmod(now, 3.2) < 0.12;
        fb_put(icx - eo, ey, blink ? '-' : 'o', coal);
        fb_put(icx + eo, ey, blink ? '-' : 'o', coal);
        int ny = (int)roundf(cy[2]);
        if (ny == ey) ny++;
        fb_put(icx,     ny, '=', C_ORANGE);
        fb_put(icx + 1, ny, '>', C_ORANGE);
        int my = (int)roundf(cy[2] + r3 * 0.6f);
        if (my > ny){
            fb_put(icx - 1, my, '\\', coal);
            fb_put(icx,     my, '_',  coal);
            fb_put(icx + 1, my, '/',  coal);
        }
        /* coal buttons */
        for (int k = -1; k <= 1; k++){
            int by = (int)roundf(cy[1] + (float)k * r2 * 0.5f);
            fb_put(icx, by, '*', coal);
        }
    }
    /* scarf with a fluttering tail */
    if (el > 3.4){
        int sy = (int)roundf(cy[2] + r3);
        int sw = (int)roundf(r3 * 2.0f);
        for (int x = icx - sw; x <= icx + sw; x++)
            fb_fill(x, sy, (((x + 100) / 2) & 1) ? C_RED : RGB(240, 240, 240));
        int tx = icx + sw / 2 + (int)roundf(sinf((float)now * 4.0f));
        fb_fill(tx, sy + 1, C_RED);
        fb_fill(tx + (int)roundf(sinf((float)now * 4.0f + 1.0f)), sy + 2, RGB(240, 240, 240));
    }
    /* stick arms; the right one waves */
    if (el > 3.8){
        int len = (int)((r2 + 1.0f) * tui_ease_map(tui_ease_cubic_out, (float)((el - 3.8) / 0.6)) + 0.5f);
        int sy = (int)roundf(cy[1] - r2 * 0.3f);
        int lx = (int)roundf(cx - 2.0f * r2) - 1;
        int rx = (int)roundf(cx + 2.0f * r2) + 1;
        rgb_t stick = RGB(110, 70, 35);
        int up = tui_ease_oscillate(fracf((float)now * 1.2f)) > 0.5f;
        for (int k = 0; k < len; k++){
            fb_put(lx - k, sy - k, '\\', stick);
            if (up) fb_put(rx + k, sy - k, '/', stick);
            else    fb_put(rx + k, sy - (k > len / 2 ? 1 : 0), k == len - 1 ? '/' : '_', stick);
        }
    }
    /* top hat drops last */
    if (el > 4.4){
        float e = tui_ease_map(tui_ease_bounce_out, (float)((el - 4.4) / 0.7));
        int by = (int)roundf(cy[2] - r3);
        int yo = (int)((1.0f - e) * (float)(by - top));
        by -= yo;
        int bw = (int)roundf(r3 * 2.0f) + 1;
        int cw = (int)roundf(r3 * 1.3f);
        int chh = r3 > 2.0f ? 3 : 2;
        rgb_t hat = RGB(25, 25, 32);
        for (int x = icx - bw; x <= icx + bw; x++) fb_fill(x, by, hat);
        for (int y = by - chh; y < by; y++)
            for (int x = icx - cw; x <= icx + cw; x++)
                fb_fill(x, y, y == by - 1 ? C_CRIMSON : hat);
        fb_put(icx + cw - 1, by - 1, '%', C_GREEN);       /* holly sprig */
        fb_put(icx + cw,     by - 1, '.', C_RED);
    }
    /* speech bubble */
    if (el > 5.5){
        const char *msg = " Let it snow! ";
        int L = (int)strlen(msg);
        int shown = (int)((el - 5.5) * 18.0);
        if (shown > L) shown = L;
        int bx = (int)roundf(cx + r3 * 2.0f) + 4;
        int byy = (int)roundf(cy[2] - r3) - 1;
        if (bx + L < FRAME_RIGHT && byy > top){
            fb_put(bx - 2, byy + 1, '/', C_SNOW);
            for (int i = 0; i < shown; i++){
                fb_put(bx + i, byy, (uint8_t)msg[i], C_RED);
                fb_bg(bx + i, byy, C_SNOW);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Tradition cards                                                     */
/* ------------------------------------------------------------------ */
static const char *TRADITIONS[NUM_TRAD_CARDS] = {
    "TRIM THE TREE", "HANG STOCKINGS", "SING CAROLS", "BAKE COOKIES",
    "BUILD SNOWMEN", "WRAP GIFTS", "SHARE JOY",
};
_Static_assert(sizeof TRADITIONS / sizeof TRADITIONS[0] == NUM_TRAD_CARDS, "card count");

static const char *PICTO[NUM_TRAD_CARDS][6] = {
 { "   *   ", "  /o\\  ", " /*.o\\ ", "/o.*.o\\", "  |_|  ", "       " },
 { "  ___  ", " |___| ", " |   | ", " |   \\_", " \\____)", "       " },
 { "   |\\  ", "   | \\ ", "   |   ", " __|   ", "(__)   ", "       " },
 { "  (\")  ", " /(:)\\ ", "  (:)  ", "  / \\  ", "       ", "       " },
 { "  _=_  ", "  (\")  ", " ( : ) ", "(  :  )", "       ", "       " },
 { " \\\\o// ", "|==#==|", "|  #  |", "|__#__|", "       ", "       " },
 { " ## ## ", "#######", " ##### ", "  ###  ", "   #   ", "       " },
};
static const rgb_t PICTO_COL[NUM_TRAD_CARDS] = {
    {40, 190, 90}, {225, 40, 55}, {255, 215, 90}, {200, 130, 60},
    {235, 242, 255}, {225, 40, 55}, {255, 80, 110},
};

static float card_duration_for(const char *line){
    float d = (float)CARD_BASE_SEC + (float)strlen(line) * (float)CARD_SEC_CHAR;
    if (d < (float)CARD_MIN_SEC) d = (float)CARD_MIN_SEC;
    if (d > (float)CARD_MAX_SEC) d = (float)CARD_MAX_SEC;
    return d;
}

/* Header slides in with back-out overshoot, each body letter drops in with
 * a bounce, the pictogram fades in and bobs, the rule extends expo-out. */
static void draw_tradition_card(int idx, double el){
    if (idx < 0) idx = 0;
    if (idx >= NUM_TRAD_CARDS) idx = NUM_TRAD_CARDS - 1;
    const char *line = TRADITIONS[idx];
    int L = (int)strlen(line);

    float slide = tui_ease_map(tui_ease_back_out, (float)(el / 0.6));
    int slide_px = (int)((1.0f - slide) * 8.0f);

    const char *head = "CHRISTMAS TRADITIONS";
    int hl = (int)strlen(head);
    int head_w = mini_width(head);
    int hy = content_top() + 1 + slide_px;
    int big_head = (head_w <= g_w - 4 && g_h >= 26);
    if (big_head){
        int hx = (g_w - head_w) / 2;
        for (int i = 0; i < hl; i++){
            float a = tui_ease_map(tui_ease_quad_out, ((float)el - (float)i * 0.02f) / 0.25f);
            if (a <= 0.0f) continue;
            draw_big_glyph(hx + i*(MINI_COLS+1), hy, head[i], 1,
                           scalec(mixc(C_GREEN, C_RED, (float)i / (float)hl), a));
        }
    } else {
        int hxs = (g_w - hl) / 2;
        if (hxs < 0) hxs = 0;
        for (int i = 0; i < hl; i++){
            float a = clamp01(((float)el - (float)i * 0.03f) / 0.2f);
            fb_put(hxs + i, hy, (uint8_t)head[i], scalec((i & 1) ? C_GREEN : C_RED, a));
        }
    }

    int body_w = mini_width(line);
    int ly = g_h / 2 - MINI_ROWS / 2;
    int min_ly = hy + (big_head ? MINI_ROWS : 1) + 2;
    if (ly < min_ly) ly = min_ly;

    int pstart_x = (g_w - body_w) / 2 - 10, pstart_y = ly - 1;
    if (pstart_x <= FRAME_LEFT + 1){ pstart_x = (g_w - 7) / 2; pstart_y = ly - 7; }
    if (g_h >= 18 && pstart_y > hy + 1){
        float pa = tui_ease_map(tui_ease_sine_inout, (float)(el / 0.6));
        float bob = tui_ease_oscillate((float)fmod(el * 0.8, 1.0));
        for (int r = 0; r < 6; r++)
            for (int c = 0; c < 7 && PICTO[idx][r][c]; c++){
                char ch = PICTO[idx][r][c];
                if (ch == ' ') continue;
                rgb_t col = PICTO_COL[idx];
                if (ch == '*') col = C_GOLD;
                if (ch == 'o' && idx != 4) col = C_RED;
                fb_put(pstart_x + c, pstart_y + r - (int)(bob + 0.5f), (uint8_t)ch, scalec(col, pa));
            }
    }

    if (body_w <= g_w - 2 && g_h >= 16){
        int lx = (g_w - body_w) / 2;
        if (lx < 0) lx = 0;
        for (int i = 0; i < L; i++){
            float st = 0.3f + (float)i * 0.06f;
            float t  = ((float)el - st) / 0.45f;
            if (t <= 0.0f) continue;
            float e  = tui_ease_map(tui_ease_bounce_out, t);
            int   dy = (int)((1.0f - e) * -6.0f);
            float a  = clamp01(t * 3.0f);
            rgb_t settle = (i & 1) ? C_GREEN : C_RED;
            draw_big_glyph(lx + i*(MINI_COLS+1), ly + dy, line[i], 1,
                           scalec(mixc(C_WHITE, settle, clamp01(1.0f - t)), a));
        }
    } else {
        int lx = (g_w - L) / 2;
        if (lx < 0) lx = 0;
        int rev = (int)(el * 20.0);
        if (rev > L) rev = L;
        for (int i = 0; i < rev; i++)
            fb_put(lx + i, ly, (uint8_t)line[i], (i & 1) ? C_GREEN : C_RED);
    }

    float rule = tui_ease_map(tui_ease_expo_out, ((float)el - 0.6f) / 0.8f);
    int rl = (int)(rule * (float)(g_w / 3));
    if (rl > 4){
        int rx = (g_w - rl) / 2;
        int ry = ly + MINI_ROWS + 2;
        if (ry < FRAME_BOTTOM - 3){
            int sh = cane_shift();
            for (int i = 0; i < rl; i++)
                fb_put(rx + i, ry, 0x2501u, (((i + sh) / 3) & 1) ? C_RED : RGB(240, 240, 240));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Interludes                                                          */
/* ------------------------------------------------------------------ */
static const char *INTERLUDES[NUM_INTERLUDES] = {
    "Christmas is a season of light in the darkest, coldest days of winter.",
    "Families gather, trees are trimmed, and carols fill the frosty night air.",
    "Gifts are shared, kindness is spread, and hope is renewed for the year ahead.",
    "Somewhere a fire crackles, a kettle sings, and the whole house smells of gingerbread.",
};
static int count_wrapped_rows(const char *txt, int cpr){
    int n = (int)strlen(txt);
    if (cpr < 1) cpr = 1;
    return (n + cpr - 1) / cpr;
}
static float interlude_duration_for(const char *txt, int cpr){
    int n = (int)strlen(txt);
    int rows = count_wrapped_rows(txt, cpr);
    float d = (float)INT_BASE_SEC + (float)n * (float)INT_SEC_CHAR + (float)rows * 0.5f;
    if (d < (float)INT_MIN_SEC) d = (float)INT_MIN_SEC;
    if (d > (float)INT_MAX_SEC) d = (float)INT_MAX_SEC;
    return d;
}
static void draw_interlude(int i, double el){
    if (i < 0) i = 0;
    if (i >= NUM_INTERLUDES) i = NUM_INTERLUDES - 1;
    const char *txt = INTERLUDES[i];
    int L = (int)strlen(txt);

    const char *head = "*  ~ Christmas ~  *";
    int hl = (int)strlen(head);
    int hx = (g_w - hl) / 2;
    if (hx < 0) hx = 0;
    int hy = content_top() + 1;
    for (int k = 0; k < hl; k++){
        rgb_t c = head[k] == '*' ? C_GOLD : ((k & 1) ? C_GREEN : C_RED);
        fb_put(hx + k, hy, (uint8_t)head[k], c);
    }

    int chars_per_row = g_w - 10;
    if (chars_per_row > 60) chars_per_row = 60;
    if (chars_per_row < 12) chars_per_row = 12;
    int rows = count_wrapped_rows(txt, chars_per_row);
    int y = g_h / 2 - rows / 2;
    if (y < hy + 2) y = hy + 2;

    int k = 0;
    while (k < L){
        int row_chars = chars_per_row;
        if (k + row_chars > L) row_chars = L - k;
        if (k + row_chars < L){
            int j = k + row_chars;
            while (j > k && txt[j] != ' ') j--;
            if (j > k) row_chars = j - k;
        }
        int rx = (g_w - row_chars) / 2;
        if (rx < 0) rx = 0;
        for (int m = 0; m < row_chars; m++){
            float st = (float)(k + m) * 0.020f;
            float a  = clamp01(((float)el - st) / 0.10f);
            if (a <= 0.0f) continue;
            /* each letter flashes white, then cools to snow */
            rgb_t c = mixc(C_WHITE, C_SNOW, clamp01(1.0f - ((float)el - st) / 0.6f));
            fb_put(rx + m, y, (uint8_t)txt[k + m], scalec(c, a));
        }
        y++;
        k += row_chars;
        while (k < L && txt[k] == ' ') k++;
        if (y >= FRAME_BOTTOM - 3) break;
    }
}

/* ------------------------------------------------------------------ */
/* Rockets: each one is a TUI_Tween (x,y channels, quad-out ascent).    */
/* The update callback leaves a spark trail; done() detonates it.       */
/* ------------------------------------------------------------------ */
#define MAX_ROCKETS 24
typedef struct { float x, y; int kind; int active; } rocket_t;
static rocket_t RK[MAX_ROCKETS];

static int rocket_update(void *ud, float t, const float *v){
    rocket_t *r = ud;
    (void)t;
    r->x = v[0]; r->y = v[1];
    if (frand() < 0.7f)
        g_spawn(r->x + frange(-0.3f, 0.3f), r->y + 1.0f,
                frange(-0.6f, 0.6f), frange(0.5f, 2.0f), frange(0.25f, 0.6f),
                (frand() < 0.5f) ? C_GOLD : C_WHITE, (frand() < 0.5f) ? '.' : '\'');
    return 0;
}
static void rocket_done(void *ud){
    rocket_t *r = ud;
    p_burst_pattern(r->x, r->y, (burst_kind_t)r->kind);
    r->active = 0;
}
static void launch_rocket(float tx, float ty, burst_kind_t kind){
    for (int i = 0; i < MAX_ROCKETS; i++){
        if (RK[i].active) continue;
        rocket_t *r = &RK[i];
        r->active = 1; r->kind = (int)kind;
        r->x = tx + frange(-6.0f, 6.0f); r->y = (float)(FRAME_BOTTOM - 2);
        TUI_Tween tw;
        memset(&tw, 0, sizeof tw);
        tw.duration_ms = frange(550.0f, 1000.0f);
        tw.ease = tui_ease_quad_out;
        tw.nchan = 2;
        tw.from[0] = r->x; tw.from[1] = r->y;
        tw.to[0]   = tx;   tw.to[1]   = ty;
        tw.ud = r;
        tw.update = rocket_update;
        tw.done = rocket_done;
        if (tui_tween_start(&tw) != OK) r->active = 0;
        return;
    }
}
static void rockets_draw(void){
    for (int i = 0; i < MAX_ROCKETS; i++)
        if (RK[i].active) fb_put((int)RK[i].x, (int)RK[i].y, '^', C_WHITE);
}
static void rockets_reset(void){
    for (int i = 0; i < MAX_ROCKETS; i++)
        if (RK[i].active){ tui_tween_cancel(&RK[i]); RK[i].active = 0; }
}

/* ------------------------------------------------------------------ */
/* Finale: candle, 3-2-1, shockwave, MERRY CHRISTMAS, sleigh, fireworks */
/* ------------------------------------------------------------------ */
static int g_finale_shocked = 0;

static void draw_candle(int cx, int cy, float k){
    float fl = tui_animator_progress(&a_gallop);
    rgb_t flame = scalec(mixc(C_WHITE, C_GOLD, fl), k);
    fb_put(cx, cy - 3, fl > 0.5f ? '^' : '*', flame);
    for (int y = cy - 2; y <= cy; y++) fb_fill(cx, y, scalec(RGB(240, 230, 210), k));
    fb_put(cx - 2, cy + 1, '%', scalec(C_GREEN, k));
    fb_put(cx - 1, cy + 1, '.', scalec(C_RED, k));
    fb_put(cx,     cy + 1, '=', scalec(C_GOLD, k));
    fb_put(cx + 1, cy + 1, '.', scalec(C_RED, k));
    fb_put(cx + 2, cy + 1, '%', scalec(C_GREEN, k));
    for (int dx = -5; dx <= 5; dx++)
        for (int dy = -5; dy <= 1; dy++){
            float d = sqrtf((float)(dx*dx) / 4.0f + (float)((dy + 3) * (dy + 3)));
            float a = clamp01(1.0f - d / 3.5f) * k * 0.55f;
            if (IS_IN_FRAME(cx + dx, cy + dy)) fb_glow(cx + dx, cy + dy, RGB(140, 90, 25), a);
        }
}

/* Two lines of 5x5 block lettering; each pixel row drops in with a bounce,
 * letters alternate red/green under a gold shimmer, and once the top row
 * has landed a little cap of snow settles on it. Returns the bottom row. */
static int draw_xmas_banner(double el){
    static const char *LN[2] = { "MERRY", "CHRISTMAS" };
    int inner = FRAME_RIGHT - FRAME_LEFT - 3;
    int cw = inner / 54;
    if (cw < 1) cw = 1;
    if (cw > 2) cw = 2;
    int sv = (g_h >= 42) ? 2 : 1;
    int gh = MINI_ROWS * sv;
    int total_h = gh * 2 + 2;
    int by = (FRAME_TOP + FRAME_BOTTOM) / 2 - total_h / 2 - 2;
    if (by < content_top() + 1) by = content_top() + 1;
    float sweep = tui_animator_progress(&a_shimmer);

    for (int li = 0; li < 2; li++){
        const char *s = LN[li];
        int n = (int)strlen(s);
        int w = n * (MINI_COLS + 1) * cw - cw;
        int ox = (g_w - w) / 2;
        if (ox < 0) ox = 0;
        int oy = by + li * (gh + 2);
        for (int r = 0; r < MINI_ROWS; r++){
            int gr = li * MINI_ROWS + r;
            float t = (float)((el - (double)gr * 0.12) / 0.55);
            if (t <= 0.0f) continue;
            float e = tui_ease_map(tui_ease_bounce_out, t);
            int y0 = oy + r * sv;
            int ydrop = (int)((1.0f - e) * (float)(y0 - FRAME_TOP));
            for (int k = 0; k < n; k++){
                const glyph5 *g = glyph_for(s[k]);
                rgb_t base = ((k + li) & 1) ? C_GREEN : C_RED;
                for (int c = 0; c < MINI_COLS; c++){
                    if ((*g)[r][c] != '#') continue;
                    int xc = ox + (k * (MINI_COLS + 1) + c) * cw;
                    for (int dy = 0; dy < sv; dy++)
                        for (int dx = 0; dx < cw; dx++){
                            int x = xc + dx;
                            float u = (float)(x - ox) / (float)(w > 1 ? w : 1);
                            float dist = fabsf(u - sweep);
                            if (dist > 0.5f) dist = 1.0f - dist;
                            float hl = clamp01(1.0f - dist * 6.0f);
                            fb_put(x, y0 - ydrop + dy, GLYPH_BLOCK, mixc(C_GOLD, base, hl * 0.7f));
                        }
                    if (t >= 1.0f && r == 0)
                        for (int dx = 0; dx < cw; dx++)
                            fb_put(xc + dx, y0 - 1, GLYPH_LOWHALF, C_SNOW);
                }
            }
        }
    }
    return by + total_h;
}

static void draw_reveal_line(const char *s, int y, float rev, float pulse, rgb_t c0, rgb_t c1){
    int L = utf8_cols(s);
    int mx = (g_w - L) / 2;
    if (mx < 0) mx = 0;
    int half = (int)(rev * (float)(L / 2 + 1));
    const unsigned char *u = (const unsigned char *)s;
    for (int col = 0; *u; col++){
        uint32_t cp = utf8_next(&u);
        if (abs(col - (L - 1) / 2) <= half)
            fb_put(mx + col, y, cp, scalec(mixc(c1, c0, (float)col / (float)(L > 1 ? L : 1)), pulse));
    }
}

static void draw_finale(double el){
    static int cd_last_n = -1;
    if (el < PRE_FINALE_DT){
        cd_last_n = -1;
        float pulse = tui_animator_progress(&a_glow);
        draw_candle(g_w/2, g_h/2, 0.5f + 0.5f * pulse);
        return;
    }

    double cdel = el - PRE_FINALE_DT;
    if (cdel < 1.5){
        /* 3-2-1 countdown: each digit pops in with back-out overshoot */
        int n = (int)(cdel / 0.5);
        int v = 3 - n;
        if (v < 1) v = 1;
        if (v != cd_last_n){
            cd_last_n = v;
            tui_tone_note(15, TUI_WAVE_SQUARE, 320.0f + (3 - v) * 90.0f, 0.14f, 130);
        }
        float t = (float)((cdel - n * 0.5) / 0.5);
        int maxs = (g_h - 6) / MINI_ROWS;
        if (maxs > 4) maxs = 4;
        if (maxs < 1) maxs = 1;
        float pop = tui_ease_map(tui_ease_back_out, t / 0.45f);
        int scale = 1 + (int)(pop * (float)(maxs - 1) + 0.5f);
        if (scale < 1) scale = 1;
        int tw = MINI_COLS * scale, th = MINI_ROWS * scale;
        float fadeout = 1.0f - tui_ease_map(tui_ease_quad_in, (t - 0.7f) / 0.3f);
        rgb_t col = (v == 2) ? C_GREEN : C_RED;
        draw_big_glyph(g_w/2 - tw/2, g_h/2 - th/2, (char)('0' + v), scale,
                       scalec(mixc(C_WHITE, col, clamp01(1.0f - t * 2.0f)), fadeout));
        return;
    }

    if (cdel < 2.5){
        if (!g_finale_shocked){
            p_burst_pattern((float)(g_w/2), (float)(g_h/2), BURST_SNOWFLAKE);
            tui_tone_note(12, TUI_WAVE_TRIANGLE, 523.25f, 0.18f, 320); /* C5 */
            tui_tone_note(13, TUI_WAVE_TRIANGLE, 659.25f, 0.18f, 360); /* E5 */
            tui_tone_note(14, TUI_WAVE_TRIANGLE, 783.99f, 0.20f, 500); /* G5 */
            g_finale_shocked = 1;
        }
        float maxr = (float)(g_w > g_h*2 ? g_w : g_h*2) * 0.6f;
        float t = (float)(cdel - 1.5);
        float rad = tui_ease_map(tui_ease_expo_out, t) * maxr;
        float bright = 1.0f - tui_ease_map(tui_ease_quad_in, t);
        for (int y = FRAME_TOP + 1; y < FRAME_BOTTOM; y++)
            for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
                float dx = (float)(x - g_w/2), dy = (float)(y - g_h/2) * 2.0f;
                float d = sqrtf(dx*dx + dy*dy);
                float w = fabsf(d - rad);
                if (w < 2.5f){
                    float k = (1.0f - w / 2.5f) * bright;
                    fb_put(x, y, w < 1.0f ? '*' : '.', scalec(mixc(C_WHITE, C_ICE, k), 0.4f + 0.6f * k));
                    fb_glow(x, y, RGB(90, 120, 170), k * 0.6f);
                } else if (d < rad){
                    fb_glow(x, y, RGB(30, 40, 70), 0.3f * bright);
                }
            }
        return;
    }

    double bdel = cdel - 2.5;
    int bottom = draw_xmas_banner(bdel);

    double landed = (2 * MINI_ROWS - 1) * 0.12 + 0.55;
    double since = bdel - landed;
    if (since > 0.0){
        float pulse = 0.6f + 0.4f * tui_animator_progress(&a_glow);
        int fy = bottom + 1;
        if (fy < FRAME_BOTTOM - 3)
            draw_reveal_line("~  Peace on Earth  ·  Joy to the World  ~", fy,
                             tui_ease_map(tui_ease_cubic_out, (float)(since / 1.2)),
                             pulse, C_GOLD, C_SNOW);
        if (since > 1.5 && fy + 2 < FRAME_BOTTOM - 3)
            draw_reveal_line("Ho!  Ho!  Ho!", fy + 2,
                             tui_ease_map(tui_ease_back_out, (float)((since - 1.5) / 0.6)),
                             1.0f, C_RED, C_WHITE);
    }
    /* Santa takes a victory lap in front of everything */
    double lap0 = 8.0, lap1 = (double)FINALE_DT - 1.0;
    draw_sleigh((float)((el - lap0) / (lap1 - lap0)));
}

/* ------------------------------------------------------------------ */
/* Closing blizzard: the last frame is swallowed by a white-out, then   */
/* a single star shines and fades.                                     */
/* ------------------------------------------------------------------ */
/* Closing blizzard (the outro): dissolves in from the finale, sustains a
 * breathing white-out, thins to a single star and a farewell, then fades
 * the whole scene to black. Every phase is eased and cross-blended. */
static float globe_flash(double el){
    static const double ft[3] = { 8.4, 11.6, 14.3 };
    float f = 0.0f;
    for (int i = 0; i < 3; i++){
        double d = el - ft[i];
        if (d >= 0.0 && d < 0.32){
            float k = (float)(1.0 - d / 0.32);
            if (k * k > f) f = k * k;
        }
    }
    return f;
}
/* A jagged sheet-lightning bolt that flickers for a fraction of a second. */
static void globe_bolt(double el, double ft, int seed){
    double d = el - ft;
    if (d < 0.0 || d > 0.5) return;
    float a = (float)(1.0 - d / 0.5);
    int x = FRAME_LEFT + 6 + (int)(h01(hash2(seed, 0, 5)) * (uint32_t)(g_w - 14));
    int y0 = content_top() + 1;
    int y1 = (FRAME_TOP + FRAME_BOTTOM) / 2 + 6;
    for (int y = y0; y < y1; y++){
        int j = (int)(h01(hash2(seed, y, 9)) * 3.0f) - 1;
        x += j;
        if (!IS_IN_FRAME(x, y)) continue;
        uint32_t ch = j > 0 ? '\\' : (j < 0 ? '/' : '|');
        fb_put(x, y, ch, scalec(RGB(238, 247, 255), a));
        if (a > 0.5f){
            fb_glow(x, y, C_ICE, 0.35f * a);
            fb_glow(x - 1, y, C_ICE, 0.16f * a);
            fb_glow(x + 1, y, C_ICE, 0.16f * a);
        }
    }
}
/* Closing blizzard (the outro): the last frame is swallowed by a swirling
 * white-out with gusting wind and sheet lightning, the storm parts to reveal
 * a single gold star, an orbiting constellation of sparkles and a farewell,
 * then the whole scene fades to black. Every phase is eased and cross-blended. */
static void draw_globe(double el, double now){
    /* phase boundaries in seconds */
    const float T_BUILD = 4.0f;   /* storm gathers, dissolve from finale  */
    const float T_PEAK  = 12.0f;  /* full blizzard hold (breathing)      */
    const float T_PART  = 16.5f;  /* storm thins, sky darkens            */

    float wo, dens, swirl;
    if (el < T_BUILD){
        float t = smoothstep((float)el / T_BUILD);
        wo = t;
        dens = 0.06f + 0.55f * t;
        swirl = 0.30f * t;
    } else if (el < T_PEAK){
        float breathe = 0.5f + 0.5f * sinf((float)el * 1.15f);
        wo = 1.0f;
        dens = 0.58f + 0.12f * (0.5f - breathe);
        swirl = 0.85f + 0.15f * breathe;
    } else if (el < T_PART){
        float t = smoothstep(clamp01((el - T_PEAK) / (T_PART - T_PEAK)));
        wo = 1.0f - t;
        dens = 0.58f * (1.0f - t);
        swirl = 0.9f * (1.0f - t);
    } else {
        wo = 0.0f; dens = 0.0f; swirl = 0.0f;
    }
    float flash = globe_flash(el);
    float clear = smoothstep(clamp01((el - 13.5f) / 3.0f));

    int offx = (int)(el * 10.0 + el * el * 13.0);
    int offy = (int)(el * 5.0 + el * el * 3.0);
    int streak = el > 1.5;
    int cx = g_w / 2, cy = g_h / 2;

    /* ---- swirling white-out field ---- */
    for (int y = 0; y < g_h; y++){
        for (int x = 0; x < g_w; x++){
            cell *q = &fb[y*g_w + x];
            rgb_t wbg = RGB(182, 194, 221);
            if (flash > 0.0f) wbg = mixc(wbg, RGB(228, 240, 255), flash * 0.6f);
            q->bg = mixc(wbg, q->bg, wo);

            uint32_t h = hash2(x - offx, y - offy, 1);
            float sk = 0.0f;
            int armhit = 0;
            if (swirl > 0.02f && wo > 0.05f){
                float dx = (float)(x - cx);
                float dy = (float)(y - cy) * 2.2f;
                float r = sqrtf(dx*dx + dy*dy) + 0.5f;
                float a = atan2f(dy, dx);
                float arm = sinf(a * 3.0f + logf(r) * 2.4f - (float)el * 1.8f);
                if (arm > 0.15f) sk = (arm - 0.15f) * 0.75f * swirl;
                if (fabsf(arm) < 0.05f && r > 3.0f) armhit = 1;
            }
            if (armhit){
                q->ch = (h & 4u) ? '-' : '.';
                q->fg = scalec(RGB(150, 175, 225), 0.55f + 0.45f * swirl);
            } else if (h01(h) < dens + sk){
                q->ch = (streak && (h & 4u)) ? '-' : ((h & 2u) ? '*' : '.');
                float v = 0.55f + 0.45f * h01(h >> 16);
                q->fg = (h & 8u) ? scalec(RGB(120, 150, 205), v) : scalec(C_SNOW, v);
                if (sk > 0.08f) q->fg = mixc(q->fg, C_ICE, 0.35f);
            }
        }
    }

    /* sheet lightning on top of the field */
    globe_bolt(el, 8.4, 3);
    globe_bolt(el, 11.6, 7);
    globe_bolt(el, 14.3, 11);

    /* ---- dissolve in from the finale while the storm builds ---- */
    if (ghost && el < T_BUILD){
        float k = smoothstep((float)el / (T_BUILD * 0.85f));
        fb_crossfade(k > 0.001f ? k : 0.001f);
    }

    /* ---- the storm parts: aurora and stars return ---- */
    if (clear > 0.02f){
        draw_aurora(now, 0.65f * clear);
        if (clear > 0.35f){
            draw_stars(now);
            draw_shooting_star(now);
        }
    }

    /* ---- the star, pulse rings and orbiting sparkles ---- */
    float star_t = smoothstep(clamp01((el - 14.5f) / 2.2f));
    if (star_t > 0.0f){
        static int chimed = 0;
        if (el < 0.2) chimed = 0;
        if (!chimed && star_t > 0.55f){
            chimed = 1;
            tui_tone_note(14, TUI_WAVE_SINE, 1046.50f, 0.20f, 900); /* C6 */
        }
        float pulse = 0.55f + 0.45f * tui_ease_oscillate(fracf((float)el * 0.45f));
        float a = star_t;
        int sy = cy - 2;

        /* soft halo */
        for (int dy = -5; dy <= 5; dy++)
            for (int dx = -12; dx <= 12; dx++){
                float d = sqrtf((float)(dx*dx)/4.5f + (float)(dy*dy));
                float k = clamp01(1.0f - d / 5.5f);
                fb_glow(cx + dx, sy + dy, RGB(120, 95, 30), k * k * a * 0.55f * pulse);
            }
        /* expanding pulse rings, one every 2.8 s */
        if (el > 16.5f){
            float rt = fmodf((float)el - 16.5f, 2.8f);
            float rp = rt / 2.1f;
            if (rp < 1.0f){
                float rr = tui_ease_map(tui_ease_quad_out, rp) *
                           (float)(g_w > g_h * 2 ? g_w : g_h * 2) * 0.42f;
                float ra = (1.0f - rp) * a * 0.7f;
                for (int y = FRAME_TOP; y < g_h; y++)
                    for (int x = 0; x < g_w; x++){
                        float dx = (float)(x - cx), dy = (float)(y - sy) * 2.0f;
                        float d = sqrtf(dx*dx + dy*dy);
                        float w = fabsf(d - rr);
                        if (w < 1.1f)
                            fb_put(x, y, w < 0.5f ? '*' : '.',
                                   scalec(mixc(C_GOLD, C_ICE, rp), ra * (1.0f - w / 1.1f)));
                    }
            }
        }
        /* four-point flare whose arms breathe */
        int len = 2 + (int)(pulse * 2.0f) + (int)(a * 2.0f);
        for (int k = 1; k <= len; k++){
            rgb_t rc = scalec(mixc(C_WHITE, C_GOLD, (float)k / (float)(len + 1)),
                              a * (1.0f - (float)k / (float)(len + 2)));
            fb_put(cx - k, sy, '-', rc);
            fb_put(cx + k, sy, '-', rc);
        }
        for (int k = 1; k <= (len + 1) / 2; k++){
            rgb_t rc = scalec(C_WHITE, a * (1.0f - (float)k / (float)(len + 2)));
            fb_put(cx, sy - k, '|', rc);
            fb_put(cx, sy + k, '|', rc);
        }
        fb_put(cx, sy, '*', scalec(C_WHITE, a));
        fb_glow(cx, sy, C_GOLD, 0.6f * a * pulse);

        /* a small constellation of sparkles drifting around the star */
        for (int i = 0; i < 22; i++){
            uint32_t hh = hash2(i, 7, 11);
            float ang = (float)i * 2.399963f + (float)el * (0.45f + 0.35f * h01(hh));
            float rad = 5.0f + 5.0f * h01(hh >> 8) + 1.2f * sinf((float)el * 1.3f + (float)i);
            int sx = cx + (int)(cosf(ang) * rad * 1.7f);
            int sy2 = sy + (int)(sinf(ang) * rad * 0.62f);
            float tw = tui_ease_oscillate(fracf((float)el * 0.5f + h01(hh >> 16)));
            if (!IS_IN_FRAME(sx, sy2)) continue;
            fb_put(sx, sy2, tw > 0.75f ? '*' : '.',
                   scalec(mixc(C_GOLD, C_SNOW, h01(hh >> 4)), a * (0.25f + 0.75f * tw)));
        }
    }

    /* ---- soft snow settling at the bottom of the scene ---- */
    if (clear > 0.15f){
        int yb = FRAME_BOTTOM - 1;
        for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
            float hgt = (1.1f + 0.55f * sinf((float)x * 0.075f + (float)el * 0.25f)
                              + 0.30f * sinf((float)x * 0.21f + 1.4f)) * clear;
            if (hgt < 0.0f) hgt = 0.0f;
            int full = (int)hgt;
            float frac = hgt - (float)full;
            for (int k = 0; k < full; k++){
                int y = yb - k;
                if (y <= FRAME_TOP) break;
                float t = (float)(k + 1) / (float)(full + 1);
                fb_fill(x, y, mixc(C_SNOW, RGB(75, 95, 145), 0.35f + 0.5f * t));
            }
            int p = (int)(frac * 8.0f);
            if (p > 0 && yb - full > FRAME_TOP)
                fb_put(x, yb - full, 0x2580u + (uint32_t)p, C_SNOW);
            if ((hash2(x, full, g_frames / 8) & 127u) == 0)
                fb_put(x, yb, '*', C_WHITE);   /* glint */
        }
    }

    /* ---- farewell lines type on, then settle ---- */
    if (el > 17.0f){
        float rev = tui_ease_map(tui_ease_cubic_out, (float)((el - 17.0) / 1.6));
        float pulse = 0.65f + 0.35f * tui_ease_oscillate(fracf((float)el * 0.4f));
        draw_reveal_line("Merry Christmas & a Happy New Year", cy + 4, rev, pulse, C_GOLD, C_SNOW);
    }
    if (el > 20.5f){
        static int chimed2 = 0;
        if (el < 0.2) chimed2 = 0;
        if (!chimed2 && el > 20.7f){
            chimed2 = 1;
            tui_tone_note(15, TUI_WAVE_SINE, 783.99f, 0.20f, 650); /* G5 */
        }
        float rev = tui_ease_map(tui_ease_back_out, (float)((el - 20.5) / 1.0));
        draw_reveal_line("~  See you next winter  ~", cy + 6, rev,
                         0.8f + 0.2f * tui_ease_oscillate(fracf((float)el * 0.35f)),
                         C_RED, C_ICE);
    }

    /* ---- a last gentle snowfall drifting past the farewell ---- */
    if (el > 16.5f && el < 26.5f){
        float fade = smoothstep(clamp01((el - 16.5f) / 1.5f)) *
                     (1.0f - smoothstep(clamp01((el - 24.5f) / 2.0f)));
        for (int i = 0; i < 70; i++){
            uint32_t hh = hash2(i, 19, 5);
            float sp = 0.5f + 0.9f * h01(hh);
            float x = (float)FRAME_LEFT + h01(hh >> 8) * (float)(g_w - 2)
                    + sinf((float)el * sp + (float)i) * 1.5f;
            float y = fmodf(h01(hh >> 16) * (float)g_h + (float)el * (3.0f + 4.0f * sp),
                            (float)g_h);
            int ix = (int)x, iy = (int)y;
            if (!IS_IN_FRAME(ix, iy)) continue;
            fb_put(ix, iy, (hh & 2u) ? '.' : '*',
                   scalec(mixc(C_SNOW, C_GOLD, h01(hh >> 4)), fade * (0.35f + 0.5f * h01(hh))));
        }
    }

    /* ---- final fade to black ---- */
    if (el > 25.3f){
        float k = smoothstep(clamp01((el - 25.3f) / 2.7f));
        apply_fade(k);
    }
}

/* ------------------------------------------------------------------ */
/* Timeline                                                            */
/* ------------------------------------------------------------------ */
typedef enum {
    PH_FLAKE, PH_VILLAGE, PH_TREE, PH_SNOWMAN, PH_TRAD, PH_INTERLUDE, PH_FINALE, PH_GLOBE
} phase_t;
typedef struct { phase_t what; int idx; } spec_t;
typedef struct { phase_t what; int idx; float dur; } slot_t;
typedef struct { phase_t what; int idx; float el; float dur; } step_t;
typedef struct { slot_t slots[MAX_SLOTS]; int n; double total; } timeline_t;

static const spec_t SPEC[] = {
    { PH_FLAKE, 0 },     { PH_FLAKE, 1 },     { PH_VILLAGE, 0 },
    { PH_INTERLUDE, 0 }, { PH_TRAD, 0 },      { PH_TREE, 0 },
    { PH_TRAD, 1 },      { PH_FLAKE, 2 },     { PH_FLAKE, 3 },
    { PH_TRAD, 2 },      { PH_TRAD, 3 },      { PH_INTERLUDE, 1 },
    { PH_TRAD, 4 },      { PH_SNOWMAN, 0 },   { PH_FLAKE, 4 },
    { PH_TRAD, 5 },      { PH_FLAKE, 5 },     { PH_TRAD, 6 },
    { PH_INTERLUDE, 2 }, { PH_INTERLUDE, 3 }, { PH_FINALE, 0 },    { PH_GLOBE, 0 },
};
#define N_SPEC ((int)(sizeof SPEC / sizeof SPEC[0]))
_Static_assert(sizeof SPEC / sizeof SPEC[0] <= MAX_SLOTS, "timeline too long");

static float slot_duration(phase_t w, int idx, int cpr){
    switch (w){
    case PH_FLAKE:     return (float)FLAKE_DT;
    case PH_VILLAGE:   return (float)VILLAGE_DT;
    case PH_TREE:      return (float)TREE_DT;
    case PH_SNOWMAN:   return (float)SNOWMAN_DT;
    case PH_TRAD:      return card_duration_for(TRADITIONS[idx]);
    case PH_INTERLUDE: return interlude_duration_for(INTERLUDES[idx], cpr);
    case PH_FINALE:    return (float)FINALE_DT;
    case PH_GLOBE:     return (float)GLOBE_DT;
    }
    return 1.0f;
}
static void build_timeline(timeline_t *tl){
    int cpr = g_w - 10;
    if (cpr > 60) cpr = 60;
    if (cpr < 12) cpr = 12;
    tl->n = N_SPEC;
    tl->total = 0.0;
    for (int i = 0; i < N_SPEC; i++){
        tl->slots[i].what = SPEC[i].what;
        tl->slots[i].idx  = SPEC[i].idx;
        tl->slots[i].dur  = slot_duration(SPEC[i].what, SPEC[i].idx, cpr);
        tl->total += tl->slots[i].dur;
    }
}
static step_t step_at(const timeline_t *tl, double now){
    step_t st = { PH_GLOBE, 0, 0.0f, (float)GLOBE_DT };
    if (now < 0.0) now = 0.0;
    double acc = 0.0;
    for (int i = 0; i < tl->n; i++){
        double next = acc + tl->slots[i].dur;
        if (now < next){
            st.what = tl->slots[i].what;
            st.idx  = tl->slots[i].idx;
            st.el   = (float)(now - acc);
            st.dur  = tl->slots[i].dur;
            return st;
        }
        acc = next;
    }
    if (tl->n > 0){
        st.what = tl->slots[tl->n-1].what;
        st.idx  = tl->slots[tl->n-1].idx;
        st.el   = tl->slots[tl->n-1].dur;
        st.dur  = tl->slots[tl->n-1].dur;
    }
    return st;
}
static double slot_start(const timeline_t *tl, int idx){
    double t = 0.0;
    for (int i = 0; i < idx && i < tl->n; i++) t += tl->slots[i].dur;
    return t;
}
static int slot_index_at(const timeline_t *tl, double now){
    double acc = 0.0;
    for (int i = 0; i < tl->n; i++){
        acc += tl->slots[i].dur;
        if (now < acc) return i;
    }
    return tl->n - 1;
}

static float snow_intensity(phase_t w){
    switch (w){
    case PH_VILLAGE:   return 1.3f;
    case PH_SNOWMAN:   return 1.1f;
    case PH_INTERLUDE: return 1.0f;
    case PH_FLAKE:     return 0.9f;
    case PH_TREE:      return 0.8f;
    case PH_TRAD:      return 0.6f;
    case PH_FINALE:    return 0.5f;
    default:           return 0.0f;
    }
}

/* ------------------------------------------------------------------ */
/* Frame composition                                                   */
/* ------------------------------------------------------------------ */
static const char *MARQUEE_TEXT =
    "  ✦ Merry Christmas ✦  May your days be merry and bright  "
    "✦  Trim the tree · Hang stockings · Sing carols · Bake cookies · Wrap gifts  "
    "✦  q quit · space pause · n / p skip scenes  ";

static rgb_t band_color(phase_t what){
    if (what == PH_GLOBE) return RGB(0, 0, 0);
    return RGB(10, 8, 22);
}

static void render_frame(double now, double total, const step_t *st){
    rgb_t band = band_color(st->what);
    if (g_w < 24 || g_h < 12){
        for (int i = 0; i < fb_n; i++) fb[i].bg = band;
        draw_text(0, 0, "enlarge the terminal", C_WHITE);
        return;
    }
    rgb_t top = RGB(4, 6, 22), bot = RGB(22, 36, 72);
    switch (st->what){
    case PH_VILLAGE: top = RGB(6, 6, 26);   bot = RGB(52, 40, 82);  break;
    case PH_TREE:    top = RGB(5, 8, 24);   bot = RGB(20, 46, 56);  break;
    case PH_SNOWMAN: top = RGB(8, 14, 36);  bot = RGB(42, 64, 106); break;
    case PH_TRAD:    top = RGB(6, 8, 26);   bot = RGB(34, 22, 52);  break;
    case PH_FINALE:  top = RGB(10, 6, 30);  bot = RGB(70, 24, 46);  break;
    case PH_GLOBE:   top = RGB(2, 2, 8);    bot = RGB(10, 10, 20);  break;
    default: break;
    }
    draw_gradient_sky(top, bot);
    draw_aurora(now, st->what == PH_FINALE ? 0.7f : 1.0f);
    draw_horizon(now);
    draw_vignette();

    if (st->what == PH_GLOBE){
        draw_globe((double)st->el, now);
    } else {
        draw_stars(now);
        draw_shooting_star(now);
        draw_moon();
        snow_draw(0, 1);                   /* far + mid layers behind */
        draw_drift();

        switch (st->what){
        case PH_FLAKE:     draw_snowflake(st->idx, (double)st->el, now); break;
        case PH_VILLAGE:   draw_village((double)st->el, now); break;
        case PH_TREE:      draw_tree((double)st->el, now); break;
        case PH_SNOWMAN:   draw_snowman((double)st->el, now); break;
        case PH_TRAD:      draw_tradition_card(st->idx, (double)st->el); break;
        case PH_INTERLUDE: draw_interlude(st->idx, (double)st->el); break;
        case PH_FINALE:    draw_finale((double)st->el); break;
        default: break;
        }
        if (st->what == PH_FLAKE || st->what == PH_INTERLUDE)
            draw_sleigh(tui_animator_progress(&a_sleigh));
        if (st->what == PH_VILLAGE)
            draw_sleigh((st->el - 1.0f) / (st->dur - 1.5f));

        snow_draw(2, 2);                   /* near layer in front */
        g_draw();
        p_draw();
        rockets_draw();

        draw_garland();
        draw_frame();
        draw_title_bar(now, total);

        if (st->what != PH_FINALE && st->el < (float)XFADE_SEC){
            float k = tui_ease_map(tui_ease_cubic_out, st->el / (float)XFADE_SEC);
            fb_crossfade(k > 0.001f ? k : 0.001f);
        }
        float fade = 0.0f;
        if (st->el < (float)FADE_SEC)
            fade = 1.0f - tui_ease_map(tui_ease_sine_inout, st->el / (float)FADE_SEC);
        else if (st->what != PH_FINALE && st->dur - st->el < (float)FADE_SEC)
            fade = tui_ease_map(tui_ease_sine_inout,
                                ((float)FADE_SEC - (st->dur - st->el)) / (float)FADE_SEC);
        if (fade > 0.0f) apply_fade(fade * 0.9f);
    }

    /* solid header/footer band outside the frame */
    for (int x = 0; x < g_w; x++){
        for (int y = 0; y < FRAME_TOP; y++){ fb[y*g_w + x].bg = band; fb[y*g_w + x].ch = 0; }
        fb[(g_h-1)*g_w + x].bg = band;
        fb[(g_h-1)*g_w + x].ch = 0;
    }
}

static double mono_now(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* ------------------------------------------------------------------ */
/* Music: a looping "Jingle Bells" carol + a few event chimes.        */
/* ------------------------------------------------------------------ */
#define MUS_NOTE(w, f1, f2, f3, v, b) { w, f1, f2, f3, v, b }

/* The carol is played from the embedded, pre-rendered WAV in
 * christmas_wav.h (produced by tools/song_to_wav.py --bpm 175 and
 * tools/wav_to_c.py). Regenerate both with:
 *   python3 tools/song_to_wav.py christmas.c --bpm 175 -o /tmp/c.wav
 *   python3 tools/wav_to_c.py /tmp/c.wav --name WEWISH_WAV -o christmas_wav.h
 */

static void start_christmas_music(void){
    if (!tui_sound_active()) return;
    /* Play the embedded carol WAV (8000 Hz source, resampled on the fly). */
    tui_wav_play(0, WEWISH_WAV, (long)WEWISH_WAV_NFRAMES,
                 WEWISH_WAV_SRATE, 1, 1.0f);
}

/* On entering the real outro, end the music gracefully and bring in the
 * pink-noise fade (slow in, quick out) baked into outro_noise_wav.h. */
static int g_outro_started = 0;
static void start_outro_audio(void){
    if (!tui_sound_active() || g_outro_started) return;
    g_outro_started = 1;
    tui_wav_stop(0);              /* stop the carol loop (music ends) */
    tui_wav_play(1, OUTRO_NOISE_WAV, (long)OUTRO_NOISE_WAV_NFRAMES,
                 OUTRO_NOISE_WAV_SRATE, 1, 1.0f);  /* loop the wind for the longer storm */
}

int main(int argc, char **argv){
    int opt;
    int start_scene = 0;
    unsigned seed_override = 0;
    int have_seed = 0;
    double duration_cap = 0.0;

    static const struct option longopts[] = {
        { "scene",    required_argument, 0, 'n' },
        { "seed",     required_argument, 0, 's' },
        { "duration", required_argument, 0, 'd' },
        { "help",     no_argument,       0, 'h' },
        { 0, 0, 0, 0 }
    };
    while ((opt = getopt_long(argc, argv, "n:s:d:h", longopts, NULL)) != -1){
        switch (opt){
        case 'n': start_scene = atoi(optarg); break;
        case 's': seed_override = (unsigned)strtoul(optarg, NULL, 10); have_seed = 1; break;
        case 'd': duration_cap = atof(optarg); break;
        case 'h':
            fprintf(stderr, "usage: %s [--scene N] [--seed S] [--duration T]\n"
                            "keys:  q/Esc quit, space pause, n/right next, p/left previous\n",
                    argv[0]);
            return 0;
        default:
            fprintf(stderr, "try --help\n");
            return 2;
        }
    }

    unsigned seed = have_seed ? seed_override : ((unsigned)time(NULL) ^ (unsigned)getpid());
    srand(seed);

    if (initscr() == NULL) return 1;
    start_color();
    noecho();
    cbreak();
    curs_set(0);
    keypad(stdscr, true);
    nodelay(stdscr, true);

    g_w = COLS; g_h = LINES;
    if (fb_alloc() != 0){ endwin(); return 1; }

    tui_sound_init();            /* 0 if ALSA absent -> all tones no-op */
    start_christmas_music();

    tui_animator_init_sine(&a_glow, 2200);
    tui_animator_init_sine(&a_wind, 9000);
    tui_animator_init(&a_cane, 1500, true, false);
    tui_animator_init(&a_chase, 2400, true, false);
    tui_animator_init(&a_sleigh, 16000, true, false);
    tui_animator_init_eased(&a_gallop, 220, true, true, tui_ease_sine_inout);
    tui_animator_init(&a_marquee, 30000, true, false);
    tui_animator_init_eased(&a_shimmer, 2600, true, false, tui_ease_sine_inout);
    tui_animator_init(&a_intro, 1600, false, false);

    timeline_t tl;
    build_timeline(&tl);

    double total = tl.total;
    if (duration_cap > 0.5 && duration_cap < total) total = duration_cap;

    double scene_time = 0.0;
    if (start_scene > 0 && start_scene < tl.n) scene_time = slot_start(&tl, start_scene);

    snow_seed(snow_intensity(step_at(&tl, scene_time).what));

    double prev = mono_now();
    double next_burst = -1.0;
    g_finale_shocked = 0;
    const char *WTITLE = "Merry Christmas!";
    int title_shown = -1;

    for (;;){
        tui_wait_anim_or_input(16);
        tui_anim_step();

        double now = mono_now();
        float dt = (float)(now - prev);
        if (dt <= 0.0f) dt = 1.0f / FPS;
        if (dt > 0.1f)  dt = 0.1f;
        prev = now;

        int quit = 0, jump = 0, resized = 0;
        int ch;
        while ((ch = getch()) != ERR){
            switch (ch){
            case 'q': case 'Q': case KEY_ESC: case 3: quit = 1; break;
            case ' ': g_paused = !g_paused; break;
            case 'n': case 'N': case KEY_RIGHT: jump = +1; break;
            case 'p': case 'P': case KEY_LEFT:  jump = -1; break;
            case KEY_RESIZE: resized = 1; break;
            default: break;
            }
        }
        if (resized || COLS != g_w || LINES != g_h){
            g_w = COLS; g_h = LINES;
            if (fb_alloc() != 0) quit = 1;
        }
        if (quit) break;

        if (jump){
            int cur = slot_index_at(&tl, scene_time);
            int nxt = cur + jump;
            if (nxt < 0) nxt = 0;
            if (nxt >= tl.n) nxt = tl.n - 1;
            fb_to_ghost();
            scene_time = slot_start(&tl, nxt);
            g_finale_shocked = 0;
            g_outro_started = 0;
            next_burst = -1.0;
        }

        if (!g_paused) scene_time += dt;
        if (scene_time >= total) break;

        /* animated window title (typewriter via the intro animator) */
        {
            int L = (int)strlen(WTITLE);
            int n = (int)(tui_animator_progress(&a_intro) * (float)L + 0.5f);
            if (n != title_shown){
                char buf[32];
                snprintf(buf, sizeof buf, "%.*s", n, WTITLE);
                tui_title(buf);
                title_shown = n;
            }
        }

        step_t st = step_at(&tl, scene_time);
        g_wind = (tui_animator_progress(&a_wind) - 0.5f) * 4.0f;

        if (st.what == PH_GLOBE) start_outro_audio();

        if (st.what == PH_FINALE && !g_paused){
            if (next_burst < 0.0) next_burst = scene_time;
            if (scene_time >= next_burst && (double)st.el > (PRE_FINALE_DT + 2.5)){
                launch_rocket(frange(g_w*0.15f, g_w*0.85f),
                              frange(g_h*0.2f, g_h*0.45f),
                              (burst_kind_t)(rand() % BURST_KINDS));
                next_burst = scene_time + frange(0.3f, 0.8f);
            }
        }

        if (!g_paused){
            if (st.what != PH_GLOBE) snow_update(dt, snow_intensity(st.what), g_wind);
            g_update(dt);
            p_update(dt);
        }

        fb_clear();
        render_frame(scene_time, total, &st);
        fb_present();

        if (st.what != PH_GLOBE){
            wset_rgb(stdscr, to_u32(C_GOLD), to_u32(band_color(st.what)));
            tui_effect_marquee(stdscr, 0, COLS, MARQUEE_TEXT,
                               tui_animator_progress(&a_marquee));
        }
        wnoutrefresh(stdscr);
        doupdate();               /* one write() per frame */

        int si = slot_index_at(&tl, scene_time);
        double next_boundary = slot_start(&tl, si + 1);
        if (!g_paused && (next_boundary - scene_time) < (double)dt * 1.5 + 1e-6)
            fb_to_ghost();

        if (!g_paused) g_frames++;
    }

    rockets_reset();
    tui_tween_cancel_all();
    tui_song_stop();
    tui_sound_shutdown();
    endwin();
    free(fb); free(ghost); free(drift);
    return 0;
}

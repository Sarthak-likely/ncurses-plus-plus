/* diwali.c — Happy Diwali, 60 FPS, TRUE COLOR, glibc-only.
 * Build: make        Run: ./diwali [--scene N] [--seed S] [--duration T]
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <getopt.h>
#include <math.h>

#define FPS            60
#define FRAME_NS       (1000000000L / FPS)
#define SCENE_DT        0.8
#define RANGOLI_COUNT   7
#define AUTHORED_COUNT 30
#define ACTS            5
#define SCENES_PER_ACT  6
#define NUM_TRAD_CARDS  7
#define CARD_EVERY_N    4
#define NUM_INTERLUDES  3
#define FINALE_DT      10.0
#define SIGNAL_DT       4.0
#define PRE_FINALE_DT   1.2
#define MAX_SLOTS      160
#define MAXP           8192
#define MAXS           1024
#define MAXG            512

#define CARD_BASE_SEC   1.4
#define CARD_SEC_CHAR   0.045
#define CARD_MIN_SEC    3.0
#define CARD_MAX_SEC    5.0

#define INT_BASE_SEC    1.5
#define INT_SEC_CHAR    0.045
#define INT_MIN_SEC     3.0
#define INT_MAX_SEC     6.0

#define PI_F 3.14159265f

typedef struct { uint8_t r, g, b; } rgb_t;
#define RGB(r,g,b) ((rgb_t){(uint8_t)(r),(uint8_t)(g),(uint8_t)(b)})

static const rgb_t C_GOLD   = {255, 220,  90};
static const rgb_t C_ORANGE = {255, 140,  40};
static const rgb_t C_RED    = {255,  60,  60};
static const rgb_t C_WHITE  = {255, 255, 255};
static const rgb_t C_EMER   = { 40, 220, 140};
static const rgb_t C_SAPH   = { 70, 150, 255};
static const rgb_t C_MAG    = {255,  80, 200};
static const rgb_t C_VIOLET = {180,  90, 255};
static const rgb_t C_TEAL   = { 30, 220, 220};
static const rgb_t C_ROSE   = {255, 120, 200};
static const rgb_t C_LIME   = {160, 255,  90};
static const rgb_t C_SKY    = {120, 220, 255};
static const rgb_t C_PEACH  = {255, 180, 120};
static const rgb_t C_MINT   = {160, 255, 200};
static const rgb_t C_DIM    = {170, 150,  80};

static struct termios g_saved;
static int  g_raw = 0;
static int  g_w = 100, g_h = 30;
static volatile sig_atomic_t g_quit = 0;
static void on_sig(int s){ (void)s; g_quit = 1; }

static int term_enter_raw(void){
    if (tcgetattr(STDIN_FILENO, &g_saved) != 0) return -1;
    struct termios t = g_saved;
    t.c_lflag &= ~(ICANON|ECHO|ISIG);
    t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &t) != 0) return -1;
    g_raw = 1; return 0;
}
static void term_leave_raw(void){
    if (g_raw){ tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_saved); g_raw = 0; }
}
static void term_size(void){
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col && ws.ws_row){
        g_w = ws.ws_col; g_h = ws.ws_row;
    }
}

static void out(const char *s, size_t n){
    while (n){
        ssize_t r = write(STDOUT_FILENO, s, n);
        if (r < 0){ if (errno == EINTR) continue; return; }
        s += (size_t)r; n -= (size_t)r;
    }
}
static void outs(const char *s){ out(s, strlen(s)); }

typedef struct { uint8_t ch; uint8_t r, g, b; } cell;
static cell *fb;
static cell *ghost;
static int   fb_n;

static int fb_alloc(void){
    if (g_w <= 0 || g_h <= 0) return -1;
    fb_n = g_w * g_h;
    fb = calloc((size_t)fb_n, sizeof *fb);
    ghost = calloc((size_t)fb_n, sizeof *ghost);
    return (fb && ghost) ? 0 : -1;
}
static void fb_clear(void){ if (fb) memset(fb, 0, (size_t)fb_n * sizeof *fb); }
static void fb_to_ghost(void){
    if (fb && ghost) memcpy(ghost, fb, (size_t)fb_n * sizeof *fb);
}
static void fb_put(int x, int y, uint8_t ch, rgb_t c){
    if (x < 0 || y < 0 || x >= g_w || y >= g_h) return;
    cell *p = &fb[y * g_w + x];
    p->ch = ch; p->r = c.r; p->g = c.g; p->b = c.b;
}
static void fb_crossfade(float k){
    if (k <= 0.0f || !ghost) return;
    if (k > 1.0f) k = 1.0f;
    for (int i = 0; i < fb_n; i++){
        fb[i].r = (uint8_t)(fb[i].r * k + ghost[i].r * (1.0f - k));
        fb[i].g = (uint8_t)(fb[i].g * k + ghost[i].g * (1.0f - k));
        fb[i].b = (uint8_t)(fb[i].b * k + ghost[i].b * (1.0f - k));
        if (k < 0.5f && ghost[i].ch && !fb[i].ch) fb[i].ch = ghost[i].ch;
    }
}
static void fb_present(void){
    char buf[32];
    outs("\033[H");
    int lr=-1, lg=-1, lb=-1;
    for (int i = 0; i < fb_n; i++){
        cell c = fb[i];
        if (c.ch == 0) c.ch = ' ';
        if (c.r!=lr || c.g!=lg || c.b!=lb){
            int n = snprintf(buf, sizeof buf, "\033[38;2;%u;%u;%um",
                             (unsigned)c.r,(unsigned)c.g,(unsigned)c.b);
            if (n > 0) out(buf,(size_t)n);
            lr=c.r; lg=c.g; lb=c.b;
        }
        char ch = (char)c.ch;
        out(&ch,1);
        if ((i+1)%g_w==0 && i+1<fb_n) out("\r\n",2);
    }
    outs("\033[0m");
    fflush(stdout);
}

static float clamp01(float t){ return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
static float smoothstep(float t){ t = clamp01(t); return t*t*(3.0f - 2.0f*t); }
static float ease_out_cubic(float t){ t = clamp01(t); float u = 1.0f - t; return 1.0f - u*u*u; }
static float frand(void){ return (float)rand()/(float)RAND_MAX; }
static float frange(float a, float b){ return a + (b-a)*frand(); }

typedef struct {
    float x, y, vx, vy, life, maxlife;
    uint8_t r, g, b, ch, active;
} particle;
static particle P[MAXP];

static void p_spawn(float x,float y,float vx,float vy,float life,
                    uint8_t r,uint8_t g,uint8_t b,uint8_t ch){
    for (int i=0;i<MAXP;i++) if (!P[i].active){
        P[i].x=x; P[i].y=y; P[i].vx=vx; P[i].vy=vy;
        P[i].life=0; P[i].maxlife=life;
        P[i].r=r; P[i].g=g; P[i].b=b; P[i].ch=ch; P[i].active=1; return;
    }
}

typedef enum {
    BURST_PEONY, BURST_WILLOW, BURST_CHRYS, BURST_PALM,
    BURST_RING, BURST_CROSSETTE, BURST_FISH, BURST_HORSETAIL
} burst_kind_t;

static void p_burst_pattern(float cx, float cy, burst_kind_t kind){
    static const rgb_t pal[] = { C_GOLD,C_ORANGE,C_EMER,C_SAPH,
                                  C_MAG,C_RED,C_TEAL,C_VIOLET,C_WHITE };
    rgb_t base = pal[rand() % (int)(sizeof pal/sizeof pal[0])];
    switch (kind){
    case BURST_PEONY:
        for (int i=0;i<120;i++){
            float a = frand()*2.0f*PI_F;
            float s = frange(3.0f, 9.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.2f,2.0f),
                    base.r, base.g, base.b, '*');
        }
        break;
    case BURST_WILLOW:
        for (int i=0;i<80;i++){
            float a = frand()*2.0f*PI_F;
            float s = frange(1.0f, 4.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.4f, frange(2.0f,2.8f),
                    base.r, base.g, base.b, '.');
        }
        break;
    case BURST_CHRYS:
        for (int i=0;i<160;i++){
            float a = frand()*2.0f*PI_F;
            float s = frange(2.0f, 11.0f);
            uint8_t cch = (i&3) ? '.' : '*';
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(0.8f,1.6f),
                    base.r, base.g, base.b, cch);
        }
        break;
    case BURST_PALM:
        for (int i=0;i<14;i++){
            float a = (float)i/14.0f*2.0f*PI_F;
            for (int j=0;j<10;j++){
                float s = frange(4.0f, 9.0f);
                p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.4f,2.2f),
                        base.r, base.g, base.b, '*');
            }
        }
        break;
    case BURST_RING:
        for (int i=0;i<100;i++){
            float a = (float)i/100.0f*2.0f*PI_F;
            float s = 7.0f;
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, 1.4f,
                    base.r, base.g, base.b, 'o');
        }
        break;
    case BURST_CROSSETTE:
        for (int i=0;i<8;i++){
            float a = (float)i/8.0f*2.0f*PI_F;
            for (int j=0;j<12;j++){
                float s = frange(2.0f, 8.0f);
                p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.0f,1.6f),
                        base.r, base.g, base.b, (j&1)?'*':'+');
            }
        }
        break;
    case BURST_FISH:
        for (int i=0;i<90;i++){
            float a = frand()*2.0f*PI_F;
            float s = frange(1.0f, 6.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.5f, frange(1.6f,2.4f),
                    base.r, base.g, base.b, '~');
        }
        break;
    case BURST_HORSETAIL:
    default:
        for (int i=0;i<70;i++){
            float a = frand()*2.0f*PI_F;
            float s = frange(1.5f, 3.0f);
            p_spawn(cx, cy, cosf(a)*s, sinf(a)*s*0.4f, frange(2.4f,3.2f),
                    base.r, base.g, base.b, '.');
        }
        break;
    }
    for (int i=0;i<12;i++){
        float a = frand()*2.0f*PI_F;
        p_spawn(cx, cy, cosf(a)*frange(0.5f,2.0f), sinf(a)*frange(0.3f,1.0f),
                0.5f, 255, 255, 255, '@');
    }
}
static void p_update(float dt){
    for (int i=0;i<MAXP;i++){
        if (!P[i].active) continue;
        P[i].life += dt;
        if (P[i].life >= P[i].maxlife){ P[i].active=0; continue; }
        P[i].vy += 9.0f*dt;
        P[i].vx *= (1.0f - 1.2f*dt);
        P[i].vy *= (1.0f - 0.9f*dt);
        P[i].x  += P[i].vx*dt;
        P[i].y  += P[i].vy*dt;
    }
}
static void p_draw(void){
    for (int i=0;i<MAXP;i++){
        if (!P[i].active) continue;
        float t = P[i].life / P[i].maxlife;
        rgb_t c = { P[i].r, P[i].g, P[i].b };
        if (t > 0.7f){
            c.r = (uint8_t)(c.r/2); c.g = (uint8_t)(c.g/2); c.b = (uint8_t)(c.b/2);
        }
        fb_put((int)P[i].x, (int)P[i].y, P[i].ch, c);
    }
}

typedef struct {
    float x, y, vy, life, maxlife;
    uint8_t r, g, b, ch, active;
} spark_t;
static spark_t S[MAXS];

static void s_spawn(float x, float y, float vy, float life, rgb_t c, uint8_t ch){
    for (int i=0;i<MAXS;i++) if (!S[i].active){
        S[i].x=x; S[i].y=y; S[i].vy=vy;
        S[i].life=0; S[i].maxlife=life;
        S[i].r=c.r; S[i].g=c.g; S[i].b=c.b; S[i].ch=ch; S[i].active=1;
        return;
    }
}
static void s_update(float dt){
    for (int i=0;i<MAXS;i++){
        if (!S[i].active) continue;
        S[i].life += dt;
        if (S[i].life >= S[i].maxlife){ S[i].active=0; continue; }
        S[i].y += S[i].vy * dt;
        if (S[i].y < 1.0f) S[i].active = 0;
    }
}
static void s_draw(void){
    for (int i=0;i<MAXS;i++){
        if (!S[i].active) continue;
        float t = S[i].life / S[i].maxlife;
        float fade = 1.0f - t;
        rgb_t c = { (uint8_t)(S[i].r*fade), (uint8_t)(S[i].g*fade), (uint8_t)(S[i].b*fade) };
        fb_put((int)S[i].x, (int)S[i].y, S[i].ch, c);
    }
}

typedef struct {
    float x, y, vx, vy, life, maxlife;
    uint8_t r, g, b, ch, active;
} gspark_t;
static gspark_t G[MAXG];

static void g_spawn(float x, float y, float vx, float vy, float life,
                    rgb_t c, uint8_t ch){
    for (int i=0;i<MAXG;i++) if (!G[i].active){
        G[i].x=x; G[i].y=y; G[i].vx=vx; G[i].vy=vy;
        G[i].life=0; G[i].maxlife=life;
        G[i].r=c.r; G[i].g=c.g; G[i].b=c.b; G[i].ch=ch; G[i].active=1;
        return;
    }
}
static void g_update(float dt){
    for (int i=0;i<MAXG;i++){
        if (!G[i].active) continue;
        G[i].life += dt;
        if (G[i].life >= G[i].maxlife){ G[i].active=0; continue; }
        G[i].x += G[i].vx * dt;
        G[i].y += G[i].vy * dt;
    }
}
static void g_draw(void){
    for (int i=0;i<MAXG;i++){
        if (!G[i].active) continue;
        float t = G[i].life / G[i].maxlife;
        float fade = 1.0f - t;
        rgb_t c = { (uint8_t)(G[i].r*fade), (uint8_t)(G[i].g*fade), (uint8_t)(G[i].b*fade) };
        fb_put((int)G[i].x, (int)G[i].y, G[i].ch, c);
    }
}

static void draw_str(int x, int y, const char *s, rgb_t c){
    for (int i=0; s[i]; i++) fb_put(x+i, y, (uint8_t)s[i], c);
}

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
static const glyph5 GLYPH_0 = {" ### ","#  ##","# # #","##  #"," ### "};
static const glyph5 GLYPH_1 = {"  #  "," ##  ","  #  ","  #  "," ### "};
static const glyph5 GLYPH_2 = {" ### ","#   #","  ## "," #   ","#####"};
static const glyph5 GLYPH_3 = {"#### ","    #"," ### ","    #","#### "};
static const glyph5 GLYPH_4 = {"#   #","#   #","#####","    #","    #"};
static const glyph5 GLYPH_5 = {"#####","#    ","#### ","    #","#### "};
static const glyph5 GLYPH_6 = {" ### ","#    ","#### ","#   #"," ### "};
static const glyph5 GLYPH_7 = {"#####","    #","   # ","  #  ","  #  "};
static const glyph5 GLYPH_8 = {" ### ","#   #"," ### ","#   #"," ### "};
static const glyph5 GLYPH_9 = {" ### ","#   #"," ####","    #"," ### "};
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
    case '0': return &GLYPH_0; case '1': return &GLYPH_1; case '2': return &GLYPH_2;
    case '3': return &GLYPH_3; case '4': return &GLYPH_4; case '5': return &GLYPH_5;
    case '6': return &GLYPH_6; case '7': return &GLYPH_7; case '8': return &GLYPH_8;
    case '9': return &GLYPH_9;
    default:  return &GLYPH_SP;
    }
}
static int mini_width(const char *s){
    int i = 0; while (s[i]) i++;
    return i * (MINI_COLS + 1);
}
static void draw_mini(int ox, int oy, const char *s, rgb_t col, int rev){
    int i = 0;
    for (; s[i]; i++){
        if (rev >= 0 && i >= rev) break;
        const glyph5 *g = glyph_for(s[i]);
        for (int r = 0; r < MINI_ROWS; r++)
            for (int c = 0; c < MINI_COLS; c++)
                if ((*g)[r][c] == '#')
                    fb_put(ox + i*(MINI_COLS+1) + c, oy + r, '#', col);
    }
}

static const char BANNER[13][7][8] = {
 {"#   #","#   #","#   #","#####","#   #","#   #","#   #"},
 {" ### ","#   #","#####","#   #","#   #","#   #","#   #"},
 {"#### ","#   #","#### ","#    ","#    ","#    ","#    "},
 {"#### ","#   #","#### ","#    ","#    ","#    ","#    "},
 {"#   #","#   #"," # # ","  #  ","  #  ","  #  ","  #  "},
 {"     ","     ","     ","     ","     ","     ","     "},
 {"#### ","#   #","#   #","#   #","#   #","#   #","#### "},
 {" # "," # "," # "," # "," # "," # "," # "},
 {"#   #","#   #","#   #","# # #","# # #","# # #"," # # "},
 {" ### ","#   #","#####","#   #","#   #","#   #","#   #"},
 {"#    ","#    ","#    ","#    ","#    ","#    ","#####"},
 {" # "," # "," # "," # "," # "," # "," # "},
 {" # "," # "," # "," # "," # ","   "," # "},
};
_Static_assert(sizeof BANNER / sizeof BANNER[0] == 13, "banner glyphs");
_Static_assert(sizeof BANNER[0] / sizeof BANNER[0][0] == 7, "banner rows");
#define BANNER_GLYPHS 13
#define BANNER_ROWS   7
#define BANNER_COLS   6

static void draw_banner_rows(int ox, int oy, int cw, rgb_t c, int rows_visible){
    if (rows_visible <= 0) return;
    if (rows_visible > BANNER_ROWS) rows_visible = BANNER_ROWS;
    if (cw < 1) cw = 1;
    for (int k = 0; k < BANNER_GLYPHS; k++)
        for (int r = 0; r < rows_visible; r++){
            const char *row = BANNER[k][r];
            if (!row) continue;
            for (int cx = 0; row[cx] && cx < 7; cx++)
                if (row[cx] == '#')
                    for (int d = 0; d < cw; d++)
                        fb_put(ox + (k*BANNER_COLS + cx)*cw + d, oy + r, '#', c);
        }
}

#define FRAME_TOP    2
#define FRAME_BOTTOM (g_h - 2)
#define FRAME_LEFT   1
#define FRAME_RIGHT  (g_w - 2)

static void draw_gradient_sky(rgb_t top, rgb_t bot){
    for (int y = 0; y < g_h; y++){
        float t = (g_h > 1) ? (float)y / (float)(g_h - 1) : 0.0f;
        rgb_t c = RGB(top.r + (bot.r - top.r) * t,
                      top.g + (bot.g - top.g) * t,
                      top.b + (bot.b - top.b) * t);
        for (int x = 0; x < g_w; x++) fb_put(x, y, ' ', c);
    }
}
static void draw_vignette(rgb_t base){
    for (int y = 0; y < g_h; y++){
        for (int x = 0; x < g_w; x++){
            float dx = (float)(x - g_w/2) / (g_w/2);
            float dy = (float)(y - g_h/2) / (g_h/2);
            float d  = sqrtf(dx*dx + dy*dy);
            if (d > 0.75f){
                cell *p = &fb[y*g_w + x];
                float k = 1.0f - 0.6f * (d - 0.75f) / 0.75f;
                if (k < 0.4f) k = 0.4f;
                p->r = (uint8_t)(p->r * k + base.r * (1-k) * 0.15f);
                p->g = (uint8_t)(p->g * k + base.g * (1-k) * 0.15f);
                p->b = (uint8_t)(p->b * k + base.b * (1-k) * 0.15f);
            }
        }
    }
}
static void draw_frame(rgb_t c){
    for (int x = FRAME_LEFT; x <= FRAME_RIGHT; x++){
        fb_put(x, FRAME_TOP,    '-', c);
        fb_put(x, FRAME_BOTTOM, '-', c);
    }
    for (int y = FRAME_TOP; y <= FRAME_BOTTOM; y++){
        fb_put(FRAME_LEFT,  y, '|', c);
        fb_put(FRAME_RIGHT, y, '|', c);
    }
    fb_put(FRAME_LEFT,  FRAME_TOP,    '+', c);
    fb_put(FRAME_RIGHT, FRAME_TOP,    '+', c);
    fb_put(FRAME_LEFT,  FRAME_BOTTOM, '+', c);
    fb_put(FRAME_RIGHT, FRAME_BOTTOM, '+', c);
}
static void draw_title_bar(double now, double total, rgb_t c1, rgb_t c2){
    if (g_h < 4) return;
    char timebuf[32];
    int secs = (int)now, tsecs = (int)total;
    snprintf(timebuf, sizeof timebuf, " HAPPY DIWALI  %02d:%02d / %02d:%02d ",
             secs/60, secs%60, tsecs/60, tsecs%60);
    int tw = (int)strlen(timebuf);
    int tx = (g_w - tw) / 2;
    if (tx < FRAME_LEFT + 2) tx = FRAME_LEFT + 2;
    for (int i = 0; i < tw && tx + i < FRAME_RIGHT; i++)
        fb_put(tx + i, FRAME_TOP, (uint8_t)timebuf[i], c1);

    int inner = FRAME_RIGHT - FRAME_LEFT - 3;
    if (inner < 8) return;
    float prog = clamp01((float)(now / total));
    int filled = (int)(prog * inner);
    for (int i = 0; i < inner; i++){
        int x = FRAME_LEFT + 2 + i;
        fb_put(x, FRAME_BOTTOM, (uint8_t)(i < filled ? '=' : '.'), i < filled ? c1 : c2);
    }
    char progbuf[8];
    snprintf(progbuf, sizeof progbuf, " %d%% ", (int)(prog*100.0f));
    int pw = (int)strlen(progbuf);
    int px = (g_w - pw) / 2;
    for (int i = 0; i < pw; i++)
        fb_put(px + i, FRAME_BOTTOM, (uint8_t)progbuf[i], C_GOLD);
}
static void draw_diya_parade(double now, rgb_t glow){
    if (g_h < 6) return;
    int y = FRAME_BOTTOM - 1;
    static const char *sils[] = { " (^)", "<(>", "~^~" };
    int n = (int)(sizeof sils / sizeof sils[0]);
    for (int i = 0; i < n; i++){
        int period = 14 + i*4;
        int shift = (int)(now * (4.0 + i*1.2)) % period;
        for (int j = 0; j < 3; j++){
            int x = FRAME_LEFT + 1 + (((j*(period/n)) + shift) % (FRAME_RIGHT-FRAME_LEFT-2));
            uint8_t ch = (uint8_t)sils[i][j];
            rgb_t col = (ch == '^') ? glow : RGB(200, 120, 40);
            fb_put(x, y, ch, col);
        }
    }
}
static void apply_fade(float k){
    if (k <= 0.0f) return;
    if (k > 1.0f) k = 1.0f;
    for (int i = 0; i < fb_n; i++){
        fb[i].r = (uint8_t)(fb[i].r * (1.0f - k));
        fb[i].g = (uint8_t)(fb[i].g * (1.0f - k));
        fb[i].b = (uint8_t)(fb[i].b * (1.0f - k));
    }
}

typedef struct { rgb_t primary, secondary, accent; } act_palette_t;
static const act_palette_t ACT_PAL[ACTS] = {
    { C_SAPH, C_VIOLET, C_MINT },
    { C_EMER, C_LIME,   C_GOLD },
    { C_GOLD, C_ORANGE, C_ROSE },
    { C_RED,  C_ORANGE, C_GOLD },
    { C_MAG,  C_GOLD,   C_WHITE },
};

static void draw_rangoli(int variant, float phase, int frame){
    phase = ease_out_cubic(phase);
    int cx = g_w/2, cy = g_h/2 + 1;
    float rmax = (float)((g_w < g_h*2) ? g_w/2 : g_h);
    if (rmax > 40.0f) rmax = 40.0f;
    if (rmax < 3.0f)  rmax = 3.0f;
    static const rgb_t rings[6] = { C_RED, C_ORANGE, C_GOLD, C_EMER, C_SAPH, C_MAG };
    int fold = 4 + (variant % 4) * 2;
    int pan = (int)(phase * 3.0f) - 1;
    for (int y = FRAME_TOP + 1; y < FRAME_BOTTOM; y++){
        for (int x = FRAME_LEFT + 1; x < FRAME_RIGHT; x++){
            float dx = (float)(x-cx-pan);
            float dy = (float)(y-cy)*2.0f;
            float r  = sqrtf(dx*dx+dy*dy);
            float rn = r/rmax;
            if (rn > 1.0f) continue;
            float a  = atan2f(dy,dx);
            int hit = 0;
            switch (variant){
            case 0:
                if (rn > phase) continue;
                hit = (cosf(6.0f*a) > 0.55f) || (rn < 0.15f);
                break;
            case 1:
                {
                    float swept = (a + 2.0f*PI_F) / (2.0f*PI_F);
                    if (swept > phase) continue;
                    hit = fabsf(sinf(8.0f*a + rn*6.0f)) > 0.6f;
                }
                break;
            case 2:
                if (rn > phase) continue;
                hit = (fabsf(cosf(4.0f*a)) > 0.85f) || (rn < 0.2f);
                break;
            case 3:
                if (rn > phase) continue;
                hit = cosf(8.0f*a) > 0.4f;
                break;
            case 4:
                hit = (((int)(x/2 + y/2 + frame/2)) & 1) && (rn < phase);
                break;
            case 5:
                {
                    int ring = (int)(rn * 6.0f);
                    float rp = (float)ring / 6.0f;
                    if (rp > phase) continue;
                    hit = (((int)(a * fold / PI_F + 100)) & 1);
                }
                break;
            default:
                if (rn > phase) continue;
                hit = (cosf(fold * a + rn * 4.0f) > 0.2f);
                break;
            }
            if (!hit) continue;
            int ci = (int)(rn*6.0f); if (ci>5) ci=5; if (ci<0) ci=0;
            char ch = ((x+y+frame)&1)?'*':'o';
            fb_put(x,y,(uint8_t)ch,rings[ci]);
        }
    }
    if (phase > 0.6f){
        fb_put(cx,cy,'O',C_GOLD);
        fb_put(cx,cy-1,'*',C_WHITE);
    }
}

typedef struct { rgb_t c1, c2; char ch1, ch2; int pat; } authored_t;
static const authored_t AUTHORED[AUTHORED_COUNT] = {
 {{255,214,102},{255, 80, 30},'*','.', 0},
 {{ 40,220,140},{ 10, 90, 60},'#',' ', 1},
 {C_ROSE,       {120, 10, 90},'o','.', 2},
 {{255,220, 90},{230,170, 40},'*','+', 3},
 {{ 70,150,255},{ 10, 40,140},'#','.', 4},
 {{ 30,220,220},{  5, 80, 90},'~',' ', 5},
 {{255, 60, 60},{120, 10, 20},'*','.', 6},
 {{180, 90,255},{ 60, 10,120},'o','.', 7},
 {{255,180,120},{200,100, 40},'O','o', 8},
 {{255,120,200},{200, 30,150},'*','.', 9},
 {C_LIME,       { 80,140, 20},'+',' ',10},
 {{255,255,255},{255,200,120},'|','/',11},
 {{ 40,220,140},{160,255,200},'/','\\',12},
 {{255,220, 90},{255,140, 40},'.',' ',13},
 {{255, 60, 60},{255,180,120},'/','\\',14},
 {{ 70,150,255}, C_SKY,       '+',' ',15},
 {{255, 80,200},{255,220, 90},'*','.',16},
 {{ 30,220,220},{160,255,255},'/','\\',17},
 {{255,214,102},{120, 80, 20},'#',' ',18},
 {{180, 90,255},{255,180,230},'o','O',19},
 {{255,140, 40},{255,220, 90},'>','<',20},
 {{ 40,220,140},{ 10, 90, 60},'(',')',21},
 {C_RED,        C_WHITE,      '*','+',22},
 {C_PEACH,      C_GOLD,       '=','~',23},
 {C_SAPH,       C_WHITE,      '#',' ',24},
 {C_VIOLET,     C_MINT,       '@','.',25},
 {{ 40,220,140},{ 10, 60, 30},'0','1',26},
 {{255,220, 90},{255,140, 40},'*','.',27},
 {{255,120,200},{ 40,220,140},'*','o',28},
 {{255,255,255},{255,220, 90},'*','.',29},
};
_Static_assert(sizeof AUTHORED / sizeof AUTHORED[0] == AUTHORED_COUNT, "authored count");

#define IS_IN_FRAME(x,y) ((x) > FRAME_LEFT && (x) < FRAME_RIGHT && (y) > FRAME_TOP && (y) < FRAME_BOTTOM)

static void draw_authored(int k, float phase_raw, int frame){
    if (k < 0) k = 0;
    if (k >= AUTHORED_COUNT) k = AUTHORED_COUNT - 1;
    const authored_t *s = &AUTHORED[k];
    int cx = g_w/2, cy = g_h/2;
    float phase = smoothstep(phase_raw);
    int pan = (int)(phase * 4.0f) - 2;

    switch (s->pat){
    case 0: {
        for (int i=0;i<fb_n;i++){
            int x = i%g_w, y = i/g_w;
            if (!IS_IN_FRAME(x,y)) continue;
            float dx=(float)(x-cx-pan), dy=(float)(y-cy)*2.0f;
            float r=sqrtf(dx*dx+dy*dy); float a=atan2f(dy,dx);
            if (r > phase*(g_h<g_w?g_h:g_w)/2) continue;
            if (fabsf(sinf(3.0f*a + r*0.6f)) > 0.6f)
                fb_put(x,y,(uint8_t)s->ch1, ((i/3+frame)&1)?s->c1:s->c2);
        }
        break; }
    case 1: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++)
                if (((x/2)+(y)+((int)(phase*8)))&1)
                    fb_put(x,y,(uint8_t)s->ch1, ((x+y)&1)?s->c1:s->c2);
        break; }
    case 2: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                int d = abs(x-cx-pan)+abs(y-cy);
                int lim = (int)(phase*(cx<cy?cx:cy)*2.0f);
                if (d==lim) fb_put(x,y,(uint8_t)s->ch1,s->c1);
                else if (d==lim-2) fb_put(x,y,(uint8_t)s->ch2,s->c2);
            }
        break; }
    case 3: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                float dx=(float)(x-cx-pan), dy=(float)(y-cy)*2.0f;
                float r=sqrtf(dx*dx+dy*dy), a=atan2f(dy,dx);
                float star = cosf(5.0f*a);
                float lim = phase*(g_h/2);
                if (r < lim && (star > 0.3f || r < 2.0f))
                    fb_put(x,y,(uint8_t)s->ch1, (r<lim/2)?s->c1:s->c2);
            }
        break; }
    case 4: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++)
                if ((((x+y+frame/2)&3)==0) && ((x*3-y+frame)&7) < 8*phase)
                    fb_put(x,y,(uint8_t)s->ch1,s->c1);
        break; }
    case 5: {
        int amp = (int)(phase*(g_h/4));
        for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
            int y = cy + (int)(sinf((float)x*0.3f + (float)frame*0.15f)*amp);
            if (y > FRAME_TOP && y+1 < FRAME_BOTTOM){
                fb_put(x,y,(uint8_t)s->ch1,s->c1);
                fb_put(x,y+1,(uint8_t)s->ch2,s->c2);
            }
        }
        break; }
    case 6: {
        for (int i=0;i<fb_n;i++){
            int x=i%g_w, y=i/g_w;
            if (!IS_IN_FRAME(x,y)) continue;
            float dx=(float)(x-cx), dy=(float)(y-cy)*2.0f;
            float r=sqrtf(dx*dx+dy*dy);
            if (r > phase*(g_h/2)) continue;
            int ring = (int)r;
            if ((ring+frame)&1) fb_put(x,y,(uint8_t)s->ch1, ring&1?s->c1:s->c2);
        }
        break; }
    case 7: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                int hx = (x + ((y&1)?0:3)) / 6;
                int hy = y / 4;
                if ((hx+hy+frame)&1 && hx*4 < phase*g_w/2)
                    fb_put(x,y,(uint8_t)s->ch1, ((hx+hy)&1)?s->c1:s->c2);
            }
        break; }
    case 8: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                float dx=(float)(x-cx), dy=(float)(y-cy)*2.0f;
                int r = (int)sqrtf(dx*dx+dy*dy);
                int lim = (int)(phase*g_h/2);
                if (r < lim && (r%3)==(frame/2)%3)
                    fb_put(x,y,(uint8_t)((r&1)?s->ch1:s->ch2), (r&1)?s->c1:s->c2);
            }
        break; }
    case 9: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                float dx=(float)(x-cx), dy=(float)(y-cy)*2.0f;
                float r=sqrtf(dx*dx+dy*dy), a=atan2f(dy,dx);
                if (r > phase*g_h/2) continue;
                if (cosf(8.0f*a) > 0.4f) fb_put(x,y,(uint8_t)s->ch1,s->c1);
            }
        break; }
    case 10: {
        int step = (int)(2 + (1.0f-phase)*6);
        if (step < 1) step = 1;
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y+=step)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x+=step)
                fb_put(x,y,(uint8_t)s->ch1, ((x/step+y/step)&1)?s->c1:s->c2);
        break; }
    case 11: {
        for (int i=0;i<48;i++){
            float a = (float)i/48.0f*2.0f*PI_F;
            float len = phase*(g_h<g_w?g_h:g_w)/2;
            for (float r=2.0f;r<len;r+=1.0f){
                int x = cx + (int)(cosf(a)*r);
                int y = cy + (int)(sinf(a)*r/2.0f);
                if (IS_IN_FRAME(x,y))
                    fb_put(x,y,(uint8_t)s->ch1, (i&1)?s->c1:s->c2);
            }
        }
        break; }
    case 12: {
        for (int x=FRAME_LEFT+1;x<FRAME_LEFT+1+(int)(phase*(FRAME_RIGHT-FRAME_LEFT-2));x++){
            int y = cy + (int)(sinf((float)x*0.8f + (float)frame*0.2f)*(g_h/3));
            if (IS_IN_FRAME(x,y))
                fb_put(x,y,(uint8_t)((x&1)?s->ch1:s->ch2), (x&1)?s->c1:s->c2);
        }
        break; }
    case 13: {
        int sp = 4;
        for (int y=FRAME_TOP+2;y<FRAME_BOTTOM;y+=sp)
            for (int x=FRAME_LEFT+2;x<FRAME_RIGHT;x+=sp)
                if (((x/sp+y/sp+frame/3)&1) && (float)(x+y)/g_w < phase*4.0f)
                    fb_put(x,y,(uint8_t)s->ch1,s->c1);
        break; }
    case 14: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                int tri = (x + y) % 8;
                if (tri<4 && (float)(x+y)/g_w < phase*4.0f)
                    fb_put(x,y,(uint8_t)((tri&1)?s->ch1:s->ch2), (tri&1)?s->c1:s->c2);
            }
        break; }
    case 15: {
        int sp = 6;
        for (int y=FRAME_TOP+2;y<FRAME_BOTTOM;y+=sp)
            for (int x=FRAME_LEFT+2;x<FRAME_RIGHT;x+=sp){
                if ((float)(x+y)/g_w > phase*4.0f) continue;
                fb_put(x,y,(uint8_t)s->ch1,s->c1);
                fb_put(x+1,y,(uint8_t)'|',s->c1);
                fb_put(x-1,y,(uint8_t)'|',s->c1);
                fb_put(x,y+1,(uint8_t)'-',s->c1);
                fb_put(x,y-1,(uint8_t)'-',s->c1);
            }
        break; }
    case 16: {
        int seed = frame/3;
        for (int i=0;i<8;i++){
            float a = (float)((i*47 + seed*13) % 360) * PI_F / 180.0f;
            int cx2 = (int)((g_w*0.15)+(i*0.09f)*g_w);
            int cy2 = (int)((g_h*0.3)+(i&1)*(g_h*0.3));
            for (int d=1;d<(int)(phase*8);d++){
                int x = cx2 + (int)(cosf(a)*d*2);
                int y = cy2 + (int)(sinf(a)*d);
                if (IS_IN_FRAME(x,y))
                    fb_put(x,y,(uint8_t)((d&1)?s->ch1:s->ch2),(i&1)?s->c1:s->c2);
            }
        }
        break; }
    case 17: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                if (((x/2+y)&1) && (float)x/g_w < phase)
                    fb_put(x,y,(uint8_t)(((x+y)&2)?s->ch1:s->ch2),((x+y)&2)?s->c1:s->c2);
            }
        break; }
    case 18: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++)
                if ((((x*7+y*3+frame/2)^(x*y)) % 5) == 0 && (float)x/g_w < phase)
                    fb_put(x,y,(uint8_t)s->ch1,s->c1);
        break; }
    case 19: {
        for (int i=0;i<20;i++){
            int bx = FRAME_LEFT + 2 + (i*37)%(FRAME_RIGHT-FRAME_LEFT-4);
            int by = FRAME_BOTTOM - ((i*13 + frame*2) % (FRAME_BOTTOM-FRAME_TOP+8));
            if (!IS_IN_FRAME(bx,by)) continue;
            int rad = 1 + (i%3);
            for (int dy=-rad;dy<=rad;dy++) for (int dx=-rad;dx<=rad;dx++)
                if (dx*dx+dy*dy <= rad*rad)
                    fb_put(bx+dx,by+dy,(uint8_t)((rad==1)?s->ch1:s->ch2),
                           (i&1)?s->c1:s->c2);
        }
        break; }
    case 20: {
        int dir = (int)(phase*4) & 1;
        for (int y=FRAME_TOP+2;y<FRAME_BOTTOM-2;y+=3)
            for (int x=FRAME_LEFT+2;x<FRAME_RIGHT-2;x+=5){
                fb_put(x,y,(uint8_t)(dir?s->ch1:s->ch2), dir?s->c1:s->c2);
                fb_put(x+1,y+1,(uint8_t)'\\',dir?s->c1:s->c2);
                fb_put(x+1,y-1,(uint8_t)'/', dir?s->c1:s->c2);
            }
        break; }
    case 21: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                int sy = y/2;
                int sx = (x + (sy&1)*2)/4;
                if (((sx+sy)&1) && (float)y/g_h < phase)
                    fb_put(x,y,(uint8_t)((sx&1)?s->ch1:s->ch2),(sx&1)?s->c1:s->c2);
            }
        break; }
    case 22: {
        for (int i=0;i<60;i++){
            int px = FRAME_LEFT + 2 + (i*53 + frame*2*(1+i%3)) % (FRAME_RIGHT-FRAME_LEFT-4);
            int py = FRAME_TOP + 2 + (i*29 + frame) % (FRAME_BOTTOM-FRAME_TOP-4);
            if ((float)i/60.0f > phase) continue;
            rgb_t c = (i%3==0)?s->c1:(i%3==1)?s->c2:C_WHITE;
            char ch = (i%2)?s->ch1:s->ch2;
            fb_put(px,py,(uint8_t)ch,c);
        }
        break; }
    case 23: {
        int x_end = FRAME_LEFT + 1 + (int)(phase*(FRAME_RIGHT-FRAME_LEFT-2));
        for (int x=FRAME_LEFT+1;x<x_end;x++){
            int y = cy + (int)(sinf((float)x*0.15f + (float)frame*0.1f)*(g_h/3));
            if (y > FRAME_TOP && y+1 < FRAME_BOTTOM){
                fb_put(x,y,(uint8_t)s->ch1,s->c1);
                fb_put(x,y+1,(uint8_t)s->ch2,s->c2);
            }
        }
        break; }
    case 24: {
        for (int by=FRAME_TOP+1;by<FRAME_BOTTOM-4;by+=4)
            for (int bx=FRAME_LEFT+1;bx<FRAME_RIGHT-4;bx+=4){
                uint32_t v = (uint32_t)((bx*73856093u) ^ (by*19349663u) ^ ((uint32_t)frame*83492791u));
                if ((float)(bx+by)/(float)(FRAME_RIGHT+FRAME_BOTTOM) > phase) continue;
                if (v & 0x1000){
                    for (int yy=0;yy<4;yy++) for (int xx=0;xx<4;xx++)
                        fb_put(bx+xx, by+yy, (uint8_t)s->ch1, (v&0x2)?s->c1:s->c2);
                }
            }
        break; }
    case 25: {
        for (int i=0;i<fb_n;i++){
            int x=i%g_w, y=i/g_w;
            if (!IS_IN_FRAME(x,y)) continue;
            float dx=(float)(x-cx), dy=(float)(y-cy)*2.0f;
            float r=sqrtf(dx*dx+dy*dy); float a=atan2f(dy,dx);
            float sw = a + r*0.2f - (float)frame*0.05f;
            if (r > phase*g_h/2) continue;
            if (fabsf(sinf(sw*3.0f)) > 0.5f)
                fb_put(x,y,(uint8_t)s->ch1,((int)r&1)?s->c1:s->c2);
        }
        break; }
    case 26: {
        for (int col=FRAME_LEFT+2;col<FRAME_RIGHT;col+=2){
            int len = (int)(((col*17 + frame*3) % (FRAME_BOTTOM-FRAME_TOP)) * phase);
            for (int y=0;y<len;y++){
                int py = FRAME_TOP + 1 + y;
                if (py >= FRAME_BOTTOM) break;
                fb_put(col, py, (uint8_t)(((y*7+col+frame)&1)?s->ch1:s->ch2),
                       y==len-1?s->c1:s->c2);
            }
        }
        break; }
    case 27: {
        for (int a=0;a<360;a+=6){
            float rad = (float)a*PI_F/180.0f;
            for (float r=2.0f;r<phase*(g_h/2);r+=1.0f){
                int x = cx + (int)(cosf(rad)*r);
                int y = cy + (int)(sinf(rad)*r/2.0f);
                if (IS_IN_FRAME(x,y))
                    fb_put(x,y,(uint8_t)((a/6)&1?s->ch1:s->ch2),
                           ((a/6)&1)?s->c1:s->c2);
            }
        }
        break; }
    case 28: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y++)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x++){
                float dx=(float)(x-cx), dy=(float)(y-cy)*2.0f;
                float r=sqrtf(dx*dx+dy*dy), a=atan2f(dy,dx);
                if (r > phase*g_h/2) continue;
                if (r > 3.0f && cosf(7.0f*a) > 0.3f)
                    fb_put(x,y,(uint8_t)((r<phase*g_h/3)?s->ch1:s->ch2),
                           (r<phase*g_h/3)?s->c1:s->c2);
            }
        break; }
    case 29: {
        for (int y=FRAME_TOP+1;y<FRAME_BOTTOM;y+=2)
            for (int x=FRAME_LEFT+1;x<FRAME_RIGHT;x+=2){
                uint32_t v = (uint32_t)((x*73856093u)^(y*19349663u)^((uint32_t)frame*2654435761u));
                if ((v & 0x1f) && ((float)((v>>8)&0xff)/255.0f) < phase)
                    fb_put(x,y,(uint8_t)s->ch1, (v&0x10)?s->c1:s->c2);
            }
        break; }
    default: break;
    }
}

static const char *TRADITIONS[NUM_TRAD_CARDS] = {
    "CLEAN HOMES","LIGHT DIYAS","DRAW RANGOLI","SHARE SWEETS",
    "GIVE GIFTS","LIGHT CANDLES","FIREWORKS",
};
_Static_assert(sizeof TRADITIONS / sizeof TRADITIONS[0] == NUM_TRAD_CARDS, "card count");

static const char *PICTO[NUM_TRAD_CARDS][6] = {
 { "  |   "," / \\  ","/   \\ ","|   | ","|[] | ","|___| " },
 { "  ^   "," (*)  "," ( )  ","  |   "," /_\\  ","      " },
 { "  . . "," . * . ","* . *."," . * . ","  . . ","      " },
 { " (o)(o)","(o)(o) ","\\____/","      ","      ","      " },
 { " ____ ","|_#_| ","|_#_| ","|___| ","      ","      " },
 { "  |   ","  |   ","  |   "," [=]  ","      ","      " },
 { " *  * ","  *  *"," *.*  "," *.*  ","  *   "," *  * " },
};

static float card_duration_for(const char *line){
    int len = (int)strlen(line);
    float d = CARD_BASE_SEC + (float)len * CARD_SEC_CHAR;
    if (d < CARD_MIN_SEC) d = CARD_MIN_SEC;
    if (d > CARD_MAX_SEC) d = CARD_MAX_SEC;
    return d;
}

static void draw_tradition_card(int idx, double el){
    if (idx < 0) idx = 0;
    if (idx >= NUM_TRAD_CARDS) idx = NUM_TRAD_CARDS - 1;
    const char *line = TRADITIONS[idx];
    int L = (int)strlen(line);

    float slide = ease_out_cubic((float)(el / 0.4));
    int slide_px = (int)((1.0f - slide) * 8.0f);

    const char *head = "WHAT PEOPLE DO IN DIWALI";
    int head_w = mini_width(head);
    int hx = (g_w - head_w)/2; if (hx < 0) hx = 0;
    int hy = 4 + slide_px;
    if (head_w <= g_w - 2 && g_h >= 16){
        int hrev = (int)(el * 20.0);
        int hl = (int)strlen(head);
        if (hrev > hl) hrev = hl;
        draw_mini(hx, hy, head, C_ORANGE, hrev);
    } else {
        int hl = (int)strlen(head);
        int hxs = (g_w - hl)/2; if (hxs < 0) hxs = 0;
        draw_str(hxs, hy, head, C_ORANGE);
    }

    int body_w = mini_width(line);
    int ly = g_h/2 - MINI_ROWS/2 + slide_px;
    if (ly < 8) ly = 8;

    int pstart_x = 0, pstart_y = 0;
    int show_picto = (g_h >= 18);
    if (show_picto){
        int px = (g_w - body_w)/2 - 10;
        if (px > FRAME_LEFT + 1){
            pstart_x = px;
            pstart_y = ly - 1;
        } else {
            pstart_x = (g_w - 6)/2;
            pstart_y = ly - 8;
        }
    }
    if (show_picto && pstart_y > FRAME_TOP + 1){
        float pscore = clamp01((float)(el / 0.4f));
        rgb_t pc = RGB((uint8_t)(C_ORANGE.r*pscore),
                       (uint8_t)(C_ORANGE.g*pscore),
                       (uint8_t)(C_ORANGE.b*pscore));
        for (int r = 0; r < 6; r++){
            for (int c = 0; c < 7; c++){
                char ch = PICTO[idx][r][c];
                if (ch != 0 && ch != ' ')
                    fb_put(pstart_x + c, pstart_y + r, (uint8_t)ch, pc);
            }
        }
    }

    if (body_w <= g_w - 2 && g_h >= 16){
        int lx = (g_w - body_w)/2; if (lx < 0) lx = 0;
        int reveal_total = (int)strlen(line);
        for (int i = 0; i < reveal_total; i++){
            float st = 0.3f + (float)i * 0.08f;
            float a  = clamp01(((float)el - st) / 0.15f);
            if (a <= 0.0f) continue;
            const glyph5 *g = glyph_for(line[i]);
            rgb_t col = RGB((uint8_t)(C_GOLD.r*a), (uint8_t)(C_GOLD.g*a), (uint8_t)(C_GOLD.b*a));
            for (int r = 0; r < MINI_ROWS; r++)
                for (int c = 0; c < MINI_COLS; c++)
                    if ((*g)[r][c] == '#')
                        fb_put(lx + i*(MINI_COLS+1) + c, ly + r, '#', col);
        }
    } else {
        int lx = (g_w - L)/2; if (lx < 0) lx = 0;
        int rev = (int)(el * 20.0);
        if (rev > L) rev = L;
        if (rev < 0) rev = 0;
        for (int i = 0; i < rev; i++)
            fb_put(lx + i, ly, (uint8_t)line[i], C_GOLD);
    }

    float slide_rule = clamp01(((float)el - 0.6f) / 0.4f);
    int rl = (int)(slide_rule * (g_w/3));
    if (rl > 4){
        int rx = (g_w - rl)/2; if (rx < 0) rx = 0;
        int ry = g_h - 5;
        if (ry > 8){
            for (int i = 0; i < rl; i++)
                fb_put(rx + i, ry, (uint8_t)'~', RGB(120, 90, 30));
        }
    }
}

static const char *INTERLUDES[NUM_INTERLUDES] = {
    "Diwali is the festival of lights. We light diyas to welcome prosperity.",
    "Homes are cleaned, decorated, and rangoli is drawn at the door.",
    "Sweets are shared, gifts are given, and fireworks fill the sky.",
};
static int count_wrapped_rows(const char *txt, int cpr){
    int n = (int)strlen(txt);
    if (cpr < 1) cpr = 1;
    return (n + cpr - 1) / cpr;
}
static float interlude_duration_for(const char *txt, int cpr){
    int n = (int)strlen(txt);
    int rows = count_wrapped_rows(txt, cpr);
    float d = INT_BASE_SEC + (float)n * INT_SEC_CHAR + (float)rows * 0.5f;
    if (d < INT_MIN_SEC) d = INT_MIN_SEC;
    if (d > INT_MAX_SEC) d = INT_MAX_SEC;
    return d;
}
static void draw_interlude(int i, double el){
    if (i < 0) i = 0;
    if (i >= NUM_INTERLUDES) i = NUM_INTERLUDES - 1;
    const char *txt = INTERLUDES[i];
    int L = (int)strlen(txt);

    const char *head = "~ Diwali ~";
    int hl = (int)strlen(head);
    int hx = (g_w - hl)/2; if (hx < 0) hx = 0;
    draw_str(hx, 4, head, C_ORANGE);

    int chars_per_row = g_w - 6;
    if (chars_per_row < 12) chars_per_row = 12;
    int rows = count_wrapped_rows(txt, chars_per_row);
    int y0 = g_h/2 - rows/2;
    if (y0 < 6) y0 = 6;

    int y = y0;
    int k = 0;
    while (k < L){
        int row_chars = chars_per_row;
        if (k + row_chars > L) row_chars = L - k;
        if (k + row_chars < L){
            int j = k + row_chars;
            while (j > k && txt[j] != ' ') j--;
            if (j > k) row_chars = j - k;
        }
        char rowbuf[512];
        int rc = 0;
        for (int m = 0; m < row_chars && rc < (int)sizeof rowbuf - 1; m++)
            rowbuf[rc++] = txt[k + m];
        rowbuf[rc] = 0;
        int rx = (g_w - rc)/2; if (rx < 0) rx = 0;
        for (int m = 0; m < rc; m++){
            float st = (float)(k + m) * 0.020f;
            float a  = clamp01(((float)el - st) / 0.10f);
            if (a <= 0.0f) continue;
            rgb_t col = RGB((uint8_t)(C_GOLD.r*a), (uint8_t)(C_GOLD.g*a), (uint8_t)(C_GOLD.b*a));
            fb_put(rx + m, y, (uint8_t)rowbuf[m], col);
        }
        y++;
        k += row_chars;
        while (txt[k] == ' ') k++;
        if (y >= FRAME_BOTTOM - 1) break;
    }
}

static int g_finale_shocked = 0;

static void draw_finale(double el){
    if (el < PRE_FINALE_DT){
        float pulse = 0.5f + 0.5f * sinf((float)el * 6.0f);
        int cx = g_w/2, cy = g_h/2;
        rgb_t col = RGB((uint8_t)(C_GOLD.r * pulse), (uint8_t)(C_GOLD.g * pulse),
                        (uint8_t)(C_GOLD.b * pulse));
        fb_put(cx, cy,   'O', col);
        fb_put(cx, cy-1, '^', C_WHITE);
        fb_put(cx-1, cy, '(', RGB(180, 110, 40));
        fb_put(cx+1, cy, ')', RGB(180, 110, 40));
        return;
    }

    double cdel = el - PRE_FINALE_DT;
    if (cdel < 1.5){
        int n = (int)(cdel / 0.5);
        int v = 3 - n;
        if (v < 1) v = 1;
        char num[8];
        snprintf(num, sizeof num, "%d", v);
        int cw = 4;
        int tw = (int)strlen(num) * (MINI_COLS + 1) * cw;
        int tx = g_w/2 - tw/2;
        int ty = g_h/2 - (MINI_ROWS * cw) / 2;
        if (ty < FRAME_TOP + 2) ty = FRAME_TOP + 2;
        const glyph5 *g = glyph_for(num[0]);
        for (int r = 0; r < MINI_ROWS; r++)
            for (int c = 0; c < MINI_COLS; c++)
                if ((*g)[r][c] == '#')
                    for (int dy = 0; dy < cw; dy++)
                        for (int dx = 0; dx < cw; dx++)
                            fb_put(tx + c*cw + dx, ty + r*cw + dy, '#', C_GOLD);
        return;
    }

    if (cdel < 2.5){
        if (!g_finale_shocked){ p_burst_pattern(g_w/2, g_h/2, BURST_PEONY); g_finale_shocked = 1; }
        float rad = (float)(cdel - 1.5) * 25.0f;
        int ri = (int)rad;
        for (int i=0;i<fb_n;i++){
            int x=i%g_w, y=i/g_w;
            if (!IS_IN_FRAME(x,y)) continue;
            float dx=(float)(x-g_w/2), dy=(float)(y-g_h/2)*2.0f;
            int d = (int)sqrtf(dx*dx+dy*dy);
            if (d >= ri-2 && d <= ri){
                fb_put(x,y,'*',C_WHITE);
            }
        }
        return;
    }

    int cw = g_w / (BANNER_GLYPHS * BANNER_COLS);
    if (cw < 1) cw = 1;
    if (cw > 2) cw = 2;
    int bw = BANNER_GLYPHS * BANNER_COLS * cw;
    int bx = (g_w - bw)/2; if (bx < 0) bx = 0;
    int by = g_h/2 - BANNER_ROWS/2;
    if (by < 4) by = 4;
    if (by + BANNER_ROWS >= FRAME_BOTTOM - 1) by = FRAME_BOTTOM - BANNER_ROWS - 1;

    double bdel = cdel - 2.5;
    int row_visible = (int)(bdel / 0.30);
    if (row_visible < 0) row_visible = 0;
    if (row_visible > BANNER_ROWS) row_visible = BANNER_ROWS;
    draw_banner_rows(bx, by, cw, C_GOLD, row_visible);

    if (row_visible == BANNER_ROWS){
        double since_done = bdel - BANNER_ROWS * 0.30;
        if (since_done > 0.2){
            float pulse = 0.6f + 0.4f * sinf((float)since_done * 5.0f);
            const char *FAREWELL = "!!  Happy Diwali  !!";
            int L = (int)strlen(FAREWELL);
            int mx = (g_w - L)/2; if (mx < 0) mx = 0;
            int fy = by + BANNER_ROWS + 1;
            if (fy < FRAME_BOTTOM){
                for (int i = 0; i < L; i++){
                    rgb_t col = RGB((uint8_t)(C_ORANGE.r*pulse),
                                    (uint8_t)(C_ORANGE.g*pulse),
                                    (uint8_t)(C_ORANGE.b*pulse));
                    fb_put(mx + i, fy, (uint8_t)FAREWELL[i], col);
                }
            }
        }
    }
}

static void draw_signal_loss(double el){
    float P01 = clamp01((float)(el / (double)SIGNAL_DT));
    static const char GLYPHS[] = "0123456789ABCDEF@#$%&*";
    const int nglyphs = (int)sizeof GLYPHS - 1;

    const float fade_start = 0.55f;
    const float drift_end  = 0.90f;

    for (int y = 0; y < g_h; y++){
        for (int x = 0; x < g_w; x++){
            uint32_t h = (uint32_t)x*73856093u ^ (uint32_t)y*19349663u
                       ^ (uint32_t)(el * 1000.0);
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            float hf = (float)(h & 0xffff) / 65535.0f;

            if (P01 < fade_start){
                float keep = 1.0f - (P01 / fade_start);
                if (hf > keep){
                    fb_put(x, y, ' ', RGB(0,0,0));
                } else {
                    char ch = GLYPHS[h % (uint32_t)nglyphs];
                    rgb_t col = ((h & 0x40) ? C_GOLD : C_ORANGE);
                    fb_put(x, y, (uint8_t)ch, col);
                }
            } else if (P01 < drift_end){
                float t = (P01 - fade_start) / (drift_end - fade_start);
                float drift = t * 20.0f * (1.0f + hf);
                int ny = y - (int)drift;
                if (ny < 0) continue;
                float keep = 1.0f - t;
                if (hf > keep) continue;
                char ch = GLYPHS[h % (uint32_t)nglyphs];
                rgb_t col = ((h & 0x40) ? C_GOLD : C_ORANGE);
                fb_put(x, ny, (uint8_t)ch, col);
            }
        }
    }
    if (P01 >= 0.75f){
        float k = (P01 - 0.75f) / 0.25f;
        float a = 1.0f - k;
        if (a > 0.0f){
            int cx = g_w/2, cy = g_h/2;
            rgb_t col = RGB((uint8_t)(C_GOLD.r*a), (uint8_t)(C_GOLD.g*a), (uint8_t)(C_GOLD.b*a));
            fb_put(cx, cy,   'O', col);
            fb_put(cx, cy-1, '^', col);
            fb_put(cx-1, cy, '(', RGB((uint8_t)(200*a),(uint8_t)(120*a),(uint8_t)(40*a)));
            fb_put(cx+1, cy, ')', RGB((uint8_t)(200*a),(uint8_t)(120*a),(uint8_t)(40*a)));
        }
    }
}

typedef enum {
    PH_RANGOLI, PH_AUTHORED, PH_TRAD, PH_INTERLUDE, PH_FINALE, PH_SIGNAL
} phase_t;
typedef struct { phase_t what; int idx; float dur; int act; } slot_t;
typedef struct { phase_t what; int idx; float el; float dur; int act; } step_t;

typedef struct {
    slot_t slots[MAX_SLOTS];
    int    n;
    double total;
} timeline_t;

static void build_timeline(timeline_t *tl){
    int s = 0;
    for (int k = 0; k < RANGOLI_COUNT; k++){
        tl->slots[s++] = (slot_t){ .what=PH_RANGOLI, .idx=k, .dur=(float)SCENE_DT, .act=0 };
    }
    int card = 0;
    for (int k = 0; k < AUTHORED_COUNT; k++){
        int act = k / SCENES_PER_ACT;
        tl->slots[s++] = (slot_t){ .what=PH_AUTHORED, .idx=k, .dur=(float)SCENE_DT, .act=act };
        if ((k+1) % CARD_EVERY_N == 0 && card < NUM_TRAD_CARDS){
            tl->slots[s++] = (slot_t){ .what=PH_TRAD, .idx=card,
                                       .dur=card_duration_for(TRADITIONS[card]), .act=act };
            card++;
        }
    }
    int cpr = g_w - 6;
    if (cpr < 12) cpr = 12;
    for (int k = 0; k < NUM_INTERLUDES; k++){
        tl->slots[s++] = (slot_t){ .what=PH_INTERLUDE, .idx=k,
                                   .dur=interlude_duration_for(INTERLUDES[k], cpr),
                                   .act=ACTS-1 };
    }
    tl->slots[s++] = (slot_t){ .what=PH_FINALE, .idx=0, .dur=(float)FINALE_DT, .act=ACTS-1 };
    tl->slots[s++] = (slot_t){ .what=PH_SIGNAL, .idx=0, .dur=(float)SIGNAL_DT, .act=ACTS-1 };
    tl->n = s;
    double t = 0.0;
    for (int i = 0; i < tl->n; i++) t += tl->slots[i].dur;
    tl->total = t;
}

static step_t step_at(const timeline_t *tl, double now){
    step_t st = { .what=PH_SIGNAL, .idx=0, .el=0.0f, .dur=(float)SIGNAL_DT, .act=ACTS-1 };
    if (now < 0.0) now = 0.0;
    double acc = 0.0;
    for (int i = 0; i < tl->n; i++){
        double next = acc + tl->slots[i].dur;
        if (now < next){
            st.what = tl->slots[i].what;
            st.idx  = tl->slots[i].idx;
            st.el   = (float)(now - acc);
            st.dur  = tl->slots[i].dur;
            st.act  = tl->slots[i].act;
            return st;
        }
        acc = next;
    }
    if (tl->n > 0){
        st.what = tl->slots[tl->n-1].what;
        st.idx  = tl->slots[tl->n-1].idx;
        st.el   = tl->slots[tl->n-1].dur;
        st.dur  = tl->slots[tl->n-1].dur;
        st.act  = tl->slots[tl->n-1].act;
    }
    return st;
}

static void render_frame(double now, double total, const step_t *st, int frames){
    float phase = (st->dur > 0.0f) ? st->el / st->dur : 0.0f;
    phase = clamp01(phase);

    rgb_t top = RGB(18, 8, 40), bot = RGB(70, 20, 20);
    if (st->what == PH_FINALE)  { top = RGB(30, 10, 60); bot = RGB(120, 30, 30); }
    if (st->what == PH_SIGNAL)  { top = RGB(6, 4, 12);   bot = RGB(20, 10, 10);   }
    if (st->what == PH_AUTHORED && st->act >= 0 && st->act < ACTS){
        rgb_t ac = ACT_PAL[st->act].primary;
        top = RGB(ac.r/8, ac.g/8, ac.b/8);
        bot = RGB(ac.r/3, ac.g/3, ac.b/3);
    }
    draw_gradient_sky(top, bot);
    draw_vignette(bot);

    switch (st->what){
    case PH_RANGOLI:   draw_rangoli(st->idx, phase, frames); break;
    case PH_AUTHORED:  draw_authored(st->idx, phase, frames); break;
    case PH_TRAD:      draw_tradition_card(st->idx, (double)st->el); break;
    case PH_INTERLUDE: draw_interlude(st->idx, (double)st->el); break;
    case PH_FINALE:    draw_finale((double)st->el); break;
    case PH_SIGNAL:    draw_signal_loss((double)st->el); break;
    }

    if (st->what != PH_SIGNAL){
        if (frand() < 0.15f){
            s_spawn(frange(FRAME_LEFT+2, FRAME_RIGHT-2),
                    FRAME_BOTTOM - 2, -frange(2.0f, 6.0f),
                    frange(1.0f, 2.5f),
                    (frand() < 0.5f) ? C_GOLD : C_ORANGE, '.');
        }
    }
    s_draw();
    g_draw();
    p_draw();

    if (st->what != PH_SIGNAL){
        draw_frame(RGB(120, 90, 40));
        draw_title_bar(now, total, C_ORANGE, RGB(80, 60, 20));
        draw_diya_parade(now, C_GOLD);
    }

    if (st->what != PH_SIGNAL && st->what != PH_FINALE && phase < 0.20f){
        float k = ease_out_cubic(phase / 0.20f);
        fb_crossfade(k);
    }

    float fade = 0.0f;
    if (st->what != PH_SIGNAL){
        if (phase < 0.08f)      fade = 1.0f - phase / 0.08f;
        else if (phase > 0.92f) fade = (phase - 0.92f) / 0.08f;
        if (st->what == PH_FINALE && (double)st->el > 5.0) fade = 0.0f;
    }
    if (fade > 0.0f) apply_fade(fade * 0.9f);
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
            fprintf(stderr, "usage: %s [--scene N] [--seed S] [--duration T]\n", argv[0]);
            return 0;
        default:
            fprintf(stderr, "try --help\n");
            return 2;
        }
    }

    unsigned seed = have_seed ? seed_override : ((unsigned)time(NULL) ^ (unsigned)getpid());
    srand(seed);

    if (term_enter_raw() != 0){ perror("termios"); return 1; }
    struct sigaction sa = {0};
    sa.sa_handler = on_sig;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    {
        const char *T = "Happy Diwali!";
        outs("\033]0;");
        for (int i=0; T[i]; i++){
            char c = T[i]; out(&c, 1);
            struct timespec ts = {0, 120L*1000L*1000L};
            nanosleep(&ts, NULL);
        }
        outs("\007");
    }

    term_size();
    if (fb_alloc() != 0){ term_leave_raw(); return 1; }

    timeline_t tl;
    build_timeline(&tl);

    double total = tl.total;
    if (duration_cap > 0.5 && duration_cap < total) total = duration_cap;

    double t_start = 0.0;
    if (start_scene > 0 && start_scene < tl.n){
        for (int i = 0; i < start_scene; i++) t_start += tl.slots[i].dur;
    }

    outs("\033[?1049h");
    outs("\033[?25l");
    outs("\033[2J");

    struct timespec t0, tn, sl;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    double prev = 0.0;
    int    frames = 0;
    double next_burst = -1.0;
    g_finale_shocked = 0;

    for (;;){
        if (g_quit) break;
        clock_gettime(CLOCK_MONOTONIC, &tn);
        double now = (double)(tn.tv_sec - t0.tv_sec)
                   + (double)(tn.tv_nsec - t0.tv_nsec)/1e9;
        double scene_time = now + t_start;
        if (scene_time >= total) break;

        float dt = (float)(now - prev);
        if (dt <= 0.0f) dt = 1.0f/FPS;
        if (dt > 0.1f)  dt = 0.1f;
        prev = now;

        struct pollfd pfd = { STDIN_FILENO, POLLIN, 0 };
        if (poll(&pfd, 1, 0) > 0){
            char c;
            ssize_t r = read(STDIN_FILENO, &c, 1);
            if (r == 1 && (c=='q'||c=='Q'||c==27)) break;
        }

        step_t st = step_at(&tl, scene_time);

        if (st.what == PH_FINALE){
            if (next_burst < 0.0) next_burst = scene_time;
            if (scene_time >= next_burst && (double)st.el > (PRE_FINALE_DT + 2.5)){
                int kind = rand() % 8;
                p_burst_pattern(frange(g_w*0.15f, g_w*0.85f),
                                frange(g_h*0.2f, g_h*0.55f),
                                (burst_kind_t)kind);
                next_burst = scene_time + frange(0.15f, 0.55f);
            }
        }

        s_update(dt);
        g_update(dt);
        p_update(dt);

        fb_clear();
        render_frame(scene_time, total, &st, frames);
        fb_present();

        double next_boundary = -1.0;
        {
            double acc = 0.0;
            for (int i = 0; i < tl.n; i++){
                acc += tl.slots[i].dur;
                if (scene_time < acc){ next_boundary = acc; break; }
            }
        }
        if (next_boundary > 0.0 && (next_boundary - scene_time) < (double)dt + 1e-6){
            fb_to_ghost();
        }

        frames++;

        sl.tv_sec = 0; sl.tv_nsec = FRAME_NS;
        nanosleep(&sl, NULL);
    }

    outs("\033[0m");
    outs("\033[?25h");
    outs("\033[?1049l");
    free(fb); free(ghost);
    term_leave_raw();
    return 0;
}

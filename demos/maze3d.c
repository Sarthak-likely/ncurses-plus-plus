/*
 * maze3d.c - a tiny ray-cast maze explorer for ncurses++ / termui.
 *
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o maze3d maze3d.c termui.c -lm
 */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAZE_MAX_W 63
#define MAZE_MAX_H 63
#define MAZE_BASE_W 17
#define MAZE_BASE_H 17
#define PI 3.14159265358979323846

static int maze[MAZE_MAX_H][MAZE_MAX_W]; /* 1 = wall, 0 = walkable */
static int maze_w = MAZE_BASE_W, maze_h = MAZE_BASE_H;
static int start_x = 1, start_y = 1, exit_x = MAZE_BASE_W - 2, exit_y = MAZE_BASE_H - 2;
static float player_x = 1.5f, player_y = 1.5f, player_yaw = 0.0f;
static float pulse = 0.0f, camera_bob = 0.0f;
static float map_transition = 0.0f;
static int map_view_mode = 0;
static int moving = 0, won = 0, steps = 0, tween_walking = 0;
static int map_tween_token;
static unsigned maze_seed;
static uint32_t wall_glow = 0x8de4d0;
static TUI_Animator pulse_anim, scan_anim;
static float scan_progress = 0.0f;
static float intro_progress = 0.0f;

static struct {
    float x, y, yaw;
} tween_state;

static uint32_t lerp_color(uint32_t a, uint32_t b, float t) {
    return rgb_lerp(a, b, t);
}

static void put_cell(WINDOW *win, int y, int x, uint32_t ch,
                     uint32_t fg, uint32_t bg) {
    wset_rgb(win, fg, bg);
    wmove(win, y, x);
    waddch(win, ch);
}

static int tween_player(void *ud, float t, const float *value) {
    (void)ud;
    (void)t;
    player_x = value[0];
    player_y = value[1];
    player_yaw = value[2];
    camera_bob = tween_walking ? sinf(PI * t) * 0.035f : 0.0f;
    return 0;
}

static void tween_done(void *ud) {
    (void)ud;
    moving = 0;
    tween_walking = 0;
    camera_bob = 0.0f;
}

static int intro_tween_update(void *ud, float t, const float *value) {
    (void)ud;
    (void)t;
    intro_progress = value[0];
    return 0;
}

static int map_transition_update(void *ud, float t, const float *value) {
    (void)ud;
    (void)t;
    map_transition = value[0];
    return 0;
}

static void toggle_map_view(void) {
    TUI_Tween tw;
    map_view_mode = !map_view_mode;
    tui_tween_cancel(&map_tween_token);
    memset(&tw, 0, sizeof tw);
    tw.duration_ms = 2000.0;
    tw.ease = tui_ease_smoothstep;
    tw.nchan = 1;
    tw.from[0] = map_transition;
    tw.to[0] = map_view_mode ? 1.0f : 0.0f;
    tw.ud = &map_tween_token;
    tw.update = map_transition_update;
    if (tui_tween_start(&tw) != OK)
        map_transition = tw.to[0];
}

static int resize_maze_to_terminal(void) {
    int cols_extra = (COLS - 60) / 12;
    int rows_extra = (LINES - 23) / 5;
    int next_w, next_h;
    if (cols_extra < 0) cols_extra = 0;
    if (rows_extra < 0) rows_extra = 0;
    next_w = MAZE_BASE_W + 2 * cols_extra;
    next_h = MAZE_BASE_H + 2 * rows_extra;
    if (next_w > MAZE_MAX_W) next_w = MAZE_MAX_W;
    if (next_h > MAZE_MAX_H) next_h = MAZE_MAX_H;
    if (next_w == maze_w && next_h == maze_h) return 0;
    maze_w = next_w;
    maze_h = next_h;
    return 1;
}

static void generate_maze(void) {
    int stack_x[MAZE_MAX_W * MAZE_MAX_H];
    int stack_y[MAZE_MAX_W * MAZE_MAX_H];
    int queue_x[MAZE_MAX_W * MAZE_MAX_H];
    int queue_y[MAZE_MAX_W * MAZE_MAX_H];
    int distance[MAZE_MAX_H][MAZE_MAX_W];
    int top = 0, head = 0, tail = 0;
    static const uint32_t palettes[] = {
        0x71e6d2, 0xb1a0ff, 0xffbd69, 0x77c8ff, 0xff83aa
    };

    /* Re-seed each run so quick restarts still produce a fresh layout. */
    maze_seed = (unsigned)rand();
    if (maze_seed == 0) maze_seed = 1;
    srand(maze_seed);
    wall_glow = palettes[rand() % (sizeof palettes / sizeof palettes[0])];
    memset(maze, 1, sizeof maze);
    start_x = 1 + 2 * (rand() % ((maze_w - 1) / 2));
    start_y = 1 + 2 * (rand() % ((maze_h - 1) / 2));
    maze[start_y][start_x] = 0;
    stack_x[top] = start_x;
    stack_y[top++] = start_y;

    /* Randomized depth-first carving gives every cell a connected route. */
    while (top > 0) {
        int x = stack_x[top - 1];
        int y = stack_y[top - 1];
        int options[4][2];
        int count = 0;
        static const int dx[4] = { 0, 0, -2, 2 };
        static const int dy[4] = { -2, 2, 0, 0 };

        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx > 0 && nx < maze_w - 1 && ny > 0 && ny < maze_h - 1 &&
                maze[ny][nx]) {
                options[count][0] = dx[d];
                options[count++][1] = dy[d];
            }
        }
        if (count == 0) {
            top--;
        } else {
            int pick = rand() % count;
            int sx = options[pick][0], sy = options[pick][1];
            maze[y + sy / 2][x + sx / 2] = 0;
            maze[y + sy][x + sx] = 0;
            stack_x[top] = x + sx;
            stack_y[top++] = y + sy;
        }
    }

    /* Braid a few dead ends into loops for alternate routes. */
    for (int y = 1; y < maze_h - 1; y++) {
        for (int x = 1; x < maze_w - 1; x++) {
            int horizontal, vertical;
            if (!maze[y][x] || rand() % 100 >= 14) continue;
            horizontal = !maze[y][x - 1] && !maze[y][x + 1];
            vertical = !maze[y - 1][x] && !maze[y + 1][x];
            if (horizontal || vertical) maze[y][x] = 0;
        }
    }

    /* Put the exit at a farthest reachable tile, not at a fixed corner. */
    memset(distance, 0xff, sizeof distance);
    distance[start_y][start_x] = 0;
    queue_x[tail] = start_x;
    queue_y[tail++] = start_y;
    while (head < tail) {
        int x = queue_x[head], y = queue_y[head++];
        static const int dx[4] = { 0, 0, -1, 1 };
        static const int dy[4] = { -1, 1, 0, 0 };
        for (int d = 0; d < 4; d++) {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx > 0 && nx < maze_w - 1 && ny > 0 && ny < maze_h - 1 &&
                !maze[ny][nx] && distance[ny][nx] < 0) {
                distance[ny][nx] = distance[y][x] + 1;
                queue_x[tail] = nx;
                queue_y[tail++] = ny;
            }
        }
    }
    exit_x = start_x;
    exit_y = start_y;
    for (int y = 1; y < maze_h - 1; y++) {
        for (int x = 1; x < maze_w - 1; x++) {
            if (distance[y][x] > distance[exit_y][exit_x]) {
                exit_x = x;
                exit_y = y;
            }
        }
    }

    player_x = (float)start_x + 0.5f;
    player_y = (float)start_y + 0.5f;
    {
        static const int face_dx[4] = { 1, 0, -1, 0 };
        static const int face_dy[4] = { 0, 1, 0, -1 };
        int choices[4], count = 0;
        for (int d = 0; d < 4; d++) {
            int nx = start_x + face_dx[d], ny = start_y + face_dy[d];
            if (nx > 0 && nx < maze_w - 1 && ny > 0 && ny < maze_h - 1 &&
                !maze[ny][nx])
                choices[count++] = d;
        }
        player_yaw = count ? (float)choices[rand() % count] * (PI / 2.0f) : 0.0f;
    }
    camera_bob = 0.0f;
    tween_walking = 0;
    moving = won = steps = 0;
    tui_tween_cancel(&tween_state);
    tui_tween_cancel(&map_tween_token);
    map_transition = map_view_mode ? 1.0f : 0.0f;
}

static void start_tween(float x, float y, float yaw, double duration,
                        int walking) {
    TUI_Tween tw;
    memset(&tw, 0, sizeof tw);
    tw.duration_ms = duration;
    tw.ease = tui_ease_cubic_inout;
    tw.nchan = 3;
    tw.from[0] = player_x;
    tw.from[1] = player_y;
    tw.from[2] = player_yaw;
    tw.to[0] = x;
    tw.to[1] = y;
    tw.to[2] = yaw;
    tw.ud = &tween_state;
    tw.update = tween_player;
    tw.done = tween_done;
    if (tui_tween_start(&tw) == OK) {
        moving = 1;
        tween_walking = walking;
    }
}

static int facing_index(void) {
    int facing = (int)floorf((player_yaw + PI / 4.0f) / (PI / 2.0f));
    facing %= 4;
    if (facing < 0) facing += 4;
    return facing;
}

static void move_player(int forward, int strafe) {
    if (moving || won)
        return;
    /* Snap to the nearest cardinal heading for collision checks. */
    int facing = facing_index();
    static const int fx[4] = { 1, 0, -1, 0 };
    static const int fy[4] = { 0, 1, 0, -1 };
    int dx = fx[facing] * forward - fy[facing] * strafe;
    int dy = fy[facing] * forward + fx[facing] * strafe;
    int nx = (int)floorf(player_x) + dx;
    int ny = (int)floorf(player_y) + dy;
    if (nx < 0 || nx >= maze_w || ny < 0 || ny >= maze_h || maze[ny][nx])
        return;
    start_tween((float)nx + 0.5f, (float)ny + 0.5f, player_yaw, 190.0, 1);
    steps++;
}

static void turn_player(float amount) {
    if (moving || won)
        return;
    start_tween(player_x, player_y, player_yaw + amount, 150.0, 0);
}

static float cast_ray(float ray_x, float ray_y, int *side_out, int *hit_x,
                      int *hit_y) {
    int map_x = (int)floorf(player_x);
    int map_y = (int)floorf(player_y);
    float delta_x = fabsf(ray_x) < 0.00001f ? 1.0e6f : fabsf(1.0f / ray_x);
    float delta_y = fabsf(ray_y) < 0.00001f ? 1.0e6f : fabsf(1.0f / ray_y);
    int step_x = ray_x < 0.0f ? -1 : 1;
    int step_y = ray_y < 0.0f ? -1 : 1;
    float side_x = ray_x < 0.0f ? (player_x - (float)map_x) * delta_x :
                   ((float)map_x + 1.0f - player_x) * delta_x;
    float side_y = ray_y < 0.0f ? (player_y - (float)map_y) * delta_y :
                   ((float)map_y + 1.0f - player_y) * delta_y;
    int side = 0;

    for (int i = 0; i < 64; i++) {
        if (side_x < side_y) {
            side_x += delta_x;
            map_x += step_x;
            side = 0;
        } else {
            side_y += delta_y;
            map_y += step_y;
            side = 1;
        }
        if (map_x < 0 || map_x >= maze_w || map_y < 0 || map_y >= maze_h ||
            maze[map_y][map_x])
            break;
    }
    *side_out = side;
    *hit_x = map_x;
    *hit_y = map_y;
    return side ? side_y - delta_y : side_x - delta_x;
}

static void draw_view(int x0, int y0, int width, int height) {
    float fov = 1.08f + map_transition * 0.72f;
    int pixel_h = height * 2;
    const float horizon = (float)pixel_h *
                          (0.49f + camera_bob + map_transition * 0.38f);
    int scan_y = (int)(scan_progress * (float)height);
    if (scan_y >= height) scan_y = height - 1;

    for (int x = 0; x < width; x++) {
        float camera = (2.0f * ((float)x + 0.5f) / (float)width) - 1.0f;
        float angle = player_yaw + atanf(camera * tanf(fov * 0.5f));
        float ray_x = cosf(angle), ray_y = sinf(angle);
        int side, hit_x, hit_y;
        float distance = cast_ray(ray_x, ray_y, &side, &hit_x, &hit_y);
        distance *= cosf(angle - player_yaw);
        if (distance < 0.12f) distance = 0.12f;
        float zoom = 1.05f + map_transition * 2.2f;
        float squash = 1.0f - map_transition * 0.70f;
        int wall_h = (int)((float)pixel_h * squash / (distance * zoom));
        if (wall_h > pixel_h) wall_h = pixel_h;
        int wall_top = (int)horizon - wall_h / 2;
        int wall_bottom = wall_top + wall_h;
        float shade = 1.0f / (1.0f + distance * 0.16f);
        if (side) shade *= 0.76f;
        if (((hit_x + hit_y) & 3) == 0) shade *= 0.88f;
        if (shade > 1.0f) shade = 1.0f;

        for (int y = 0; y < height; y++) {
            uint32_t color[2];
            for (int part = 0; part < 2; part++) {
                int py = y * 2 + part;
                uint32_t ch = ' ';
                uint32_t fg = 0x293a52, bg = 0x07111e;
                if (py >= wall_top && py < wall_bottom) {
                    float depth = 0.35f + shade * 0.65f;
                    fg = lerp_color(0x20364b, wall_glow, depth);
                    bg = lerp_color(0x07111e, wall_glow, depth * 0.26f);
                    if (shade > 0.72f) ch = 0x2588;
                    else if (shade > 0.48f) ch = 0x2592;
                    else if (shade > 0.27f) ch = 0x2591;
                    else ch = ':';
                    if (py == wall_top || py == wall_bottom - 1)
                        fg = lerp_color(0x27445a, wall_glow, shade);
                } else if ((float)py < horizon) {
                    float sky_t = (float)py / (horizon > 1.0f ? horizon : 1.0f);
                    unsigned sparkle = (unsigned)(x * 37 + py * 17) + maze_seed % 89u;
                    bg = lerp_color(0x080d20, 0x293753, sky_t);
                    fg = lerp_color(0x27314c, wall_glow, 0.10f + sky_t * 0.18f);
                    if ((float)py < horizon - 2.0f && sparkle % 89u == 0u) {
                        ch = '*';
                        fg = 0xc5d8ef;
                    }
                } else {
                    float floor_depth = (float)(py - (int)horizon + 1) /
                                        (float)(pixel_h - (int)horizon + 1);
                    float floor_dist = (float)pixel_h * 0.42f /
                                       ((float)py - horizon + 0.75f);
                    float world_x = player_x + ray_x * floor_dist;
                    float world_y = player_y + ray_y * floor_dist;
                    float frac_x = world_x - floorf(world_x);
                    float frac_y = world_y - floorf(world_y);
                    int grid_x = frac_x < 0.055f || frac_x > 0.945f;
                    int grid_y = frac_y < 0.055f || frac_y > 0.945f;
                    fg = lerp_color(0x102332, wall_glow,
                                    0.08f + floor_depth * 0.25f);
                    bg = lerp_color(0x07111e, 0x10251f, floor_depth * 0.45f);
                    if (grid_x && grid_y) ch = '+';
                    else if (grid_x) ch = '|';
                    else if (grid_y) ch = '-';
                    else ch = (floor_depth > 0.72f && (x + py) % 5 == 0) ? '.' : ' ';
                }
                color[part] = ch == ' ' ? bg : rgb_lerp(bg, fg, 0.58f);
            }
            {
                int band = abs(y - scan_y);
                if (band == 0) {
                    color[0] = rgb_lerp(color[0], 0xd5e8ff, 0.24f);
                    color[1] = rgb_lerp(color[1], 0xd5e8ff, 0.24f);
                } else if (band == 1) {
                    color[0] = rgb_lerp(color[0], wall_glow, 0.07f);
                    color[1] = rgb_lerp(color[1], wall_glow, 0.07f);
                }
            }
            if (color[0] == color[1])
                put_cell(stdscr, y0 + y, x0 + x, ' ', color[0], color[1]);
            else
                put_cell(stdscr, y0 + y, x0 + x, 0x2580, color[0], color[1]);
        }
    }

    /* A subtle crosshair at the center of the view. */
    if (width > 4 && height > 4) {
        int cx = x0 + width / 2, cy = y0 + height / 2;
        put_cell(stdscr, cy, cx, '+', rgb_lerp(0x7ce0c4, 0xffffff, pulse),
                 0x10251f);
    }
}

static int minimap_display_width(int scale_x) {
    int width = maze_w * scale_x;
    /* Keep the map enlarged, but return five columns to the 3D viewport. */
    if (scale_x > 1 && width - maze_w >= 5)
        width -= 5;
    return width;
}

static void minimap_scale(int *scale_x, int *scale_y) {
    int max_x = (COLS - 35) / maze_w;
    int max_y = (LINES - 6) / maze_h;
    int cap_x = 2;
    if (max_x < 1) max_x = 1;
    if (max_y < 1) max_y = 1;
    *scale_x = max_x < cap_x ? max_x : cap_x;
    *scale_y = max_y < 2 ? max_y : 2;
}

static void draw_minimap(int x, int y, int scale_x, int scale_y) {
    int map_w = minimap_display_width(scale_x);
    wset_rgb(stdscr, 0x47716d, 0x0b1721);
    wmove(stdscr, y, x);
    waddch(stdscr, 0x256d);
    for (int i = 0; i < map_w; i++) waddch(stdscr, 0x2500);
    waddch(stdscr, 0x256e);
    for (int my = 0; my < maze_h; my++) {
        for (int sy = 0; sy < scale_y; sy++) {
            int row = y + 1 + my * scale_y + sy;
            put_cell(stdscr, row, x, 0x2502, 0x47716d, 0x0b1721);
            for (int mx = 0; mx < maze_w; mx++) {
                uint32_t glyph, fg, bg = 0x0b1721;
                int is_exit = mx == exit_x && my == exit_y;
                int is_start = mx == start_x && my == start_y;
                if (is_exit) {
                    glyph = 'X';
                    fg = rgb_lerp(0xffa62b, 0xfff0a0, pulse);
                    bg = rgb_lerp(0x0b1721, 0x46361c, pulse * 0.45f);
                } else if (is_start) {
                    glyph = 'S';
                    fg = 0x78c9ff;
                } else if (maze[my][mx]) {
                    glyph = 0x2588;
                    fg = 0x4a6874;
                    bg = 0x142531;
                } else {
                    glyph = 0x00b7;
                    fg = 0x28483f;
                }
                int cell_x = mx * map_w / maze_w;
                int cell_end = (mx + 1) * map_w / maze_w;
                int cell_w = cell_end - cell_x;
                for (int sx = 0; sx < cell_w; sx++) {
                    int marker = sy == scale_y / 2 && sx == cell_w / 2;
                    uint32_t ch = glyph;
                    if (glyph != 0x2588 && !marker)
                        ch = ' ';
                    put_cell(stdscr, row, x + 1 + cell_x + sx,
                             ch, fg, bg);
                }
            }
            put_cell(stdscr, row, x + map_w + 1, 0x2502,
                     0x47716d, 0x0b1721);
        }
    }
    wset_rgb(stdscr, 0x47716d, 0x0b1721);
    wmove(stdscr, y + maze_h * scale_y + 1, x);
    waddch(stdscr, 0x2570);
    for (int i = 0; i < map_w; i++) waddch(stdscr, 0x2500);
    waddch(stdscr, 0x256f);

    /* One overlay pass guarantees a single player marker at every map scale. */
    {
        static const uint32_t arrows[4] = { '>', 'v', '<', '^' };
        int pmx = (int)floorf(player_x), pmy = (int)floorf(player_y);
        int x0 = pmx * map_w / maze_w;
        int x1 = (pmx + 1) * map_w / maze_w;
        int marker_x = x + 1 + (x0 + x1) / 2;
        int marker_y = y + 1 + pmy * scale_y + scale_y / 2;
        put_cell(stdscr, marker_y, marker_x, arrows[facing_index()],
                 0x07111e, wall_glow);
    }
}

static void draw_map_morph(float t, int source_x, int source_y,
                           int source_w, int source_h) {
    int box_x, box_y, box_w, box_h;
    int inner_w, inner_h;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    box_x = (int)lroundf((float)source_x + (1.0f - (float)source_x) * t);
    box_y = (int)lroundf((float)source_y + (2.0f - (float)source_y) * t);
    box_w = (int)lroundf((float)source_w + ((float)COLS - 2.0f - (float)source_w) * t);
    box_h = (int)lroundf((float)source_h + ((float)LINES - 4.0f - (float)source_h) * t);
    if (box_x < 0) box_x = 0;
    if (box_y < 1) box_y = 1;
    if (box_w > COLS - box_x) box_w = COLS - box_x;
    if (box_h > LINES - box_y) box_h = LINES - box_y;
    if (box_w < 3 || box_h < 3) return;
    inner_w = box_w - 2;
    inner_h = box_h - 2;

    wset_rgb(stdscr, wall_glow, 0x0b1422);
    wmove(stdscr, box_y, box_x);
    waddch(stdscr, 0x256d);
    for (int x = 0; x < inner_w; x++) waddch(stdscr, 0x2500);
    waddch(stdscr, 0x256e);

    {
        static const unsigned char braille_bits[4][2] = {
            { 0x01, 0x08 }, { 0x02, 0x10 },
            { 0x04, 0x20 }, { 0x40, 0x80 }
        };
        int pixel_w = inner_w * 2;
        int pixel_h = inner_h * 4;
        for (int py = 0; py < inner_h; py++) {
            put_cell(stdscr, box_y + 1 + py, box_x,
                     0x2502, wall_glow, 0x0b1422);
            for (int px = 0; px < inner_w; px++) {
                unsigned mask = 0;
                int wall_dots = 0;
                for (int dy = 0; dy < 4; dy++) {
                    int vy = py * 4 + dy;
                    int my = vy * maze_h / pixel_h;
                    if (my >= maze_h) my = maze_h - 1;
                    for (int dx = 0; dx < 2; dx++) {
                        int vx = px * 2 + dx;
                        int mx = vx * maze_w / pixel_w;
                        if (mx >= maze_w) mx = maze_w - 1;
                        if (maze[my][mx]) {
                            mask |= braille_bits[dy][dx];
                            wall_dots++;
                        }
                    }
                }
                if (mask == 0 && ((px * 7 + py * 11 + (int)(maze_seed % 5u)) % 23 == 0))
                    mask = 0x01;
                if (mask == 0) {
                    put_cell(stdscr, box_y + 1 + py, box_x + 1 + px,
                             ' ', 0x0b1721, 0x0b1721);
                } else if (mask == 0xff) {
                    put_cell(stdscr, box_y + 1 + py, box_x + 1 + px,
                             0x2588, wall_glow, 0x0b1422);
                } else {
                    uint32_t glow = wall_dots ?
                        rgb_lerp(0x36516a, wall_glow,
                                 0.38f + 0.06f * (float)wall_dots) : 0x42615a;
                    put_cell(stdscr, box_y + 1 + py, box_x + 1 + px,
                             0x2800u + mask, glow, 0x0b1721);
                }
            }
            put_cell(stdscr, box_y + 1 + py, box_x + box_w - 1,
                     0x2502, wall_glow, 0x0b1422);
        }
    }

    wset_rgb(stdscr, wall_glow, 0x0b1422);
    wmove(stdscr, box_y + box_h - 1, box_x);
    waddch(stdscr, 0x2570);
    for (int x = 0; x < inner_w; x++) waddch(stdscr, 0x2500);
    waddch(stdscr, 0x256f);

    /* Overlay labels once after rasterizing the high-resolution map. */
    if (map_transition >= 0.998f) {
        static const uint32_t arrows[4] = { '>', 'v', '<', '^' };
        int pmx = (int)floorf(player_x), pmy = (int)floorf(player_y);
        int pixel_w = inner_w * 2, pixel_h = inner_h * 4;
        int player_vx0 = pmx * pixel_w / maze_w;
        int player_vx1 = (pmx + 1) * pixel_w / maze_w;
        int player_vy0 = pmy * pixel_h / maze_h;
        int player_vy1 = (pmy + 1) * pixel_h / maze_h;
        int marker_x = box_x + 1 + ((player_vx0 + player_vx1) / 4);
        int marker_y = box_y + 1 + ((player_vy0 + player_vy1) / 8);
        int exit_x_cell0 = exit_x * pixel_w / maze_w;
        int exit_x_cell1 = (exit_x + 1) * pixel_w / maze_w;
        int exit_y_cell0 = exit_y * pixel_h / maze_h;
        int exit_y_cell1 = (exit_y + 1) * pixel_h / maze_h;
        int start_x_cell0 = start_x * pixel_w / maze_w;
        int start_x_cell1 = (start_x + 1) * pixel_w / maze_w;
        int start_y_cell0 = start_y * pixel_h / maze_h;
        int start_y_cell1 = (start_y + 1) * pixel_h / maze_h;
        int exit_marker_x = box_x + 1 + (exit_x_cell0 + exit_x_cell1) / 4;
        int exit_marker_y = box_y + 1 + (exit_y_cell0 + exit_y_cell1) / 8;
        int start_marker_x = box_x + 1 + (start_x_cell0 + start_x_cell1) / 4;
        int start_marker_y = box_y + 1 + (start_y_cell0 + start_y_cell1) / 8;
        put_cell(stdscr, exit_marker_y, exit_marker_x, 'X', 0xffd166, 0x342b27);
        if (start_x != pmx || start_y != pmy)
            put_cell(stdscr, start_marker_y, start_marker_x, 'S', 0x78c9ff, 0x0b1721);
        put_cell(stdscr, marker_y, marker_x, arrows[facing_index()],
                 0x07111e, wall_glow);
    }
}

static void draw_intro_frame(float reveal, int exploding, int spin) {
    int width = COLS, height = LINES;
    int scale_x = width >= maze_w * 2 + 6 ? 2 : 1;
    int map_w = maze_w * scale_x;
    int map_x = (width - map_w) / 2;
    int map_y = (height - maze_h) / 2;
    float center_x = (float)(maze_w - 1) * 0.5f;
    float center_y = (float)(maze_h - 1) * 0.5f;
    float max_radius = sqrtf(center_x * center_x + center_y * center_y);
    float radius = reveal * max_radius;

    if (map_y < 3) map_y = 3;
    if (map_y + maze_h + 1 >= height - 1)
        map_y = height - maze_h - 3;
    if (map_y < 1) map_y = 1;

    erase();
    /* Atmospheric, row-wise gradient under the maze and its particles. */
    for (int y = 0; y < height; y++) {
        float v = (float)y / (float)(height > 1 ? height - 1 : 1);
        uint32_t bg = rgb_lerp(0x070b18, 0x17192c, v);
        wset_rgb(stdscr, 0x18233a, bg);
        wmove(stdscr, y, 0);
        for (int x = 0; x < width; x++) waddch(stdscr, ' ');
    }
    /* Sparse, fixed stars keep the background alive without flicker. */
    for (int y = 2; y < height - 2; y++) {
        for (int x = 1; x < width - 1; x++) {
            unsigned h = (unsigned)(x * 31 + y * 67) + maze_seed % 173u;
            if (h % 173u == 0u)
                put_cell(stdscr, y, x, '.', 0x52627f, 0x10162a);
        }
    }

    if (!exploding && 1 < map_y - 1) {
        wset_rgb(stdscr, 0x20283d, 0x10162a);
        mvaddstr(1, 3, "M A Z E   /   D E P T H S");
    }
    mvgradstr(0, 2, "M A Z E   /   D E P T H S", wall_glow, 0xffdea0);
    wset_rgb(stdscr, 0x8294b5, 0x10162a);
    if (width > 55)
        mvaddstr(0, width - 25, "RANDOM SECTOR / BOOT");
    wset_rgb(stdscr, 0x6e819f, 0x10162a);
    if (map_y > 3) {
        char subtitle[80];
        snprintf(subtitle, sizeof subtitle,
                 "MAZE %dx%d  //  %05u  //  SPIN %02d",
                 maze_w, maze_h, maze_seed % 100000u, spin + 1);
        mvaddstr(2, (width - (int)strlen(subtitle)) / 2, subtitle);
    }

    /* Framed, double-width map: each fast cut shows a different seed. */
    wset_rgb(stdscr, wall_glow, 0x0d1425);
    wmove(stdscr, map_y - 1, map_x);
    waddch(stdscr, 0x256d);
    for (int x = 0; x < map_w; x++) waddch(stdscr, 0x2500);
    waddch(stdscr, 0x256e);
    for (int my = 0; my < maze_h; my++) {
        put_cell(stdscr, map_y + my, map_x, 0x2502, wall_glow, 0x0d1425);
        put_cell(stdscr, map_y + my, map_x + map_w + 1,
                 0x2502, wall_glow, 0x0d1425);
        for (int mx = 0; mx < maze_w; mx++) {
            float dx = (float)mx - center_x;
            float dy = (float)my - center_y;
            float d = sqrtf(dx * dx + dy * dy);
            float jitter = (float)((mx * 13 + my * 37 + (int)(maze_seed % 17u)) % 17) * 0.07f;
            int shown = !exploding || d <= radius + jitter;
            int core_flash = exploding && reveal < 0.10f && d < 2.8f;
            int spark = core_flash ||
                        (exploding && !shown && fabsf(d - radius) < 1.25f &&
                         ((mx + my + spin) % 3 != 0));
            float spark_glow = core_flash ? 1.0f - d / 2.8f :
                               1.0f - fabsf(d - radius) / 1.25f;
            int cx = map_x + 1 + mx * scale_x;
            uint32_t glyph = ' ', fg = 0x52627f, bg = 0x0d1425;

            if (spark) {
                glyph = ((mx + my + spin) & 1) ? '*' : '+';
                fg = rgb_lerp(wall_glow, 0xffe0a0, spark_glow);
                bg = 0x211b2d;
            } else if (shown && mx == start_x && my == start_y) {
                glyph = 'S';
                fg = 0x07111e;
                bg = wall_glow;
            } else if (shown && mx == exit_x && my == exit_y) {
                glyph = 'X';
                fg = 0xffd36e;
                bg = 0x342b27;
            } else if (shown && maze[my][mx]) {
                float shade = 0.30f + 0.55f * (1.0f - d / max_radius);
                glyph = 0x2588;
                fg = rgb_lerp(0x30455b, wall_glow, shade);
                bg = rgb_lerp(0x0b1220, wall_glow, shade * 0.18f);
            } else if (shown) {
                glyph = scale_x == 2 ? 0x00b7 : '.';
                fg = 0x304a5a;
                bg = 0x0d1425;
            }
            put_cell(stdscr, map_y + my, cx, glyph, fg, bg);
            for (int part = 1; part < scale_x; part++) {
                uint32_t second = (glyph == 0x2588) ? glyph : ' ';
                if (spark) second = (mx + my + spin) & 1 ? '+' : '*';
                put_cell(stdscr, map_y + my, cx + part, second, fg, bg);
            }
        }
    }
    wset_rgb(stdscr, wall_glow, 0x0d1425);
    wmove(stdscr, map_y + maze_h, map_x);
    waddch(stdscr, 0x2570);
    for (int x = 0; x < map_w; x++) waddch(stdscr, 0x2500);
    waddch(stdscr, 0x256f);

    wset_rgb(stdscr, 0x8294b5, 0x10162a);
    if (height > 1)
        mvaddstr(height - 1, 2, exploding ?
                 "CORE BREACH  //  RADIAL REVEAL  //  PRESS ANY KEY TO SKIP" :
                 "RANDOMIZED SEED  //  ACCELERATING MAZE SEQUENCE");
    wnoutrefresh(stdscr);
    doupdate();
}

static int run_intro(void) {
    int spin;

    resize_maze_to_terminal();
    /* The cuts shrink from 260ms to 38ms: a deliberately accelerating reel. */
    for (spin = 0; spin < 20; spin++) {
        int delay;
        generate_maze();
        draw_intro_frame(1.0f, 0, spin);
        delay = (int)(260.0f * powf(0.87f, (float)spin));
        if (delay < 38) delay = 38;
        if (tui_wait_anim_or_input(delay) == 1) {
            int key = getch();
            if (key == 'q' || key == 'Q' || key == KEY_ESC)
                return 0;
            break;
        }
        tui_anim_step();
    }

    /* One last independent seed becomes the actual playable maze. */
    generate_maze();
    intro_progress = 0.0f;
    {
        TUI_Tween tw;
        memset(&tw, 0, sizeof tw);
        tw.duration_ms = 1100.0;
        tw.ease = tui_ease_cubic_out;
        tw.nchan = 1;
        tw.from[0] = 0.0f;
        tw.to[0] = 1.0f;
        tw.update = intro_tween_update;
        if (tui_tween_start(&tw) != OK)
            intro_progress = 1.0f;
    }
    while (tui_tween_active()) {
        int input = tui_wait_anim_or_input(16);
        tui_anim_step();
        draw_intro_frame(intro_progress, 1, spin);
        if (input == 1) {
            int key = getch();
            if (key == 'q' || key == 'Q' || key == KEY_ESC) {
                tui_tween_cancel_all();
                return 0;
            }
            tui_tween_cancel_all();
            intro_progress = 1.0f;
        }
    }
    intro_progress = 1.0f;
    draw_intro_frame(1.0f, 1, spin);
    return 1;
}

static void draw_frame(void) {
    int width = COLS;
    int height = LINES;
    int scale_x, scale_y;
    int panel_w, view_x = 1, view_y = 3;
    int view_w, view_h = height - 7;
    int panel_x;

    minimap_scale(&scale_x, &scale_y);
    panel_w = minimap_display_width(scale_x) + 4;
    view_w = width - panel_w - 1;
    panel_x = view_x + view_w + 2;

    erase();
    wset_rgb(stdscr, 0x20283d, 0x07111e);
    mvaddstr(1, 3, "M A Z E   /   D E P T H S");
    wset_rgb(stdscr, wall_glow, 0x07111e);
    mvgradstr(0, 2, "M A Z E   /   D E P T H S", wall_glow, 0xffdea0);

    if (width < 60 || height < 23) {
        wset_rgb(stdscr, 0xf2c879, 0x07111e);
        mvaddstr(height / 2, width > 35 ? (width - 35) / 2 : 0,
                 "Enlarge terminal to at least 60 x 23");
        wset_rgb(stdscr, 0x8296a3, 0x07111e);
        mvaddstr(height / 2 + 2, 2, "WASD / arrows to move   Q to quit");
        wnoutrefresh(stdscr);
        doupdate();
        return;
    }

    draw_view(view_x, view_y, view_w, view_h);

    /* Viewport rails. */
    wset_rgb(stdscr, 0x355563, 0x07111e);
    wmove(stdscr, view_y - 1, view_x - 1);
    for (int i = 0; i < view_w + 2; i++) waddch(stdscr, 0x2500);
    wmove(stdscr, view_y + view_h, view_x - 1);
    for (int i = 0; i < view_w + 2; i++) waddch(stdscr, 0x2500);
    for (int y = 0; y < view_h; y++) {
        put_cell(stdscr, view_y + y, view_x - 1, 0x2502, 0x355563, 0x07111e);
        put_cell(stdscr, view_y + y, view_x + view_w, 0x2502, 0x355563, 0x07111e);
    }
    put_cell(stdscr, view_y - 1, view_x - 1, 0x256d, 0x355563, 0x07111e);
    put_cell(stdscr, view_y - 1, view_x + view_w, 0x256e, 0x355563, 0x07111e);
    put_cell(stdscr, view_y + view_h, view_x - 1, 0x2570, 0x355563, 0x07111e);
    put_cell(stdscr, view_y + view_h, view_x + view_w, 0x256f, 0x355563, 0x07111e);

    wset_rgb(stdscr, wall_glow, 0x07111e);
    mvprintw(1, panel_x + 1, "MAP %dx%d / %05u",
             maze_w, maze_h, maze_seed % 100000u);
    if (map_transition <= 0.001f) {
        draw_minimap(panel_x, 3, scale_x, scale_y);
        if (3 + maze_h * scale_y + 2 < height) {
            wset_rgb(stdscr, 0x91a8af, 0x07111e);
            mvaddstr(3 + maze_h * scale_y + 2, panel_x + 1, "YOU >   S   X");
        }
    }

    wset_rgb(stdscr, 0x385563, 0x07111e);
    wmove(stdscr, height - 3, 2);
    for (int i = 0; i < panel_x - 4; i++) waddch(stdscr, 0x2500);
    wset_rgb(stdscr, 0xc0d2d0, 0x07111e);
    {
        const char *controls = map_view_mode ?
            "M 3D view  W/S move  R new  Q quit" :
            "W/S move A/D strafe J/L turn M toggle";
        int limit = panel_x - 4;
        wmove(stdscr, height - 2, 2);
        for (int i = 0; controls[i] && i < limit; i++)
            waddch(stdscr, (unsigned char)controls[i]);
    }
    wset_rgb(stdscr, 0x718a92, 0x07111e);
    char status[96];
    snprintf(status, sizeof status, "STEPS %03d   %s", steps,
             map_view_mode ? "2D MAP // TOP DOWN" :
             won ? "EXIT REACHED  //  NICE RUN" : moving ? "MOVING..." : "FIND THE GOLD X");
    mvaddstr(height - 1, 2, status);
    if (won) {
        uint32_t glow = rgb_lerp(0xffce64, 0xfff4c2, pulse);
        wset_rgb(stdscr, glow, 0x07111e);
        mvaddstr(height - 1, width - 25, "  MAZE CONQUERED  ");
    }
    if (map_transition > 0.001f) {
        draw_map_morph(map_transition, panel_x, 3,
                       minimap_display_width(scale_x) + 2,
                       maze_h * scale_y + 2);
    }

    wnoutrefresh(stdscr);
    doupdate();
}

int main(void) {
    struct timespec seed_time;
    if (clock_gettime(CLOCK_REALTIME, &seed_time) == 0)
        srand((unsigned)(seed_time.tv_sec ^ seed_time.tv_nsec));
    else
        srand((unsigned)time(NULL));
    if (initscr() == NULL)
        return 1;
    noecho();
    cbreak();
    curs_set(0);
    keypad(stdscr, true);
    tui_title("MAZE / DEPTHS — ncurses++");
    tui_animator_init_sine(&pulse_anim, 1800.0);
    tui_animator_init(&scan_anim, 6800.0, true, false);

    int running = run_intro();
    while (running) {
        int frame_wait = tui_tween_active() ? 16 : 33;
        int result = tui_wait_anim_or_input(frame_wait);
        if (resize_maze_to_terminal())
            generate_maze();
        tui_anim_step();
        pulse = tui_animator_progress(&pulse_anim);
        scan_progress = tui_animator_progress(&scan_anim);
        if ((int)floorf(player_x) == exit_x &&
            (int)floorf(player_y) == exit_y)
            won = 1;

        if (result == 1) {
            int key = getch();
            switch (key) {
            case 'q': case 'Q': case KEY_ESC:
                running = 0;
                break;
            case 'r': case 'R':
                generate_maze();
                break;
            case 'm': case 'M':
                toggle_map_view();
                break;
            case 'w': case 'W': case KEY_UP:
                move_player(1, 0);
                break;
            case 's': case 'S': case KEY_DOWN:
                move_player(-1, 0);
                break;
            case 'a': case 'A':
                move_player(0, -1);
                break;
            case 'd': case 'D':
                move_player(0, 1);
                break;
            case KEY_LEFT: case 'j': case 'J':
                turn_player(-PI / 2.0f);
                break;
            case KEY_RIGHT: case 'l': case 'L':
                turn_player(PI / 2.0f);
                break;
            case KEY_RESIZE:
                if (resize_maze_to_terminal())
                    generate_maze();
                break;
            default:
                break;
            }
        }
        draw_frame();
    }

    tui_tween_cancel_all();
    endwin();
    delwin(stdscr);
    return 0;
}

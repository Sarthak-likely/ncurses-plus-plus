#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define TAU 6.283185307179586
#define ZOOM_PERIOD 2.4
#define BG 0x080d1bu

typedef struct { double x, y, z; } Vec3;
typedef struct { Vec3 right, up, forward, eye; } Camera;
enum Scene {
    BULB, ZOOM, SQUARE, SPHERE, CUBE, ROUNDED_CUBE, TORUS, CYLINDER, CONE,
    PYRAMID, OCTAHEDRON, ELLIPSOID, CAPSULE, HEX_PRISM, TRI_PRISM, CROSS,
    RINGS, GYROID, SPONGE, DRILLED_CUBE, SCENE_COUNT
};
static const struct { const char *name, *arg; } scenes[SCENE_COUNT] = {
    [BULB] = {"Mandelbulb", "bulb"},
    [ZOOM] = {"Infinite zoom", "zoom"},
    [SQUARE] = {"Square", "square"},
    [SPHERE] = {"Sphere", "sphere"},
    [CUBE] = {"Cube", "cube"},
    [ROUNDED_CUBE] = {"Rounded cube", "rounded-cube"},
    [TORUS] = {"Torus", "torus"},
    [CYLINDER] = {"Cylinder", "cylinder"},
    [CONE] = {"Cone", "cone"},
    [PYRAMID] = {"Pyramid", "pyramid"},
    [OCTAHEDRON] = {"Octahedron", "octahedron"},
    [ELLIPSOID] = {"Ellipsoid", "ellipsoid"},
    [CAPSULE] = {"Capsule", "capsule"},
    [HEX_PRISM] = {"Hexagonal prism", "hex-prism"},
    [TRI_PRISM] = {"Triangular prism", "tri-prism"},
    [CROSS] = {"3D cross", "cross"},
    [RINGS] = {"Linked rings", "rings"},
    [GYROID] = {"Gyroid", "gyroid"},
    [SPONGE] = {"Menger sponge", "sponge"},
    [DRILLED_CUBE] = {"Drilled cube", "drilled-cube"}
};

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1000.0 * t.tv_sec + t.tv_nsec / 1e6;
}

static Vec3 add(Vec3 a, Vec3 b) {
    return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z};
}

static Vec3 scale(Vec3 v, double k) {
    return (Vec3){v.x*k, v.y*k, v.z*k};
}

static double dot(Vec3 a, Vec3 b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

static Vec3 rotate(Vec3 v, Vec3 s, Vec3 c) {
    v = (Vec3){v.x, c.x*v.y - s.x*v.z, s.x*v.y + c.x*v.z};
    v = (Vec3){c.y*v.x + s.y*v.z, v.y, c.y*v.z - s.y*v.x};
    return (Vec3){c.z*v.x - s.z*v.y, s.z*v.x + c.z*v.y, v.z};
}

static Camera camera(Vec3 angle, enum Scene scene) {
    Vec3 s = {sin(angle.x), sin(angle.y), sin(angle.z)};
    Vec3 c = {cos(angle.x), cos(angle.y), cos(angle.z)};
    Camera cam = {
        .right = rotate((Vec3){1, 0, 0}, s, c),
        .up = rotate((Vec3){0, 1, 0}, s, c),
        .forward = rotate((Vec3){0, 0, 1}, s, c),
        .eye = {0, 0, 0}
    };
    if (scene != ZOOM)
        cam.eye = scale(cam.forward, -3.6);
    return cam;
}

static double bulb_distance(Vec3 p, int iterations) {
    Vec3 z = p;
    double derivative = 1;
    for (int i = 0; i <= iterations; ++i) {
        double r2 = dot(z, z);
        if (r2 > 4)
            return 0.25 * log(r2) * sqrt(r2) / derivative;
        if (r2 < 1e-16 || i == iterations)
            return 0;
        double r = sqrt(r2), r4 = r2*r2, r8 = r4*r4;
        double theta = 8 * atan2(sqrt(z.x*z.x + z.y*z.y), z.z);
        double phi = 8 * atan2(z.y, z.x);
        double radial = r8 * sin(theta);
        derivative = 8 * (r8 / r) * derivative + 1;
        z = add(p, (Vec3){radial*cos(phi), radial*sin(phi), r8*cos(theta)});
    }
    return 0;
}

static double length(Vec3 p) {
    return sqrt(dot(p, p));
}

static double max3(double x, double y, double z) {
    return fmax(x, fmax(y, z));
}

static double box_distance(Vec3 p, double x, double y, double z) {
    Vec3 q = {fabs(p.x)-x, fabs(p.y)-y, fabs(p.z)-z};
    return length((Vec3){fmax(q.x, 0), fmax(q.y, 0), fmax(q.z, 0)})
           + fmin(max3(q.x, q.y, q.z), 0);
}

static double torus(double x, double y, double z, double major, double minor) {
    double radial = sqrt(x*x + z*z) - major;
    return sqrt(radial*radial + y*y) - minor;
}

static double scene_distance(enum Scene scene, Vec3 p, int iterations) {
    double x = fabs(p.x), y = fabs(p.y), z = fabs(p.z);
    switch (scene) {
    case BULB: return bulb_distance(p, iterations);
    case SPHERE: return length(p) - 0.99;
    case CUBE: return box_distance(p, 0.78, 0.78, 0.78);
    case ROUNDED_CUBE: return box_distance(p, 0.61, 0.61, 0.61) - 0.23;
    case TORUS: return torus(p.x, p.y, p.z, 0.76, 0.27);
    case CYLINDER: return fmax(sqrt(x*x + z*z) - 0.67, y - 0.95);
    case CONE: return fmax(0.93*sqrt(x*x + z*z) + 0.36*(p.y-1), -p.y-0.9);
    case PYRAMID: return fmax(0.91*fmax(x, z) + 0.41*(p.y-1), -p.y-0.85);
    case OCTAHEDRON: return (x + y + z - 1.33) * 0.57735026919;
    case ELLIPSOID:
        return 0.55 * (length((Vec3){p.x/1.28, p.y/0.76, p.z/0.55}) - 1);
    case CAPSULE:
        return length((Vec3){p.x, fmax(y-0.56, 0), p.z}) - 0.49;
    case HEX_PRISM:
        return max3(0.86602540378*x + 0.5*z - 0.71, z - 0.71, y - 0.87);
    case TRI_PRISM:
        return max3(0.86602540378*x + 0.5*p.y - 0.46, -p.y - 0.46, z - 0.68);
    case CROSS:
        return fmin(box_distance(p, 1.16, 0.30, 0.30),
                    fmin(box_distance(p, 0.30, 1.16, 0.30), box_distance(p, 0.30, 0.30, 1.16)));
    case RINGS:
        return fmin(torus(p.x+0.35, p.y, p.z, 0.64, 0.14),
                    torus(p.x-0.35, p.z, p.y, 0.64, 0.14));
    case GYROID: {
        double a = 6*p.x, b = 6*p.y, c = 6*p.z;
        double wave = sin(a)*cos(b) + sin(b)*cos(c) + sin(c)*cos(a);
        return fmax(length(p) - 1.12, (fabs(wave) - 0.29) / 21);
    }
    case SPONGE: {
        double d = box_distance(p, 1, 1, 1), cell = 2;
        for (int i = 0; i < iterations; ++i) {
            double a = cell/6 - fabs(remainder(p.x, cell));
            double b = cell/6 - fabs(remainder(p.y, cell));
            double c = cell/6 - fabs(remainder(p.z, cell));
            d = fmax(d, max3(fmin(a, b), fmin(b, c), fmin(c, a)));
            cell /= 3;
        }
        return d;
    }
    case DRILLED_CUBE: {
        double hole = sqrt(fmin(x*x+y*y, fmin(y*y+z*z, z*z+x*x)));
        return fmax(box_distance(p, 0.85, 0.85, 0.85), 0.43-hole);
    }
    default: return 2;
    }
}

static uint32_t solid_pixel(enum Scene scene, Vec3 eye, Vec3 ray, double pixel_size,
                            int quality, bool ortho) {
    ray = scale(ray, 1 / length(ray));
    double b = dot(eye, ray);
    double disc = b*b - dot(eye, eye) + 3.24;
    if (disc <= 0)
        return BG;
    double extent = sqrt(disc), t = -b - extent, far = -b + extent;
    int iterations = scene == SPONGE ? quality : 5 + 3*quality;
    for (int step = 0; step < 24 + 32*quality && t < far; ++step) {
        Vec3 p = add(eye, scale(ray, t));
        double d = scene_distance(scene, p, iterations);
        double eps = fmax(0.001, (ortho ? 3.6 : t) * pixel_size * 0.24);
        if (scene == GYROID || scene == SPONGE)
            eps = fmin(eps, 0.007);
        if (d < eps) {
            Vec3 dx = {eps, 0, 0}, dy = {0, eps, 0}, dz = {0, 0, eps};
            Vec3 n = {
                scene_distance(scene, add(p, dx), iterations) - scene_distance(scene, add(p, scale(dx, -1)), iterations),
                scene_distance(scene, add(p, dy), iterations) - scene_distance(scene, add(p, scale(dy, -1)), iterations),
                scene_distance(scene, add(p, dz), iterations) - scene_distance(scene, add(p, scale(dz, -1)), iterations)
            };
            double norm = length(n);
            Vec3 light = {0.36, 0.48, -0.8};
            if (norm > 0)
                n = scale(n, 1 / norm);
            double diffuse = fmax(0, dot(n, light));
            double rim = 1 - fmin(1, fabs(dot(n, ray)));
            uint32_t hue = rgb_lerp(0x437cf6, 0xffac60, (p.y + 1.2) / 2.4);
            return rgb_lerp(BG, hue, 0.27 + 0.63*diffuse + 0.10*rim);
        }
        t += (scene == BULB ? 0.8 : 1.0) * d;
    }
    return BG;
}

static uint32_t square_pixel(Vec3 eye, Vec3 ray, double pixel_size, bool ortho) {
    if (fabs(ray.z) < 1e-8)
        return BG;
    double t = -eye.z / ray.z;
    if (t <= 0)
        return BG;
    Vec3 p = add(eye, scale(ray, t));
    double edge = 1 - fmax(fabs(p.x), fabs(p.y));
    double aa = 0.6 * (ortho ? 3.6 : t) * pixel_size;
    if (edge < -aa)
        return BG;
    uint32_t face = rgb_lerp(0x234282, 0x179d9c, (p.y + 1) * 0.5);
    face = rgb_lerp(0x8df9ef, face, (edge - 0.075) / aa);
    return rgb_lerp(BG, face, (edge + aa) / (2 * aa));
}

static uint32_t zoom_pixel(Vec3 ray, double phase, double pixel_size, int quality) {
    const double spacing = ZOOM_PERIOD / 4;
    static const uint32_t hues[] = {0x2af4e5, 0x577cff, 0xde69ff, 0xffaf5c};
    if (ray.z <= 0.05)
        return BG;
    int layers = 24 + 12*quality;
    double depth = (layers - 4)*spacing;
    uint32_t color = BG;
    for (int i = layers - 1; i >= 0; --i) {
        double z = (i+1)*spacing - phase;
        if (z <= 0.04 || z >= depth)
            continue;
        double t = z/ray.z;
        double edge = fabs(fmax(fabs(t*ray.x), fabs(t*ray.y)) - 1);
        double aa = 0.5*t*pixel_size;
        double glow = (0.04 + aa - edge) / (2*aa);
        if (glow > 0) {
            double fog = 1 - z/depth;
            color = rgb_lerp(color, hues[i % 4], fmin(1, glow) * fog*fog);
        }
    }
    return color;
}

typedef struct {
    double magnification;
    int quality, palette;
    bool ortho;
} View;

static const struct { const char *name; uint32_t dark, bright; } palettes[] = {
    {"RGB", BG, 0xffffff}, {"Amber", 0x170906, 0xffce6e},
    {"Ice", 0x050f20, 0x9ef8ff}, {"Mono", 0x0d0d0d, 0xffffff}
};

static uint32_t recolor(uint32_t color, int palette) {
    if (palette == 0)
        return color;
    uint8_t r, g, b;
    rgb_split(color, &r, &g, &b);
    double glow = (2*r + 3*g + b - 82) / 1448.0;
    return rgb_lerp(palettes[palette].dark, palettes[palette].bright, glow);
}

static uint32_t pixel(Camera cam, enum Scene scene, double x, double y,
                      double step, double phase, View view) {
    Vec3 shift = add(scale(cam.right, x), scale(cam.up, y));
    bool ortho = view.ortho && scene != ZOOM;
    Vec3 eye = ortho ? add(cam.eye, scale(shift, 3.6)) : cam.eye;
    Vec3 ray = ortho ? cam.forward : add(cam.forward, shift);
    uint32_t color;
    switch (scene) {
    case ZOOM: color = zoom_pixel(ray, phase, step, view.quality); break;
    case SQUARE: color = square_pixel(eye, ray, step, ortho); break;
    default: color = solid_pixel(scene, eye, ray, step, view.quality, ortho); break;
    }
    return recolor(color, view.palette);
}

static void render(enum Scene scene, Vec3 angle, double phase, View view) {
    int width = COLS < 240 ? COLS : 240;
    int height = LINES-3 < 80 ? LINES-3 : 80;
    int left = (COLS-width)/2, top = 1 + (LINES-3-height)/2;
    double step = 1.25 / (fmin(width, 2*height) * view.magnification);
    Camera cam = camera(angle, scene);
    for (int row = 0; row < height; ++row) {
        double y = (height - 2*row - 0.5) * step;
        move(top+row, left);
        for (int col = 0; col < width; ++col) {
            double x = (col + 0.5 - width*0.5) * step;
            uint32_t upper = pixel(cam, scene, x, y, step, phase, view);
            uint32_t lower = pixel(cam, scene, x, y-step, step, phase, view);
            wset_rgb(stdscr, upper, lower);
            addch(0x2580);
        }
    }
}

static void render_picker(int cursor) {
    int visible = LINES-2 < SCENE_COUNT ? LINES-2 : SCENE_COUNT;
    int first = cursor - visible/2;
    if (first < 0)
        first = 0;
    if (first > SCENE_COUNT-visible)
        first = SCENE_COUNT-visible;
    wset_rgb(stdscr, 0xdbf1ff, BG);
    mvprintw(0, 0, "%.*s", COLS, " Scene picker | Up/Down, Enter to select, Tab/Esc to close");
    for (int i = 0; i < visible; ++i) {
        int item = first+i;
        char line[64];
        snprintf(line, sizeof line, " %c %2d. %s", item == cursor ? '>' : ' ', item+1, scenes[item].name);
        wset_rgb(stdscr, item == cursor ? 0xffffff : 0xdbf1ff, item == cursor ? 0x234282 : BG);
        mvprintw(i+1, 0, "%.*s", COLS, line);
    }
    wset_rgb(stdscr, 0xdbf1ff, BG);
    mvprintw(LINES-1, 0, " %d/%d", cursor+1, SCENE_COUNT);
}

static void usage(FILE *out) {
    fputs("Usage: stress3d [scene] | --list | --help\n", out);
}

int main(int argc, char **argv) {
    enum Scene scene = BULB;
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        usage(stdout);
        puts("Press Tab for the scene picker, or use --list for scene names.");
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--list") == 0) {
        for (int i = 0; i < SCENE_COUNT; ++i)
            printf("%2d. %-14s %s\n", i+1, scenes[i].arg, scenes[i].name);
        return 0;
    }
    if (argc == 2) {
        while (scene < SCENE_COUNT && strcmp(argv[1], scenes[scene].arg) != 0)
            ++scene;
    }
    if (argc > 2 || scene == SCENE_COUNT) {
        usage(stderr);
        return 2;
    }
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO) || !initscr()) {
        endwin();
        fprintf(stderr, "stress3d needs an interactive terminal.\n");
        return 1;
    }
    Vec3 offset = {0, 0, 0};
    View view = {.magnification = 1, .quality = 2};
    bool paused = false, capped = true, picker = false;
    int cursor = scene, key = KEY_RESIZE, frames = 0, status = 0;
    int last_rows = 0, last_cols = 0;
    double time = 0, phase = 0, tick = now_ms(), epoch = tick;
    double fps = 0, draw_ms = 0, flush_ms = 0, draw_sum = 0, flush_sum = 0;
    while (key != 'q' && key != 'Q' && key != 3) {
        if (key == KEY_ESC && !picker)
            break;
        double start = now_ms(), dt = fmin(0.1, (start-tick) / 1000);
        tick = start;
        if ((!paused && !picker) || (paused && !picker && key == '.')) {
            double advance = paused ? 1.0/30 : dt;
            time = fmod(time + advance, 20*TAU);
            phase = fmod(phase + 1.8*advance, ZOOM_PERIOD);
        }
        if (key == ERR && (paused || picker) && last_rows == LINES && last_cols == COLS) {
            key = getch();
            continue;
        }
        enum Scene next = scene;
        if (picker) {
            if (key == '\t' || key == KEY_ESC) {
                picker = false;
            } else if (key == KEY_ENTER || key == '\n' || key == '\r') {
                next = (enum Scene)cursor;
                picker = false;
            } else if (key == KEY_UP || key == KEY_DOWN) {
                cursor = (cursor + SCENE_COUNT + (key == KEY_UP ? -1 : 1)) % SCENE_COUNT;
            } else if (key == KEY_HOME || key == KEY_END) {
                cursor = key == KEY_HOME ? 0 : SCENE_COUNT-1;
            }
        } else if (key == '\t') {
            cursor = scene;
            picker = true;
        } else if (key >= '1' && key <= '3') {
            next = (enum Scene)(key - '1');
        } else if (key == KEY_LEFT || key == KEY_RIGHT) {
            next = (enum Scene)((scene + SCENE_COUNT + (key == KEY_LEFT ? -1 : 1)) % SCENE_COUNT);
        } else if (key == ' ') {
            paused = !paused;
        } else if (key == 'c') {
            capped = !capped;
        } else if (key == 'o') {
            view.ortho = !view.ortho;
        } else if (key == 'p') {
            view.palette = (view.palette + 1) % (int)(sizeof palettes / sizeof palettes[0]);
        } else if (key == '[' || key == ']') {
            view.magnification = fmax(0.5, fmin(3, view.magnification * (key == ']' ? 1.2 : 1/1.2)));
        } else if ((key == '+' || key == '=') && view.quality < 4) {
            ++view.quality;
        } else if (key == '-' && view.quality > 1) {
            --view.quality;
        } else if (key == 'x' || key == 'X') {
            offset.x = remainder(offset.x + (key == 'x' ? 0.12 : -0.12), TAU);
        } else if (key == 'y' || key == 'Y') {
            offset.y = remainder(offset.y + (key == 'y' ? 0.12 : -0.12), TAU);
        } else if (key == 'z' || key == 'Z') {
            offset.z = remainder(offset.z + (key == 'z' ? 0.12 : -0.12), TAU);
        }
        if (key == 'r' && !picker)
            view.magnification = 1;
        if (scene != next || (key == 'r' && !picker)) {
            scene = next;
            time = phase = 0;
            offset = (Vec3){0, 0, 0};
        }
        if (key != ERR) {
            epoch = start;
            fps = draw_ms = flush_ms = draw_sum = flush_sum = 0;
            frames = 0;
        }
        Vec3 angle = scene == ZOOM
            ? (Vec3){0.12*sin(0.7*time), 0.16*sin(0.5*time), 0.25*time}
            : (Vec3){0.35+0.55*sin(0.7*time), 0.45*time, 0.2*time};
        angle = add(angle, offset);
        if (scene == ZOOM) {
            angle.x = fmax(-0.55, fmin(0.55, angle.x));
            angle.y = fmax(-0.55, fmin(0.55, angle.y));
        }
        last_rows = LINES;
        last_cols = COLS;
        erase();
        bool fits = LINES >= 6 && COLS >= 20;
        if (fits && picker) {
            render_picker(cursor);
        } else if (fits) {
            if (!paused && frames > 0 && start-epoch >= 500) {
                fps = 1000*frames/(start-epoch);
                draw_ms = draw_sum/frames;
                flush_ms = flush_sum/frames;
                epoch = start;
                draw_sum = flush_sum = 0;
                frames = 0;
            }
            render(scene, angle, phase, view);
            char line[160];
            snprintf(line, sizeof line, " %s | %s | Q%d | %5.1f FPS | draw %.2f ms / flush %.2f ms",
                     scenes[scene].name, paused ? "paused" : capped ? "60 cap" : "uncapped",
                     view.quality, fps, draw_ms, flush_ms);
            wset_rgb(stdscr, 0xdbf1ff, BG);
            mvprintw(0, 0, "%.*s", COLS, line);
            snprintf(line, sizeof line, " Tab scenes | XYZ rotate | [/] %.2fx | o %s | p %s",
                     view.magnification, view.ortho && scene != ZOOM ? "Ortho" : "Perspective",
                     palettes[view.palette].name);
            mvprintw(LINES-2, 0, "%.*s", COLS, line);
            mvprintw(LINES-1, 0, "%.*s", COLS, " Space pause . step | +/- load | c cap | r reset | q quit");
        } else {
            mvprintw(0, 0, "%.*s", COLS, "Resize (20x6) or q");
        }
        double drawn = now_ms();
        if (refresh() == ERR) {
            status = 1;
            break;
        }
        double flushed = now_ms();
        if (fits && !picker && !paused) {
            draw_sum += drawn-start;
            flush_sum += flushed-drawn;
            ++frames;
        }
        int delay = capped ? (int)ceil(fmax(0, start + 1000.0/60 - flushed)) : 0;
        timeout(paused || picker || !fits ? 100 : delay);
        key = getch();
    }
    endwin();
    return status;
}

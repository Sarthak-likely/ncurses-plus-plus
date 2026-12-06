# ncurses++ — a zero-dependency C11 terminal UI library

`termui.h` + `termui.c` form a lightweight, modern drop-in replacement for a
useful subset of `ncurses(3)`. It talks to the terminal directly with POSIX
`<termios.h>`, `<sys/ioctl.h>`, `<poll.h>`, and VT100/xterm ANSI escape
sequences — **no terminfo, no libncurses, no external dependencies**.

`demo.c` is an interactive showcase application.

## Features

- **Lifecycle & terminal mode** — `initscr`/`endwin`, `raw`/`cbreak`,
  `noecho`/`echo`, `keypad`, `nodelay`, `timeout`, `curs_set`.
  `initscr` saves the original `termios`, enters raw/non-canonical mode,
  switches to the alternate screen buffer (`ESC[?1049h`), hides the cursor,
  installs `SIGINT`/`SIGTERM`/`SIGWINCH` handlers, and queries size via
  `TIOCGWINSZ`.
- **Windows** — global `stdscr`, `LINES`, `COLS`; `newwin`, `delwin`,
  `wrefresh`/`wnoutrefresh`/`doupdate`, `werase`/`wclear`,
  `wmove`/`move`.
- **Drawing (UTF-8 aware)** — `(mv)addch/addstr/printw` + `w`-variants,
  `box`, `box_rounded` (Unicode `╭─╮│╰╯`), `whline`, `wvline`.
- **Color & attributes** — `start_color`, `init_pair`, `COLOR_PAIR(n)`,
  `A_*` flags, and a truecolor extension `wset_rgb(win, fg_rgb, bg_rgb)`
  for 24-bit `0xRRGGBB` colors.
- **Input** — `getch`/`wgetch` decoding `KEY_UP/DOWN/LEFT/RIGHT/HOME/END/
  PPAGE/NPAGE/DC/BACKSPACE/ENTER/ESC/F(1..12)/RESIZE/MOUSE`, SGR mouse
  reporting via `mousemask` + `getmouse(MEVENT*)`, and a poll()-based lone
  `ESC` disambiguation step.
- **Rendering** — double-buffered cell grid (`front` vs `back`); all drawing
  is in-memory; `doupdate()` diffs and emits minimal cursor positioning +
  SGR deltas into one buffer, flushed in a **single `write()` syscall**.

## Modern extensions (beyond ncurses)

- **24-bit color utilities** — `rgb()`, `rgb_lerp()`, `rgb_split()`,
  and independent `wset_fg_rgb()`/`wset_bg_rgb()` channel setters.
- **Styled markup strings** — `wprintm()`/`printm()`/`mvprintm()` render a
  small inline DSL: attribute tags `[b][i][u][d][r][x]` (combinable, e.g.
  `[bu]`), color tags `{fg:red}` / `{bg:#ffcc00}` / `{pair:2}` / `{x}`,
  and `\[` `\{` `\\` escapes.
- **Gradient text** — `wgradstr()`/`gradstr()`/`mvgradstr()` ramp the
  foreground color across the printed width from one RGB color to another.
- **Transparent overlay windows** — `newwin_overlay()` and
  `wset_transparent()` create "floating" panes whose blank cells let the
  underlying content show through (per-cell compositing in `wnoutrefresh`).
- **Progress bar widget** — `wprogressbar()` with a gradient fill and an
  optional centered label.
- **Terminal integration** — `tui_title()` (OSC 0), `tui_clipboard()`
  (OSC 52, base64), `tui_link()` (OSC 8 hyperlinks), `tui_bell()`/
  `tui_flash()` (visual bell), and `focusreport()` enabling `KEY_FOCUS_IN`/
  `KEY_FOCUS_OUT` events (CSI ?1004h).
- **Animation** — `tui_ease_*()` easings (linear, smoothstep, oscillate,
  sine, quad…quint, expo, circ, back, elastic, bounce; each in/out/in-out),
  `tui_ease_map()` (clamped application), `TUI_Animator` (looping /
  ping-pong normalized clock, optionally eased via
  `tui_animator_init_eased`, or a seamless sine oscillator via
  `tui_animator_init_sine`), `TUI_Keyframe` timelines +
  `tui_keyframe_sample()`, and a `TUI_Tween` scheduler (`tui_tween_start`,
  `tui_anim_step`, `tui_wait_anim_or_input` — the latter syncs the app loop
  to ~60fps while tweens run). Progress-based effects apply to a window after
  drawing: `tui_effect_fade_win`, `tui_effect_fade_out`,
  `tui_effect_typewriter`, `tui_effect_marquee`,
  `tui_effect_glow_to_bg` (sinusoidal glow blended into the terminal
  background); `tui_win_move()` repositions a window for slide/shake
  motions. The build links `-lm` for the trig/eased equations.
- **Terminal detection & background blending** — `TUI_TermInfo` +
  `tui_terminal_detect()`/`tui_terminal_info()` classify the terminal
  (alacritty, kitty, wezterm, ghostty, iTerm2, konsole, xterm, screen, vga/
  linux, unknown), report RGB capability / color depth, and give a
  best-effort background color (from `COLORFGBG` or overridable via
  `tui_set_terminal_background()`). `tui_effect_fade_to_bg()` fades toward
  that background, and the progress-bar empty track blends from it.
- **Sound (ALSA auto-detected)** — `tui_sound_init()` probes `libasound`
  at runtime with `dlopen` (no compile-time ALSA dependency; silently
  disabled if absent). Up to `TUI_MAX_TONES` (16) simultaneous synthesised
  voices, each sine / square / triangle / sawtooth:
  `tui_tone_start`, `tui_tone_note` (auto-stops after N ms),
  `tui_tone_stop`, `tui_tone_all_stop`, `tui_sound_shutdown`. A dedicated
  mixer thread writes mono 44.1 kHz S16 PCM. Uses POSIX threads + `dlopen`;
  no extra link flags are needed on glibc ≥ 2.34 (add `-ldl` on older
  systems).
- **Song sequencer** — `tui_song_play(notes, count, bpm, loop, voice)`
  plays a queue of `TUI_Note`s (each a single tone or a 3-voice chord, with
  rests) at a tempo, optionally looping, on its own background thread;
  `tui_song_stop()` / `tui_song_active()`. Managed by `tui_sound_shutdown()`.
- **Wide characters** — built-in UTF-8 decoder + East-Asian width table;
  wide glyphs occupy two cells with a sentinel continuation cell.
- **Resize** — `SIGWINCH` sets a `sig_atomic_t` flag; the next
  `wgetch()`/`doupdate()` re-queries `TIOCGWINSZ`, reallocates the grids,
  forces a full redraw, and returns `KEY_RESIZE`.

## Building

```sh
# gcc (link libm for the eased equations)
gcc -std=gnu11 -O2 -Wall -Wextra -lm -o demo demo.c termui.c

# tcc
tcc -std=gnu11 -O2 -Wall -Wextra -lm -o demo demo.c termui.c
```

Notes:

- `termui.c` deliberately avoids libc's `atexit` so it links under both
  `gcc` and older `tcc` toolchains (tcc cannot consume glibc's
  `libc_nonshared.a`). Terminal restoration on **normal** exit is the
  application's job — call `endwin()` before returning (the demo does), and
  on **abrupt** exit the `SIGINT`/`SIGTERM` handlers restore the terminal
  automatically.
- The `KEY_*` constants occupy the reserved range `[0x100, 0x400)`. Decoded
  UTF-8 codepoints ≥ `0x100` are returned verbatim; the small `KEY_*`
  values make this unambiguous for typical input.
- `wprintw`/`printw`/`mvprintw` use a fixed 8 KiB formatting buffer.

## Demo usage

Run `./demo`, then:

- `↑`/`↓` / `PgUp`/`PgDn` / `Home`/`End` — move the selection.
- mouse click — select the item under the cursor (left/right panes);
  the status bar shows the last clicked coordinates and button.
- mouse wheel — scroll the list.
- `c` — copy the selected item text to the system clipboard (OSC 52)
  and flash the visual bell.
- `q`, `Q`, or `Esc` — quit.

Resize the terminal window at any time — `SIGWINCH` triggers a redraw.

## Stress test

`stress.c` hammers RGB rendering, animation, and effects all at once across
10 escalating levels (Warm-up → Meltdown): static/flowing/plasma/half-block
truecolor backgrounds, up to 2500 particles (CJK + emoji at levels 9–10),
32 opaque + transparent windows, 30 chained tweens cycling all 31 easings,
128 keyframe sprites, fade / fade-out / fade-to-bg / glow effects, marquee,
typewriter, markup, progress bars, SGR attribute churn, and window shake.
Each level has a fixed seed and duration; a results table (fps, avg/p99/worst
frame cost split into build vs. `doupdate` flush, cells per frame, and a
0–100 smoothness score) is shown at the end and printed to stdout on exit.

```sh
gcc -std=gnu11 -O2 -Wall -Wextra -o stress stress.c termui.c -lm
./stress              # levels 1..10, 6 s each (uncapped fps)
./stress -l 10        # only level 10
./stress -s 3 -e 8 -d 10 -c   # levels 3..8, 10 s each, 60 fps cap
```

- `q` / `Esc` — quit (results so far are still printed).
- `n` / `Space` / `→` — skip to the next level; `c` — toggle the 60 fps cap.

## 3D stress test

`stress3d.c` renders 20 scenes in a truecolor terminal using ncurses++ and
Unicode half-blocks (two vertical samples per cell):

- **Original tests:** Mandelbulb, infinite square-tunnel zoom, and flat square.
- **Solid shapes:** sphere, cube, rounded cube, torus, cylinder, cone, pyramid,
  octahedron, ellipsoid, capsule, hexagonal prism, and triangular prism.
- **Complex shapes:** 3D cross, linked rings, gyroid, Menger sponge, and drilled cube.

```sh
gcc -std=gnu11 -O2 -Wall -Wextra -o stress3d stress3d.c termui.c -lm
./stress3d             # starts in Mandelbulb mode
./stress3d --list      # prints all 20 scene names
./stress3d sponge      # starts with the Menger sponge
```

TCC can also build it with the same command, replacing `gcc` with `tcc`.

- `Tab` opens the scene picker; use `↑`/`↓` and `Enter` to select, or `Tab`/`Esc`
  to close it. Outside the picker, `←`/`→` cycle scenes and `1`–`3` select the
  original three tests.
- `x`/`y`/`z` rotate about those axes; uppercase reverses direction. `[`/`]` zoom
  out/in, and `r` resets orientation and magnification.
- `o` toggles perspective/orthographic projection (the tunnel stays in
  perspective). `p` cycles RGB, amber, ice, and monochrome shading.
- `Space` pauses automatic movement; `.` advances it by 1/30 of a second while
  paused. `+`/`-` adjust ray-step limits, Mandelbulb iterations, Menger sponge
  detail, or tunnel depth, depending on the scene. The flat square stays at a
  fixed load.
- `c` switches between the default ~60 FPS cap and uncapped rendering.
  `q`, `Esc` (outside the picker), or `Ctrl+C` exits.

The HUD shows measured FPS and average draw/flush times. Draw includes the
scene math and terminal-cell preparation; flush includes `termui`'s screen
update and write, not the terminal emulator's display time. The viewport
resizes with the terminal (maximum 240 columns by 80 rows of graphics).

## 3D maze game

`maze3d.c` is a standalone ray-cast maze explorer built with ncurses++. Every
run creates a fresh, braided maze with randomized start and far-away exit
positions. The maze grid grows with terminal width and height, while minimap
cells scale up to fill available space; its horizontal packing reserves about
five extra columns for the 3D viewport. Resizing the terminal regenerates the
maze at the new size. On launch, a rapid maze reel accelerates through random
layouts, then a radial burst reveals the playable maze. Unicode half-blocks
(`▀`) give the 3D viewport double vertical shading resolution, and Braille
characters provide a 2×4 subcell raster for the expanded 2D map. The game also
features a static gradient title, star-field sky, perspective floor grid, eased
movement, a sweeping scanline, and a pulsing exit beacon.

```sh
gcc -std=gnu11 -O2 -Wall -Wextra -o maze3d maze3d.c termui.c -lm
./maze3d
```

- `W` / `↑` — move forward; `S` / `↓` — move backward.
- `A` / `D` — strafe; `←` / `→` (or `J` / `L`) — turn.
- `M` — tween between the 3D view and an expanding full-screen 2D map (2s).
- `R` — generate a new maze; `Q` / `Esc` — quit.

The game uses `TUI_Tween` with eased interpolation for player movement,
rotation, and the startup reveal. It needs a terminal at least 60 columns by
23 rows for the full view; press any key during the startup reel to skip ahead.

# ncurses++ — a zero-dependency C11 terminal UI library

`ncursespp.h` is a **single-file** C11 library: a lightweight, modern,
**source-compatible re-implementation of the ncurses(3X) API** (narrow +
wide-character "ncursesw" interfaces), plus the panel, menu, and form
companion
libraries. It talks to the terminal directly with POSIX
`<termios.h>`, `<sys/ioctl.h>`, `<poll.h>`, and VT100/xterm ANSI escape
sequences — **no terminfo database, no libncurses, no external dependencies**.

`demo.c` is an interactive showcase application.

### Single-file usage

Include the header for the API. In **exactly one** translation unit, define
`NCURSESPP_IMPLEMENTATION` before including to emit the implementation:

```c
#define NCURSESPP_IMPLEMENTATION
#include "ncursespp.h"
```

Every other file just does `#include "ncursespp.h"`. Build the demo with
`gcc -std=gnu11 -O2 -Wall -Wextra -lm -I. -o demo demos/demo.c` (no separate `.c`).

## API coverage

The header implements ~500 functions across the full ncurses core:

- **Lifecycle & terminal mode** — `initscr`/`endwin`/`isendwin`,
  `raw`/`cbreak`/`nocbreak`/`noraw`, `echo`/`noecho`, `nl`/`nonl`,
  `keypad`, `nodelay`, `timeout`/`wtimeout`, `halfdelay`, `notimeout`,
  `curs_set`, `meta`, `intrflush`, `typeahead`, `qiflush`/`noqiflush`,
  `flushinp`, `savetty`/`resetty`, `def_prog_mode`/`def_shell_mode`/
  `reset_prog_mode`/`reset_shell_mode`, `newterm`/`set_term`/`delscreen`,
  `resizeterm`/`resize_term`, `ripoffline`, `napms`, `curses_version`,
  `use_env`/`use_tioctl`/`filter`.
- **Windows, sub-windows, pads** — `stdscr`/`curscr`/`newscr`,
  `LINES`/`COLS`; `newwin`, `delwin`, `subwin`, `derwin`, `mvderwin`,
  `dupwin`, `mvwin`, `wresize`, `newpad`, `subpad`, `prefresh`,
  `pnoutrefresh`, `pechochar`, `overlay`, `overwrite`, `copywin`,
  `wnoutrefresh`/`wrefresh`/`refresh`/`doupdate`, `touchwin`/`touchline`/
  `untouchwin`/`wtouchln`/`redrawwin`/`wredrawln`,
  `is_linetouched`/`is_wintouched`, scrolling regions
  `setscrreg`/`wsetscrreg`/`scrl`/`wscrl`/`scroll`, options
  `scrollok`/`leaveok`/`idlok`/`idcok`/`immedok`/`clearok`/`syncok`,
  and the opaque accessors (`getyx`, `getmaxyx`, `getbegyx`, `getparyx`,
  `getcury`, `is_*`, `wgetscrreg`, …).
- **Drawing (UTF-8 aware)** — `(mv)addch/addstr/printw` + `w`-variants,
  `addnstr`, `addchnstr`/`addchstr`, `box`, `box_rounded`, `wborder`/
  `border`, `whline`/`wvline`/`hline`/`vline` + `mv*` variants,
  `clrtoeol`/`clrtobot`.
- **Insertion / deletion** — `insch`, `winsch`, `insstr`/`insnstr`,
  `delch`, `deleteln`/`insertln`, `insdelln`, `chgat`.
- **Reading back** — `inch`/`winch`, `inchstr`/`inchnstr`, `instr`/
  `innstr`, `winstr`/`winnstr`.
- **Color & attributes** — `start_color`, `init_pair`, `COLOR_PAIR(n)`,
  `A_*`/`WA_*` flags, `has_colors`, `can_change_color`, `init_color`,
  `color_content`, `pair_content`, extended pair/color interfaces,
  `use_default_colors`, `assume_default_colors`, `alloc_pair`/`find_pair`/
  `free_pair`, `attr_get`/`attr_on`/`attr_off`/`attr_set`, `color_set`,
  `standout`/`standend`, `bkgd`/`bkgdset`/`getbkgd`, plus truecolor
  extensions `wset_rgb`/`wset_fg_rgb`/`wset_bg_rgb`.
- **Input** — `getch`/`wgetch` decoding `KEY_*` codes (arrows, Home/End,
  PgUp/PgDn, Insert/Delete, F1..F12, Backspace, Enter, Esc, Resize, Mouse,
  Focus), `ungetch`, `getstr`/`getnstr`, `scanw`, `has_key`,
  `define_key`/`key_defined`, `keyname`, `unctrl`, SGR mouse reporting via
  `mousemask` + `getmouse(MEVENT*)`, `wenclose`, `mouse_trafo`,
  `has_mouse`, `ungetmouse`, `mouseinterval`.
- **Wide-character (ncursesw)** — `setcchar`/`getcchar`, `add_wch`/
  `wadd_wch`, `addwstr`/`waddwstr`, `ins_wch`/`ins_wstr`, `in_wch`/
  `win_wch`, `inwstr`/`winwstr`, `get_wch`/`wget_wch`, `get_wstr`,
  `border_set`/`box_set`/`hline_set`/`vline_set`, `bkgrnd` family,
  `key_name`, `wunctrl`, the `WACS_*` line-drawing set.
- **Low-level terminfo/termcap emulation** — `setupterm`, `tigetstr`/
  `tigetnum`/`tigetflag`, `tparm`/`tiparm`, `tputs`/`putp`, `vidput`/
  `vidattr`, `mvcur`, `tgetent`/`tgetflag`/`tgetnum`/`tgetstr`/`tgoto`.
- **Forms** — `new_form`, `new_field`, `post_form`/`unpost_form`,
  `form_driver` (REQ_* requests + printable input), `scale_form`,
  `set_form_win`/`set_form_sub`, field types `TYPE_ALPHA`/`TYPE_ALNUM`/
  `TYPE_ENUM`/`TYPE_INTEGER`/`TYPE_NUMERIC`/`TYPE_REGEXP`/`TYPE_IPV4`/
  `TYPE_IPV6`, field/form attributes, options, buffers (`field_buffer`/
  `set_field_buffer`), and justification.
- **Misc** — `beep`/`flash`, `baudrate`, `erasechar`/`killchar`,
  `has_ic`/`has_il`, `longname`/`termname`/`termattrs`/`term_attrs`,
  `putwin`/`getwin`, `scr_dump`/`scr_restore`/`scr_init`/`scr_set`,
  soft-label keys (`slk_*`).
- **Rendering** — double-buffered cell grid (`front` vs `back`); all drawing
  is in-memory; `doupdate()` diffs and emits minimal cursor positioning +
  SGR deltas into one buffer, flushed in a **single `write()` syscall**.

`chtype` is a 64-bit value: low 21 bits carry the character (Unicode code
point), bits 21–31 the video attributes, bits 32–47 the color-pair number —
so the classic idiom `waddch(win, 'x' | A_BOLD | COLOR_PAIR(2))` works
exactly as in ncurses.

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
# gcc (link libm for the eased equations) - a single TU, no extra .c
gcc -std=gnu11 -O2 -Wall -Wextra -lm -I. -o demo demos/demo.c

# tcc
tcc -std=gnu11 -O2 -Wall -Wextra -lm -I. -o demo demos/demo.c
```

Notes:

- The library deliberately avoids libc's `atexit` so it links under both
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
gcc -std=gnu11 -O2 -Wall -Wextra -I. -o stress demos/stress.c -lm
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
gcc -std=gnu11 -O2 -Wall -Wextra -I. -o stress3d demos/stress3d.c -lm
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
gcc -std=gnu11 -O2 -Wall -Wextra -I. -o maze3d demos/maze3d.c -lm
./maze3d
```

- `W` / `↑` — move forward; `S` / `↓` — move backward.
- `A` / `D` — strafe; `←` / `→` (or `J` / `L`) — turn.
- `M` — tween between the 3D view and an expanding full-screen 2D map (2s).
- `R` — generate a new maze; `Q` / `Esc` — quit.

The game uses `TUI_Tween` with eased interpolation for player movement,
rotation, and the startup reveal. It needs a terminal at least 60 columns by
23 rows for the full view; press any key during the startup reel to skip ahead.

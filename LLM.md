# LLM.md — Operating Manual for AI Coding Agents

This file is written for AI coding agents (Claude Code, Codex, OpenCode,
Cursor, etc.) that are asked to modify or extend **ncurses++**
(`ncursespp.h` / `demo.c`). Read it before editing. It encodes the non-obvious
design decisions, hard constraints, and testing procedure that keep the
project correct.

---

## 1. What this project is

A **zero-external-dependency C11 terminal UI library** that is a lightweight,
modern drop-in replacement for a useful subset of `ncurses`. It talks to the
terminal directly with:

- POSIX `<termios.h>`, `<sys/ioctl.h>`, `<poll.h>`, `<signal.h>`, `<time.h>`
- VT100/xterm ANSI escape sequences → no terminfo, no libncurses

| File | Role |
|------|------|
| `ncursespp.h` | Single-file library. Public API (ncurses core + wide-char + panel + menu + form) plus the full implementation, emitted when `NCURSESPP_IMPLEMENTATION` is defined. Internal statics are namespaced with per-library prefixes (`ncp_`, `ncpan_`, `ncmen_`, `ncfor_`) so they can never collide with application code. |
| `demo.c` | Interactive showcase. **The canonical example of correct usage.** |
| `demo.c` | Interactive showcase. **The canonical example of correct usage.** |
| `README.md` | End-user build/usage. |
| `LLM.md` | This file. |

---

## 2. Non-negotiable constraints

1. **C11 + POSIX only.** Compile flags are fixed:
   `-std=gnu11 -O2 -Wall -Wextra`. The code must build warning-free with
   **both `gcc` and `tcc`**.
2. **Zero external dependencies.** Only libc/libm. `-lm` is required only
   because the easing functions use `sin/cos/sqrt/pow`. There must never be a
   link to any third-party library, and no `#include` outside the standard
   C/POSIX headers.
3. **No `atexit`.** `tcc` cannot consume glibc's `libc_nonshared.a`
   (`atexit`), so the library must not call libc `atexit`. Terminal restore is
   guaranteed by the `SIGINT`/`SIGTERM` handlers (`on_sigterm` →
   `restore_terminal`) and by applications calling `endwin()`.
4. **Memory-safety.** Must stay `valgrind`/ASan-clean when `delwin` +
   `endwin` are called. No leaks, no OOB access. A known pitfall was an
   out-of-bounds write in `waddch` when the cursor was at the last column of
   the last row — the wrap/clip logic must never index `curx == maxx`.
5. **Single-write rendering.** `doupdate()` must emit the whole frame into a
   buffer and flush with **one `write()` syscall**. Never loop over windows
   calling `wrefresh` in a single frame (that exposes intermediate blank
   states → flicker). See §5.

---

## 3. Architecture & mental model

### Cell model (internal, in the implementation section of `ncursespp.h`)
```c
typedef struct Cell {
    uint32_t cp;        /* codepoint; 0 = empty, 0xFFFFFFFF = wide-right */
    uint8_t  width;     /* 0 empty, 1 single, 2 wide-lead, 0xFE cont    */
    uint32_t fg;        /* foreground (24-bit RGB or indexed palette idx) */
    uint32_t bg;        /* background                                     */
    uint16_t attrs;     /* A_* flags (pair number lives in high byte)    */
    uint8_t  color_mode; /* 0 = indexed pair, 1 = 24-bit RGB             */
} Cell;
```

- `front` / `back` are two full-screen `Cell` arrays.
- **All drawing mutates only window buffers in memory.** Nothing touches
  stdout except `doupdate()` (and a few explicit OSC/CSI emitters).
- `wnoutrefresh(win)` copies a window's cells onto the virtual `back` grid
  (clipped; skips blank cells on transparent overlay windows).
- `doupdate()` diffs `back` vs `front`, emits minimal cursor positioning +
  SGR deltas, flushes once, then copies `back` → `front`.

### WINDOW (opaque)
```c
struct WINDOW { int begy,begx,maxy,maxx,cury,curx, keypad_on, delay_ms,
    nodelay_on, overlay; uint16_t attrs; uint32_t fg,bg; uint8_t color_mode;
    Cell *cells; };
```
`WINDOW` is **opaque in the public header**. Applications/demo must go
through the API; they cannot read `win->maxy`. (A `WINDOW*` is a *pointer*
to an opaque `struct WINDOW`.)

### Key rendering invariants
- Every cell is zero-initialized so `cell_eq` / `memcmp`-style comparisons
  are deterministic.
- Wide (CJK/emoji) glyphs occupy two columns: the lead cell has
  `width=2`; the right half is a sentinel (`cp=0xFFFFFFFF`, `width=0xFE`).
  When overwriting a wide glyph you must clear **both** halves. The renderer
  writes the lead once and skips the continuation sibling to avoid splitting
  the glyph on screen.
- `cell_blank` = default fg white, bg black, attrs normal, color_mode 0.

### Input model
- `next_token()` reads raw bytes from `STDIN` via `poll`.
- A lone `ESC` (0x1B) is disambiguated from CSI/SS3 sequences with a
  ~25 ms `poll()` after the ESC. Do not remove this; it's what makes `Esc`
  work as a standalone key.
- Decoded keys: `KEY_UP/DOWN/LEFT/RIGHT/HOME/END/PPAGE/NPAGE/DC/
  BACKSPACE/ENTER/ESC/F(1..12)/RESIZE/MOUSE/FOCUS_IN/FOCUS_OUT`.
- SGR mouse: `ESC[<b;x;yM/m` → `KEY_MOUSE` + `MEVENT`. **One event must
  yield exactly one `KEY_MOUSE` read** — there was a historical double-delivery
  bug; never reintroduce a "pending mouse" flag that re-serves the same event
  on the next `wgetch` call.
- Focus events (`ESC[I`/`ESC[O`) come only after `focusreport(true)`.
- `KEY_RESIZE` is produced from the `SIGWINCH` handler; the next
  `wgetch()`/`doupdate()` re-queries `TIOCGWINSZ`, reallocates the grids and
  forces a full redraw.

---

## 4. Where things live (quick symbol map)

**Lifecycle / mode:** `initscr`, `endwin`, `raw`, `cbreak`, `noecho`,
`echo`, `keypad`, `nodelay`, `timeout`, `curs_set`.

**Windows:** `newwin`, `delwin`, `wrefresh`, `refresh`, `wnoutrefresh`,
`doupdate`, `werase`, `erase`, `wclear`, `clear`, `wmove`, `move`.

**Drawing:** `waddch`/`addch`/`mvaddch`, `waddstr`/`addstr`/`mvaddstr`,
`wprintw`/`printw`/`mvprintw`, `box`, `box_rounded`, `whline`, `wvline`.

**Color/attrs:** `start_color`, `init_pair`, `COLOR_PAIR(n)`, `A_*`,
`wattron`, `wattroff`, `wattrset`, `wset_rgb`, `wset_fg_rgb`,
`wset_bg_rgb`, `wset_pair`.

**Input:** `getch`, `wgetch`, `mousemask`, `getmouse`.

**Modern extensions:** `rgb`, `rgb_lerp`, `rgb_split`, `wprintm`/`printm`/
`mvprintm` (markup DSL), `wgradstr`/`gradstr`/`mvgradstr`, `newwin_overlay`,
`wset_transparent`, `wprogressbar`, `tui_title`, `tui_clipboard`,
`tui_link`, `tui_bell`, `tui_flash`, `focusreport`.

**Animation:** `tui_ease_*`, `tui_ease_map`, `TUI_Animator`, `tui_animator_init`,
`tui_animator_init_eased`, `tui_animator_init_sine`, `tui_animator_progress`,
`TUI_Keyframe`, `tui_keyframe_sample`, `TUI_Tween`, `tui_tween_start`,
`tui_tween_cancel`, `tui_tween_cancel_all`, `tui_tween_active`,
`tui_anim_step`, `tui_wait_anim_or_input`, `tui_win_move`,
`tui_effect_fade_win`, `tui_effect_fade_out`, `tui_effect_typewriter`,
`tui_effect_marquee`.

**Terminal profile / QoL:** `TUI_TermInfo`, `tui_terminal_detect`,
`tui_terminal_info`, `tui_terminal_rgb_capable`, `tui_terminal_background`,
`tui_set_terminal_background`, `tui_effect_fade_to_bg`,
`tui_effect_glow_to_bg`.

**Sound (ALSA auto-detected):** `tui_sound_init`, `tui_sound_active`,
`tui_tone_start`, `tui_tone_note`, `tui_tone_stop`, `tui_tone_all_stop`,
`tui_sound_shutdown`, `tui_wave_t` (`TUI_WAVE_SINE/SQUARE/TRIANGLE/SAWTOOTH`),
`TUI_MAX_TONES`. NOTE: ALSA is loaded only at runtime via `dlopen`
(`libasound.so`), so the library never requires ALSA headers or a link-time
dependency. The mixer is thread-safe (a `pthread_mutex_t` guards the voice
table; a single worker thread feeds ALSA). Keep tones asserted within
`[0, TUI_MAX_TONES)`. Call `tui_sound_shutdown()` before `endwin()`.

**Song sequencer:** `TUI_Note` (`wave`, `f1/f2/f3` chord freqs, `vol`,
`beats`), `tui_song_play(notes, count, bpm, loop, voice)`, `tui_song_stop`,
`tui_song_active`, `TUI_SONG_MAX_NOTES`. Runs on its own pthread that sleeps
to a monotonic schedule and programs voices via `tui_tone_note`. Only one song
plays at a time; starting a new one stops the old. `tui_sound_shutdown()`
stops any playing song first. Beware thread timing: keep note counts small and
always stop before shutdown.

---

## 5. Flicker rule (most common mistake)

**Never call `wrefresh()` (or `refresh()`) multiple times within one logical
frame.** Each `wrefresh` runs `doupdate()` and flushes stdout. Because the
screen is cleared/repainted incrementally, that causes visible flicker
(reported on Alacritty). Instead:

```c
wnoutrefresh(winA);
wnoutrefresh(winB);
wnoutrefresh(winC);
doupdate();            /* ONE write per frame */
```

`wnoutrefresh` composites without flushing. This is exactly what `demo.c`'s
`redraw_all()` does.

---

## 6. Guidelines when extending

- **Keep `termui.h` self-documenting.** Add doc comments for new API. Place
  new declarations in the appropriate section (lifecycle / windows / drawing /
  color / input / modern extensions / animation).
- **Implement in `termui.c`** near the related code, or append at the end for
  a distinct subsystem. Static helpers that already exist and are reusable:
  `now_ms`, `cp_width`, `utf8_width_of_str`, `next_cp_adv`, `cell_blank`,
  `win_at`, `ob_write`/`ob_puts`/`ob_printf`/`ob_utf8`, `flush_out`,
  `emit_sgr`, `draw_diff`.
- **Wide characters:** when you place a glyph into a cell yourself (as the
  effects do), always write the continuation sentinel into the next column for
  `cp_width == 2`, and guard the column boundaries.
- **Transparent overlay** behavior is implemented in `wnoutrefresh_win`:
  blank cells (`width==0 && cp==0`) are skipped when `win->overlay` is set.
  Preserve this if you touch compositing.
- **Watch `-Wextra`:** don't leave unused variables/parameters; the build is
  warning-clean.
- **Do not break opaque `WINDOW`** by exposing struct fields in the header
  unless a public accessor is genuinely needed. The demo never dereferences
  windows.

---

## 7. Building & testing (always run these before finishing)

```sh
# both compilers must succeed warning-free
gcc -std=gnu11 -O2 -Wall -Wextra -lm -o /tmp/demo_gcc demo.c
tcc -std=gnu11 -O2 -Wall -Wextra -lm -o /tmp/demo_tcc demo.c

# ASan/UBSan
gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
    -Wall -Wextra -lm -o /tmp/demo_asan demo.c
```

Run the demo under a pseudo-terminal and greet for problems:

```sh
script -qec "/tmp/demo_asan" /tmp/demo.log >/dev/null 2>&1
# send SIGTERM to trigger the restore path; grep the log for sanitizer errors
pgrep -x demo_asan | xargs -r kill -TERM
grep -iE "AddressSanitizer|LeakSanitizer|definitely lost|runtime error:" /tmp/demo.log
```

Sanity checks:

- Leak/UB harnesses live under `/tmp/opencode/harness*.c` (converted to ad-hoc
  tests). Rebuild a minimal harness that exercises new API under ASan when you
  add substantial code.
- Confirm the frame is still one flush (no per-window `wrefresh`).
- Confirm `q`/`Esc` quits, resize returns `KEY_RESIZE` and redraws, mouse
  clicks map to the list, and a lone `Esc` returns `KEY_ESC`.

---

## 8. Terminal/output conventions

- Alternate screen: `ESC[?1049h` / `ESC[?1049l`; cursor hidden `ESC[?25l`.
- Mouse: enable `ESC[?1000h` + `ESC[?1006h` (SGR); disable on exit.
- Focus: `ESC[?1004h` / `ESC[?1004l`.
- Truecolor SGR: `38;2;r;g;b` / `48;2;r;g;b`.
- OSC: title `ESC]0;...BEL`, clipboard `ESC]52;c;BASE64BEL`, hyperlink
  `ESC]8;;urlBEL`.
- All output goes through the buffered `obuf` and a single `flush_out()`;
  never write directly to stdout with `printf`.

---

## 9. Demo layout (for orientation)

- Row 0: title (typewriter animated).
- List pane (left, rounded border) + gradient pane (right, slides in).
- Transparent overlay floating over the gradient pane.
- Showcase band: markup line, gradient text, scrolling marquee, progress bar,
  hyperlink.
- Status band: mouse/focus info + link.
- The main loop runs `tui_wait_anim_or_input(16)` → `tui_anim_step()` →
  handle input → `redraw_all()`.

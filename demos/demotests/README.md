# demotests

Prebuilt demo binaries, compiled from the sources in `../` against the
single-file `../ncursespp.h` (with `NCURSESPP_IMPLEMENTATION`).

Each binary is a standalone build of one demo application (no separate
`.c` to link — the library is header-only):

| Binary | Source | Description |
|---|---|---|
| `demo` | `demo.c` | Interactive showcase of the full ncurses API |
| `stress` | `stress.c` | Stess test (RGB rendering, animation, effects) |
| `stress3d` | `stress3d.c` | 20-scene 3D ray-cast stress test |
| `maze3d` | `maze3d.c` | Ray-cast maze explorer game |
| `anim_sample` | `anim_sample.c` | Animation/easing sample |
| `christmas` | `christmas.c` | Christmas-themed animation (embedded WAV) |
| `diwali` | `diwali.c` | Diwali-themed animation |
| `story` | `story.c` | Story animation |
| `trig` | `trig.c` | Trig / waveform demo |

Build command (from the repository root):

```sh
for src in demos/*.c; do
  name=$(basename "$src" .c)
  gcc -std=gnu11 -O2 -Wall -Wextra -lm -I. \
      -o "demos/demotests/$name" "$src"
done
```

> Note: these compiled binaries are gitignored (build artifacts); this
> folder is tracked via this README.

# tools

## midi_to_notes.py

Convert a Standard MIDI File (SMF) into a C array of `TUI_Note`
initializers for the ncurses++ (termui) sound engine, matching the
`MUS_NOTE(...)` format used by `christmas.c`.

Notes are emitted as **beats** (fractions of a quarter note), so the rhythm
is preserved exactly regardless of the BPM chosen at playback time.

### Usage

```sh
# Clean single-note melody -> C array
python3 tools/midi_to_notes.py song.mid > song_notes.c

# Keep chords (up to 3 voices per beat)
python3 tools/midi_to_notes.py --poly song.mid

# Drop bass/accompaniment (notes below MIDI 52 = E3) when extracting melody
python3 tools/midi_to_notes.py --min-note 52 song.mid

# Transpose / change volume / waveform
python3 tools/midi_to_notes.py --octave -4 --vol 0.12 --wave SINE song.mid
```

To use the result, copy the emitted `static const TUI_Note SONG[] = { ... };`
into `christmas.c` (rename `SONG` to your own array) and play it with
`tui_song_play(SONG, N, bpm, loop, voice)`.

### Options

| Option | Meaning |
|---|---|
| `--mono` | Reduce to one melody line (highest active note). Default. |
| `--poly` | Group simultaneous notes into chords (up to 3 voices). |
| `--min-note N` | Ignore MIDI notes below `N` when picking the melody. |
| `--double` / `--no-double` | Double the melody (f1=f2) for presence. |
| `--vol V` | Amplitude per voice in [0,1]. |
| `--wave W` | `SINE|SQUARE|TRIANGLE|SAWTOOTH`. |
| `--octave N` | Transpose by `N` semitones. |
| `--merge` / `--no-merge` | Merge consecutive same-pitch notes. |

## song_to_wav.py

Render a `MUS_NOTE(...)` C array (as used by `christmas.c`) into a 16-bit
PCM WAV file, reproducing the termui.c synthesis (waveforms, attack/release
envelope, clipping, master gain). Use this to hear exactly what the
ncurses++ sound engine plays, without running the animation.

```sh
python3 tools/song_to_wav.py christmas.c --bpm 104 -o song.wav
# --wave TRIANGLE  --vol 0.14  --sr 44100  (all optional)
```

## wav_to_c.py

Convert a mono 16-bit PCM WAV into a C header with a `static const short NAME[]`
array plus `#define NAME_NFRAMES`, so you can embed a rendered WAV directly in
a program and play it with `tui_wav_play()`.

```sh
python3 tools/wav_to_c.py song.wav --name SONG_WAV -o song_wav.h
# then in C:  tui_wav_play(SONG_WAV, SONG_WAV_NFRAMES, 1, 1.0f);
```

Pipeline used by christmas.c (bakes the carol at 175 BPM into the binary):

```sh
python3 tools/song_to_wav.py christmas.c --bpm 175 -o /tmp/carol.wav
python3 tools/wav_to_c.py /tmp/carol.wav --name WEWISH_WAV -o christmas_wav.h
```

## noise_to_wav.py

Generate a **pink noise** WAV with a fade envelope (slow fade-in, quick
fade-out) — used as the real outro's audio.

```sh
python3 tools/noise_to_wav.py --sr 8000 --dur 13 --fade-in 0.65 \
    --out-frac 0.25 -o outro_noise.wav
python3 tools/wav_to_c.py outro_noise.wav --name OUTRO_NOISE_WAV \
    -o outro_noise_wav.h
```

The termui mixer now plays 8000 Hz WAV sources (resampled to its 44100 Hz
output on the fly) across `TUI_WAV_CHANNELS` channels via
`tui_wav_play(chan, samples, nframes, source_rate, loop, vol)`.

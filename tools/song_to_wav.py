#!/usr/bin/env python3
"""song_to_wav.py — render a MUS_NOTE(...) C array (as used by christmas.c)
into a 16-bit PCM WAV file, reproducing the termui.c synthesis as faithfully
as possible (same waveforms, attack/release envelope, clipping and master
gain). This lets you hear exactly what the ncurses++ sound engine plays.

Notes in the array are sequential: note N starts where note N-1 ends, so the
start time of each note is the cumulative sum of the preceding beat lengths.

Usage:
  python3 tools/song_to_wav.py [input.c ...] --bpm 104 -o song.wav

Options:
  --bpm B   Playback tempo in beats per minute. (default: 104)
  --sr N    Sample rate. (default: 44100)
  --wave W  Override waveform: SINE|SQUARE|TRIANGLE|SAWTOOTH.
  --vol V   Override volume per voice (0..1).
  -o FILE   Output WAV path. (default: song.wav)
"""
import sys, re, math, struct, argparse, wave

WAVE_FN = {
    'SINE':      lambda p: math.sin(2.0 * math.pi * p),
    'SQUARE':    lambda p: 1.0 if p < 0.5 else -1.0,
    'TRIANGLE':  lambda p: 1.0 - 4.0 * abs(p - 0.5),
    'SAWTOOTH':  lambda p: 2.0 * p - 1.0,
}

NOTE_RE = re.compile(
    r'MUS_NOTE\(\s*TUI_WAVE_(\w+)\s*,\s*([-\d.]+)f\s*,\s*([-\d.]+)f\s*,'
    r'\s*([-\d.]+)f\s*,\s*([-\d.]+)f\s*,\s*([-\d.]+)f\s*\)'
)

def parse_notes(text):
    notes = []
    for m in NOTE_RE.finditer(text):
        wave = m.group(1)
        f1, f2, f3, vol, beats = (float(g) for g in m.groups()[1:])
        notes.append((wave, f1, f2, f3, vol, beats))
    return notes

def render(notes, bpm, sr, vol_override, wave_override):
    beat = 60.0 / bpm
    spans = []
    t = 0.0
    for wave, f1, f2, f3, v, b in notes:
        v = v if vol_override is None else vol_override
        w = wave if wave_override is None else wave_override
        dur = b * beat
        for f in (f1, f2, f3):
            if f > 0.0:
                spans.append((t, dur, f, w, v))
        t += dur
    total = t
    n = int(math.ceil(total * sr))
    buf = [0.0] * n

    ATTACK, RELEASE = 240, 420     # termui.c SND_ATTACK/RELEASE_FRAMES
    for st, dur, freq, wave, v in spans:
        fs = int(round(dur * sr))
        if fs <= 0:
            continue
        fn = WAVE_FN.get(wave.upper(), WAVE_FN['TRIANGLE'])
        inc = freq / sr
        phase = 0.0
        ist = int(round(st * sr))
        for k in range(fs):
            idx = ist + k
            if idx >= n:
                break
            env = 1.0
            if k < ATTACK:
                env = k / ATTACK
            left = fs - k
            if left < RELEASE:
                env = left / RELEASE
            if env > 1.0: env = 1.0
            if env < 0.0: env = 0.0
            buf[idx] += fn(phase) * v * env
            phase += inc
            if phase >= 1.0:
                phase -= 1.0

    out = bytearray()
    for s in buf:
        if s > 1.0: s = 1.0
        elif s < -1.0: s = -1.0
        y = int(round(s * 0.33 * 32767.0))   # termui master gain
        out += struct.pack('<h', y)
    return n, bytes(out)

def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('input', nargs='*', default=['christmas.c'],
                    help='C source file(s) containing MUS_NOTE(...) arrays')
    ap.add_argument('--bpm', type=float, default=104.0)
    ap.add_argument('--sr', type=int, default=44100)
    ap.add_argument('--wave', default=None)
    ap.add_argument('--vol', type=float, default=None)
    ap.add_argument('-o', '--out', default='song.wav')
    args = ap.parse_args()

    text = ""
    for path in args.input:
        try:
            with open(path, 'r', encoding='utf-8', errors='replace') as f:
                text += f.read() + "\n"
        except OSError as e:
            print("cannot read %s: %s" % (path, e), file=sys.stderr)
            return 1

    notes = parse_notes(text)
    if not notes:
        print("no MUS_NOTE(...) entries found in %s" % ", ".join(args.input),
              file=sys.stderr)
        return 1

    n, pcm = render(notes, args.bpm, args.sr, args.vol, args.wave)
    with wave.open(args.out, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(args.sr)
        w.writeframes(pcm)

    print("notes=%d  bpm=%.1f  sr=%d  duration=%.2fs  -> %s"
          % (len(notes), args.bpm, args.sr, n / args.sr, args.out))
    return 0

if __name__ == '__main__':
    sys.exit(main())

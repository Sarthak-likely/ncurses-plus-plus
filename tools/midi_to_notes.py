#!/usr/bin/env python3
"""midi_to_notes.py — convert a Standard MIDI File (SMF) into a C array of
TUI_Note initializers for the ncurses++ (termui) sound engine, matching the
MUS_NOTE(...) format used by christmas.c.

Notes are emitted as BEATS (fractions of a quarter note), so the rhythm is
preserved exactly regardless of the BPM chosen at playback time (the song is
played with tui_song_play(notes, n, bpm, ...)).

Usage:
  python3 tools/midi_to_notes.py input.mid [options]

Options:
  --mono        Reduce to a single melody line (the highest active note at
                any moment); good for a clean, recognisable tune. [default]
  --raw         Emit exactly the note-on -> note-off events, one array entry
                per note (preserves repeated-note articulations). Ideal for
                monophonic files.
  --poly        Emit chords: simultaneous notes are grouped into one entry
                (up to 3 voices: f1/f2/f3) with the shared start time.
  --min-note N  Ignore pitches below MIDI note N (drop bass/accompaniment)
                when picking the melody in mono mode. (default: 52 = E3)
  --double      Double the melody (f1=f2) for extra presence. [default: on]
  --vol V       Amplitude per voice in [0,1]. (default: 0.14)
  --wave W      Waveform name: SINE|SQUARE|TRIANGLE|SAWTOOTH. (default:
                TRIANGLE)
  --octave N    Transpose by N semitones (negative = down). (default: 0)
  --merge       Merge consecutive same-pitch notes into one longer note.
                [default: on]
"""
import sys, struct, argparse

NOTE_NAMES = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
def note_name(p):
    return "%s%d" % (NOTE_NAMES[int(p) % 12], (int(p) // 12) - 1)

def freq_of(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)

def read_vlq(data, off):
    v = 0
    while True:
        b = data[off]; off += 1
        v = (v << 7) | (b & 0x7f)
        if not (b & 0x80):
            return v, off

def parse_midi(path):
    with open(path, 'rb') as f:
        data = f.read()
    if data[:4] != b'MThd':
        raise ValueError("not a MIDI file (missing MThd)")
    fmt, ntrks, div = struct.unpack('>HHH', data[8:14])
    if div & 0x8000:
        raise ValueError("SMPTE timing division not supported")
    tpb = div
    tempo = 500000
    off = 14
    events = []          # (tick, midi_note, 1/0 on/off)
    for _ in range(ntrks):
        if data[off:off+4] != b'MTrk':
            continue
        length = struct.unpack('>I', data[off+4:off+8])[0]
        chunk = data[off+8:off+8+length]
        off += 8 + length
        pos = 0; tick = 0; running = None
        while pos < len(chunk):
            d, pos = read_vlq(chunk, pos)
            tick += d
            b = chunk[pos]; pos += 1
            if b & 0x80:
                running = b
            else:
                b = running; pos -= 1
            kind = b & 0xF0
            if b == 0xFF:
                mt = chunk[pos]; pos += 1
                ln, pos = read_vlq(chunk, pos)
                meta = chunk[pos:pos+ln]; pos += ln
                if mt == 0x51 and len(meta) >= 3:
                    tempo = meta[0] << 16 | meta[1] << 8 | meta[2]
                continue
            if kind == 0x90:
                n = chunk[pos]; v = chunk[pos+1]; pos += 2
                events.append((tick, n, 1 if v > 0 else 0))
            elif kind == 0x80:
                n = chunk[pos]; pos += 2
                events.append((tick, n, 0))
            elif kind in (0xB0, 0xE0):
                pos += 2
            elif kind in (0xC0, 0xD0):
                pos += 1
            elif kind == 0xA0:
                pos += 2
            elif b in (0xF0, 0xF7):
                ln, pos = read_vlq(chunk, pos); pos += ln
    return fmt, tpb, tempo, events

def collect_notes(events):
    """Return [(start_beat, dur_beat, midi)] from on/off events."""
    active = {}
    notes = []
    for tick, n, on in sorted(events, key=lambda e: (e[0], e[1])):
        if on:
            active[n] = tick
        else:
            if n in active:
                notes.append((active[n], tick, n))
                del active[n]
    end_tick = max((e[0] for e in notes), default=0)
    for n, t0 in active.items():
        notes.append((t0, end_tick + tpb, n))   # clamp hanging notes
    return notes

def mono_segments(notes, tpb, min_note, merge):
    """Reduce to one melody line: the highest active note over time."""
    active = set()
    times = sorted({s for s, e, p in notes} | {e for s, e, p in notes})
    by_time = {}
    for s, e, p in notes:
        by_time.setdefault(s, []).append((p, +1))
        by_time.setdefault(e, []).append((p, -1))
    segments = []
    cur_top = None
    cur_start = None
    for t in times:
        for p, sign in by_time.get(t, []):
            if p < min_note:
                continue
            if sign > 0:
                active.add(p)
            else:
                active.discard(p)
        top = max(active) if active else None
        if top != cur_top:
            if cur_top is not None:
                segments.append((cur_start, t, cur_top))
            cur_top = top
            cur_start = t
    if cur_top is not None:
        segments.append((cur_start, times[-1], cur_top))
    out = []
    for t0, t1, p in segments:
        if t1 <= t0:
            continue
        if merge and out and out[-1][2] == p:
            out[-1] = (out[-1][0], t1, p)
        else:
            out.append((t0, t1, p))
    return [(t0 / tpb, (t1 - t0) / tpb, p) for t0, t1, p in out]

def poly_notes(notes, tpb):
    """Group simultaneous note-ons into chord entries (up to 3 voices)."""
    starts = {}
    for s, e, p in notes:
        starts.setdefault(s, []).append((p, e))
    out = []
    for s in sorted(starts):
        grp = sorted(starts[s], key=lambda x: (x[0], x[1]))
        end = max(e for _, e in grp)
        pitches = [p for p, e in grp]
        # slice into up to 3 voices: low, mid, high
        f1 = pitches[0] if len(pitches) >= 1 else 0
        f2 = pitches[1] if len(pitches) >= 2 else 0
        f3 = pitches[2] if len(pitches) >= 3 else 0
        out.append((s / tpb, (end - s) / tpb, f1, f2, f3))
    return out

WAVES = {
    'SINE': 'TUI_WAVE_SINE',
    'SQUARE': 'TUI_WAVE_SQUARE',
    'TRIANGLE': 'TUI_WAVE_TRIANGLE',
    'SAWTOOTH': 'TUI_WAVE_SAWTOOTH',
}

def emit_mono(segs, args):
    wave = WAVES[args.wave.upper()]
    lines = []
    for beat0, dur, p in segs:
        f = freq_of(p + args.octave)
        if args.double:
            lines.append("    MUS_NOTE(%s, %.2ff, %.2ff, 0.0f, %.2ff, %.2ff),"
                         % (wave, f, f, args.vol, dur))
        else:
            lines.append("    MUS_NOTE(%s, %.2ff, 0.0f, 0.0f, %.2ff, %.2ff),"
                         % (wave, f, args.vol, dur))
    return lines

def emit_poly(notes, args):
    wave = WAVES[args.wave.upper()]
    lines = []
    for beat0, dur, f1, f2, f3 in notes:
        q = [freq_of(f + args.octave) if f else 0.0 for f in (f1, f2, f3)]
        lines.append("    MUS_NOTE(%s, %.2ff, %.2ff, %.2ff, %.2ff, %.2ff),"
                     % (wave, q[0], q[1], q[2], args.vol, dur))
    return lines

def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('midi', help='input .mid file')
    ap.add_argument('--mono', action='store_true', dest='mono')
    ap.add_argument('--raw', action='store_true', dest='raw')
    ap.add_argument('--poly', action='store_true', dest='poly')
    ap.add_argument('--min-note', type=int, default=52)
    ap.add_argument('--double', action='store_true', default=True)
    ap.add_argument('--no-double', action='store_false', dest='double')
    ap.add_argument('--vol', type=float, default=0.14)
    ap.add_argument('--wave', default='TRIANGLE')
    ap.add_argument('--octave', type=int, default=0)
    ap.add_argument('--merge', action='store_true', default=True)
    ap.add_argument('--no-merge', action='store_false', dest='merge')
    args = ap.parse_args()

    fmt, tpb, tempo, events = parse_midi(args.midi)
    notes = collect_notes(events)
    if not notes:
        print("// no notes found", file=sys.stderr)
        return 1

    bpm = 60.0e6 / tempo
    print("// Generated by tools/midi_to_notes.py from %s" % args.midi)
    print("// format=%d ticks_per_beat=%d source_bpm=%.1f notes=%d"
          % (fmt, tpb, bpm, len(notes)))
    if args.poly:
        out = poly_notes(notes, tpb)
        body = emit_poly(out, args)
    elif args.raw:
        raws = [(s / tpb, (e - s) / tpb, p) for s, e, p in notes]
        raws.sort(key=lambda x: (x[0], x[2]))
        body = emit_mono(raws, args)
    else:
        segs = mono_segments(notes, tpb, args.min_note, args.merge)
        body = emit_mono(segs, args)
    print("static const TUI_Note SONG[] = {")
    for ln in body:
        print(ln)
    print("};")
    return 0

if __name__ == '__main__':
    sys.exit(main())

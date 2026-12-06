#!/usr/bin/env python3
"""noise_to_wav.py — generate a pink-noise WAV with a fade envelope:
slow fade-in, then a quick fade-out. Use it for the outro's "real" audio.

Usage:
  python3 tools/noise_to_wav.py -o outro_noise.wav [options]

Options:
  --sr N      Sample rate. (default: 8000)
  --dur S     Total duration in seconds. (default: 13)
  --in F      Fraction of duration used for the slow fade-in. (default: 0.65)
  --out F     Fraction of duration used for the quick fade-out (taken from
              the end). (default: 0.25)
  --amp A     Peak amplitude 0..1. (default: 0.45)
"""
import sys, math, random, struct, wave, argparse

def pink_particles(n, rng):
    """Paul Kellet / Voss-style pink noise (one-pole filter)."""
    b0=b1=b2=b3=b4=b5=0.0
    out=[]
    for _ in range(n):
        white = rng.uniform(-1.0, 1.0)
        b0 = 0.99886*b0 + white*0.0555179
        b1 = 0.99332*b1 + white*0.0750759
        b2 = 0.96900*b2 + white*0.1538520
        b3 = 0.86650*b3 + white*0.3104856
        b4 = 0.55000*b4 + white*0.5329522
        b5 = -0.7616*b5 - white*0.0168980
        v = b0+b1+b2+b3+b4+b5 + white*0.5362
        out.append(v * 0.11)
    return out

def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('-o','--out', default='outro_noise.wav')
    ap.add_argument('--sr', type=int, default=8000)
    ap.add_argument('--dur', type=float, default=13.0)
    ap.add_argument('--fade-in', dest='fade_in', type=float, default=0.65)
    ap.add_argument('--out-frac', type=float, default=0.25)
    ap.add_argument('--amp', type=float, default=0.45)
    ap.add_argument('--seed', type=int, default=12345)
    args = ap.parse_args()

    n = int(round(args.dur * args.sr))
    rng = random.Random(args.seed)
    p = pink_particles(n, rng)

    fade_in = int(n * args.fade_in)
    fade_out = int(n * args.out_frac)
    samples = []
    for i, v in enumerate(p):
        env = 1.0
        if i < fade_in:
            env = i / float(fade_in) if fade_in else 1.0
        if i > n - fade_out:
            env = (n - i) / float(fade_out) if fade_out else 0.0
        if env < 0.0: env = 0.0
        if env > 1.0: env = 1.0
        y = v * env * args.amp * 32767.0
        y = max(-32767.0, min(32767.0, y))
        samples.append(int(round(y)))

    pcm = b''.join(struct.pack('<h', s) for s in samples)
    with wave.open(args.out, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(args.sr)
        w.writeframes(pcm)
    print("wrote %s (%d frames @ %d Hz, %.2fs)" % (args.out, n, args.sr, args.dur))
    return 0

if __name__ == '__main__':
    sys.exit(main())

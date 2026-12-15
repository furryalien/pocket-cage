#!/usr/bin/env python3
"""make_birdsong.py - pocket-cage's sounds, made from numbers (no recordings, no service).

Writes the cage's cues into assets/sounds/ as canonical clips (16 kHz mono s16, the
600 Hz - 7 kHz band the speaker plays, peak -1 dBFS, 5 ms fades), ready for

    python3 tools/make_sounds.py build

The cage's own cues (appended to make_sounds.py's CUES): song (three variants: a
canary's roll, a budgie's warble, a lovebird's chatter), flap (wings on take-off),
bell (the little bell, the ball's rattle), splash (the bath). And the tank's cues
said of a cage: feed (seed into the cup), light_on /
light_off (the cover lifted / drawn down), wipe (the floor swept), eat (a peck),
spook (an alarm and a burst of wings), investigate (a curious chirp), welcome (a
dawn chorus), arrival (a chick's cheeps), stage_up (a phrase of song, rising).
The rest (the UI's, the crab's, the drop-in) stay as they were; a tap stays silent, as
the tank's always was (c_tap, a fingernail on brass, is kept for whoever wants it).

Deterministic: the same numbers every run (a fixed seed per cue).

    python3 tools/make_birdsong.py            # every cue
    python3 tools/make_birdsong.py song bell  # some
"""
import os, sys, wave

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DST = os.path.join(ROOT, "assets", "sounds")
RATE = 16000
NORM_DB = -1.0
FADE_MS = 5


def t_of(sec):
    return np.arange(int(sec * RATE)) / RATE


def env(n, a=0.004, r=0.05, shape=1.0):
    """attack a s, release r s (exponential-ish), over n samples"""
    e = np.ones(n)
    na, nr = max(1, int(a * RATE)), max(1, int(r * RATE))
    e[:na] = np.linspace(0, 1, na)
    if nr < n:
        e[-nr:] *= np.linspace(1, 0, nr) ** shape
    return e


def sweep(f0, f1, sec, curve=1.0, harm=(1.0, 0.25, 0.08), vib=0.0, vib_hz=0.0):
    """a tone gliding f0 -> f1 (curve > 1: late, < 1: early), a few harmonics, optional vibrato"""
    t = t_of(sec)
    u = (t / max(sec, 1e-6)) ** curve
    f = f0 + (f1 - f0) * u
    if vib:
        f = f * (1 + vib * np.sin(2 * np.pi * vib_hz * t))
    ph = 2 * np.pi * np.cumsum(f) / RATE
    x = np.zeros_like(t)
    for k, a in enumerate(harm, 1):
        x += a * np.sin(k * ph)
    return x


def noise(sec, rng):
    return rng.standard_normal(int(sec * RATE))


def bandpass(x, lo, hi, edge=0.25):
    """a band in the spectrum with raised-cosine edges (edge: of each edge's frequency) - a brick wall would ring at
    the edge all through the clip, a faint steady whine"""
    n = len(x)
    pad = int(0.05 * RATE)
    X = np.fft.rfft(np.pad(x, (pad, pad)))
    f = np.fft.rfftfreq(n + 2 * pad, 1 / RATE)
    g = np.ones_like(f)
    w0, w1 = lo * edge, hi * edge
    g[f < lo - w0] = 0
    m = (f >= lo - w0) & (f < lo)
    g[m] = 0.5 - 0.5 * np.cos(np.pi * (f[m] - (lo - w0)) / w0)
    g[f > hi + w1] = 0
    m = (f > hi) & (f <= hi + w1)
    g[m] = 0.5 + 0.5 * np.cos(np.pi * (f[m] - hi) / w1)
    return np.fft.irfft(X * g, n + 2 * pad)[pad:pad + n]


def place(out, x, at):
    i = int(at * RATE)
    if i >= len(out):
        return
    n = min(len(x), len(out) - i)
    out[i:i + n] += x[:n]


def chirp(f0, f1, sec, curve=1.0, a=0.003, r=0.4, **kw):
    x = sweep(f0, f1, sec, curve, **kw)
    return x * env(len(x), a, sec * r)


def finish(x):
    x = bandpass(x, 650, 6600, 0.12)             # the speaker's band, gently
    pk = np.max(np.abs(x)) or 1
    x = x / pk * 10 ** (NORM_DB / 20)
    nf = int(FADE_MS * RATE / 1000)
    x[:nf] *= np.linspace(0, 1, nf)
    x[-nf:] *= np.linspace(1, 0, nf)
    return np.round(x * 32767).astype("<i2")


# ------------------------------------------------------------------ the cues
def c_tap(rng):        # a fingernail on a brass bar: three inharmonic partials, a quick ring
    t = t_of(0.12)
    x = sum(a * np.sin(2 * np.pi * f * t) * np.exp(-t * d) for f, a, d in ((2850, 1, 38), (4170, 0.6, 52), (5630, 0.35, 70)))
    click = np.zeros_like(t); click[:40] = rng.standard_normal(40) * np.linspace(1, 0, 40)
    return x + 0.6 * click


def c_feed(rng):       # seed poured into the cup: a patter of tiny clicks, thickest in the middle
    out = np.zeros(int(0.45 * RATE))
    for i in range(34):
        at = 0.02 + 0.38 * rng.beta(2, 2)
        n = rng.integers(20, 50)
        c = rng.standard_normal(n) * np.linspace(1, 0, n) ** 2
        c = bandpass(np.pad(c, (0, 200)), 1800 + rng.random() * 2500, 6500)[:n + 120]
        place(out, c * (0.5 + rng.random()), at)
    return out


def swish(rng, sec, f0, f1):
    n = noise(sec, rng)
    out = np.zeros_like(n)
    k = 8
    for i in range(k):     # the band moves f0 -> f1 across the clip, in k pieces cross-faded
        u = (i + 0.5) / k
        fc = f0 + (f1 - f0) * u
        part = bandpass(n, fc * 0.6, fc * 1.5)
        w = np.exp(-((np.linspace(0, 1, len(n)) - u) * k / 1.6) ** 2)
        out += part * w
    return out * env(len(out), 0.06, 0.15)


def c_light_off(rng):  # the cover drawn down: cloth, falling
    return swish(rng, 0.5, 3200, 1100)


def c_light_on(rng):   # the cover lifted: cloth, rising
    return swish(rng, 0.42, 1200, 3400)


def c_wipe(rng):       # the floor swept: two strokes of a little brush
    out = np.zeros(int(0.36 * RATE))
    for at in (0.0, 0.17):
        s = bandpass(noise(0.15, rng), 2200, 6800) * env(int(0.15 * RATE), 0.02, 0.08)
        place(out, s, at)
    return out


def c_eat(rng, v):     # a peck at a seed: tk-tk, a husk cracking
    out = np.zeros(int(0.16 * RATE))
    for i, at in enumerate((0.0, 0.055 + 0.01 * v)):
        t = t_of(0.03)
        f = 2300 + 500 * v + 300 * i
        k = np.sin(2 * np.pi * f * t) * np.exp(-t * 180) + 0.5 * rng.standard_normal(len(t)) * np.exp(-t * 400)
        place(out, k * (1 - 0.3 * i), at)
    return out


def c_spook(rng):      # an alarm: two sharp falling calls and a burst of wings
    out = np.zeros(int(0.55 * RATE))
    place(out, chirp(4800, 2600, 0.09, 0.7, r=0.3), 0.0)
    place(out, chirp(4600, 2500, 0.09, 0.7, r=0.3) * 0.8, 0.11)
    n = 0.4
    w = bandpass(noise(n, rng), 700, 3500) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 21 * t_of(n)))) * env(int(n * RATE), 0.01, 0.2)
    place(out, w * 0.7, 0.12)
    return out


def c_investigate(rng):   # curious: pip, pip, and a rising question
    out = np.zeros(int(0.5 * RATE))
    place(out, chirp(3600, 3900, 0.045), 0.0)
    place(out, chirp(3700, 4000, 0.045), 0.09)
    place(out, chirp(3000, 4900, 0.16, 1.6, r=0.5, vib=0.02, vib_hz=30), 0.2)
    return out


def roll(rng, f_hi, f_lo, syl, rate, n, harm=(1, 0.2)):   # a canary's roll: one syllable many times over
    out = np.zeros(int((n / rate + 0.1) * RATE))
    for i in range(n):
        j = 1 + 0.03 * rng.standard_normal()
        place(out, chirp(f_hi * j, f_lo * j, syl, 0.8, r=0.5, harm=harm), i / rate)
    return out


def c_song(rng, v):
    if v == 1:          # a canary: two rolls and a clear whistle
        out = np.zeros(int(1.7 * RATE))
        place(out, roll(rng, 5200, 3400, 0.035, 18, 11), 0.0)
        place(out, roll(rng, 3800, 4600, 0.03, 22, 9) * 0.9, 0.68)
        place(out, chirp(3300, 3300, 0.45, r=0.4, vib=0.015, vib_hz=12) * 0.8, 1.15)
        return out
    if v == 2:          # a budgie: a soft warble, wandering in pitch
        t = t_of(1.4)
        f = 2900 + 700 * np.sin(2 * np.pi * 3.1 * t) + 400 * np.sin(2 * np.pi * 7.3 * t + 1) + 250 * np.sin(2 * np.pi * 17 * t)
        ph = 2 * np.pi * np.cumsum(f) / RATE
        am = 0.55 + 0.45 * np.abs(np.sin(2 * np.pi * 5.5 * t))
        return (np.sin(ph) + 0.3 * np.sin(2 * ph)) * am * env(len(t), 0.03, 0.2)
    out = np.zeros(int(1.2 * RATE))   # a lovebird: quick sharp chatter
    at = 0.0
    for i in range(9):
        f = 3800 + 900 * rng.random()
        place(out, chirp(f, f * (0.75 + 0.2 * rng.random()), 0.05 + 0.03 * rng.random(), r=0.5, harm=(1, 0.35, 0.15)), at)
        at += 0.09 + 0.06 * rng.random()
    return out


def c_flap(rng):       # wings on take-off: a soft flutter
    n = 0.28
    w = bandpass(noise(n, rng), 800, 3000) * (0.4 + 0.6 * np.abs(np.sin(2 * np.pi * 11 * t_of(n)))) * env(int(n * RATE), 0.01, 0.12)
    return w


def c_bell(rng):       # the little brass bell
    t = t_of(0.9)
    return sum(a * np.sin(2 * np.pi * f * t) * np.exp(-t * d) for f, a, d in ((2430, 1, 5.5), (2448, 0.6, 6), (5830, 0.45, 9), (6600, 0.2, 14)))


def c_splash(rng):     # the bath: splashes and droplets
    out = np.zeros(int(0.6 * RATE))
    for at in (0.0, 0.14, 0.3):
        s = bandpass(noise(0.12, rng), 900, 5500) * env(int(0.12 * RATE), 0.005, 0.1, 2)
        place(out, s * (1 - at), at)
    for i in range(10):
        f = 2500 + 3000 * rng.random()
        place(out, chirp(f, f * 1.4, 0.025, r=0.6) * 0.35, 0.05 + 0.5 * rng.random())
    return out


def c_welcome(rng):    # a dawn chorus: calls coming in one by one, then together
    out = np.zeros(int(2.1 * RATE))
    place(out, chirp(3400, 4200, 0.12, r=0.5), 0.0)
    place(out, chirp(3600, 4400, 0.12, r=0.5), 0.22)
    place(out, roll(rng, 5000, 3600, 0.035, 18, 8) * 0.7, 0.45)
    place(out, c_song(np.random.default_rng(7), 3)[: int(0.8 * RATE)] * 0.6, 0.9)
    place(out, chirp(3300, 3300, 0.5, r=0.5, vib=0.015, vib_hz=11) * 0.7, 1.5)
    return out


def c_arrival(rng):    # a chick: thin high cheeps, quickening, and a little trill
    out = np.zeros(int(1.5 * RATE))
    at = 0.0
    for i in range(5):
        place(out, chirp(5600, 4900, 0.07, r=0.5), at)
        at += 0.2 - 0.025 * i
    place(out, roll(rng, 5800, 4600, 0.03, 24, 9) * 0.8, at + 0.05)
    return out


def c_stage_up(rng):   # grown: a phrase of song climbing, then held
    out = np.zeros(int(0.85 * RATE))
    for i, f in enumerate((2800, 3300, 3900, 4500)):
        place(out, chirp(f, f * 1.08, 0.07, r=0.4), i * 0.1)
    place(out, chirp(4700, 4700, 0.4, r=0.5, vib=0.02, vib_hz=14), 0.42)
    return out


CUES = {
    "feed": [c_feed], "light_on": [c_light_on], "light_off": [c_light_off], "wipe": [c_wipe],
    "eat": [lambda r: c_eat(r, 0), lambda r: c_eat(r, 1), lambda r: c_eat(r, 2)],
    "spook": [c_spook], "investigate": [c_investigate], "welcome": [c_welcome], "arrival": [c_arrival], "stage_up": [c_stage_up],
    "song": [lambda r: c_song(r, 1), lambda r: c_song(r, 2), lambda r: c_song(r, 3)],
    "flap": [c_flap], "bell": [c_bell], "splash": [c_splash],
}


def write(path, x):
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(x.tobytes())


def main(names):
    for cue in names or CUES:
        makers = CUES[cue]
        for fn in os.listdir(DST):              # a cue's old clips (and variants) go: these are its clips now
            if fn == f"{cue}.wav" or (fn.startswith(f"{cue}-") and fn.endswith(".wav") and fn[len(cue) + 1:-4].isdigit()):
                os.remove(os.path.join(DST, fn))
        for v, make in enumerate(makers, 1):
            rng = np.random.default_rng(sum(map(ord, cue)) * 31 + v)
            x = finish(make(rng))
            name = f"{cue}.wav" if len(makers) == 1 else f"{cue}-{v}.wav"
            write(os.path.join(DST, name), x)
            print(f"{name}: {len(x) / RATE:.2f} s")


if __name__ == "__main__":
    bad = [a for a in sys.argv[1:] if a not in CUES]
    if bad:
        sys.exit(f"not a cage cue: {' '.join(bad)} (the cues: {' '.join(CUES)})")
    main(sys.argv[1:])

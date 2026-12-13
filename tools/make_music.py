"""Original chiptune soundtrack of the five bonus levels. Everything is synthesised here from code.
usage: python make_music.py <output folder>      (needs numpy and ffmpeg)"""
import subprocess, sys, wave
from pathlib import Path
import numpy as np

SR = 44100
SCALES = {"minor": [0, 2, 3, 5, 7, 8, 10], "major": [0, 2, 4, 5, 7, 9, 11], "hijaz": [0, 1, 4, 5, 7, 8, 10], "dorian": [0, 2, 3, 5, 7, 9, 10]}
hz = lambda n: 440 * 2 ** ((n - 69) / 12)


def pulse(f, t, duty):
    """Band-limited enough pulse wave: the difference of two polyBLEP saws."""
    def saw(ph, dt):
        y = 2 * ph - 1
        a = ph < dt; y[a] -= -(1 - ph[a] / dt) ** 2
        b = ph > 1 - dt; y[b] -= ((ph[b] - 1) / dt + 1) ** 2
        return y
    dt = f / SR
    return (saw((f * t) % 1, dt) - saw((f * t + duty) % 1, dt)) * .5


def env(n, a, d, s, r):
    e = np.ones(n) * s; A, D, R = int(a * SR), int(d * SR), int(r * SR)
    e[:A] = np.linspace(0, 1, A)[:n]; k = max(0, min(n - A, D)); e[A:A + k] = np.linspace(1, s, D)[:k]
    R = min(R, n); e[n - R:] *= np.linspace(1, 0, R); return e


class Song:
    def __init__(self, seed, bpm, root, scale, prog, bars):
        self.r = np.random.default_rng(seed); self.b = 60 / bpm; self.root = root; self.sc = SCALES[scale]; self.prog = prog
        self.n = int((bars * 4 * self.b + 1.5) * SR); self.m = np.zeros((self.n, 2)); self.duck = np.ones(self.n)

    def deg(self, d, octv=0):
        return self.root + 12 * (octv + d // 7) + self.sc[d % 7]

    def add(self, buf, beat, x, g, pan=0.):
        i = int(beat * self.b * SR); x = x[:max(0, self.n - i)]
        buf[i:i + len(x), 0] += x * g * (1 - max(0, pan)); buf[i:i + len(x), 1] += x * g * (1 + min(0, pan))

    def tone(self, note, beats, duty=.25, a=.004, d=.09, s=.55, r=.03, vib=0.):
        n = int(beats * self.b * SR); t = np.arange(n) / SR
        if vib: t = t + vib * np.sin(2 * np.pi * 5.5 * t) * np.clip(t * 4, 0, 1) / hz(note)
        return pulse(hz(note), t, duty) * env(n, a, d, s, r)

    def tri(self, note, beats):
        n = int(beats * self.b * SR); ph = (hz(note) * np.arange(n) / SR) % 1
        return np.round((4 * np.abs(ph - .5) - 1) * 7.5) / 7.5 * env(n, .003, .05, .85, .02)

    def kick(self):
        n = int(.2 * SR); t = np.arange(n) / SR; return np.sin(2 * np.pi * (48 * t + 150 / 28 * (1 - np.exp(-28 * t)))) * np.exp(-t * 15)

    def noise(self, dur, hold, dec):
        n = int(dur * SR); x = np.repeat(self.r.choice([-1., 1.], n // hold + 1), hold)[:n]; return x * np.exp(-np.arange(n) / SR * dec)

    def build(self, plan, motif, lead_duty):
        lead, rest, drums = (np.zeros((self.n, 2)) for _ in range(3)); bar = 0
        for part, bars in plan:
            for b in range(bars):
                t0 = bar * 4; ch = self.prog[b % len(self.prog)]; last = b == bars - 1; loud = part in ("drop", "drop2")
                # bass
                if part != "intro":
                    pat = [0, .5, 1, 1.5, 2, 2.5, 3, 3.5] if loud else [0, 1.5, 2, 3.5]
                    for i, p in enumerate(pat):
                        self.add(rest, t0 + p, self.tri(self.deg(ch, -2) + (12 if loud and i % 2 else 0), .46), .42)
                # arpeggio
                tones = [ch, ch + 2, ch + 4, ch + 7]; step = .25 if part != "break" else .5
                for i in range(int(4 / step)):
                    k = [0, 1, 2, 3, 2, 1][i % 6] if part != "drop2" else [0, 2, 1, 3][i % 4]
                    self.add(rest, t0 + i * step, self.tone(self.deg(tones[k], 0), step * .9, .125, d=.05, s=.25), .10 if loud else .13, .45 if i % 2 else -.45)
                # melody
                if part != "intro":
                    for p, ln, d in motif[(b // 2) % len(motif)] if b % 2 == 0 else motif[(b // 2 + 1) % len(motif)]:
                        dd = d + ch; o = 1
                        if part == "break": self.add(lead, t0 + p, self.tone(self.deg(dd, 0), ln * 1.3, .5, a=.02, s=.6, r=.1, vib=.25), .13)
                        else:
                            self.add(lead, t0 + p, self.tone(self.deg(dd, o), ln * .92, lead_duty, vib=.2 if ln >= 1 else 0), .19 if loud else .14, -.1)
                            if loud: self.add(lead, t0 + p, self.tone(self.deg(dd + 2, o), ln * .92, lead_duty), .08, .35)
                # drums
                if part in ("verse", "drop", "drop2", "outro") and not (last and part == "verse"):
                    for q in range(4):
                        self.add(drums, t0 + q, self.kick(), .75); i = int((t0 + q) * self.b * SR); n = int(.16 * SR); self.duck[i:i + n] = np.minimum(self.duck[i:i + n], np.linspace(.45, 1, n)[:self.n - i])
                        if q % 2: self.add(drums, t0 + q, self.noise(.16, 3, 24), .30)
                        self.add(drums, t0 + q + .5, self.noise(.05, 1, 70), .16)
                        if loud: [self.add(drums, t0 + q + h, self.noise(.03, 1, 110), .09) for h in (.25, .75)]
                if last and part in ("verse", "break"):            # snare roll into the drop
                    for i in range(16): self.add(drums, t0 + i * .25, self.noise(.1, 3, 34), .05 + .018 * i)
                if b == 0 and loud: self.add(drums, t0, self.noise(1.4, 2, 3.2), .22)
                bar += 1
        e = int(self.b * .75 * SR); echo = np.zeros_like(lead)
        for k in (1, 2, 3): echo[e * k:] += lead[:-e * k][:, ::-1 if k % 2 else 1] * .34 ** k * 1.3
        m = (lead + echo + rest) * self.duck[:, None] + drums
        self.add(m, bar * 4, self.tone(self.deg(self.prog[0], 0), 2, .25, s=.6, r=.8), .3); self.add(m, bar * 4, self.kick(), .8)
        m = np.tanh(m * 1.25); return m / np.abs(m).max() * .89


PLAN = [("intro", 2), ("verse", 8), ("drop", 8), ("break", 4), ("verse", 4), ("drop2", 8), ("outro", 2)]
M1 = [[(0, 1, 4), (1, .5, 2), (1.5, .5, 4), (2, 1.5, 7), (3.5, .5, 4)], [(0, .5, 4), (.5, .5, 5), (1, 1, 4), (2, 1, 2), (3, 1, 0)]]
M2 = [[(0, .75, 0), (.75, .75, 2), (1.5, .5, 4), (2, .75, 7), (2.75, .75, 4), (3.5, .5, 2)], [(0, 1.5, 4), (1.5, .5, 2), (2, 2, 0)], [(0, .5, 7), (.5, .5, 4), (1, .5, 2), (1.5, .5, 4), (2, 1, 7), (3, 1, 9)]]
M3 = [[(0, .5, 4), (.5, .25, 3), (.75, .25, 4), (1, .5, 2), (1.5, .5, 1), (2, 1, 0), (3, .5, 1), (3.5, .5, 2)], [(0, 1, 4), (1, .5, 5), (1.5, .5, 4), (2, .5, 3), (2.5, .5, 2), (3, 1, 1)]]
M4 = [[(i * .5, .5, d) for i, d in enumerate([0, 4, 7, 4, 2, 4, 9, 7])], [(0, .75, 7), (.75, .75, 6), (1.5, .5, 4), (2, 1, 2), (3, .5, 4), (3.5, .5, 2)]]
M5 = [[(i * .25, .25, d) for i, d in enumerate([0, 7, 4, 7, 2, 7, 4, 7, 0, 7, 4, 9, 7, 4, 2, 4])], [(0, .5, 9), (.5, .5, 7), (1, .5, 4), (1.5, .5, 7), (2, .5, 4), (2.5, .5, 2), (3, 1, 0)]]
SONGS = [("1", Song, 1, 112, 60, "major", [0, 4, 5, 3], M1, .5), ("2", Song, 2, 124, 57, "minor", [0, 5, 2, 6], M2, .25), ("3", Song, 3, 130, 62, "hijaz", [0, 0, 1, 0], M3, .25),
         ("4", Song, 4, 142, 59, "dorian", [0, 3, 6, 4], M4, .125), ("5", Song, 5, 152, 52, "minor", [0, 5, 3, 4], M5, .25)]

if __name__ == "__main__":
    out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
    for name, cls, seed, bpm, root, sc, prog, motif, duty in SONGS:
        s = cls(seed, bpm, root, sc, prog, sum(b for _, b in PLAN)); x = s.build(PLAN, motif, duty); w = out / f"{name}.wav"
        with wave.open(str(w), "wb") as f: f.setnchannels(2); f.setsampwidth(2); f.setframerate(SR); f.writeframes((x * 32767).astype("<i2").tobytes())
        subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(w), "-b:a", "160k", str(out / f"{name}.mp3")], check=True); w.unlink(); print(name, bpm, round(len(x) / SR, 1), "s")

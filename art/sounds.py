"""Makes the launcher's sounds from nothing but arithmetic.

    python art/sounds.py

Writes assets/*.wav (16-bit mono, 22050 Hz) and src/engine.h, the engine speed
that both the sound and the rev counter follow.
"""
import math
import random
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RATE = 22050
LENGTH = 5.0    # seconds, as LENGTH in src/downhill.c
TAU = 2 * math.pi

# Seconds and revs per minute. The dips are the four hairpins and two gear changes.
RPM = [(0, 950), (1.03, 950), (1.25, 5400), (1.42, 7600), (1.70, 7450), (1.75, 5300), (1.92, 6700),
       (2.02, 4300), (2.32, 7200), (2.43, 4200), (2.92, 7500), (3.05, 4200), (3.66, 7600),
       (3.80, 4200), (4.36, 7700), (4.42, 5500), (5.0, 7000)]
THROTTLE = [(0, .12), (1.03, .12), (1.08, 1), (1.70, 1), (1.72, .2), (1.77, 1), (1.90, 1), (1.93, .2),
            (2.02, .2), (2.06, 1), (2.32, 1), (2.34, .2), (2.43, .2), (2.47, 1), (2.92, 1), (2.94, .2),
            (3.05, .2), (3.09, 1), (3.66, 1), (3.68, .2), (3.80, .2), (3.84, 1), (4.36, 1), (4.38, .2),
            (4.43, 1), (5, 1)]
# Start, end and loudness of each squeal: the launch, then the hairpins.
SQUEALS = [(1.22, 1.66, .8), (1.90, 2.10, .5), (2.32, 2.53, .55), (2.94, 3.16, .6), (3.67, 3.93, .75)]


def follow(keys, t):
    for (a, x), (b, y) in zip(keys, keys[1:]):
        if t <= b:
            return x + (y - x) * (t - a) / (b - a)
    return keys[-1][1]


def cycle(falloff, size=4096):
    """One turn of a four-stroke, four-cylinder engine: every fourth harmonic is
    the firing, and the weak ones between make it burble."""
    r = random.Random(86)
    parts = [(k, (1 if k % 4 == 0 else .30 if k % 2 == 0 else .13) * k ** -falloff, r.uniform(0, TAU))
             for k in range(1, 64)]
    wave_ = [sum(a * math.sin(TAU * k * i / size + p) for k, a, p in parts) for i in range(size)]
    top = max(map(abs, wave_))
    return [v / top for v in wave_]


def launch():
    r = random.Random(86)
    soft, hard = cycle(1.5), cycle(.55)
    out, phase, hiss = [], 0.0, 0.0
    squeal_phase, wobble = 0.0, 0.0
    for n in range(int(LENGTH * RATE)):
        t = n / RATE
        rpm, gas = follow(RPM, t), follow(THROTTLE, t)
        phase = (phase + rpm / 120 / RATE) % 1
        i = int(phase * 4096) & 4095
        noise = r.uniform(-1, 1)
        hiss += (noise - hiss) * .35
        body = soft[i] * (1 - .7 * gas) + hard[i] * .7 * gas
        body += hiss * .16 * gas * (1 + body)               # air and exhaust
        loud = (.22 + .5 * gas) * (.55 + .45 * rpm / 7600)
        v = math.tanh(body * 1.7) * loud

        wobble += (r.uniform(-1, 1) - wobble) * .012
        for start, end, level in SQUEALS:
            if start < t < end:
                x = (t - start) / (end - start)
                level *= min(1, x * 6) * min(1, (1 - x) * 3)
                squeal_phase += (1120 - 170 * x + 900 * wobble) / RATE
                s = (math.sin(TAU * squeal_phase) + .5 * math.sin(2 * TAU * squeal_phase + 1)
                     + .28 * math.sin(3 * TAU * squeal_phase))
                v += level * (.24 * s + .16 * hiss) * (.8 + 2.5 * abs(wobble))

        if .18 < t < .47:                                   # the pop-up lights
            v += .10 * math.sin(TAU * 172 * t) * (1 + math.sin(TAU * 43 * t)) * min(1, (.47 - t) * 20)
        for click in (.455, .575):
            if t >= click:
                v += .5 * noise * math.exp(-(t - click) * 260)
        out.append(v * max(0, min(1, t * 8)) * max(0, min(1, (4.95 - t) / .4)))
    return out


def tone(notes, seconds, decay):
    """Soft notes, given as (start, Hz)."""
    out = []
    for n in range(int(seconds * RATE)):
        t, v = n / RATE, 0
        for start, hz in notes:
            x = t - start
            if x >= 0:
                v += min(1, x * 700) * math.exp(-x * decay) * (
                    math.sin(TAU * hz * x) + .25 * math.sin(2 * TAU * hz * x))
        out.append(v * min(1, (seconds - t) * 100))
    return out


def save(name, samples, peak):
    top = max(map(abs, samples))
    data = b"".join(struct.pack("<h", int(v / top * peak * 32767)) for v in samples)
    with wave.open(str(ROOT / f"assets/{name}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data)
    print(name, len(data))


def main():
    save("move", tone([(0, 1500)], .035, 130), .16)
    save("choose", tone([(0, 660), (.06, 990)], .22, 22), .26)
    save("back", tone([(0, 880), (.06, 587)], .2, 24), .22)
    save("launch", launch(), .8)
    steps = [round(follow(RPM, LENGTH * i / 200)) for i in range(201)]
    rows = "\n".join("    " + " ".join(f"{v}," for v in steps[i:i + 14]) for i in range(0, 201, 14))
    (ROOT / "src/engine.h").write_text(
        "/* Made by art/sounds.py. Engine speed during the launch animation, evenly spaced. */\n"
        f"#define ENGINE_POINTS {len(steps)}\n"
        f"static const unsigned short engine_rpm[ENGINE_POINTS] = {{\n{rows}\n}};\n",
        encoding="utf-8", newline="\n")


main()

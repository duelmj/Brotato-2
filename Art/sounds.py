"""Makes every sound and all the music for Scrapheart from scratch.
    python Art/sounds.py <output folder> [name ...]
Prints one line per file with its length, peak and loudness, and fails if anything is silent or clips."""
import os
import sys
import wave
from concurrent.futures import ProcessPoolExecutor
import numpy as np

SR = 44100
TAU = 2 * np.pi


# ------------------------------------------------------------------ building blocks
def span(sec):
    return np.arange(int(SR * sec)) / SR


def noise(sec, seed):
    return np.random.default_rng(seed).uniform(-1, 1, int(SR * sec))


def sweep(f0, f1, sec, curve=1.0, shape="sine", phase=0.0):
    """A tone that slides from f0 to f1."""
    t = np.linspace(0, 1, int(SR * sec), endpoint=False) ** curve
    return tone(f0 * (f1 / f0) ** t, shape, phase)


def tone(freq, shape="sine", phase=0.0):
    p = (np.cumsum(freq) / SR + phase) % 1.0
    if shape == "sine":
        return np.sin(TAU * p)
    if shape == "tri":
        return 4 * np.abs(p - 0.5) - 1
    d = np.maximum(freq / SR, 1e-6)

    def blep(x):  # rounds the corner of each jump, so the tone does not hiss
        y = np.zeros_like(x)
        a, b = x < d, x > 1 - d
        u = x[a] / d[a]
        y[a] = u + u - u * u - 1
        u = (x[b] - 1) / d[b]
        y[b] = u * u + u + u + 1
        return y
    if shape == "saw":
        return 2 * p - 1 - blep(p)
    if shape == "square":
        return np.where(p < 0.5, 1.0, -1.0) + blep(p) - blep((p + 0.5) % 1.0)
    raise ValueError(shape)


def env(n, attack=0.002, decay=0.1, hold=0.0, power=1.0):
    """Quick rise, optional hold, then an exponential fall."""
    t = np.arange(n) / SR
    up = np.clip(t / max(attack, 1e-5), 0, 1)
    down = np.exp(-np.maximum(t - attack - hold, 0) / max(decay, 1e-4))
    tail = np.clip((n - np.arange(n)) / (0.004 * SR), 0, 1)
    return up * down ** power * tail


def band(x, low=None, high=None, order=2):
    """Keeps frequencies between low and high."""
    n = len(x)
    size = n + SR // 10
    f = np.fft.rfftfreq(size, 1 / SR)
    gain = np.ones_like(f)
    if high:
        gain /= np.sqrt(1 + (f / high) ** (2 * order))
    if low:
        gain *= 1 / np.sqrt(1 + (low / np.maximum(f, 1e-3)) ** (2 * order))
    return np.fft.irfft(np.fft.rfft(x, size) * gain, size)[:n]


def slide(x, h0, h1, low=None, steps=8, curve=1.0):
    """A low-pass filter that moves from h0 to h1, by blending between fixed filters."""
    pos = np.linspace(0, 1, len(x)) ** curve * (steps - 1)
    out = np.zeros(len(x))
    for i in range(steps):
        w = np.clip(1 - np.abs(pos - i), 0, 1)
        if w.any():
            out += band(x, low, h0 * (h1 / h0) ** (i / (steps - 1))) * w
    return out


def drive(x, amount):
    return np.tanh(x * amount) / np.tanh(amount)


def mix(*parts):
    """Each part is a sound, or (sound, start in seconds, volume)."""
    parts = [p if isinstance(p, tuple) else (p, 0, 1) for p in parts]
    n = max(int(s * SR) + len(x) for x, s, _ in parts)
    out = np.zeros(n)
    for x, s, v in parts:
        i = int(s * SR)
        out[i:i + len(x)] += x * v
    return out


def ring(freqs, sec, decay, seed=0, falloff=0.75):
    """Struck metal: a set of clashing partials, higher ones dying sooner."""
    rng = np.random.default_rng(seed)
    t = span(sec)
    out = np.zeros(len(t))
    for i, f in enumerate(freqs):
        out += np.sin(TAU * f * t + rng.uniform(0, TAU)) * np.exp(-t / (decay * falloff ** i)) / (1 + 0.35 * i)
    return out * env(len(t), 0.0008, 10)


def room(x, sec=0.35, wet=0.18, seed=5, bright=4500):
    """A short echo made of fading noise."""
    tail = noise(sec, seed) * np.exp(-span(sec) / (sec * 0.28))
    tail = band(tail, 200, bright)
    tail /= np.sqrt(np.sum(tail ** 2))
    n = len(x) + len(tail)
    w = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(tail, n), n)
    out = np.zeros(n)
    out[:len(x)] += x
    return out + w * wet


# ------------------------------------------------------------------ sound effects
def fire_rifle():
    crack = band(noise(0.16, 1), 500, 6500) * env(int(SR * 0.16), 0.0006, 0.022)
    punch = sweep(260, 62, 0.16, 0.45) * env(int(SR * 0.16), 0.001, 0.045)
    clank = ring([1870, 2650, 3910], 0.12, 0.02, 1)
    return room(drive(mix((crack, 0, 0.8), (punch, 0, 1.0), (clank, 0.012, 0.18)), 1.8), 0.25, 0.14)


def fire_smg():
    a = band(noise(0.08, 2), 1200, 8000) * env(int(SR * 0.08), 0.0005, 0.012)
    b = sweep(420, 130, 0.08, 0.5, "tri") * env(int(SR * 0.08), 0.001, 0.018)
    return drive(mix((a, 0, 0.7), (b, 0, 0.7), (ring([2900, 4100], 0.06, 0.01, 2), 0.01, 0.2)), 1.5)


def fire_shotgun():
    n = int(SR * 0.42)
    blast = slide(noise(0.42, 3), 7000, 500, 60) * env(n, 0.001, 0.07)
    punch = sweep(170, 40, 0.42, 0.4) * env(n, 0.001, 0.09)
    pump = mix((band(noise(0.05, 4), 900, 4000) * env(int(SR * 0.05), 0.002, 0.012), 0, 1), (band(noise(0.05, 5), 700, 3000) * env(int(SR * 0.05), 0.002, 0.012), 0.09, 1))
    return room(mix((drive(mix((blast, 0, 1.4), (punch, 0, 1.2)), 2.2), 0, 1), (pump, 0.24, 0.22)), 0.4, 0.2)


def fire_sniper():
    n = int(SR * 0.6)
    zap = sweep(3400, 120, 0.6, 0.35, "saw") * env(n, 0.001, 0.08)
    body = sweep(210, 45, 0.6, 0.4) * env(n, 0.001, 0.13)
    crack = band(noise(0.6, 6), 1500, None) * env(n, 0.0004, 0.02)
    hum = ring([880, 1318, 1975], 0.6, 0.16, 3) * 0.16
    return room(drive(mix((band(zap, 100, 6000), 0, 0.5), (body, 0, 1), (crack, 0, 0.6), (hum, 0, 1)), 1.8), 0.6, 0.25)


def fire_launcher():
    n = int(SR * 0.34)
    thump = sweep(190, 55, 0.34, 0.5) * env(n, 0.003, 0.09)
    air = band(noise(0.34, 7), 200, 1400) * env(n, 0.004, 0.05)
    lid = ring([640, 1010, 1490], 0.3, 0.07, 4)
    return room(drive(mix((thump, 0, 1.2), (air, 0, 0.7), (lid, 0.02, 0.16)), 1.6), 0.3, 0.15)


def fire_welder():
    n = int(SR * 0.2)
    gate = np.repeat(np.random.default_rng(8).uniform(0, 1, 60) > 0.42, n // 60 + 1)[:n]
    buzz = tone(np.full(n, 118.0), "saw") * 0.5 + band(noise(0.2, 9), 2200, 9000)
    return band(buzz * np.convolve(gate, np.ones(24) / 24, "same"), 150, 9000) * env(n, 0.001, 0.05)


def fire_saw():
    n = int(SR * 0.4)
    spin = sweep(520, 940, 0.4, 0.5, "saw") * (0.7 + 0.3 * np.sin(TAU * 46 * span(0.4)))
    return room(mix((band(spin, 400, 5000) * env(n, 0.01, 0.09), 0, 0.6), (ring([2210, 3340, 4720, 6100], 0.4, 0.1, 5), 0, 0.3),
                    (band(noise(0.4, 10), 1500, 6000) * env(n, 0.01, 0.05), 0, 0.3)), 0.25, 0.12)


def fire_flame():
    n = int(SR * 0.26)
    e = np.sin(np.pi * np.linspace(0, 1, n)) ** 1.2
    roar = band(noise(0.26, 11), 90, 1500, 1) * (0.75 + 0.25 * np.sin(TAU * 31 * span(0.26)))
    return roar * e


def fire_fist():
    n = int(SR * 0.3)
    hiss = band(noise(0.3, 12), 2500, 9000) * env(n, 0.002, 0.04)
    thunk = sweep(230, 60, 0.3, 0.4) * env(n, 0.001, 0.06)
    return room(drive(mix((hiss, 0, 0.45), (thunk, 0, 1.1), (ring([410, 690, 1180], 0.25, 0.05, 6), 0.03, 0.3)), 1.8), 0.25, 0.12)


def fire_needle():
    n = int(SR * 0.22)
    chord = sum(sweep(f * 1.5, f, 0.22, 0.4, "tri") for f in (1318, 1760, 2217))
    return room(mix((chord / 3 * env(n, 0.001, 0.035), 0, 0.8), (band(noise(0.22, 13), 5000, None) * env(n, 0.0005, 0.01), 0, 0.4)), 0.3, 0.2, bright=8000)


def hit(i):
    f = [(1240, 1930, 3010), (1410, 2240, 3350), (1090, 1720, 2790)][i]
    return mix((ring(f, 0.11, 0.02, 20 + i), 0, 0.5), (band(noise(0.05, 23 + i), 800, 5000) * env(int(SR * 0.05), 0.0005, 0.008), 0, 0.7))


def crit():
    return room(mix((hit(0), 0, 0.8), (ring([2093, 3136, 4186, 6270], 0.35, 0.09, 30), 0, 0.6), (sweep(300, 90, 0.12, 0.5) * env(int(SR * 0.12), 0.001, 0.03), 0, 0.8)), 0.3, 0.2, bright=8000)


def kill(i):
    n = int(SR * 0.42)
    pop = slide(noise(0.42, 40 + i), 5000, 400, 90) * env(n, 0.001, 0.05)
    low = sweep(210 - 25 * i, 50, 0.42, 0.45) * env(n, 0.001, 0.06)
    rng = np.random.default_rng(50 + i)
    bits = [(ring(rng.uniform(900, 4200, 4), 0.2, 0.035, 60 + i * 9 + k), 0.04 + 0.055 * k + rng.uniform(0, 0.02), 0.3 * 0.75 ** k) for k in range(5)]
    return room(drive(mix((pop, 0, 0.9), (low, 0, 0.9), *bits), 1.5), 0.3, 0.14)


def explode(sec, low, seed):
    n = int(SR * sec)
    boom = slide(noise(sec, seed), 6500, 130, 30, curve=0.5) * env(n, 0.002, sec * 0.2)
    sub = sweep(low * 3, low, sec, 0.35) * env(n, 0.002, sec * 0.22)
    crack = band(noise(sec, seed + 1), 1200, None) * env(n, 0.0004, 0.018)
    rng = np.random.default_rng(seed)
    bits = [(ring(rng.uniform(700, 3000, 4), 0.25, 0.04, seed + k), rng.uniform(0.12, sec * 0.7), 0.10) for k in range(6)]
    return room(drive(mix((boom, 0, 2.2), (sub, 0, 1.3), (crack, 0, 0.5), *bits), 2.4), 0.7, 0.2, bright=2500)


def bolt():
    return mix((ring([2637, 5274, 7040], 0.16, 0.035, 70), 0, 0.6), (ring([3520, 5990], 0.12, 0.03, 71), 0.03, 0.4))


def hurt():
    n = int(SR * 0.34)
    crunch = drive(band(noise(0.34, 72), 150, 2600) * env(n, 0.001, 0.05), 3)
    glitch = sweep(520, 110, 0.34, 0.6, "square") * env(n, 0.001, 0.07)
    return room(mix((crunch, 0, 0.8), (band(glitch, 80, 3000), 0, 0.4), (ring([330, 507, 811], 0.3, 0.08, 73), 0, 0.5)), 0.25, 0.12)


def whoosh(sec, f0, f1, seed):
    n = int(SR * sec)
    return slide(noise(sec, seed), f0, f1, 300) * np.sin(np.pi * np.linspace(0, 1, n) ** 0.7) ** 2


def notes(seq, sec, decay, shape="tri", gap=0.09, extra=2.0):
    """A little tune from frequencies."""
    parts = []
    for i, f in enumerate(seq):
        n = int(SR * sec)
        x = tone(np.full(n, float(f)), shape) + 0.35 * tone(np.full(n, f * extra), "sine")
        parts.append((x * env(n, 0.003, decay), i * gap, 0.6))
    return band(mix(*parts), 60, 7000)


def note(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def revive():
    return room(mix((notes([note(n) for n in (57, 64, 69, 73, 76, 81)], 0.6, 0.2, "tri", 0.07), 0.08, 1), (sweep(60, 700, 0.5, 1.5, "saw") * env(int(SR * 0.5), 0.2, 0.1) * 0.25, 0, 1)), 0.6, 0.25)


def jump():
    return mix((sweep(210, 460, 0.16, 0.7, "tri") * env(int(SR * 0.16), 0.004, 0.05), 0, 0.6), (whoosh(0.16, 1500, 4000, 74), 0, 0.5))


def land():
    n = int(SR * 0.16)
    return mix((sweep(150, 55, 0.16, 0.5) * env(n, 0.001, 0.035), 0, 1), (band(noise(0.16, 75), 200, 1800) * env(n, 0.001, 0.02), 0, 0.6))


def step(i):
    n = int(SR * 0.08)
    return mix((sweep(180 + 40 * i, 80, 0.08, 0.5) * env(n, 0.001, 0.014), 0, 0.7), (ring([(620, 940), (700, 1100)][i], 0.08, 0.014, 76 + i), 0, 0.3),
               (band(noise(0.08, 78 + i), 400, 2400) * env(n, 0.001, 0.01), 0, 0.5))


def round_start():
    horn = sum(tone(np.full(int(SR * 0.75), f * d), "saw") for f in (110, 164.8, 220) for d in (0.996, 1.004)) / 6
    horn = slide(horn, 500, 3200, 60, curve=0.6) * env(len(horn), 0.03, 0.16, 0.3)
    return room(drive(mix((horn, 0, 1.6), (explode(0.5, 45, 80), 0, 0.35)), 1.4), 0.8, 0.25)


def round_clear():
    return room(notes([note(n) for n in (69, 73, 76, 81)], 0.55, 0.16, "square", 0.1) * 0.7, 0.6, 0.25)


def ui(kind):
    n = int(SR * 0.07)
    if kind == "Click":
        return mix((sweep(900, 520, 0.07, 0.6, "tri") * env(n, 0.001, 0.014), 0, 0.7), (band(noise(0.03, 81), 2000, 7000) * env(int(SR * 0.03), 0.0005, 0.004), 0, 0.5))
    if kind == "Hover":
        return sweep(1250, 1400, 0.045, 1, "sine") * env(int(SR * 0.045), 0.002, 0.01)
    if kind == "Lock":
        return mix((ring([1500, 2300], 0.08, 0.015, 82), 0, 0.6), (ring([1050, 1700], 0.1, 0.02, 83), 0.06, 0.8))
    if kind == "Tick":
        return mix((ring([1760, 3520], 0.12, 0.03, 84), 0, 0.7), (sweep(500, 300, 0.05) * env(int(SR * 0.05), 0.001, 0.01), 0, 0.5))
    if kind == "Deny":
        a = band(tone(np.full(int(SR * 0.11), 150.0), "square"), 80, 1500) * env(int(SR * 0.11), 0.003, 0.05)
        return mix((a, 0, 0.6), (a, 0.12, 0.6))


def buy():
    return room(mix((ring([1568, 3136, 4700], 0.4, 0.09, 85), 0.05, 0.6), (ring([2093, 4186, 6270], 0.5, 0.12, 86), 0.13, 0.6), (band(noise(0.04, 87), 1000, 5000) * env(int(SR * 0.04), 0.001, 0.008), 0, 0.6)), 0.3, 0.15, bright=8000)


def sell():
    return room(mix(*[(ring([1900 + 260 * k, 3700 + 310 * k], 0.14, 0.03, 88 + k), 0.045 * k, 0.5) for k in range(5)]), 0.2, 0.12, bright=8000)


def reroll():
    rng = np.random.default_rng(93)
    clicks = [(band(noise(0.03, 94 + k), 900, 4500) * env(int(SR * 0.03), 0.0005, 0.005), 0.012 * k + 0.0022 * k * k, 0.5 + 0.2 * rng.random()) for k in range(11)]
    return mix(*clicks, (ring([1318, 1976], 0.25, 0.05, 95), 0.40, 0.4))


def combine():
    clank = ring([523, 811, 1310, 2090], 0.5, 0.12, 96)
    return room(mix((clank, 0, 0.7), (clank, 0.14, 0.6), (notes([note(n) for n in (64, 69, 76, 81)], 0.5, 0.18, "tri", 0.05), 0.26, 0.9)), 0.5, 0.22)


def heal():
    return room(notes([note(n) for n in (76, 81, 88)], 0.35, 0.1, "sine", 0.06), 0.4, 0.25)


def enemy_shoot():
    n = int(SR * 0.2)
    return mix((sweep(700, 170, 0.2, 0.5, "square") * env(n, 0.002, 0.04), 0, 0.35), (band(noise(0.2, 97), 300, 2200) * env(n, 0.002, 0.03), 0, 0.8))


def enemy_charge():
    n = int(SR * 0.6)
    rev = sweep(70, 260, 0.6, 1.3, "saw") * (0.7 + 0.3 * tone(np.linspace(18, 44, n), "square"))
    return band(rev, 60, 2600) * np.linspace(0.25, 1, n) * np.clip((n - np.arange(n)) / (0.06 * SR), 0, 1)


def mortar():
    n = int(SR * 0.35)
    return room(drive(mix((sweep(150, 60, 0.35, 0.5) * env(n, 0.002, 0.08), 0, 1.2), (band(noise(0.35, 98), 150, 900) * env(n, 0.003, 0.06), 0, 1)), 1.6), 0.4, 0.2)


def beep():
    return tone(np.full(int(SR * 0.07), 1480.0), "square") * env(int(SR * 0.07), 0.002, 0.03, 0.03) * 0.5


def spawn():
    n = int(SR * 0.3)
    return room(mix((sweep(90, 420, 0.3, 0.8, "saw") * env(n, 0.06, 0.06, 0.05) * 0.3, 0, 1), (ring([370, 590, 950], 0.25, 0.05, 99), 0.12, 0.5)), 0.3, 0.2)


def boss_roar():
    n = int(SR * 1.7)
    t = span(1.7)
    growl = sum(tone(f * (1 + 0.03 * np.sin(TAU * 5.3 * t + i)) * np.linspace(1.15, 0.72, n), "saw") for i, f in enumerate((55, 58.5, 82.4, 110.7)))
    growl *= 0.65 + 0.35 * np.sin(TAU * np.linspace(27, 17, n).cumsum() / SR)
    steam = band(noise(1.7, 100), 900, 5000) * np.linspace(0, 1, n) ** 2 * 0.35
    e = np.clip(t / 0.09, 0, 1) * np.clip((1.7 - t) / 0.55, 0, 1)
    return room(drive((slide(growl, 500, 1900, 40, curve=0.7) + steam) * e, 2.0), 0.9, 0.3, bright=2500)


def game_over():
    return room(mix((notes([note(n) for n in (64, 60, 57, 52)], 1.0, 0.35, "saw", 0.28), 0, 0.6), (sweep(120, 34, 1.5, 0.6, "saw") * env(int(SR * 1.5), 0.02, 0.4) * 0.3, 0.75, 1)), 1.0, 0.3)


def victory():
    tune = [(69, 0), (69, 0.14), (69, 0.28), (73, 0.42), (71, 0.70), (73, 0.88), (76, 1.02)]
    parts = [(notes([note(n), ], 0.7, 0.22 if i < 6 else 0.6, "square"), s, 0.55) for i, (n, s) in enumerate(tune)]
    chord = [(notes([note(n)], 1.8, 0.7, "saw"), 1.02, 0.28) for n in (45, 57, 64, 69, 73)]
    return room(mix(*parts, *chord), 1.1, 0.3)


def heartbeat():
    n = int(SR * 0.16)
    beat = sweep(95, 42, 0.16, 0.5) * env(n, 0.004, 0.045)
    return mix((beat, 0, 1), (beat, 0.2, 0.7))


EFFECTS = {
    "Fire_Rifle": fire_rifle, "Fire_Smg": fire_smg, "Fire_Shotgun": fire_shotgun, "Fire_Sniper": fire_sniper, "Fire_Launcher": fire_launcher,
    "Fire_Welder": fire_welder, "Fire_Saw": fire_saw, "Fire_Flame": fire_flame, "Fire_Fist": fire_fist, "Fire_Needle": fire_needle,
    "Hit1": lambda: hit(0), "Hit2": lambda: hit(1), "Hit3": lambda: hit(2), "Crit": crit,
    "Kill1": lambda: kill(0), "Kill2": lambda: kill(1), "Kill3": lambda: kill(2),
    "Explode": lambda: explode(0.8, 38, 110), "BigExplode": lambda: explode(1.8, 28, 120), "Slam": lambda: explode(1.0, 32, 130),
    "Bolt": bolt, "Hurt": hurt, "Dodge": lambda: whoosh(0.24, 900, 5000, 140), "Revive": revive, "Jump": jump, "Land": land,
    "Step1": lambda: step(0), "Step2": lambda: step(1), "RoundStart": round_start, "RoundClear": round_clear,
    "Click": lambda: ui("Click"), "Hover": lambda: ui("Hover"), "Lock": lambda: ui("Lock"), "Tick": lambda: ui("Tick"), "Deny": lambda: ui("Deny"),
    "Buy": buy, "Sell": sell, "Reroll": reroll, "Combine": combine, "Heal": heal,
    "EnemyShoot": enemy_shoot, "EnemyCharge": enemy_charge, "Mortar": mortar, "Beep": beep, "Spawn": spawn, "BossRoar": boss_roar,
    "GameOver": game_over, "Victory": victory, "Heartbeat": heartbeat,
}


# ------------------------------------------------------------------ music
class Song:
    """A loop in 16th-note steps. Tails that run past the end wrap round to the start, so it repeats without a gap."""

    def __init__(self, bpm, bars):
        self.step = 60 / bpm / 4
        self.n = int(round(bars * 16 * self.step * SR))
        self.tracks = {}
        self.cache = {}

    def add(self, track, x, step, vol=1.0, pan=0.0):
        out = self.tracks.setdefault(track, np.zeros((self.n, 2)))
        i = int(round(step * self.step * SR)) % self.n
        gains = np.array([np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)]) * vol
        while len(x):
            part = x[:self.n - i]
            out[i:i + len(part)] += part[:, None] * gains
            x, i = x[len(part):], 0

    def once(self, key, make):
        if key not in self.cache:
            self.cache[key] = make()
        return self.cache[key]

    def wrap_filter(self, track, low, high, order=2):
        x = self.tracks[track]
        f = np.fft.rfftfreq(self.n, 1 / SR)
        g = np.ones_like(f)
        if high:
            g /= np.sqrt(1 + (f / high) ** (2 * order))
        if low:
            g /= np.sqrt(1 + (low / np.maximum(f, 1e-3)) ** (2 * order))
        self.tracks[track] = np.fft.irfft(np.fft.rfft(x, axis=0) * g[:, None], self.n, axis=0)

    def echo(self, track, steps, back, times=4):
        x = self.tracks[track]
        d, out = int(round(steps * self.step * SR)), x.copy()
        for k in range(1, times + 1):
            tap = np.roll(x, d * k, axis=0) * back ** k
            out += tap[:, ::-1] if k % 2 else tap
        self.tracks[track] = out

    def reverb(self, tracks, sec, wet, seed=9):
        n = int(SR * sec)
        rng = np.random.default_rng(seed)
        ir = np.zeros((self.n, 2))
        ir[:n] = rng.normal(size=(n, 2)) * np.exp(-np.arange(n) / SR / (sec * 0.22))[:, None]
        f = np.fft.rfftfreq(self.n, 1 / SR)
        g = 1 / np.sqrt(1 + (f / 3800) ** 4) / np.sqrt(1 + (250 / np.maximum(f, 1e-3)) ** 4)
        ir /= np.sqrt(np.sum(ir ** 2, axis=0))
        bus = sum(self.tracks[t] for t in tracks)
        self.tracks["reverb"] = np.fft.irfft(np.fft.rfft(bus, axis=0) * np.fft.rfft(ir, axis=0) * g[:, None], self.n, axis=0) * wet

    def duck(self, tracks, hits, depth=0.6, sec=0.16):
        """Dips the volume at each kick, so the beat breathes."""
        g = np.ones(self.n)
        m = int(sec * SR)
        dip = 1 - depth * (1 - np.linspace(0, 1, m)) ** 1.5
        for h in hits:
            i = int(round(h * self.step * SR)) % self.n
            k = min(m, self.n - i)
            g[i:i + k] = np.minimum(g[i:i + k], dip[:k])
        for t in tracks:
            self.tracks[t] *= g[:, None]

    def done(self, loud):
        x = sum(self.tracks.values())
        x = x / np.sqrt(np.mean(x ** 2)) * loud
        return np.tanh(x * 1.1) / 1.1


def kick(deep=48, click=0.35):
    n = int(SR * 0.34)
    return drive(mix((sweep(deep * 4.2, deep, 0.34, 0.28) * env(n, 0.001, 0.09, 0.02), 0, 1), (band(noise(0.02, 200), 1500, 7000) * env(int(SR * 0.02), 0.0005, 0.004), 0, click)), 1.6)


def snare(seed=201, tail=0.07):
    n = int(SR * 0.3)
    return mix((band(noise(0.3, seed), 900, 8500) * env(n, 0.001, tail), 0, 0.8), (sweep(290, 170, 0.3, 0.4, "tri") * env(n, 0.001, 0.04), 0, 0.6), (ring([820, 1330], 0.15, 0.03, seed), 0, 0.15))


def hat(open_=False, seed=202):
    sec = 0.22 if open_ else 0.05
    return band(noise(sec, seed), 6500, None, 3) * env(int(SR * sec), 0.0008, 0.06 if open_ else 0.011)


def clank(seed, lo=500):
    rng = np.random.default_rng(seed)
    return ring(np.sort(rng.uniform(lo, lo * 6, 5)), 0.35, 0.05, seed)


def bass(n, sec, bright, dirt=2.0, shape="saw"):
    f = np.full(int(SR * sec), note(n))
    x = tone(f, shape) * 0.6 + tone(f * 1.006, shape, 0.3) * 0.4 + tone(f / 2, "sine") * 0.7
    return drive(slide(x, bright, bright * 0.25, 30, steps=5) * env(len(f), 0.004, sec * 0.55, sec * 0.2), dirt)


def pluck(n, sec=0.4, decay=0.1, shape="square", bright=4000):
    f = np.full(int(SR * sec), note(n))
    return band(tone(f, shape) * 0.5 + tone(f * 1.004, shape, 0.4) * 0.4, 80, bright) * env(len(f), 0.002, decay)


def pad(chord, sec, bright=1500, seed=0):
    n = int(SR * (sec + 0.8))
    rng = np.random.default_rng(seed)
    x = sum(tone(np.full(n, note(c) * d), "saw", rng.random()) for c in chord for d in (0.994, 1.0, 1.006)) / (len(chord) * 3)
    t = np.arange(n) / SR
    return band(x, 120, bright) * np.clip(t / 0.5, 0, 1) * np.clip((sec + 0.8 - t) / 0.8, 0, 1)


def lead(n, sec, bright=3500, shape="saw", vibrato=0.006):
    t = span(sec + 0.15)
    f = note(n) * (1 + vibrato * np.sin(TAU * 5.6 * t) * np.clip(t * 3 - 0.4, 0, 1))
    x = tone(f, shape) * 0.5 + tone(f * 1.005, shape, 0.3) * 0.4 + tone(f * 0.5, "square") * 0.2
    return band(x, 150, bright) * env(len(t), 0.012, 0.09, sec * 0.85)


def music_combat():
    s = Song(132, 24)
    roots = [40, 40, 43, 38, 40, 40, 36, 38]                      # E minor
    riff = [0, None, 0, 12, None, 0, 10, None, 0, None, 0, 7, None, 10, 12, None]
    kicks = []
    for bar in range(24):
        b, r, part = bar * 16, roots[bar % 8], bar // 8
        for k in ((0, 6, 8, 14) if bar % 2 else (0, 4, 8, 12) if part else (0, 8, 10)):
            s.add("kick", s.once("k", kick), b + k, 0.95)
            kicks.append(b + k)
        for k in (4, 12):
            s.add("snare", s.once("s", snare), b + k, 0.62)
        if bar % 8 == 7:
            for k in (13, 14, 15):
                s.add("snare", s.once("s", snare), b + k, 0.3 + 0.1 * (k - 13))
        for k in range(16):
            if k % 2 == 0 or part == 2:
                s.add("hat", s.once("o" if k % 8 == 6 else "h", lambda k=k: hat(k % 8 == 6)), b + k, 0.30 if k % 4 == 2 else 0.17, 0.25)
        for k in (3, 11) if bar % 2 else (7, 10):
            s.add("metal", s.once(("c", k), lambda k=k: clank(210 + k)), b + k, 0.18, -0.45 if k % 2 else 0.45)
        for k, up in enumerate(riff):
            if up is not None:
                s.add("bass", s.once(("b", r + up, part), lambda: bass(r + up, s.step * 1.15, 900 + 500 * part)), b + k, 0.5)
        minor = {40: (52, 55, 59), 43: (55, 59, 62), 38: (54, 57, 62), 36: (52, 55, 60)}[r]
        if part:
            for k in range(0, 16, 2):
                n = minor[(k // 2) % 3] + (12 if (k // 2) % 4 == 3 else 0) + 12
                s.add("arp", s.once(("a", n), lambda: pluck(n, 0.3, 0.07)), b + k, 0.20, 0.4 * (-1) ** (k // 2))
        if bar % 2 == 0 or r != roots[(bar - 1) % 8]:
            s.add("pad", pad(minor, 16 * s.step * (2 if r == roots[(bar + 1) % 8] else 1), 1300, bar), b, 0.30)
    tune = [(76, 0, 6), (74, 6, 2), (71, 8, 6), (67, 14, 2), (69, 16, 4), (71, 20, 4), (74, 24, 8),
            (74, 32, 6), (71, 38, 2), (67, 40, 8), (66, 48, 4), (69, 52, 4), (74, 56, 8)]
    for start in (128, 192, 256, 320):
        for n, k, l in tune:
            s.add("lead", lead(n - (12 if start == 128 else 0), l * s.step * 0.9), start + k, 0.20, 0.1)
    s.echo("lead", 3, 0.38)
    s.echo("arp", 3, 0.3, 3)
    s.reverb(["snare", "lead", "arp", "metal", "pad"], 1.4, 0.22)
    s.duck(["bass", "pad", "arp", "reverb"], kicks)
    return s.done(0.17)


def music_boss():
    s = Song(150, 16)
    roots = [36, 36, 39, 38, 36, 36, 41, 43]                      # C minor, heavier
    kicks = []
    for bar in range(16):
        b, r = bar * 16, roots[bar % 8]
        for k in ((0, 2, 4, 6, 8, 10, 12, 14) if bar % 4 == 3 else (0, 3, 6, 8, 11, 14)):
            s.add("kick", s.once("k", lambda: kick(44, 0.5)), b + k, 0.85)
            kicks.append(b + k)
        for k in (4, 12):
            s.add("snare", s.once("s", lambda: snare(220, 0.10)), b + k, 0.7)
        for k in range(0, 16, 2):
            s.add("hat", s.once("h", hat), b + k, 0.26, 0.3)
        for k in (0, 8) if bar % 2 == 0 else (0, 6, 10):
            s.add("metal", s.once(("c", k), lambda k=k: clank(230 + k, 260)), b + k, 0.32, 0.5 - k * 0.1)
        for k in range(16):
            up = (0, 0, 12, 0, 1, 0, 12, 0, 0, 0, 12, 0, 6, 5, 3, 1)[k]
            s.add("bass", s.once(("b", r + up), lambda: bass(r + up, s.step * 1.05, 1500, 3.2)), b + k, 0.46)
        for k, l in ((0, 3), (3, 3), (6, 2)) if bar % 2 == 0 else ((0, 8),):
            for up in (24, 31, 36):
                s.add("brass", s.once(("br", r + up, l), lambda: lead(r + up, l * s.step * 0.8, 2200)), b + k, 0.13, (up - 30) * 0.05)
    tune = [(72, 0, 4), (73, 4, 4), (72, 8, 4), (67, 12, 4), (75, 16, 6), (74, 22, 2), (72, 24, 8),
            (75, 32, 4), (77, 36, 4), (78, 40, 6), (77, 46, 2), (74, 48, 8), (71, 56, 8)]
    for start in (128, 192):
        for n, k, l in tune:
            s.add("lead", lead(n, l * s.step * 0.9, 4200, "square"), start + k, 0.17)
    s.echo("lead", 3, 0.35)
    s.reverb(["snare", "lead", "brass", "metal"], 1.8, 0.28)
    s.duck(["bass", "brass", "reverb"], kicks, 0.5, 0.12)
    return s.done(0.18)


def music_shop():
    s = Song(96, 16)
    chords = [(45, (60, 64, 67, 71)), (50, (60, 65, 69, 72)), (43, (59, 62, 65, 69)), (48, (59, 64, 67, 71))]   # Am7 Dm7 G7 Cmaj7
    for bar in range(16):
        b, (r, c) = bar * 16, chords[bar % 4]
        for k in (0, 7, 10):
            s.add("kick", s.once("k", lambda: kick(52, 0.12)), b + k, 0.6)
        for k in (4, 12):
            s.add("snare", s.once("s", lambda: snare(240, 0.03)), b + k, 0.28)
        for k in range(0, 16, 2):
            s.add("hat", s.once("h", hat), b + k + (0.35 if k % 4 == 2 else 0), 0.16 if k % 4 else 0.10, 0.3)
        for k, up, l in ((0, 0, 3), (3, 0, 2), (6, 7, 2), (8, 12, 2), (10, 7, 3), (14, 10 if bar % 4 != 3 else 11, 2)):
            s.add("bass", s.once(("b", r + up, l), lambda: bass(r + up, l * s.step, 700, 1.2, "tri")), b + k, 0.55)
        for k in (2, 5, 10, 13):
            for i, n in enumerate(c):
                s.add("keys", s.once(("e", n), lambda: pluck(n, 0.6, 0.16, "tri", 2500)), b + k + i * 0.08, 0.19, -0.3 + 0.2 * i)
        if bar % 4 in (1, 3):
            s.add("metal", s.once(("c", bar % 4), lambda: clank(250 + bar % 4, 900)), b + 15, 0.10, -0.5)
    tune = [(76, 0, 3), (72, 3, 3), (74, 6, 2), (76, 8, 6), (69, 16, 4), (72, 20, 2), (74, 22, 6), (71, 32, 3), (74, 35, 3), (77, 38, 2), (76, 40, 4), (74, 44, 2), (71, 46, 2), (72, 48, 10)]
    for start in (64, 192):
        for n, k, l in tune:
            s.add("lead", lead(n, l * s.step * 0.85, 2200, "tri", 0.008), start + k, 0.26, 0.15)
    s.echo("lead", 3, 0.35, 3)
    s.reverb(["keys", "lead", "snare", "metal"], 1.2, 0.25)
    return s.done(0.12)


def music_menu():
    s = Song(84, 16)
    chords = [(33, (57, 60, 64)), (29, (57, 60, 65)), (36, (55, 60, 64)), (31, (55, 59, 62))]                    # Am F C G
    for bar in range(16):
        b, (r, c) = bar * 16, chords[(bar // 2) % 4]
        if bar % 2 == 0:
            s.add("pad", pad(c, 32 * s.step, 1100, bar), b, 0.55)
            s.add("bass", bass(r, 30 * s.step, 350, 1.1), b, 0.42)
        for k in range(0, 16, 2):
            n = (c[0], c[1], c[2], c[1] + 12, c[2], c[1], c[0] + 12, c[2])[k // 2] + 12
            s.add("music box", s.once(("m", n), lambda: ring([note(n), note(n) * 2.01, note(n) * 4.1], 1.0, 0.22, n)), b + k, 0.16 if bar >= 4 or k % 4 == 0 else 0.0, 0.5 * np.sin(k + bar))
        if bar >= 8:
            for k in (0, 10):
                s.add("kick", s.once("k", lambda: kick(46, 0.1)), b + k, 0.5)
            s.add("metal", s.once("c", lambda: clank(260, 700)), b + 4, 0.10, -0.4)
            s.add("metal", s.once("c2", lambda: clank(261, 600)), b + 12, 0.10, 0.4)
    tune = [(76, 0, 10), (72, 10, 6), (74, 16, 12), (72, 28, 4), (69, 32, 14), (67, 46, 2), (69, 48, 14),
            (76, 64, 10), (79, 74, 6), (81, 80, 12), (79, 92, 4), (74, 96, 16), (71, 112, 14)]
    for n, k, l in tune:
        s.add("lead", lead(n, l * s.step * 0.92, 1900, "tri", 0.008), 128 + k, 0.26)
    s.echo("music box", 3, 0.4, 4)
    s.echo("lead", 6, 0.3, 2)
    s.reverb(["pad", "music box", "lead", "metal"], 2.6, 0.45)
    return s.done(0.115)


MUSIC = {"Music_Menu": music_menu, "Music_Combat": music_combat, "Music_Boss": music_boss, "Music_Shop": music_shop}


def write(folder, name):
    loop = name in MUSIC
    x = np.asarray((MUSIC if loop else EFFECTS)[name](), dtype=float)
    if not loop:
        x = x - np.mean(x)
        fade = min(len(x), int(SR * 0.006))
        x[-fade:] *= np.linspace(1, 0, fade)
        last = np.nonzero(np.abs(x) > np.max(np.abs(x)) * 0.0008)[0][-1]       # drop silence at the end
        x = x[:last + 1] * 0.89 / np.max(np.abs(x))
    peak, rms = np.max(np.abs(x)), np.sqrt(np.mean(x ** 2))
    bad = not np.isfinite(peak) or peak > 0.99 or rms < 0.004
    line = f"{'BAD ' if bad else ''}{name}: {len(x) / SR:.2f} s, peak {peak:.2f}, loudness {20 * np.log10(rms):.1f} dB"
    if loop:
        # The jump from the last sample back to the first should be no bigger than an ordinary step inside the music.
        jump, usual = np.max(np.abs(x[0] - x[-1])), np.percentile(np.abs(np.diff(x, axis=0)), 99.5)
        line += f", loop jump {jump:.3f} against {usual:.3f} normally"
        bad |= jump > usual * 2
    with wave.open(os.path.join(folder, name + ".wav"), "wb") as w:
        w.setnchannels(2 if x.ndim == 2 else 1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    return line, bad


if __name__ == "__main__":
    out, only = sys.argv[1], sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    names = only or [*MUSIC, *EFFECTS]
    with ProcessPoolExecutor(5) as pool:
        results = list(pool.map(write, [out] * len(names), names))
    print("\n".join(r[0] for r in results))
    sys.exit(any(r[1] for r in results))

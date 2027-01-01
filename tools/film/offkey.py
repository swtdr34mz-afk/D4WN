#!/usr/bin/env python3
"""Somebody who cannot sing, for the scene with STIMMBRUCH: offkey.py <out.wav>   (made by numbers, no recording)"""
import sys, wave, numpy as np
sr = 48000; beat = 60 / 128; r = np.random.default_rng(4); n = int(64 * beat * sr); t = np.arange(n) / sr
tune = [(57, 2), (60, 1), (62, 1), (64, 2), (62, 1), (60, 1), (59, 2), (57, 2), (64, 2), (65, 1), (64, 1), (62, 2), (60, 2)]
p = np.zeros(n); a = np.zeros(n); b = 0.0; k = 0
while b < 64:
    note, ln = tune[k % len(tune)]; i, j = int(b * beat * sr), min(n, int((b + ln) * beat * sr)); q = (np.arange(j - i)) / sr
    off = r.choice([-1, 1]) * r.uniform(.42, .85); p[i:j] = note + off * (1 - .25 * q) - 1.6 * np.exp(-q * 13) + .38 * np.sin(2 * np.pi * 4.6 * q) * np.minimum(1, q * 2.5)
    a[i:j] = np.minimum(1, q * 22) * np.minimum(1, np.maximum(0, (ln * beat - .07 - q)) * 18); b += ln; k += 1
p = np.convolve(p, np.ones(1800) / 1800, 'same'); f = 440 * 2 ** ((p - 69) / 12); ph = np.cumsum(f) / sr; x = np.zeros(n)
for h in range(1, 26):
    g = sum(w * np.exp(-((h * f - c) / bw) ** 2) for c, bw, w in ((680, 190, 1), (1150, 230, .55), (2700, 380, .25))) + .05 / h; x += g * np.sin(2 * np.pi * h * ph) * (h * f < 9000)
x = x * a; x = np.int16(x / np.abs(x).max() * .7 * 32767)
with wave.open(sys.argv[1], 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes(x.tobytes())

#!/usr/bin/env python3
"""The film's own samples: a machine voice and the noises between the parts. sounds.py <folder>   (numpy, scipy, espeak-ng)"""
import subprocess, sys, os, numpy as np
from scipy.io import wavfile
from scipy import signal as sg
R = 48000; out = sys.argv[1]; os.makedirs(out, exist_ok=True); rng = np.random.default_rng(4)
def save(name, x, peak=0.8):
    x = np.stack([x, x], 1) if x.ndim == 1 else x
    wavfile.write(f'{out}/{name}.wav', R, (x / np.abs(x).max() * peak * 32767).astype(np.int16))
def hall(x, sec=2.2, wet=0.35, lo=300):
    n = int(sec * R); t = np.arange(n) / R; o = []
    for _ in range(2):
        ir = rng.standard_normal(n) * np.exp(-t * 6.9 / sec); ir = sg.sosfilt(sg.butter(2, [lo, 7000], 'band', fs=R, output='sos'), ir); ir /= np.sqrt((ir ** 2).sum())
        o.append(sg.fftconvolve(x, ir))
    m = np.pad(x, (0, len(o[0]) - len(x))); return np.stack([m + wet * o[0], m + wet * o[1]], 1)
def voice(text, name, root, speed=120, tail=1.6, cut=None):
    subprocess.run(['espeak-ng', '-v', 'en-us+m3', '-s', str(speed), '-p', '20', '-w', '/tmp/v.wav', text], check=True)
    r, x = wavfile.read('/tmp/v.wav'); x = sg.resample_poly(x.astype(float), R, r); x /= np.abs(x).max()
    nz = np.nonzero(np.abs(x) > 0.02)[0]; x = x[nz[0]:nz[-1]]
    t = np.arange(len(x)) / R                                   # vocoder: her words on a chord of saws
    car = sum(sg.sawtooth(2 * np.pi * root * k * t * d) for k in (1, 1.5, 2, 3) for d in (0.996, 1.004)) + 0.25 * rng.standard_normal(len(x))
    y = np.zeros(len(x)); edges = np.geomspace(120, 9000, 25)
    for a, b in zip(edges, edges[1:]):
        s = sg.butter(3, [a, b], 'band', fs=R, output='sos'); env = sg.sosfilt(sg.butter(1, 45, fs=R, output='sos'), np.abs(sg.sosfilt(s, x)))
        y += sg.sosfilt(s, car) * np.maximum(env, 0) * (1 + a / 2500)
    y = np.tanh(3.5 * y / np.abs(y).max()) * 0.8 + 0.12 * x
    save(name, hall(y, tail, 0.5))
beat = 60 / 128
voice('dawn', 'VOX dawn', 110, 95, 2.4)
voice('wake up', 'VOX wake up', 110, 130, 1.0)
voice('four, A, M', 'VOX 4 AM', 110, 150, 1.2)
# riser: noise and a tone climbing for four bars
n = int(16 * beat * R); t = np.arange(n) / R; p = t / t[-1]
z = rng.standard_normal((n, 2)); y = np.zeros((n, 2)); B = 1024
for i in range(0, n, B):                                         # a band-pass that climbs
    pass
f = 250 * 2 ** (p * 5.2); ph = 2 * np.pi * np.cumsum(110 * 2 ** (p * 2)) / R
for c in range(2):
    lo = bp = 0.0; zz = z[:, c]; o = np.empty(n); g = 2 * np.sin(np.pi * np.minimum(f, 7800) / R)
    for i in range(n):
        lo += g[i] * bp; hi = zz[i] - lo - 0.45 * bp; bp += g[i] * hi; o[i] = bp
    y[:, c] = o * p ** 1.6 * 0.5 + 0.25 * p ** 2 * sg.sawtooth(ph * (1 + 0.004 * (c - 0.5)))
gate = 0.55 + 0.45 * (np.sin(2 * np.pi * np.cumsum(2 ** np.floor(p * 4)) / R / beat) > 0)      # stutters faster and faster
save('FX riser', y * gate[:, None])
# impact: a boom and a splash
t = np.arange(int(3.2 * R)) / R
boom = np.sin(2 * np.pi * np.cumsum(38 + 110 * np.exp(-t * 22)) / R) * np.exp(-t * 1.9)
spl = sg.sosfilt(sg.butter(2, 1800, 'high', fs=R, output='sos'), rng.standard_normal(len(t))) * np.exp(-t * 2.6) * 0.35
save('FX impact', hall(np.tanh(1.8 * boom) + spl, 2.0, 0.3)[:int(4 * R)])
# reverse: sucks back into bar one
t = np.arange(int(4 * beat * R)) / R; e = np.exp((t - t[-1]) * 2.2)
save('FX reverse', np.stack([sg.sosfilt(sg.butter(2, 900, 'high', fs=R, output='sos'), rng.standard_normal(len(t))) * e for _ in range(2)], 1), 0.6)

#!/usr/bin/env python3
"""Oyun seslerini sentezler (16 bit mono WAV, 22050 Hz): seyirci, düdük, vuruş, ağ, direk."""
import numpy as np, wave, os
SR = 22050
OUT = os.path.join(os.path.dirname(__file__), '..', 'assets', 'snd')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)

def save(name, x, peak=0.9):
    x = np.asarray(x, dtype=np.float64)
    m = np.max(np.abs(x)) + 1e-9
    x = x / m * peak
    d = (x * 32767).astype('<i2')
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(d.tobytes())
    print('%-14s %.2fs' % (name, len(x) / SR))

def onepole_lp(x, fc):
    a = np.exp(-2 * np.pi * fc / SR); y = np.zeros_like(x); s = 0.0
    for i in range(len(x)):
        s = (1 - a) * x[i] + a * s; y[i] = s
    return y

def bandpass(x, lo, hi):
    X = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    g = np.exp(-0.5 * ((np.log(np.maximum(f, 1)) - np.log(np.sqrt(lo * hi))) / (np.log(hi / lo) / 2.2)) ** 2)
    return np.fft.irfft(X * g, len(x))

def pink(n):
    X = np.fft.rfft(rng.standard_normal(n)); f = np.fft.rfftfreq(n, 1 / SR); f[0] = 1
    return np.fft.irfft(X / np.sqrt(f), n)

def crowd_bed(sec, energy=1.0):
    n = int(sec * SR); t = np.arange(n) / SR
    base = bandpass(pink(n), 180, 2600)
    # binlerce kişinin dalgalanan uğultusu: yavaş genlik modülasyonu
    mod = 0.75 + 0.25 * np.sin(2 * np.pi * 0.13 * t + 1) * np.sin(2 * np.pi * 0.071 * t)
    voices = np.zeros(n)
    for _ in range(int(140 * sec)):  # rastgele kısa sesler (bağırış/konuşma)
        st = rng.integers(0, n - 2000); ln = rng.integers(800, 6000); ln = min(ln, n - st)
        f0 = rng.uniform(140, 420); tt = np.arange(ln) / SR
        env = np.sin(np.pi * np.arange(ln) / ln) ** 2
        v = sum(np.sin(2 * np.pi * f0 * k * tt + rng.uniform(0, 6)) / k for k in range(1, 5))
        voices[st:st + ln] += v * env * rng.uniform(0.2, 1.0)
    voices = bandpass(voices, 250, 2500)
    x = base * mod * energy + voices * 0.12 * energy
    return x

# döngü: uçları çapraz geçişle birleştir
bed = crowd_bed(9.0)
L = int(8.0 * SR); X = int(1.0 * SR)
loop = bed[:L].copy()
fade = np.linspace(0, 1, X)
loop[:X] = bed[L:L + X] * (1 - fade) + bed[:X] * fade
save('crowd_loop', loop, 0.8)

def env_ad(n, a, d):
    t = np.arange(n) / SR
    return np.minimum(t / a, 1.0) * np.exp(-np.maximum(t - a, 0) / d)

n = int(4.5 * SR)
roar = bandpass(pink(n), 250, 3500) * env_ad(n, 0.25, 1.6)
t = np.arange(n) / SR
roar += bandpass(rng.standard_normal(n), 500, 1800) * env_ad(n, 0.4, 1.2) * 0.6
save('crowd_roar', roar, 0.95)

n = int(2.2 * SR); t = np.arange(n) / SR
f = 520 - 140 * t / 2.2
ooh = bandpass(pink(n), 280, 900) * env_ad(n, 0.35, 0.8)
ooh += sum(np.sin(2 * np.pi * f * k * t + k) for k in (1, 2)) * 0.02 * env_ad(n, 0.35, 0.8)
save('crowd_ooh', ooh, 0.85)

n = int(2.5 * SR); clap = np.zeros(n)
for _ in range(1600):
    st = rng.integers(0, n - 400); ln = 220
    clap[st:st + ln] += rng.standard_normal(ln) * np.exp(-np.arange(ln) / 40) * rng.uniform(0.3, 1)
clap = bandpass(clap, 700, 5000) * np.minimum(1, (np.arange(n) / SR) / 0.2) * np.exp(-(np.arange(n) / SR) / 1.4)
save('applause', clap, 0.8)

def whistle(dur, trill=32.0):
    n = int(dur * SR); t = np.arange(n) / SR
    f = 3150 + 220 * np.sign(np.sin(2 * np.pi * trill * t)) * 0.5 + 60 * np.sin(2 * np.pi * trill * t)
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = np.sin(ph) + 0.15 * np.sin(2 * ph) + bandpass(rng.standard_normal(n), 2500, 4500) * 0.25
    e = np.minimum(t / 0.015, 1) * np.minimum((dur - t) / 0.04, 1)
    return x * np.clip(e, 0, 1)
save('whistle_short', whistle(0.32))
save('whistle_long', whistle(1.1))
gap = np.zeros(int(0.12 * SR))
save('whistle_end', np.concatenate([whistle(0.38), gap, whistle(0.38), gap, whistle(1.2)]))

def kick(dur, f0, click):
    n = int(dur * SR); t = np.arange(n) / SR
    f = f0 * (1 + 1.5 * np.exp(-t / 0.01))
    body = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.045)
    c = bandpass(rng.standard_normal(n), 1200, 6000) * np.exp(-t / 0.006) * click
    return body + c
save('kick_soft', kick(0.18, 110, 0.5), 0.6)
save('kick_hard', kick(0.25, 85, 1.2), 0.95)
n = int(0.12 * SR); t = np.arange(n) / SR
save('bounce', np.sin(2 * np.pi * 130 * t) * np.exp(-t / 0.03) + bandpass(rng.standard_normal(n), 300, 1500) * np.exp(-t / 0.01) * 0.3, 0.5)
n = int(0.7 * SR); t = np.arange(n) / SR
save('net', bandpass(rng.standard_normal(n), 1500, 7000) * np.exp(-t / 0.18) * (1 + 0.5 * np.sin(2 * np.pi * 9 * t)), 0.7)
n = int(1.4 * SR); t = np.arange(n) / SR
post = sum(np.sin(2 * np.pi * f * t) * np.exp(-t / d) * a for f, d, a in ((520, 0.6, 1), (1340, 0.35, 0.6), (2410, 0.22, 0.4), (3770, 0.12, 0.25)))
post += bandpass(rng.standard_normal(n), 2000, 8000) * np.exp(-t / 0.004) * 0.5
save('post', post, 0.85)

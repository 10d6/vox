#!/usr/bin/env python3
"""Clicks in randomly played lyrics: repeated keys, short notes, overlaps, a new key just after a release.

    python3 tools/test_clicks.py build/vox_render     # fails if it finds any

A click is a jump the sound around it doesn't explain (a second difference over 14 times its rms nearby,
with nothing like it within 12 ms: the voice's own pulses come in rows).
Needs numpy and soundfile.
"""
import json, os, random, subprocess, sys, tempfile

import numpy as np, soundfile as sf

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
H = json.load(open(os.path.join(ROOT, "presets/hymn-amazing-grace.json")))["custom"]["lyric"]
TMP = tempfile.mkdtemp()


def clicks(x,sr):
    # sample-scale jump: |2nd difference| against its own rms over the 10 ms either side (glottal pulses give ~5-9)
    d=np.abs(np.diff(x,2)); w=int(.010*sr); c=np.cumsum(np.r_[0,d**2]); out=[]
    for i in np.argsort(-d)[:4000]:
        a,b=max(0,i-w),min(len(d),i+w); g=16; e=(c[b]-c[a]-(c[min(b,i+g)]-c[max(a,i-g)]))/(b-a); r=d[i]/np.sqrt(e+1e-14)
        if d[i]>2e-3 and r>14:
            # the voice's own pulses are sharp too, but come in rows: a click has no equal within 12 ms
            m=int(.0015*sr); far=int(.012*sr); near=np.r_[d[max(0,i-far):max(0,i-m)],d[i+m:i+far]]
            if near.size and near.max()>.6*d[i]: continue
            out.append((i/sr,r,d[i]))
    out.sort(); m=[]
    for o in out:
        if m and o[0]-m[-1][0]<.004: m[-1]=max(m[-1],o,key=lambda q:q[1])
        else: m.append(o)
    return m


def rnd(B,seed,vm):
    R=random.Random(seed); ev=[];t=.2;last=60;busy={}
    for _ in range(40):
        n=last if R.random()<.25 else R.choice([55,57,59,60,62,64,65,67]); last=n; h=R.choice([.06,.12,.25,.5]); g=R.choice([-.1,-.03,.003,.01,.03,.06,.12,.25])
        t=max(t,busy.get(n,0)+.004); ev+=[{"t":round(t,4),"on":n,"vel":R.randint(50,120)},{"t":round(t+h,4),"off":n}]; busy[n]=t+h; t+=max(.03,h+g)
    ev.sort(key=lambda e:e["t"])
    json.dump({"patch":{"format":1,"synth":"vox","name":"c","params":{"lyric.on":1,"voiceMode":vm},"custom":{"lyric":H}},"length":t+1,"events":ev},open(TMP + "/k.json","w"))
    r=subprocess.run([B,TMP + "/k.json","--out",TMP + "/k.wav"],capture_output=True,text=True); assert r.returncode==0,r.stderr
    x,sr=sf.read(TMP + "/k.wav"); x=x.mean(1) if x.ndim>1 else x; return clicks(x,sr),ev


def sharpest(x, sr):
    """The sharpest moment: the second difference's rms over ~1 ms against ~40 ms around it. Attacks reach 2.5.
    Finds quiet clicks (-40 dB) that clicks() passes over."""
    d2 = np.diff(x, 2) ** 2
    def smooth(sec):
        w = np.arange(-int(4 * sec * sr), int(4 * sec * sr) + 1) / (sec * sr); k = np.exp(-.5 * w * w); k /= k.sum()
        n = len(d2) + len(k); return np.maximum(np.fft.irfft(np.fft.rfft(d2, n) * np.fft.rfft(k, n), n)[len(k) // 2:][:len(d2)], 0)
    e = np.sqrt(smooth(.0004)) / (np.sqrt(smooth(.015)) + 1e-5); i = int(e.argmax()); return float(e[i]), i / sr


def singer(B, preset, seed, vm, down, size=0):
    # a singer's tone, keys let go and struck again, and the technique keys (C1 D1 E1 F1) going up and down
    R = random.Random(seed); notes = []; t = .1; busy = {}
    for _ in range(24):
        n = R.choice([55, 60, 62, 64, 67, 69, 74]) - down; h = R.choice([.08, .12, .25, .5]); t = max(t, busy.get(n, 0) + .004)
        notes.append((t, t + h, n, R.randint(40, 127))); busy[n] = t + h; t += h + R.choice([-.05, -.03, .01, .06, .2])
    for k in (24, 26, 28, 29):
        a = 0
        for _ in range(4): a += R.uniform(.2, 2); b = a + R.uniform(.1, .8); notes.append((a, b, k, 90)); a = b + .01
    ev = [{"t": round(a, 4), "on": n, "vel": v} for a, b, n, v in notes] + [{"t": round(b, 4), "off": n} for a, b, n, v in notes]
    ev.sort(key=lambda e: (e["t"], "on" in e)); p = json.load(open(os.path.join(ROOT, f"presets/{preset}.json")))
    p["params"].update({"voiceMode": vm, "vowel.start": seed % 4, "run.scale": seed % 6})
    if size: p["params"].update({"choir.size": [2, 4, 7, 12][seed % 4], "choir.timing": [0, 25, 80][seed % 3]})
    json.dump({"patch": p, "events": ev, "length": max(b for _, b, _, _ in notes) + .8}, open(TMP + "/s.json", "w"))
    r = subprocess.run([B, TMP + "/s.json", "--out", TMP + "/s.wav"], capture_output=True, text=True); assert r.returncode == 0, r.stderr
    x, sr = sf.read(TMP + "/s.wav"); return sharpest(x.mean(1) if x.ndim > 1 else x, sr)


total = 0
for vm in (0, 2):
    n = sum(len(rnd(sys.argv[1], s, vm)[0]) for s in range(12))
    total += n
    print(f"voice mode {vm}: {n} clicks in 480 notes")
# Slurred onto a consonant from the first vowel: no burst (the layer's first frame was once blank, 14 dB over the note)
for lo, hi in ((59, 57), (55, 59), (60, 67)):
    ev = [{"t": .2, "on": lo, "vel": 100}, {"t": .8, "on": hi, "vel": 110}, {"t": .9, "off": lo}, {"t": 1.6, "off": hi}]
    json.dump({"patch": {"format": 1, "synth": "vox", "name": "c", "params": {"lyric.on": 1, "voiceMode": 2}, "custom": {"lyric": H}}, "length": 2.2, "events": ev}, open(TMP + "/b.json", "w"))
    r = subprocess.run([sys.argv[1], TMP + "/b.json", "--out", TMP + "/b.wav"], capture_output=True, text=True); assert r.returncode == 0, r.stderr
    x, sr = sf.read(TMP + "/b.wav"); x = np.abs(x.mean(1) if x.ndim > 1 else x); at = lambda a, b: x[int(a * sr):int(b * sr)].max()
    over = 20 * np.log10(at(.79, .86) / max(at(.5, .78), at(1.2, 1.5)))
    total += over > 3
    print(f"slur {lo} to {hi} onto a consonant: {over:.1f} dB over the notes around it (limit 3)")
for preset, down in (("singer-female-1", 0), ("singer-male-2", 12)):
    for vm in (1, 2):
        w, t, sd = max(singer(sys.argv[1], preset, s, vm, down) + (s,) for s in range(8))
        total += w > 3.5
        print(f"{preset}, voice mode {vm}: sharpest moment {w:.1f} (limit 3.5; run {sd} at {t:.3f} s)")
for preset, down in (("section-sopranos", -3), ("section-basses", 15)):  # the rest of a section enters, slurs and ends behind its leader
    for vm in (0, 2):
        w, t, sd = max(singer(sys.argv[1], preset, s, vm, down, 1) + (s,) for s in range(8))
        total += w > 3.5
        print(f"{preset}, voice mode {vm}: sharpest moment {w:.1f} (limit 3.5; run {sd} at {t:.3f} s)")
sys.exit(1 if total else 0)

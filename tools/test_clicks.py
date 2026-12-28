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


total = 0
for vm in (0, 2):
    n = sum(len(rnd(sys.argv[1], s, vm)[0]) for s in range(12))
    total += n
    print(f"voice mode {vm}: {n} clicks in 480 notes")
sys.exit(1 if total else 0)

# Everyday made-up lines, sung legato in Poly, transcribed freely by two Whisper sizes. Edit the build paths below.
import json,subprocess,numpy as np,soundfile as sf,re,jiwer
from align import sylls,D
from scipy.signal import resample_poly
from faster_whisper import WhisperModel
LINES=["my old friend kept the light on last night","we danced in the dark till the moon went down","hold my hand and walk back home with me","the ship left port with a red flag up","she wrote a short note and shut the book","all the birds sleep in the tall green trees","keep your feet on the ground and look up","i missed the last bus and walked in the rain","the clock struck eight and the street went quiet","give me your heart and i will give you mine"]
MEL=[62,64,66,67,69,67,66,64]
def render(B,line,out,**par):
    syl=[]
    for w in line.split():
        P=D[w][0] if w!="a" else ["AH0"]
        for o,v,st,c,a,e in sylls(P): syl.append({"p":" ".join(P[a:e]),"t":w})
    ev=[];t=.2
    for i,s in enumerate(syl):
        d=.55; ev+=[{"t":round(t,3),"on":MEL[i%8]-5,"vel":90},{"t":round(t+d+.04,3),"off":MEL[i%8]-5}]; t+=d
    ev.sort(key=lambda e:e["t"])
    json.dump({"patch":{"format":1,"synth":"vox","name":"l","params":{"lyric.on":1,"voiceMode":0,**par},"custom":{"lyric":{"text":line,"syllables":syl}}},"length":t+1,"events":ev},open("/tmp/l.json","w"))
    r=subprocess.run([B,"/tmp/l.json","--out",out],capture_output=True,text=True); assert r.returncode==0,r.stderr
if __name__=="__main__":
    M=[WhisperModel(f"models/{m}",device="cpu",compute_type="int8",cpu_threads=2) for m in("fw","fwb")]
    for n,B,par in(("before","voxprev/build/vox_render",{}),("now","../vox/build/vox_render",{}),("now +6","../vox/build/vox_render",{"lyric.diction":6})):
        E=[[],[]]
        for i,l in enumerate(LINES):
            render(B,l,f"out/line_{n}_{i}.wav",**par); x,sr=sf.read(f"out/line_{n}_{i}.wav"); x=x.mean(1) if x.ndim>1 else x; y=resample_poly(x/np.abs(x).max()*.7,1,3).astype(np.float32)
            for q,m in enumerate(M):
                s,_=m.transcribe(y,language="en",beam_size=5,condition_on_previous_text=False); h=re.sub(r"[^a-z' ]","","".join(z.text for z in s).lower()).strip(); e=jiwer.process_words(l,h or "x"); E[q].append(e.hits/len(l.split()))
                if q==0: print(f"  {n}: {l} -> {h}")
        print(n,"words right: small %.0f%%, base %.0f%%"%tuple(100*np.mean(e) for e in E),flush=True)

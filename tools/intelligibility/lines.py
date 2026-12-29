# Everyday made-up lines sung by one or more builds and transcribed freely by two Whispers: the test that
# follows what listeners report best (docs/lessons.md). Percent of words right.
#   python3 lines.py [--step 0.55] [--mode 0] [--show] ../../build/vox_render [older vox_render ...] [param=value ...]
# --step: seconds per syllable (try 0.25 and 0.4 too); --mode: voice mode (0 poly, 2 legato); --show: what it heard
import json,subprocess,argparse,re,sys,tempfile,numpy as np,soundfile as sf,jiwer
from align import sylls,D
from scipy.signal import resample_poly
from faster_whisper import WhisperModel
LINES=["my old friend kept the light on last night","we danced in the dark till the moon went down","hold my hand and walk back home with me","the ship left port with a red flag up","she wrote a short note and shut the book","all the birds sleep in the tall green trees","keep your feet on the ground and look up","i missed the last bus and walked in the rain","the clock struck eight and the street went quiet","give me your heart and i will give you mine"]
MEL=[62,64,66,67,69,67,66,64]; TMP=tempfile.mkdtemp()
def render(B,line,out,step=.55,mode=0,**par):
    syl=[]
    for w in line.split():
        P=D[w][0] if w!="a" else ["AH0"]
        for o,v,st,c,a,e in sylls(P): syl.append({"p":" ".join(P[a:e]),"t":w})
    ev=[];t=.2
    for i,s in enumerate(syl):
        ev+=[{"t":round(t,3),"on":MEL[i%8]-5,"vel":90},{"t":round(t+step+.04,3),"off":MEL[i%8]-5}]; t+=step
    ev.sort(key=lambda e:e["t"])
    json.dump({"patch":{"format":1,"synth":"vox","name":"l","params":{"lyric.on":1,"voiceMode":mode,**par},"custom":{"lyric":{"text":line,"syllables":syl}}},"length":t+1,"events":ev},open(TMP+"/l.json","w"))
    r=subprocess.run([B,TMP+"/l.json","--out",out],capture_output=True,text=True)
    if r.returncode: sys.exit(r.stdout+r.stderr)
if __name__=="__main__":
    ap=argparse.ArgumentParser(); ap.add_argument("--step",type=float,default=.55); ap.add_argument("--mode",type=int,default=0); ap.add_argument("--show",action="store_true"); ap.add_argument("what",nargs="+")
    a=ap.parse_args(); par={k:float(v) for k,v in (w.split("=") for w in a.what if "=" in w)}
    M={n:WhisperModel(f"models/whisper-{n}",device="cpu",compute_type="int8") for n in("small.en","base.en")}
    for B in [w for w in a.what if "=" not in w]:
        E={n:[] for n in M}
        for l in LINES:
            render(B,l,TMP+"/l.wav",a.step,a.mode,**par); x,sr=sf.read(TMP+"/l.wav"); x=x.mean(1) if x.ndim>1 else x; y=resample_poly(x/np.abs(x).max()*.7,1,3).astype(np.float32)
            for n,m in M.items():
                s,_=m.transcribe(y,language="en",beam_size=5,condition_on_previous_text=False); h=re.sub(r"[^a-z' ]","","".join(z.text for z in s).lower()).strip()
                E[n].append(jiwer.process_words(l,h or "x").hits/len(l.split()))
                if a.show: print(f"  {n:8} {l} -> {h}")
        print(f"{B}: words right "+", ".join(f"{n} {100*np.mean(e):.0f}%" for n,e in E.items()),flush=True)

# closed-set (6-way) scoring by two recognisers: python3 score.py dir...
# wav2vec2 CTC always; -w adds Whisper base.en (slow). Prints percent correct as ctc/whisper (0 without -w). Chance: 17.
import sys,json,numpy as np,soundfile as sf,onnxruntime as ort,collections
from scipy.signal import resample_poly
from math import gcd
from faster_whisper import WhisperModel
import ctranslate2
from faster_whisper.tokenizer import Tokenizer
from mrt import *
USEW="-w" in sys.argv; sys.argv=[a for a in sys.argv if a!="-w"]
if USEW: wm=WhisperModel("models/whisper-base.en",device="cpu",compute_type="int8",cpu_threads=2)
if USEW: tok=Tokenizer(wm.hf_tokenizer,False)
so=ort.SessionOptions(); so.intra_op_num_threads=2
w2=ort.InferenceSession("models/wav2vec2/model.onnx",so)
V=json.load(open("models/wav2vec2/vocab.json"))
def load(p):
    x,sr=sf.read(p); x=x.mean(1) if x.ndim>1 else x
    g=gcd(sr,16000); return resample_poly(x,16000//g,sr//g).astype(np.float32)
def ctc(lp,ids):
    L=[0]
    for i in ids: L+=[i,0]
    a=np.full(len(L),-1e30); a[0]=lp[0,0]; a[1]=lp[0,L[1]]
    for t in range(1,len(lp)):
        b=a.copy(); b[1:]=np.logaddexp(b[1:],a[:-1])
        for j in range(3,len(L),2):
            if L[j]!=L[j-2]: b[j]=np.logaddexp(b[j],a[j-2])
        a=b+lp[t,L]
    return np.logaddexp(a[-1],a[-2])
def whisper(x,cands):
    f=wm.feature_extractor(np.concatenate([np.zeros(4800,np.float32),x,np.zeros(4800,np.float32)]))
    f=f[:,:3000] if f.shape[1]>=3000 else np.pad(f,((0,0),(0,3000-f.shape[1])))
    enc=wm.encode(f); s=[]
    for w in cands:
        best=-1e9
        for form in (" "+w.capitalize()+".",):
            t=tok.encode(form)
            r=wm.model.align(enc,tok.sot_sequence,[t],[100],median_filter_width=7)[0]
            best=max(best,float(np.sum(np.log(np.maximum(r.text_token_probs[:len(t)],1e-12)))))
        s.append(best)
    return s
res={}
for d in sys.argv[1:]:
    rows=[]
    for i,S in enumerate(SETS):
        for w in S:
            x=load(f"{d}/{i:02d}_{w}.wav")
            v=(x-x.mean())/(x.std()+1e-7)
            lo=w2.run(None,{w2.get_inputs()[0].name:v[None]})[0][0].astype(np.float64); lp=lo-np.logaddexp.reduce(lo,1,keepdims=True)
            a=S[int(np.argmax([ctc(lp,[V[c] for c in c_.upper()]) for c_ in S]))]
            b=S[int(np.argmax(whisper(x,S)))] if USEW else ""
            rows.append((w,FINAL[i],a,b))
    json.dump(rows,open(f"{d}.json","w"))
    def pct(f): 
        r=[x for x in rows if f(x)]; return f"{100*np.mean([x[2]==x[0] for x in r]):3.0f}/{100*np.mean([x[3]==x[0] for x in r]):3.0f}"
    print(f"{d:28} all {pct(lambda x:1)} | initial {pct(lambda x:not x[1])} final {pct(lambda x:x[1])} | "+" ".join(f"{c} {pct(lambda x:key(x[0],x[1])==c)}" for c in("stop","fricative","affricate","sonorant")),flush=True)

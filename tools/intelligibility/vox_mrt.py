# render the 300 words with vox: python3 vox_mrt.py outdir note dur binary [key=val..]
import sys,json,subprocess,numpy as np,soundfile as sf,os
from mrt import *
out,note,dur,binary=sys.argv[1],int(sys.argv[2]),float(sys.argv[3]),sys.argv[4]
params={"lyric.on":1,"reverb.mix":0}
for a in sys.argv[5:]:
    k,v=a.split("="); params[k]=float(v)
os.makedirs(out,exist_ok=True)
STEP=dur+0.9
words=[(i,w) for i,s in enumerate(SETS) for w in s]
for b in range(0,300,50):
    W=words[b:b+50]
    ev=[]
    for k,_ in enumerate(W): ev+=[{"t":round(.2+k*STEP,3),"on":note,"vel":90},{"t":round(.2+k*STEP+dur,3),"off":note}]
    syl=[{"p":" ".join(phones(w)),"t":w} for _,w in W]
    json.dump({"patch":{"format":1,"synth":"vox","name":"mrt","params":params,"custom":{"lyric":{"text":" ".join(w for _,w in W),"syllables":syl}}},"length":.2+50*STEP,"events":ev},open("/tmp/m.json","w"))
    r=subprocess.run([binary,"/tmp/m.json","--out","/tmp/m.wav"],capture_output=True,text=True)
    if r.returncode: print(r.stdout,r.stderr)
    x,sr=sf.read("/tmp/m.wav"); x=x.mean(1) if x.ndim>1 else x
    for k,(i,w) in enumerate(W):
        a=int((.1+k*STEP)*sr); y=x[a:a+int((STEP-.02)*sr)]
        sf.write(f"{out}/{i:02d}_{w}.wav",y/np.abs(y).max()*.7,sr)

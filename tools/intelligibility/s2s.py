# Speech (Kokoro) of the MRT words, and the same speech turned into singing with WORLD.
import numpy as np,soundfile as sf,pyworld as pw,os,sys
from kokoro_onnx import Kokoro
from mrt import *
VO=sys.argv[1]; F0=float(sys.argv[2]); tag=sys.argv[3]
k=Kokoro("models/kokoro-v1.0.onnx","models/voices-v1.0.bin")
for d in ("speech_","sung_"): os.makedirs(f"out/{d}{tag}",exist_ok=True)
from s2s_core import sing
if __name__=="__main__":
    np.random.seed(1)
    for i,s in enumerate(SETS):
        for w in s:
            x,sr=k.create(w+".",voice=VO,speed=.9,lang="en-us")
            pad=np.zeros(int(.1*sr)); x=np.r_[pad,x,pad]
            sf.write(f"out/speech_{tag}/{i:02d}_{w}.wav",x/np.abs(x).max()*.7,sr)
            y=sing(x,sr,F0); sf.write(f"out/sung_{tag}/{i:02d}_{w}.wav",y/np.abs(y).max()*.7,sr)

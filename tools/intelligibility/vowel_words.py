# Which vowel is heard? Real words that differ only in the vowel, forced choice by Whisper small, at three pitches.
#   python3 vowel_words.py ../../build/vox_render [older vox_render ...]
# Ships with /ey/ against /eh/ and /iy/ ("wait, wet, wheat"), which settled "grace" (docs/lessons.md). For another
# vowel, change WORDS: the first word is the one sung, and every word must be a real one, or Whisper won't choose it.
import sys,json,subprocess,tempfile,numpy as np,soundfile as sf
from scipy.signal import resample_poly
from faster_whisper import WhisperModel
from faster_whisper.tokenizer import Tokenizer
WORDS=[("W EY1 T","wait","wet","wheat"),("B EY1 T","bait","bet","beat"),("S EY1 L","sale","sell","seal"),("M EY1 N","main","men","mean"),("L EY1 D","laid","led","lead"),("R EY1 D","raid","red","read"),("M EY1 T","mate","met","meat"),("F EY1 D","fade","fed","feed"),("T EY1 L","tale","tell","teal"),("G R EY1 S","grace","gress","grease")]
wm=WhisperModel("models/whisper-small.en",device="cpu",compute_type="int8"); tok=Tokenizer(wm.hf_tokenizer,False); TMP=tempfile.mkdtemp()
def sing(B,p,note):
    json.dump({"patch":{"format":1,"synth":"vox","name":"v","params":{"lyric.on":1,"vib.depth":0},"custom":{"lyric":{"text":"x","syllables":[{"p":p,"t":"x"}]}}},"length":1.8,"events":[{"t":.1,"on":note,"vel":90},{"t":.9,"off":note}]},open(TMP+"/v.json","w"))
    subprocess.run([B,TMP+"/v.json","--out",TMP+"/v.wav"],check=True,capture_output=True); x,sr=sf.read(TMP+"/v.wav"); x=x.mean(1) if x.ndim>1 else x
    return resample_poly(x/np.abs(x).max()*.7,1,3).astype(np.float32)
def likelihoods(x,words):
    f=wm.feature_extractor(np.concatenate([np.zeros(4800,np.float32),x,np.zeros(4800,np.float32)])); f=f[:,:3000] if f.shape[1]>=3000 else np.pad(f,((0,0),(0,3000-f.shape[1])))
    enc=wm.encode(f); out=[]
    for w in words:
        t=tok.encode(" "+w.capitalize()+"."); r=wm.model.align(enc,tok.sot_sequence,[t],[100],median_filter_width=7)[0]
        out.append(float(np.sum(np.log(np.maximum(r.text_token_probs[:len(t)],1e-12)))))
    return out
for B in sys.argv[1:]:
    n=[0]*(len(WORDS[0])-1)
    for note in(57,62,67):
        for p,*w in WORDS: n[int(np.argmax(likelihoods(sing(B,p,note),w)))]+=1
    print(B,"heard as",dict(zip(WORDS[0][1:],n)),"-like",flush=True)

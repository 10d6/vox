# Every common onset+vowel and vowel+ending of English by syllable: picks sentences of Hi-Fi TTS speaker 8051 and aligns their phones
import re,sys,json,pickle,random,collections

import cmudict; D=cmudict.dict(); b=lambda p:re.sub(r"\d","",p)
V0=set("AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW".split())
LEG=set()
c=collections.Counter()
for w,P in D.items():
    p=[b(x) for x in P[0]]; i=next((k for k,x in enumerate(p) if x in V0),None)
    if i is not None: c[tuple(p[:i])]+=1
LEG={o for o,n in c.items() if n>=25}|{()}
def vow(p): return "AX" if p=="AH0" else b(p)
def sylls(P):   # maximal onset: [(onset, vowel, stress, coda, first index, last index)]
    vi=[k for k,x in enumerate(P) if x[-1].isdigit()]; out=[]; st=0
    for n,v in enumerate(vi):
        if n+1<len(vi):
            cl=[b(x) for x in P[v+1:vi[n+1]]]; k=0
            while tuple(cl[k:]) not in LEG: k+=1
            e=v+1+k
        else: e=len(P)
        out.append((tuple(b(x) for x in P[st:v]),vow(P[v]),P[v][-1],tuple(b(x) for x in P[v+1:e]),st,e)); st=e
    return out
DI={"AW","AY","EY","OW","OY"}

if __name__=="__main__":
    import pyarrow.parquet as pq,io,soundfile as sf,numpy as np,torch,time
    from scipy.signal import resample_poly
    from need import SETS,HYMN,needed
    from transformers import Wav2Vec2Config,Wav2Vec2Model
    random.seed(7); torch.set_num_threads(2)
    MRT={w for S in SETS for w in S}|{w.lower() for w in HYMN}; O0,C0=needed()
    utt=[]
    for f in (40,42,44,46):
        i=0; p=pq.ParquetFile(f"hf/s{f}.parquet")
        for g in range(p.num_row_groups):
            for r in p.read_row_group(g,columns=["speaker","duration","text"]).to_pylist():
                if r["speaker"]=="8051" and r["duration"]<14: utt.append((f,g,i,r["duration"],r["text"].lower().split()))
                i+=1
    random.shuffle(utt); cand=collections.defaultdict(list); cnt=collections.Counter()
    for u,(f,g,i,d,W) in enumerate(utt):
        if not all(w in D for w in W): continue
        for k,w in enumerate(W):
            P=D[w][0]; S=sylls(P)
            for n,(o,v,st,c,a,e) in enumerate(S):
                vi=a+len(o)
                if o: cnt["O",(o,v)]+=1; cand["O",(o,v)].append((w in MRT,st!="1" and v!="AX",n!=0,d,u,k,a,vi,e))
                if c or v in DI:
                    cnt["C",(v,c)]+=1
                    if n==len(S)-1: cand["C",(v,c)].append((w in MRT,st=="0" and v not in("AX","IH","ER","IY"),k!=len(W)-1,d,u,k,a,vi,e))
    need={("O",(o,v)) for o,v in O0}|{("C",(v,c)) for v,c in C0 if c or v in DI}
    T=[t for t in cand if cnt[t]>=20 or t in need]; print(len(T),"types; onsets",sum(t[0]=="O" for t in T),"coverage",{K:round(sum(cnt[t] for t in T if t[0]==K)/sum(n for t,n in cnt.items() if t[0]==K),3) for K in "OC"})
    want=collections.defaultdict(list)
    for t in T:
        m=12 if t[0]=="C" else 8
        for x in sorted(cand[t])[:m]: want[x[4]].append((t[0],t[1],x[5],x[0],x[6],x[7],x[8]))
    print(len(want),"utterances",round(sum(utt[u][3] for u in want)/3600,2),"h",flush=True)
    V=json.loads('{"[SIL]": 0, "NG": 1, "F": 2, "M": 3, "AE": 4, "R": 5, "UW": 6, "N": 7, "IY": 8, "AW": 9, "V": 10, "UH": 11, "OW": 12, "AA": 13, "ER": 14, "HH": 15, "Z": 16, "K": 17, "CH": 18, "W": 19, "EY": 20, "ZH": 21, "T": 22, "EH": 23, "Y": 24, "AH": 25, "B": 26, "P": 27, "TH": 28, "DH": 29, "AO": 30, "G": 31, "L": 32, "JH": 33, "OY": 34, "SH": 35, "D": 36, "AY": 37, "S": 38, "IH": 39}')
    sd=torch.load("models/charsiu/pytorch_model.bin",map_location="cpu"); m=Wav2Vec2Model(Wav2Vec2Config.from_pretrained("models/charsiu"))
    r=m.load_state_dict({k[9:]:v for k,v in sd.items() if k.startswith("wav2vec2.")},strict=False); print(r); m.eval()
    hd=[k for k in sd if not k.startswith("wav2vec2.")]; print(hd); H,B=sd["lm_head.weight"],sd["lm_head.bias"]
    def viterbi(lp,seq):  # seq: list of (phone id, optional)
        T,N=len(lp),len(seq); E=lp[:,[s[0] for s in seq]]; S=np.full(N,-1e30); S[0]=E[0,0]
        if seq[0][1]: S[1]=E[0,1]
        bk=np.zeros((T,N),np.int8); opt=np.array([s[1] for s in seq])
        for t in range(1,T):
            a=np.stack([S,np.r_[-1e30,S[:-1]],np.where(np.r_[False,opt[:-1]],np.r_[-1e30,-1e30,S[:-2]],-1e30)]); j=a.argmax(0); bk[t]=j; S=a[j,np.arange(N)]+E[t]
        n=N-1 if S[-1]>S[-2] or not opt[-1] else N-2; P=[n]
        for t in range(T-1,0,-1): n-=int(bk[t][n]); P.append(n)
        return np.array(P[::-1])
    rows=collections.defaultdict(list)
    for u in want: rows[utt[u][0],utt[u][1]].append(u)
    out=[];t0=time.time();done=0
    for (f,g),us in sorted(rows.items()):
        p=pq.ParquetFile(f"hf/s{f}.parquet"); base=sum(p.metadata.row_group(q).num_rows for q in range(g)); A=p.read_row_group(g,columns=["audio"]).column(0)
        for u in us:
            W=utt[u][4]; x,sr=sf.read(io.BytesIO(A[utt[u][2]-base].as_py()["bytes"])); y=resample_poly(x,160,441).astype(np.float32); y=(y-y.mean())/(y.std()+1e-7)
            with torch.no_grad(): lp=torch.log_softmax(m(torch.tensor(y)[None]).last_hidden_state[0]@H.T+B,-1).numpy()
            seq=[(0,True)];wh=[None]
            for k,w in enumerate(W):
                for q,ph in enumerate(D[w][0]): seq.append((V[b(ph)],False)); wh.append((k,q))
                seq.append((0,True)); wh.append(None)
            if len(lp)<len(seq): continue
            P=viterbi(lp,seq); score=float(lp[np.arange(len(lp)),[seq[n][0] for n in P]].mean())
            seg={}
            for n in range(len(seq)):
                z=np.where(P==n)[0]
                if len(z): seg[n]=(int(z[0]),int(z[-1])+1)
            W2={wh[n]:(seg[n],float(lp[seg[n][0]:seg[n][1],seq[n][0]].mean())) for n in seg if wh[n]}
            sil={n for n in seg if wh[n] is None}
            out.append(dict(x=(x*32767).astype(np.int16),sr=sr,words=W,phones=[D[w][0] for w in W],seg=W2,score=score,want=want[u],
                 before=[ (wh.index((k,0))-1) in sil and seg[wh.index((k,0))-1][1]-seg[wh.index((k,0))-1][0] for k in range(len(W))],
                 after=[ (wh.index((k,len(D[w][0])-1))+1) in sil and seg[wh.index((k,len(D[w][0])-1))+1][1]-seg[wh.index((k,len(D[w][0])-1))+1][0] for k,w in enumerate(W)]))
            done+=1
        print(done,round(time.time()-t0),"s",flush=True) if done%200<len(us) else None
    pickle.dump(out,open("aligned.pkl","wb")); print("mean score",np.mean([o["score"] for o in out]),len(out))

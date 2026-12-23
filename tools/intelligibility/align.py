# pick utterances holding the needed transitions, align their phones (Charsiu, 10 ms), list candidates
import pyarrow.parquet as pq,io,soundfile as sf,numpy as np,torch,random,collections,json,pickle,re,sys,time
from scipy.signal import resample_poly
from need import *; import cmudict
from transformers import Wav2Vec2Config,Wav2Vec2Model
D=cmudict.dict(); MRT={w for s in SETS for w in s}|{w.lower() for w in HYMN}
O,C=needed(); random.seed(5); torch.set_num_threads(2)
utt=[]
for f in (40,42,44,46):
    p=pq.ParquetFile(f"hf/s{f}.parquet"); i=0
    for g in range(p.num_row_groups):
        for r in p.read_row_group(g,columns=["speaker","duration","text"]).to_pylist():
            if r["speaker"]=="8051" and r["duration"]<9: utt.append((f,g,i,r["duration"],r["text"].lower().split()))
            i+=1
random.shuffle(utt); print(len(utt),"utterances under 9 s")
cand=collections.defaultdict(list)
for u,(f,g,i,d,W) in enumerate(utt):
    if not all(w in D for w in W): continue
    for k,w in enumerate(W):
        ps=D[w][0]; vi=[j for j,p in enumerate(ps) if p[-1].isdigit()]
        if not vi: continue
        o=(tuple(ps[:vi[0]]),b(ps[vi[0]])); c=(b(ps[vi[-1]]),tuple(ps[vi[-1]+1:]))
        if o in O and ps[vi[0]][-1]=="1": cand["O",o].append((w in MRT,k!=0,d,u,k))
        if (c in C) and (ps[vi[-1]][-1]=="1" or (ps[vi[-1]][-1]=="2")): cand["C",c].append((w in MRT,k!=len(W)-1,d,u,k))
want=collections.defaultdict(list); miss=[]
for kind,T in(("O",O),("C",C)):
    for t in T:
        L=sorted(cand.get((kind,t),[]))[:14]
        if not L: miss.append((kind,t,T[t]))
        for x in L: want[x[3]].append((kind,t,x[4],x[0]))
print("missing types",miss); print("only from test words",[(k,t) for k,T in(("O",O),("C",C)) for t in T if cand.get((k,t)) and min(cand[k,t])[0]])
print(len(want),"utterances",sum(utt[u][3] for u in want)/60,"min",flush=True)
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
        out.append(dict(x=x.astype(np.float32),sr=sr,words=W,phones=[D[w][0] for w in W],seg=W2,score=score,want=want[u],
             before=[ (wh.index((k,0))-1) in sil and seg[wh.index((k,0))-1][1]-seg[wh.index((k,0))-1][0] for k in range(len(W))],
             after=[ (wh.index((k,len(D[w][0])-1))+1) in sil and seg[wh.index((k,len(D[w][0])-1))+1][1]-seg[wh.index((k,len(D[w][0])-1))+1][0] for k,w in enumerate(W)]))
        done+=1
    print(done,round(time.time()-t0),"s",flush=True) if done%200<len(us) else None
pickle.dump(out,open("aligned.pkl","wb")); print("mean score",np.mean([o["score"] for o in out]),len(out))

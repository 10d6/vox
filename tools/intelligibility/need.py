from mrt import SETS,FINAL,phones
import re
HYMN="I once was lost but now am found was blind but now I see amazing grace how sweet the sound that saved a wretch like me".split()
EXTRA={"was":["W","AA1","Z"],"i":["AY1"],"a":["AH0"],"the":["DH","AH0"],"amazing":None}
b=lambda p:re.sub(r"\d","",p)
VOW=set("AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW".split())
def split(ps):
    ps=[b(p) for p in ps]; i=next(k for k,p in enumerate(ps) if p in VOW); return tuple(ps[:i]),ps[i],tuple(ps[i+1:])
def needed():
    O,C={},{}
    W=[(w,phones(w)) for s in SETS for w in s]
    for w in HYMN:
        w=w.lower()
        if w=="amazing": W+= [("ma",["M","EY1"]),("zing",["Z","IH1","NG"])]
        else: W.append((w,EXTRA.get(w) or phones(w)))
    for w,ps in W:
        o,v,c=split(ps)
        if o:O.setdefault((o,v),[]).append(w)
        C.setdefault((v,c),[]).append(w)   # open syllables too: how the vowel ends
    return O,C
PROOF=list(range(0,50,5))
if __name__=="__main__":
    O,C=needed(); print(len(O),len(C)); print([SETS[i] for i in PROOF])

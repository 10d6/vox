SETS="""went sent bent dent tent rent|hold cold told fold sold gold|pat pad pan path pack pass|lane lay late lake lace lame|kit bit fit hit wit sit|must bust gust rust dust just|teak team teal teach tear tease|din dill dim dig dip did|bed led fed red wed shed|pin sin tin fin din win|dug dung duck dud dub dun|sum sun sung sup sub sud|seep seen seethe seek seem seed|not tot got pot hot lot|vest test rest best west nest|pig pill pin pip pit pick|back bath bad bass bat ban|way may say pay day gay|pig big dig wig rig fig|pale pace page pane pay pave|cane case cape cake came cave|shop mop cop top hop pop|coil oil soil toil boil foil|tan tang tap tack tam tab|fit fib fizz fill fig fin|same name game tame came fame|peel reel feel eel keel heel|hark dark mark bark park lark|heave hear heat heal heap heath|cup cut cud cuff cuss cub|thaw law raw paw jaw saw|pen hen men then den ten|puff puck pub pus pup pun|bean beach beat beak bead beam|heat neat feat seat meat beat|dip sip hip tip lip rip|kill kin kit kick king kid|hang sang bang rang fang gang|took cook look hook shook book|mass math map mat man mad|ray raze rate rave rake race|save same sale sane sake safe|fill kill will hill till bill|sill sick sip sing sit sin|bale gale sale tale pale male|wick sick kick lick pick tick|peace peas peak peach peat peal|bun bus but bug buck buff|sag sat sass sack sad sap|fun sun bun gun run nun"""
SETS=[s.split() for s in SETS.split("|")]
FINAL=[len({w[0] for w in s})==1 for s in SETS]
FIX={"sud":["S","AH1","D"],"tam":["T","AE1","M"],"bass":["B","AE1","S"],"tear":["T","IH1","R"],"pus":["P","AH1","S"],"seethe":["S","IY1","DH"],"feat":["F","IY1","T"],"oil":["OY1","L"],"cud":["K","AH1","D"],"fizz":["F","IH1","Z"],"heath":["HH","IY1","TH"],"teak":["T","IY1","K"],"fib":["F","IH1","B"],"dun":["D","AH1","N"]}
import cmudict
D=cmudict.dict()
def phones(w): return FIX.get(w) or D[w][0]
CLS={}
for c,ps in {"stop":"P T K B D G","fricative":"F V TH DH S Z SH ZH HH","affricate":"CH JH","sonorant":"M N NG L R W Y"}.items():
    for p in ps.split(): CLS[p]=c
def key(w,final):
    p=phones(w); c=[x for x in ([p[-1]] if final else [p[0]]) if x in CLS]
    return CLS[c[0]] if c else "none"
if __name__=="__main__":
    print(len(SETS),{len(s) for s in SETS},sum(FINAL)); 
    for s in SETS:
        for w in s: phones(w)

# Bewertung: Regeln festgelegt vor dem ersten Modell-Lauf. Ein Satz zaehlt nur, wenn ALLES stimmt.
import json, os, sys, statistics as st
S = json.load(open(os.path.join(os.path.dirname(__file__), "saetze.json")))
P = lambda a: set(a.get("parts", []))
quiet = lambda a, *skip: all(a.get(k) == v for k, v in {"section":"none","bars":4,"key":"Auto","bpm":0}.items() if k not in skip)   # nichts dazuerfunden
CLUB = {"Techno","Deep House","Minimal","House","UK Garage"}
I = [
 lambda a: a["genre"]=="Punk" and P(a)=={"Drums","Bass"} and a["bars"]==8 and quiet(a,"bars"),
 lambda a: a["genre"]=="Synthwave" and P(a)=={"Chords"} and a["key"]=="A" and a["bpm"]==90 and quiet(a,"key","bpm"),
 lambda a: a["genre"] in CLUB and P(a)=={"Drums","Bass"} and a["mood"] in {"Dark","Melancholic","Dreamy"} and quiet(a),
 lambda a: a["genre"]=="Synthwave" and P(a)=={"Drums","Bass","Lead"} and quiet(a),
 lambda a: a["genre"]=="Hip-Hop" and P(a)=={"Drums"} and quiet(a),
 lambda a: a["genre"]=="Lo-Fi" and P(a)=={"Drums","Chords"} and quiet(a),
 lambda a: P(a)=={"Pad"} and a["mood"]=="Melancholic" and a["energy"]=="Calm" and a["genre"] in {"Ambient","none"} and quiet(a),
 lambda a: a["genre"] in {"Metalcore","Metal"} and P(a)=={"Chords","Drums"} and a["energy"]=="Full" and quiet(a,"section") and a["section"] in {"none","Break","Drop"},
 lambda a: a["genre"] in {"Techno","Minimal"} and P(a)=={"Bass"} and quiet(a),
 lambda a: a["genre"]=="Trance" and a["section"]=="Build-up" and quiet(a,"section"),
 lambda a: a["genre"] in {"Punk","Indie Rock","Rock","Hard Rock"} and a["section"]=="Chorus" and a["mood"]=="Euphoric" and a["bars"]==8 and P(a)=={"Chords","Drums"} and quiet(a,"section","bars"),
 lambda a: a["genre"]=="Amapiano" and {"Bass","Percussion"}<=P(a)<={"Bass","Percussion","Drums"} and quiet(a),
 lambda a: a["genre"]=="Drum & Bass" and a["bpm"]==174 and "Drums" in P(a) and P(a)<={"Drums"} and quiet(a,"bpm"),
 lambda a: a["genre"]=="none" and P(a)=={"Bass"} and quiet(a),
 lambda a: a["genre"]=="Techno" and P(a)=={"Drums"} and a["key"]=="F" and a["cannot"].strip()!="" and quiet(a,"key"),
]
DR={"KICK","SNARE","HATS"}; VX={"LEAD VOX","BACKING VOX"}; G="Gitarre links"; ALL=DR|VX|{"BASS","LEAD","PAD",G}
T=lambda x:set(x.get("tracks",[])); A=lambda a:a["actions"]
def only(a,*tests):    # jede Aktion passt zu genau einem Test, jeder Test kommt vor
    acts=A(a); return len(acts)==len(tests) and all(any(t(x) for x in acts) for t in tests) and all(any(t(x) for t in tests) for x in acts)
def each(a,f): return len(A(a))>0 and all(f(x) for x in A(a))
def over(a,do,val):     # Spuren, die zusammen von gleichartigen Aktionen getroffen werden
    s=set()
    for x in A(a):
        if x["do"]==do and val(x["value"]): s|=T(x)
    return s
M=[
 lambda a: only(a,lambda x:x["do"]=="duck" and T(x)=={"BASS"} and x["to"]=="KICK"),
 lambda a: each(a,lambda x:x["do"]=="mute") and over(a,"mute",lambda v:True)==ALL-DR or each(a,lambda x:x["do"]=="solo") and over(a,"solo",lambda v:True)==DR,
 lambda a: only(a,lambda x:x["do"]=="assist" and T(x)=={"LEAD VOX"}),
 lambda a: only(a,lambda x:x["do"]=="duck" and T(x)=={"BASS"} and x["to"]=="KICK"),
 lambda a: each(a,lambda x: x["do"]=="volume" and (T(x)=={"LEAD VOX"} and 0<x["value"]<=8 or T(x)=={G} and -8<=x["value"]<0) or x["do"]=="duck" and T(x)=={G} and x["to"]=="LEAD VOX"),
 lambda a: only(a,lambda x:x["do"]=="tempo" and 121<=x["value"]<=130),
 lambda a: only(a,lambda x:x["do"]=="tempo" and x["value"]==60),
 lambda a: each(a,lambda x:T(x)=={"BACKING VOX"} and (x["do"]=="reverb" and x["value"]>=40 or x["do"]=="effect" and x["text"] in {"TIMEZONE","SCHALL&RAUM"} or x["do"]=="volume" and -12<=x["value"]<0)) and any(x["do"] in {"reverb","effect"} for x in A(a)),
 lambda a: only(a,lambda x:x["do"]=="pan" and T(x)=={G} and x["value"]==100, lambda x:x["do"]=="rename" and T(x)=={G} and x["text"].lower()=="gitarre rechts"),
 lambda a: each(a,lambda x:x["do"]=="solo") and over(a,"solo",lambda v:True)==DR|{"BASS"} or each(a,lambda x:x["do"]=="mute") and over(a,"mute",lambda v:True)==ALL-DR-{"BASS"},
 lambda a: only(a,lambda x:x["do"]=="reverb" and T(x)=={"PAD"} and x["value"]==0, lambda x:x["do"]=="volume" and T(x)=={"PAD"} and -10<=x["value"]<=-5),
 lambda a: only(a,lambda x:x["do"]=="volume" and T(x)=={"HATS"} and -10<=x["value"]<0),
 lambda a: not A(a) and a["question"].strip()!="",
 lambda a: not A(a) and a["question"].strip()!="",
 lambda a: each(a,lambda x:x["do"] in {"volume","group"}) and over(a,"volume",lambda v:v==-3)==VX and over(a,"volume",lambda v:v!=-3)==set() and any(x["do"]=="group" and T(x)==VX for x in A(a)),
]
HEUTE={"idea":[1,1,0,1,0,0,0,1,0,0,0,0,0,1,1],"mix":[1,1]+[0]*13}    # D4WN 16.8 nach denselben Regeln (idea15: der dritte Takt steht als nicht verstanden da)
def load(f):
    try:
        r=json.load(open(f,encoding="utf-8")); t=r.get("timings",{}); c=r["choices"][0]["message"]["content"]
        return json.loads(c), t, None
    except Exception as e: return None, {}, f"{type(e).__name__}: {str(e)[:80]}"
def main(root):
    rep={}
    for m in sorted(d for d in os.listdir(root) if os.path.isdir(os.path.join(root,d))):
        for run in sorted(os.listdir(os.path.join(root,m))):
            d=os.path.join(root,m,run)
            if not os.path.isdir(d): continue
            row={"idea":[], "mix":[], "ms":[], "tps":[], "err":[], "ans":{}}
            for name,rules in (("idea",I),("mix",M)):
                for i,rule in enumerate(rules,1):
                    a,t,e=load(os.path.join(d,f"{name}{i:02}.json"))
                    good=False
                    if a is not None:
                        try: good=bool(rule(a))
                        except Exception as x: e=f"rule {x}"
                    row[name].append(int(good)); row["ans"][f"{name}{i:02}"]=a
                    if e: row["err"].append(f"{name}{i:02} {e}")
                    if t: row["ms"].append(t["prompt_ms"]+t["predicted_ms"]); row["tps"].append(t["predicted_per_second"])
            rep[(m,run)]=row
    print(f"{'':16} {'IDEA':>5} {'Ctrl+K':>6} {'ges.':>5}  {'typ. ms':>8} {'max ms':>7} {'Tok/s':>6}")
    print(f"{'D4WN heute':16} {sum(HEUTE['idea']):>5} {sum(HEUTE['mix']):>6} {sum(HEUTE['idea'])+sum(HEUTE['mix']):>5}")
    for (m,run),r in rep.items():
        ms=r["ms"] or [0]; print(f"{m+' '+run:16} {sum(r['idea']):>5} {sum(r['mix']):>6} {sum(r['idea'])+sum(r['mix']):>5}  {st.median(ms):>8.0f} {max(ms):>7.0f} {st.median(r['tps'] or [0]):>6.0f}  {len(r['err'])} Fehler {r['err'][:2]}")
    if "-v" in sys.argv:
        for n in ("idea","mix"):
            for i,s in enumerate(S[n]):
                print(f"\n{n}{i+1:02} {s}   [heute {'ok' if HEUTE[n][i] else 'nein'}]")
                for (m,run),r in rep.items():
                    if run=="a": print(f"   {'OK ' if r[n][i] else '-- '} {m:10} {json.dumps(r['ans'][f'{n}{i+1:02}'],ensure_ascii=False)}")
    return rep
if __name__=="__main__": main(sys.argv[1])

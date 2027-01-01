import sys; sys.path.insert(0,__import__("os").path.dirname(__file__)); from score import I,M
d=dict(section="none",mood="Auto",energy="Medium",bars=4,key="Auto",bpm=0,cannot="")
i=lambda g,p,**k:{**d,"genre":g,"parts":p,**k}
gi=[i("Punk",["Drums","Bass"],bars=8),i("Synthwave",["Chords"],key="A",bpm=90),i("Techno",["Drums","Bass"],mood="Dark"),i("Synthwave",["Drums","Bass","Lead"]),i("Hip-Hop",["Drums"]),i("Lo-Fi",["Chords","Drums"]),
 i("Ambient",["Pad"],mood="Melancholic",energy="Calm"),i("Metalcore",["Chords","Drums"],energy="Full"),i("Techno",["Bass"]),i("Trance",["Riser"],section="Build-up"),i("Punk",["Chords","Drums"],section="Chorus",mood="Euphoric",bars=8),
 i("Amapiano",["Bass","Percussion"]),i("Drum & Bass",["Drums"],bpm=174),i("none",["Bass"],cannot="x"),i("Techno",["Drums"],key="F",cannot="x")]
x=lambda do,t=(),v=0,to="none",s="":{"do":do,"tracks":list(t),"value":v,"to":to,"text":s}
m=lambda *a,q="":{"actions":list(a),"question":q}
VX=["LEAD VOX","BACKING VOX"]; G="Gitarre links"
gm=[m(x("duck",["BASS"],to="KICK")),m(x("mute",["BASS","LEAD","PAD",*VX,G])),m(x("assist",["LEAD VOX"])),m(x("duck",["BASS"],to="KICK")),m(x("volume",["LEAD VOX"],3)),m(x("tempo",v=124)),m(x("tempo",v=60)),m(x("reverb",["BACKING VOX"],70)),
 m(x("pan",[G],100),x("rename",[G],s="Gitarre rechts")),m(x("solo",["KICK","SNARE","HATS","BASS"])),m(x("reverb",["PAD"],0),x("volume",["PAD"],-6)),m(x("volume",["HATS"],-4)),m(q="?"),m(q="?"),m(x("volume",VX,-3),x("group",VX))]
bad=[k+1 for k,(r,a) in enumerate(zip(I,gi)) if not r(a)],[k+1 for k,(r,a) in enumerate(zip(M,gm)) if not r(a)]
empty=[k+1 for k,r in enumerate(I) if r(i("none",[]))],[k+1 for k,r in enumerate(M) if r(m())]
wrong=sum(bool(r(gm[(k+5)%15])) for k,r in enumerate(M)),sum(bool(r(gi[(k+5)%15])) for k,r in enumerate(I))
print("Musterloesungen abgelehnt:",bad,"| leere Antworten angenommen:",empty,"| fremde Antworten angenommen:",wrong)

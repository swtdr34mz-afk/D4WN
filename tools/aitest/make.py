# Baut die Anfragen (UTF-8 JSON) fuer alle Saetze und die Soll-Loesungen. Regeln stehen fest, BEVOR ein Modell antwortet.
import json, os, sys, shutil
out = sys.argv[1]
GENRES = ["Synthwave","House","Deep House","Techno","Minimal","Trance","Drum & Bass","Dubstep","Trap","Hip-Hop","Lo-Fi","Glitch-Pop","Hyperpop","Afro House","Amapiano","Phonk","UK Garage","Ambient","Rock","Hard Rock","Indie Rock","Punk","Grunge","Metal","Metalcore","Stoner Rock"]
PARTS = ["Chords","Pad","Bass","Lead","Hook","Counter-melody","Arp","Drums","Percussion","Fill","Riser"]
SECT = ["Intro","Verse","Pre-Chorus","Chorus","Bridge","Main","Build-up","Drop","Break","Outro"]
MOOD = ["Auto","Dark","Euphoric","Melancholic","Dreamy","Aggressive"]
ENERGY = ["Calm","Medium","Full"]
KEYS = ["Auto","C","C#","D","D#","E","F","F#","G","G#","A","A#","B"]
def obj(p): return {"type":"object","properties":p,"required":list(p),"additionalProperties":False}
IDEA = obj({"genre":{"enum":["none"]+GENRES},"parts":{"type":"array","items":{"enum":PARTS},"maxItems":8},"section":{"enum":["none"]+SECT},"mood":{"enum":MOOD},"energy":{"enum":ENERGY},
            "bars":{"enum":[1,2,4,8]},"key":{"enum":KEYS},"bpm":{"type":"integer","minimum":0,"maximum":300},"cannot":{"type":"string","maxLength":160}})
TRACKS = ["KICK","SNARE","HATS","BASS","LEAD","PAD","LEAD VOX","BACKING VOX","Gitarre links"]
DO = ["mute","unmute","solo","unsolo","group","duck","unduck","rename","tempo","volume","pan","reverb","delay","effect","assist","remove"]
MIX = obj({"actions":{"type":"array","maxItems":5,"items":obj({"do":{"enum":DO},"tracks":{"type":"array","items":{"enum":TRACKS},"maxItems":9},"value":{"type":"integer","minimum":-100,"maximum":300},"to":{"enum":["none"]+TRACKS},"text":{"type":"string","maxLength":40}})},
           "question":{"type":"string","maxLength":160}})
S_IDEA = f"""You turn what a musician types into the settings of IDEA, the part generator of a music program. You write no music yourself. The musician types English or German. Answer with JSON only.
- genre: the closest of {", ".join(GENRES)}. Think of what the words describe (a place, a decade, a scene, a feeling) and pick the genre that fits. "none" if the style asked for is not in the list and nothing close is.
- parts: only what was asked for, from {", ".join(PARTS)}. Guitars, keys and piano are Chords. Shakers and congas are Percussion. Empty if nothing was named. Never add a part that was ruled out.
- section: {", ".join(SECT)}, or "none" if no place in the song was meant.
- mood: {", ".join(MOOD)}. Auto if no mood was meant.
- energy: Calm, Medium or Full. Medium if nothing was said.
- bars: 1, 2, 4 or 8. 4 if nothing was said.
- key: the root note if one was named (German H is B), else Auto.
- bpm: the tempo if one was named, else 0.
- cannot: one short sentence if a wish has no setting here, in the musician's language. Else empty.

Examples
"jazzy Klavierakkorde zum Einschlafen" -> {{"genre":"Lo-Fi","parts":["Chords"],"section":"none","mood":"Dreamy","energy":"Calm","bars":4,"key":"Auto","bpm":0,"cannot":""}}
"warehouse at 6 am, drums and a riser, 135 bpm" -> {{"genre":"Techno","parts":["Drums","Riser"],"section":"none","mood":"Dark","energy":"Full","bars":4,"key":"Auto","bpm":135,"cannot":""}}
"lead in g, pan it left" -> {{"genre":"none","parts":["Lead"],"section":"none","mood":"Auto","energy":"Medium","bars":4,"key":"G","bpm":0,"cannot":"IDEA cannot pan a track."}}"""
S_MIX = """You turn what a musician types into commands of a music program. The musician types English or German. Answer with JSON only.

The song, 120 BPM. Tracks: KICK, SNARE, HATS, BASS (fader -3 dB), LEAD (synth), PAD (synth, reverb 30 %), LEAD VOX (singer), BACKING VOX (choir voices), Gitarre links (guitar).
Installed effects: TIMEZONE (reverb), SCHALL&RAUM (reverb), KLEBSTOFF (glue compressor), Pro-Q 3 (EQ), REPLIKANT (delay).

Commands ("do"), with what they need. What a command does not need stays 0, "none" or "".
- mute, unmute, solo, unsolo, group, unduck, remove: tracks
- duck: tracks get quieter whenever the track in "to" plays. The way to make room between two tracks that clash
- rename: tracks (one), text = new name
- tempo: value = new BPM
- volume: tracks, value = change in dB (-6 is about half as loud)
- pan: tracks, value = -100 (left) to 100 (right)
- reverb, delay: tracks, value = new amount in percent, 0 takes it off
- effect: tracks, text = name of an installed effect
- assist: tracks. Listens to the track and repairs its sound with EQ and compressor: dull, muddy, harsh, boomy
Use only tracks the musician means. If a track does not exist, or it is unclear what to do, give no actions and ask one short question in "question", in the musician's language. Otherwise "question" is empty.

Examples
"Snare etwas lauter und mit Echo" -> {"actions":[{"do":"volume","tracks":["SNARE"],"value":2,"to":"none","text":""},{"do":"delay","tracks":["SNARE"],"value":30,"to":"none","text":""}],"question":""}
"the synths are too wide awake, kill them" -> {"actions":[{"do":"mute","tracks":["LEAD","PAD"],"value":0,"to":"none","text":""}],"question":""}
"mute the trumpet" -> {"actions":[],"question":"There is no trumpet in this song. Which track do you mean?"}"""
IDEAS = [
 "punk drums and bass, 8 bars",
 "synthwave chords in a minor, 90 bpm",
 "mach mir was wie ein verregneter Club um vier Uhr morgens, nur Drums und Bass",
 "music for a car chase at night in the 80s, drums, bass and a lead",
 "ein Beat zum Kopfnicken, so New York in den 90ern",
 "laid back beats to study to, with some keys",
 "traurige Fläche, ganz ruhig, bloß kein Schlagzeug",
 "a breakdown like a modern metal band, guitars and drums, as hard as it gets",
 "Basslinie wie nachts in einem Berliner Keller",
 "I need the part right before the drop, rising tension, trance",
 "Refrain für eine fröhliche Band mit verzerrten Gitarren und Schlagzeug, 8 Takte",
 "südafrikanischer House mit Log-Drum-Bass und Shakern",
 "jungle breaks, double the tempo of 87",
 "reggae bass",
 "Techno Drums in F, die Snare soll erst im dritten Takt einsetzen",
]
MIXES = [
 "duck the bass to the kick",
 "mute alles außer drums",
 "die Stimme vom Sänger klingt total dumpf",
 "der Bass und die Kick kämpfen gegeneinander",
 "I can't hear the singer over the guitar",
 "mach den Song ein kleines bisschen schneller",
 "halftime feel, halve the tempo",
 "put the backing vocals far away in a huge room",
 "schieb die Gitarre ganz nach rechts und nenn sie Gitarre rechts",
 "I just want to hear drums and bass for a moment",
 "nimm dem Pad den Hall weg und mach es halb so laut",
 "die Hi-Hats nerven, leiser, aber nicht ganz weg",
 "make it better",
 "lösch die Geige",
 "everything with a voice in it 3 dB down, then put those in a group",
]
assert len(IDEAS) == len(MIXES) == 15
def req(sysm, user, schema, temp, seed):
    return {"messages":[{"role":"system","content":sysm},{"role":"user","content":user}],"temperature":temp,"seed":seed,"max_tokens":500,"cache_prompt":True,
            "chat_template_kwargs":{"enable_thinking":False},"response_format":{"type":"json_schema","json_schema":{"name":"d4wn","strict":True,"schema":schema}}}
for run,(temp,seed) in {"a":(0,1),"b":(0.6,2),"c":(0.6,3)}.items():
    d = os.path.join(out, "fragen", run); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    for name, sysm, sents, schema in (("idea",S_IDEA,IDEAS,IDEA),("mix",S_MIX,MIXES,MIX)):
        for i,s in enumerate(sents,1):
            json.dump(req(sysm,s,schema,temp,seed), open(os.path.join(d,f"{name}{i:02}.json"),"w",encoding="utf-8"), ensure_ascii=False)
json.dump({"idea":IDEAS,"mix":MIXES}, open(os.path.join(os.path.dirname(__file__),"saetze.json"),"w"), ensure_ascii=False, indent=1)

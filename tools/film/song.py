#!/usr/bin/env python3
"""The film's song: 16 bars at 128, dark and driving, written out by hand. song.py <samples folder> <hub.json> <out.json>"""
import json, sys, os
snd, hub, out = sys.argv[1:4]
snd = os.path.abspath(snd)
A = 45  # A2
# two bars each at most: start beat, length, root (0 = C), quality (0 major, 1 minor)
CH = [(0, 8, 9, 1), (8, 4, 5, 0), (12, 4, 7, 0), (16, 8, 9, 1), (24, 4, 5, 0), (28, 4, 4, 0),
      (32, 8, 9, 1), (40, 4, 5, 0), (44, 4, 7, 0), (48, 4, 5, 0), (52, 4, 7, 0), (56, 4, 9, 1), (60, 4, 4, 0)]
def chord(b):
    for s, l, r, q in CH:
        if s <= b < s + l: return r, q
def tones(b, base):          # root, third, fifth near a base note
    r, q = chord(b); lo = base + (r - base) % 12
    return [lo, lo + (3 if q else 4), lo + 7]
PARTS = [(0, 16, 'INTRO'), (16, 16, 'BUILD'), (32, 24, 'DROP'), (56, 8, 'OUT')]
S = 0.25
def clips(fn):               # one clip a part; fn (part, beat) gives the notes of that beat: (pitch, offset, length, velocity)
    r = []
    for st, ln, nm in PARTS:
        n = []
        for b in range(st, st + ln):
            for p, o, l, v in fn(nm, b) or []: n.append([int(p), round(b - st + o, 4), l, int(v)])
        if n: r.append(dict(start=st, len=ln, name=nm, notes=n))
    return r

def bass(part, b):
    r = 33 + (chord(b)[0] - 9) % 12; r = r - 12 if r > 40 else r
    if part == 'BUILD' and b >= 30: return []
    o = [(r, S, .2, 78), (r, 2 * S, .22, 112), (r + (12 if b % 4 == 3 else 0), 3 * S, .2, 92)]
    if part == 'DROP' and b % 8 == 7: o = [(r, S, .2, 80), (r + 12, 2 * S, .1, 115), (r + 10, 2.5 * S, .1, 100), (r + 7, 3 * S, .2, 100)]
    return o
def arp(part, b):
    t = tones(b, 57); seq = [t[0], t[2], t[0] + 12, t[1] + 12, t[2], t[0] + 12, t[2] + 12, t[1] + 12]
    k = (b % 4) * 4; acc = {0, 3, 6, 10, 13}
    if part == 'INTRO' and b < 4 and b % 4 == 3: k += 1
    return [(seq[(k + i) % 8 if (k + i) % 16 != 14 else 5] + (12 if part == 'DROP' and (k + i) % 16 == 11 else 0), i * S, .16, 116 if (k + i) % 16 in acc else 76) for i in range(4)]
def stabs(part, b):
    pat = {'INTRO': {0: [3], 2: [2]}, 'BUILD': {0: [3], 1: [2], 3: [1]}, 'DROP': {0: [0, 3], 1: [2], 2: [2], 3: [1, 3]}, 'OUT': {0: [3], 2: [2]}}[part]
    if part == 'BUILD' and b >= 28: hits = [0, 2] if b < 30 else [0, 1, 2, 3]
    else: hits = pat.get(b % 4, [])
    t = tones(b, 57)
    return [(p, h * S, .2, 112 if h in (0, 3) else 96) for h in hits for p in (t[0], t[1], t[2], t[0] + 12)]
def pad(part, b):
    for s, l, r, q in CH:
        if s == b:
            t = tones(b, 52); return [(p, 0, l - .05, 88) for p in (t[0] - 12, t[0], t[1], t[2], t[1] + 12)]
def lead(part, b):
    m = {  # two bars of question, two bars of answer
        0: [(76, 0, .7, 118), (76, .75, .2, 90)], 1: [(74, .5, .45, 108)], 2: [(72, 0, .7, 112), (71, .75, .2, 92)], 3: [(69, .25, .7, 108)],
        4: [(76, 0, .7, 118), (76, .75, .2, 90)], 5: [(79, .5, .45, 114)], 6: [(77, 0, .7, 112), (76, .75, .2, 92)], 7: [(72, .25, .7, 108)],
        8: [(81, 0, .7, 122), (81, .75, .2, 92)], 9: [(79, .5, .45, 112)], 10: [(77, 0, .7, 114), (76, .75, .2, 92)], 11: [(72, .25, .7, 110)],
        12: [(74, 0, .7, 116), (74, .75, .2, 90)], 13: [(79, .5, .45, 114)], 14: [(83, 0, .45, 122), (81, .5, .2, 100), (79, .75, .2, 100)], 15: [(76, 0, .9, 112)]}
    if part == 'DROP': return m[(b - 32) % 16]
    if part == 'BUILD' and b >= 16: return [(p - 12, o, l, v - 24) for p, o, l, v in m[(b - 16) % 8]] if b < 28 else [(64 + 12, i * S, .15, 70 + (b - 28) * 12) for i in range(4)]
    if part == 'OUT': return [(p, o, l, v - 14) for p, o, l, v in m[(b - 56) % 8]] if b < 60 else []
    if part == 'INTRO' and b >= 8: return [(p - 12, o, l, v - 34) for p, o, l, v in m[(b - 8) % 8] if l > .5]
def bell(part, b):
    r = chord(b)[0]; base = 69
    line = {0: [(69, 0, 118), (69, 3, 92)], 1: [(72, 2, 110)], 2: [(69, 0, 104), (76, 3, 116)], 3: [(74, 2, 104)]}
    if part in ('INTRO', 'DROP', 'OUT') and not (part == 'OUT' and b >= 62): return [(p, i * S, .2, v) for p, i, v in line[b % 4]]

L = {}   # which row of which machine: name in the plugin -> channel (film.log prints them: "film: BEAT lanes: ...")
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lanes.py')).read())
def machine(name, plugin, pats, vol, parts=PARTS, **kw):
    cl = []
    for (st, ln, nm) in parts:
        p = pats[nm]
        cl.append(dict(start=st, len=ln, name=nm, steps=max(len(v.replace(' ', '')) for v in p.values()), lanes={f'c{L[plugin][k]}': v.replace(' ', '') for k, v in p.items()}))
    return dict(kind='machine', name=name, plugin=plugin, clips=cl, vol=vol, **kw)
def synth(name, fn, preset=None, plugin=None, **kw):
    return dict(kind='vst' if plugin else 'synth', name=name, plugin=plugin or '', preset=preset or '', clips=clips(fn), **kw)
def lineto(where, knob, pts): return dict(where=where, knob=knob, points=[[b, v, c] for b, v, c in pts])
def wav(n, b): return dict(file=f'{snd}/{n}.wav', start=b)

tracks = machines(machine) + [
    synth('BASS', bass, 'SIGNATURE BASS', vol=-6.5, knobs=dict(glide=0.0, drive=.35),
          auto=[lineto('inst', 'cutoff', [(0, .26, 0), (16, .30, 0), (30, .55, .3), (32, .36, 0), (44, .5, .2), (48, .36, 0), (56, .46, 0), (60, .3, 0), (64, .26, 0)])]),
    synth('ARP', arp, 'SIGNATURE GLITCHPOP', vol=-11, pan=-.18, knobs=dict(chop=0.0, glitch=0.0, pStep=0.0, crush=.05, vMode=0, formant=0.0, delay=.34, hall=.3), showAuto=True,
          auto=[lineto('inst', 'cutoff', [(0, .28, 0), (7.5, .5, 0), (8, .24, 0), (11.75, .95, .3), (12, .32, 0), (16, .34, 0), (31.5, .95, .35), (32, .55, 0), (40, .82, 0), (48, .5, 0), (56, .74, 0), (64, .30, .2)])]),
    synth('STABS', stabs, 'SIGNATURE POLY', vol=-10.5, pan=.16, sends=[.35, .25],
          auto=[lineto('inst', 'cutoff', [(0, .38, 0), (16, .42, 0), (31, .8, .2), (32, .62, 0), (56, .6, 0), (64, .38, 0)])]),
    synth('LEAD', lead, 'SIGNATURE SUPERSAW', vol=-10.5, sends=[.3, .3]),
    synth('COWBELL', bell, 'SIGNATURE PHONK', vol=-15, pan=.25),
    synth('PAD', pad, 'SIGNATURE PAD', vol=-13, knobs=dict(pump=.75), sends=[.3, 0],
          auto=[lineto('inst', 'cutoff', [(0, .42, 0), (16, .4, 0), (32, .7, .2), (56, .6, 0), (64, .42, 0)])]),
    dict(kind='audio', name='VOX', vol=-8, clips=[wav('VOX 4 AM', 6), wav('VOX wake up', 30), wav('VOX dawn', 32), wav('VOX dawn', 48), wav('VOX 4 AM', 58)]),
    dict(kind='audio', name='FX', vol=-9, clips=[wav('FX impact', 0), wav('FX riser', 16), wav('FX impact', 32), wav('FX reverse', 60)]),
]
MIX = {   # fader, EQ, compressor
    'KICK': (-5.5, dict(loFreq=55, loGain=2.0, midFreq1=330, midGain1=-3.5, hiFreq=4500, hiGain=3.5), (0, .3)),
    'TOPS': (-6.0, dict(hpFreq=210, midFreq1=420, midGain1=-4, hiFreq=8500, hiGain=9), (0, .25)),
    'PERC': (-2.5, dict(hpFreq=130, midFreq1=500, midGain1=-2, hiFreq=8000, hiGain=6), (0, .3)),
    'BASS': (-6.0, dict(hpFreq=30, midFreq1=280, midGain1=-2, midFreq2=1300, midGain2=5), (1, .35)),
    'ARP': (-7.0, dict(hpFreq=170, midFreq2=1800, midGain2=2.5, hiFreq=6500, hiGain=5), None),
    'STABS': (-5.0, dict(hpFreq=190, midFreq2=2400, midGain2=4, hiFreq=7000, hiGain=3), (1, .25)),
    'LEAD': (-2.0, dict(hpFreq=240, midFreq2=2800, midGain2=3, hiFreq=8000, hiGain=4), None),
    'COWBELL': (-13, dict(hpFreq=300, hiFreq=7000, hiGain=3), None),
    'PAD': (-9.5, dict(hpFreq=160, midFreq1=350, midGain1=-3, hiFreq=9000, hiGain=4), None),
    'VOX': (-9.0, dict(hpFreq=150, midFreq2=3000, midGain2=4), (2, .3)),
    'FX': (-9.0, dict(hpFreq=28), None)}
for t in tracks:
    v, e, c = MIX[t['name']]; t.update(vol=v - 5, eq=e)   # (room for the master)
    if c: t['comp'] = list(c)
d = json.load(open(hub))
root, live = 'https://swtdr34mz-afk.github.io/', os.path.dirname(os.path.abspath(hub)) + '/'   # the homepage as a folder: its pictures from the disk
for p in d['plugins'] + d['tools']: p['image'] = p.get('image', '').split('?')[0].replace(root, live)
panels = live + 'film-panels.json'; json.dump(d, open(panels, 'w'))
shelf = [dict(name=p['name'], fx=p['category'] == 'fx') for p in d['plugins'] if 'VST3' in p['tags']]
json.dump(dict(bpm=128, seconds=30, tracks=tracks, chords=[list(c) for c in CH], parts=[list(p) for p in PARTS], select='ARP', master=[0.0, 3.0, .4, .35, .3, 1.15, 10.0], kick='KICK', duck=['BASS', 'ARP', 'STABS', 'LEAD', 'PAD'],
    groups=[dict(name='DRUMS', members=[t['name'] for t in tracks if t['kind'] == 'machine']), dict(name='SYNTHS', members=['ARP', 'STABS', 'LEAD', 'COWBELL', 'PAD'])],
    scenes=[dict(beat=0), dict(beat=16), dict(beat=32), dict(beat=56)], shelf=shelf, panels=panels), open(out, 'w'))
print(len(tracks), 'tracks', len(shelf), 'on the shelf')

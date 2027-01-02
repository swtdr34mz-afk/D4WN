# D4WN - the manual

D4WN is a DAW for making music until the sun comes up. Every SWTD plugin is in it and found by itself.
This page is the short tour; the help line at the bottom of the window always says what is under the mouse.

## First start
**WHAT DO YOU WANT TO MAKE?** Pick BEATS, SYNTHS, VOICE and/or GUITAR / BASS and BEGINNER or PRO. D4WN sets up
the tracks and shows only what you need. Everything else can be added later.

**Your own templates**: set a song up the way you like to begin, then **FILE > Save as template**. **ONLY THE TRACKS** keeps the tracks with their synths, effects, sends, mixer and mastering, the tempo and the drum lanes. **THE CLIPS TOO** keeps the beats, notes, recordings and automation as well. On the start screen they are under **MINE**: a click starts a new song, right-click renames or deletes one. The template itself never changes, unless you save again under its name. Its samples are inside it. The files are in Documents/D4WN/Templates (Mac: Music/D4WN/Templates): give one to a friend, he puts it into the same folder.

**BEGINNER** shows only what a first song needs, **PRO** everything. Switch any time: the pink **PRO** button between MIX and FILE (lit = PRO). Your song stays the same.

Keys: **Space** play/stop, **R** record, **C** metronome, **O** loop on / off, **T** tap tempo, **F1-F5** workspaces, **F6** CHORD MODE, **Ctrl+K** find anything or say what to do (**?** lists all keys), **Ctrl+S** save (**Ctrl+Shift+S** save as), **Ctrl+E** export, **Ctrl+Z / Y** undo / redo.

Right-click **PLAY** or **STOP**: where the playhead goes. Each has its own answer: PLAY can pause, for example, while STOP goes back to the start.

**Say it**: Ctrl+K takes sentences too, in English and German, without internet. *group kick, snare and hats* - *duck the bass to the kick* - *mute alles ausser drums* - *reverb on the vocals* - *tempo 124*. Say it the way you talk: *the vocal sounds dull* opens ASSIST for it, *I can't hear the singer over the guitar*, *the bass and the kick are fighting*, *hats zu laut*, *mute the bass and pan the pad left*. The first line says what will happen, **Enter** does it. A word it does not know stands behind it. Two tracks could be meant? Then you pick one, it never guesses. One **Ctrl+Z** takes the whole sentence back.

Autosave: every two minutes a copy; after a crash D4WN offers the song back.

**Controllers**: plug one in and play. The pads play the selected drum machine's voices, the 8 knobs follow the selected track's best knobs (with pick-up). A Launchkey MK4 is set up by itself; other controllers learn their knobs when you turn them once (SETUP > Teach the knobs again).

**Two keyboards**: click **ALL KEYS** next to IN in the INSPECTOR (or right-click the track > **Keyboard**) and pick one. That keyboard plays this track, whichever track is selected; the others play the selected one. The other way round, one keyboard for several synths: **Layer with track**, see TRACK.

## THE FRAME
One part stays while the view in the middle (BEAT, TRACK, MIX, LIVE) changes:
- **INSPECTOR** (left; the small arrow in its corner, F7 or the first of the three switches left of TRACK closes and opens it; the other two do the same for the panel at the bottom and for the right side, INSTRUMENTS or CONTROL ROOM): whatever you clicked last - a rack lane (its SAMPLE, SHAPE and PLAY pages), a clip
  (length, notes, QUANTIZE, HUMANIZE, DUPLICATE), notes selected in the key editor (VELOCITY for all of them,
  HUMANIZE, OCT + / OCT -) or a track. When there is a tip for it, **NEXT STEP** pops up at the bottom
  with a button that does it.
- **What is on the track** stands in the INSPECTOR too: the **INSTRUMENT**, and under it its **EFFECTS**. The sound
  runs through them from top to bottom. Click one: it opens big below, and the open one is lit. The dot in front
  switches it on and off. Drag one up or down to change the order. **+ EFFECT** adds one, **QUICK FX** has the usual
  helpers in one click. The effect you clicked shows four knobs right there (< > for more), another click folds
  them in. Right-click: presets, move, remove.
- Under it **SENDS** (REVERB, DELAY) and **CHANNEL** (VOLUME, PAN, where it comes from and where it goes).
- **Plugins open inside D4WN**: in TRACK's lower zone, in a tab with the plugin's name (the beat's machine in BEAT's
  plugin view). **FLOAT** takes it out into a window of its own: drag it by its title, onto your second screen too, size it at its corner. It opens there again next time; **DOCK BACK** brings it here. So does its X. SOUND stays open meanwhile: click through the tracks and each one shows its sound here. **MIDDLE / LEFT / RIGHT** beside it: left and right the panel is only as wide as it is itself, and the song goes on beside it, to work there too. D4WN remembers the place, for every plugin. SETUP > PLUGINS: "Open inside D4WN" off = windows.

**Faders for the mixer**: SETUP > CONTROLLERS > THE MIXER ON YOUR CONTROLLER. Click **FADERS** and move your faders once, from left to right: the first is channel 1, and so on. Wait a moment, done. The same for **PANS**, **MUTES**, **SOLOS** and **RECS**, and one each for the **MASTER** and **BANK < >** (on to the next channels). One channel alone: right-click its fader, pan, M or S in MIX. It is kept with the device, for every song; two controllers can stand side by side. A small number at a fader in MIX says which of yours moves it. A fader waits until it meets the channel's level, so nothing jumps (a switch in SETUP turns that off). A nanoKONTROL2 needs no teaching. Motor faders and lamps on the controller are not driven yet.
**LEARN** (key L, SETUP, or right-click an effect's knob in the INSPECTOR): move a knob in the plugin with the mouse, then turn a
knob on your controller. From then on that controller knob turns it - saved with the track, for any plugin.
The controller's knobs go to the selected track's plugin as MIDI, so a plugin's own MIDI learn works too (right-click
a knob in the plugin > MIDI learn, turn a controller knob). REMOTE > **KNOBS TO PLUGIN** (MORE) off: D4WN puts the plugin's
main knobs on them by itself.
**Take it back**: SETUP > CONTROLLERS > *Forget what you taught*, or MORE > REMOTE > **FORGET**: a list of what was taught, one by one. The learned
knobs of this track, the controller's own knobs, PLAY, STOP, REC, LOOP, the mixer's faders. In REMOTE a right-click on a learned knob frees that one.

## SAFE BY ITSELF
- Saving writes a copy first and swaps it in only when it reads back; the last 10 versions of each song are in
  Documents/D4WN/Backups. After a crash the autosave is offered at the next start.
- Every sample a kit uses is copied to Documents/D4WN/Samples: moving or deleting the original changes nothing.
- **PANIC** (Shift+Esc): every note off, everywhere.
- Audio interface gone: the help line says so, D4WN keeps trying to get it back.

## BEAT
A step rack like FL Studio: narrow steps, lanes for STEPS, VELOCITY, CHANCE and LENGTH, a step panel on the right
(click a step) with its knobs and **sound locks** (the instrument's knobs per step). KIT picks the sound: the
built-in kit or one of the SWTD drum machines.

**Moving around in BEAT** is the same as in TRACK: the scroll bar on top goes through the song (drag an end: zoom, double-click: the whole song), the one on the right through the rows. In the ruler: click for the playhead, pull down / up to zoom, left / right to move the song, Ctrl+drag for a new loop. Drag the loop by its ends or its middle, click it to switch it on or off, right-click for the bar menu. Z or Shift+F: the whole song, Home: back to bar 1.

**Clips in BEAT**: the bar in the row with the track's name is its clips, the parts of your song. Drag one to move it, its edges for the length, Alt+drag for a copy, right-click for the menu. A synth's notes and audio are grabbed in their own row. The **tools** above (keys 1-8), SNAP and the grid are the same as in TRACK; on the steps the pencil paints them on and the eraser off. Double-click an empty place in the bar: a new pattern.

**Tracks in BEAT**: **+ TRACK** is under the last one, instruments, effects and samples can be dragged in from the right. **A** shows or hides a track's automation, **R** arms it for recording. Drag a name up or down to move the track, drag the lower edge of a row to make that track's rows higher (Ctrl: every track). **ARRANGER** and **CHORDS** are on top, as in TRACK.

**Fewer rows**: right-click a drum's name > **Hide this drum**. **Drums shown** in the same menu (also on the track's name) is the whole list: a click shows or hides one. A hidden drum still plays what is in its row.

**DICHT and BEAT**: put DICHT on an empty BEAT track and its whole song is laid out here, part by part, with a section for each in the ARRANGER. BEAT plays it from then on, DICHT's own sequencer is quiet. A step you change in BEAT changes on its panel and the other way round. Parts with the same pattern share their steps; right-click a step and pick **Only this part: a pattern of its own** to split one off. Automation, ratchets and SWING still come from DICHT. Its switch **DAWLESS | DAW** says who plays. Did you have steps in BEAT already? They stay; right-click the track's name to lay out DICHT's song instead. ENDEGELÄNDE (from its 2.4) works the same way.

**D4WN KIT** (the built-in kit) gives every lane its own sound. Click a lane's name: the INSPECTOR shows its pages:
- **SAMPLE**: the waveform with start and end (drag them), LOAD, REVERSE, NORMALIZE, FIT TO TEMPO, TUNE, FINE,
  LEVEL, PAN, FADE IN / OUT.
- **SHAPE**: ATTACK, DECAY, RELEASE; a filter (LP, HP, BP) with CUTOFF and RESO; DRIVE.
- **PLAY**: CHOKE GROUP (a sound in the same group stops the others - closed hat cuts open hat), ONE SHOT or GATE,
  SWING for this lane only, DUPLICATE, OWN TRACK (the lane moves to its own track with its own fader in MIX).

**The slicer**: drop a long drum loop onto the rack (or right-click a lane: Slice a loop...). D4WN finds the hits
(SENS: how many) or cuts on a grid (1/4, 1/8, 1/16), and the loop's tempo from its length. REPLACE LANES or ADD
LANES: every slice becomes a lane, and the pattern plays the loop as it was - at the song's tempo. Move steps to
flip it, play the slices on the pads. A short sound dropped on a lane loads onto that lane.

Right-click a lane's name: load, slice, **Fill** (every 2, 4, 8, 16 steps), rename, duplicate, own track, edit
sound.

**The SWTD drum machines** (HERZRASEN, DRUMFRUIT, HEXENKESSEL, T000R!, HD-0815, PILSNER-23, COLLAPSE, MF FRANZBAER,
DAUERWELLE, DAMPF)
link up by themselves (SWTD Link): the rack's lanes get their voices' names and notes, the step panel shows each
voice's own knobs. **PLAYS** on the top right decides who plays the beat: the machine's own sequencer (it opens in
its SEQ view) or D4WN's rack.

**Several drum machines at once**: drag the next one from DRUM on the right under the tracks (or right-click it: ADD NEW TRACK) - it gets a BEAT track of its own with its own pattern, the first one stays. An empty BEAT track is used first. To swap a machine, drag the new one onto its track. DRUMS shows the BEAT track that is selected; RACKS switches there.

**Drums on other keys**: another plugin's drums may begin on C3 instead of C1. **NOTES** beside RACKS moves all of them at once: the arrows an octave, the mouse wheel a semitone, a click for more (the first drum on any C, one key after the other, back to the usual notes). Right-click a lane: **Note it plays** sets a single one, **Notes of all drums** has the same as NOTES. D4WN remembers the notes for each plugin: a new BEAT track with it starts with them. The K1T and the linked SWTD machines keep their own.

**K1T, MASTER** (bottom right in its panel): all lanes together through a filter and a compressor. It is part of the kit, not of the mix: saved with it, shared with it in a .k1t file.
- **FILTER**: the middle is off. To the left the highs go, to the right the lows. **RESO** makes its edge whistle.
- **COMP**: 0 is off, the further the denser. The lamps beside it show how much it takes away. **PUNCH** is how much of each hit gets through before it grabs: at 0 everything is flat and dense, turned up it snaps. **MIX** puts the kit without COMP beside it.
- **ON** switches both off and on, to compare. Double-click a knob: back. Right-click: teach it to a knob on your controller. All of them can be automated, FILTER is made for it.
- On an ERROR KIT lane, **LFO | VELOCITY** beside the word MASTER shows that lane's LFO. OWN TRACK takes the MASTER along.

## TRACK
The arrangement with the **ARRANGER** lane (double-click: INTRO, VERSE, DROP ...; click: loop it; right-click:
duplicate, move, rename, delete with everything in it) and the **CHORDS** lane (double-click: a chord; right-click:
make a chord clip with smooth voicings, or fit MIDI clips to the chords).

Editing like Cubase: Ctrl+click or drag a frame to select more, Alt+drag copies, right-click a clip for cut / copy /
paste / duplicate / repeat / split / glue / mute / quantize / transpose / legato / rename / colour.
Ctrl+C, X, V, **D**, Del, Alt+X (split), Shift+M (mute), Ctrl+J (merge), G / H / Z (zoom).

**MERGE:** select two or more clips on a track and a MERGE button appears in the bar above the song (or Ctrl+J, or right-click). They become
one clip. MIDI keeps every note; audio is written into one new file with its gain, fades and clip effects, gaps stay silent. The track's
plugins and fader stay adjustable. Ctrl+Z brings the clips back.

**The tool bar** above the arrangement, keys **1-8** like Cubase (Esc or 1: back to the arrow):

| Key | Tool | What it does |
|---|---|---|
| 1 | Arrow | select, move, edges. Alt+click: cut there. Alt + right edge: **time stretch** (MIDI notes scale, audio keeps its pitch) |
| 2 | Range | drag over time and tracks. Del: delete, Shift+Del: delete and close the gap, Ctrl+C / X, right-click: split at the edges, loop it |
| 3 | Scissors | click a clip: cut it there (on the grid). Selected clips are cut together |
| 4 | Glue | click a clip: joins it with the next one. Two halves of a cut heal back into one, others are merged |
| 5 | Eraser | click or sweep over clips: gone |
| 6 | Zoom | click: in, Alt-click or right-click: out |
| 7 | Mute | click or sweep over clips: muted (grey) |
| 8 | Pencil | drag on empty space: a new MIDI clip (a click: one bar) |

Next to it: **SNAP** and the grid (bar to 1/64, triplets), **FOLLOW** (the view turns the page with the playhead - off by default, so
nothing runs away while you zoom and edit). Bars, beats and the grid are drawn as lines over all tracks. Quantize and colour are in the right-click menu of a clip.

**Groups** (Cubase's folder with a group channel): right-click a track header > Group > New group with this
track, then put more tracks in (Group > Into ..., or drag a header next to a member). The group row closes and
opens (triangle or double-click) and shows where its tracks play when closed; M and S work for all of them.
In the mixer each group has its own channel - fader, pan, M/S and **+ FX** for an effect on the whole group.
Right-click the group: rename, colour, ungroup (the tracks stay).

**Clips from track to track:** drag a clip up or down onto another track, drum tracks too, one or all you have picked. A drum pattern dropped on another track becomes notes there; right-click it > **Steps into notes** does that in its place.

**Audio clips:** the squares in the top corners are the fades (drag them in), the dot in the middle is the clip's gain (drag up / down). Double-click one: back to none / 0 dB. Audio clips moved over each other crossfade by themselves.

**IDEA** (tool bar) writes parts to start from, free and offline, every note editable. Type what you want in the line on top, "punk drums and bass, 8 bars", "sad grunge chords in e minor", "metal drums 160 bpm", and press Enter, or pick the tags below: genre, parts, section, mood, energy, length, key. Both go together: the tags light up while you type, and words it does not know are shown. *No drums* or *ohne Bass* leaves a part out, *double the tempo of 87* is 174, and a place or a scene is enough for the genre: *bassline from a Berlin basement*, *beats to study to*.
It looks at the **track you are on**: a bass gets a bass line, drums a beat, a guitar or piano chords, a flute a melody. That part is written onto your track, behind what is there, for its own instrument; other parts get tracks of their own. No instrument picked: new tracks for all of it. With LOOP on the idea lands on the loop's first beat, or behind your last clip if something is there; without LOOP in the bar of the playhead.
**Guitar music** (Rock, Hard Rock, Indie Rock, Punk, Grunge, Metal, Metalcore, Stoner Rock) has power chords, palm mutes and real drum beats, on LUFTGITARRE, BRUMMBÄR and BADUMTSSS if you have them. Bass, chords and melody follow your chord lane. Right-click IDEA: AGAIN, another one in its place.

**Takes (comping):** right-click a track > Takes (comping lanes). Each take gets a lane under the track (TAKE 1,
TAKE 2 ...), the newest plays. Drag over a part of a take: that part plays, the others at that time go quiet. Click a
piece to use it, click TAKE 1 for the whole take. The x, or Del, deletes a take; right-click for more, also
**Delete the takes that do not play**. The track row shows what plays.

**The wave while you record:** an audio track that records shows its wave as it comes in, where the clip will be. What is too loud
and gets cut off is bright red. With LOOP the round before stays to the right of the playhead.

**Hear yourself (MONITOR):** the speaker on an audio track. On: you hear its input through the track, with its effects and
sends. Off: only while R is on. Right-click it for Never. The track's IN menu has every input of your interface on its own
(mono) and in pairs (stereo).

**+ TRACK** asks what it will be: **SYNTH** (the 4AM), **DRUMS** (the K1T), **AUDIO INPUT** or **EXTERNAL SYNTH**. THE WHOLE LIST has every instrument you own. AUDIO INPUT asks which input it is: **MONO** for a microphone or a guitar, **STEREO** for a synth or a mixer. Make a sound and take the one that moves. REC there records at once.

**4AM**, D4WN's own synth, has two pages. **MACROS**: six big knobs that each move several things at once (the line under a macro says which), and the FX. The small dot outside a ring is where the sound was made; double-click goes back there. **SOUND**: every knob. Right-click any knob of 4AM and turn one on your controller: taught, for every 4AM in every song ("Forget the learned knobs" on a 4AM track takes it back). Songs from before keep the sound they were made with and show **NEW SOUND** at the top: one click changes over, undo brings it back.

**A track's name:** one click selects the track, a double-click opens its synth below, or closes the panel.

**Layers: several synths on one keyboard:** right-click the second track > **Layer with track** > pick the first one. Now select
the first track and play: both sound. Do the same with a third and a fourth. The clips count too: a layered track plays every
note of the other one, a drum rack's as well. Mute the first track to hear its clips only with the new sound. **None** ends it.

**Another drum library in BEAT:** KIT > Other plugins. If a drum sits on another key there, right-click its lane >
Note it plays.

**Samples:** drag them where they belong, you see them there before you let go. SNAP puts them on the grid. Where there is no
audio track they get a new one, mono or stereo.

**Track presets:** right-click a track > Track preset > Save this track as a preset: its instrument, effects and
mixer settings (no clips). The same menu loads one as a new track.

**Time machine:** every save keeps the version before (the last 10). FILE > Time machine: pick a time, the song
goes back to it - save to keep it, the newer one stays in the list.

**Swing:** right-click MIDI clips > Swing: the off-beat 16ths or 8ths come later.

**Time signatures.** Click **4/4** in the display on top and pick 3/4, 5/4, 6/8, 7/8, 12/8 or **Another one ...** (the lower number 4, 8 or 16). The whole song counts like that: ruler, grid, metronome (seven clicks a bar in 7/8, the first one louder), count-in, the patterns in BEAT, LIVE, IDEA, F1N1SH and what your plugins are told. A beat stays a quarter note, so the tempo does not change.

**Mixed meter.** Right-click a bar in the ruler (TRACK or BEAT): **Time signature from bar 5 on** changes it up to the next change, **Only bar 5** makes one odd bar and goes on as before. A small orange sign in the ruler shows every change. Your clips stay where they are; the loop and patterns that are still empty keep their number of bars. A drum pattern with steps in it keeps its length: 16 steps that repeat in 7/8 run against the bars, set it to 14 to follow them.

**The transport, at the bottom.** PLAY, STOP, LOOP and REC, the display with position, tempo and CPU, and what belongs to recording. A small arrow beside a button opens a menu about this one button, a right-click on the button opens the same one. The buttons stay where they are, lit when they are on.
- **PLAY** (Space): what it does while the song plays - the same as STOP, back to the start, back to where PLAY began, or pause. And FOLLOW: the picture goes along with the playhead.
- **STOP**: where the playhead goes. Pressed once more it always goes to the very start.
- **REC** (R): how a MIDI recording lands - MERGE, REPLACE, STACKED or ONE TAKE. CAPTURE and R3W1ND are here too, for what you played without REC.
- **PRE**: a count-in before recording, 1 beat to 2 bars. **LOOP** (O). **CLICK** (C): its sound, how loud, only while recording.
- **AUTO Q**: recorded notes land on the grid by themselves, the arrow is the grid. **DUCK**: the music steps back while you talk. **AUTO**: write what you turn as automation. **KEYS** (M): play with the computer keyboard.

**The bar at the top.** At the left FILE, SETUP, PRO, UNDO and REDO. In the middle the tools (keys 1 to 9 and 0), then **SNAP** with its grid, **Q** (the picked clips and their notes go onto the grid, the button beside it says which) and **FOLLOW**, then **IDEA** and **F1N1SH**. At the right the three switches for the panels and the rooms: TRACK, BEAT, LIVE, MIX.

**WARP** (key 0) moves the time inside a recording. Go over a clip: a dotted line shows the hit a click would take. Take it and pull it where it belongs, it lands on the grid (Shift: anywhere). The place stays pinned, and what lies before and behind it gets a little longer or shorter, at the same pitch. Other pins and both ends of the clip stay where they are, so pin what is already right with a click before you pull its neighbour. **Right-click**: every hit onto the grid, this pin out, or as it was recorded. **Double-click** a pin: out with it. The **right edge** with WARP makes the whole clip longer or shorter, notes too. A clip that is warped says WARP in its corner. It does not work on clips that repeat by themselves.

**HAND** (key 9): take the song and move it, up and down too. The middle mouse button does that with every tool.

**COLOUR**: the brush paints clips in the colour beside it. Click the colour to pick another one (or right-click the brush). Clips that are marked get it at once. "The track's own colour" takes the paint off.

**Over the track names: MUTE, SOLO, READ, WRITE, for every track at once.** MUTE is lit while a track is muted: a click and everything is heard again, one more click and the same tracks are muted as before. SOLO does the same. **READ**: the automation moves the knobs. Off, the curves wait and every knob stays where you put it; a song always opens with READ on. **WRITE** is AUTO at the bottom.

**Recording in a LOOP** goes round until you stop it, and all rounds land in the one clip, as long as the loop: kick and snare first, hats on top in the next round, or later with REC again. On a drum track with steps your hits become steps. That is **MERGE**, the usual way; right-click REC for REPLACE, STACKED (every round a take of its own) or ONE TAKE. It records on the track you are on; **R** on tracks picks others.

**Audio in a LOOP** (a microphone, a guitar, a synth on an input): every round is a take. The newest one is heard, the ones before are in the lanes below the clip, ready for comping; with REPLACE and ONE TAKE they go. One UNDO takes the whole recording back. You can press REC while the loop goes round already, it begins where you press it. Everything lands where you played it, D4WN takes the delay of your sound card off. Is a recording still early or late, the same amount every time? Then your sound card tells a wrong delay: SETUP > RECORDING > AUDIO TIMING moves every recording earlier or later.

**Talking over your song** (a video, a stream)? REC's arrow > **VOICE DUCK**: pick your microphone, and the music steps back while you talk, 6 to 24 dB, and comes back when you are done. Its button, DUCK, then stays beside the display: one click off, one click on again, with the same microphone. Lit is on, orange means it hears you, a right-click has the settings. Two ways to have your voice in it:
- **Through D4WN:** + TRACK > your microphone, switch on the speaker in the track's header. EQ, compressor (VOX) and gate work on your voice as on any track, and this track stays up while the others go down. A recorder like OBS then needs only one source: what D4WN plays.
- **Past D4WN:** hear yourself straight from your interface and record the microphone in OBS.

With speakers on instead of headphones the microphone hears the music too: set "How easily it hears you" to less. An export never contains any of it.

**Played without REC?** D4WN hears every note anyway. When you stop, NEXT STEP in the INSPECTOR asks: **KEEP IT**, and it is a clip. The same by hand: REC's arrow > **CAPTURE** (Ctrl+Shift+R). **R3W1ND** there does it for sound: the last 2 minutes of every input become clips.

**One main view.** TRACK is always on top; under it the lower zone has tabs (like Cubase's MixConsole / Editor /
Drum Machine ...), and they go with the selected track: **MIX** (the faders, F3), **NOTES** (the notes of its clip, on a drum track its steps),
**CHORDS** (CHORD MODE, F6), **SOUND** (its synth or drum machine, or the effect you clicked) and **SAMPLES**. **MORE** has the **SAMPLER** (the
selected drum lane: start, end, fades, tune, filter, slicing), **MODS** and **REMOTE** (your controller, its 8 knobs, LEARN). Click a tab: open, click again: closed, double-click:
big. LIVE stays apart, for the stage.

**CONTROL ROOM**, next to INSTRUMENTS: the channel of the selected track, whole, and the MASTER beside it at the very right - in TRACK and BEAT, in the place of the instruments (one of the two is open, never both; the same button again closes it). Pick another track and its channel is there. It is the mixer's own channel: INSERTS, EQ, COMP, SENDS, pan, M, S and the fader do the same in both places. While it is open the MIX tab below leaves out its own MASTER, so more channels fit.

**KEYBOARD**, next to INSTRUMENTS: no MIDI keyboard? Play the selected track with the mouse. Further down on a key is louder, slide from key to key, **right-click** holds a key (once more lets it go), so one mouse can play a chord. **<** and **>** or the wheel: octaves. **A S D F**: the letters of your computer keyboard play too and stand on the keys (M). REC records it like any keyboard, and with CHORD MODE on the low keys play its chords.

**The small synth on a track**, in TRACK and in BEAT: click it and the track's instrument opens below, click it again and what was there before is back. It is lit while the panel is open. While a synth is open below, a click on another track's name brings that track's synth, in BEAT too. In BEAT the little arrow before the name folds the track in or out, Shift+click on it folds every track.

Lower zone: **NOTES** (the note editor, see below), **MIXER**, **MOD**. Right: the plugin shelf - **SYNTH**, **INSTR** (pianos, wind, brass, strings), **DRUM** and **FX** as icons; the search looks through all of them. A new kind of plugin can bring a shelf of its own. **Drag** one into the song: a new track. Onto a track: it takes that synth's place, the notes stay. **Right-click** does the same by name: ADD NEW TRACK, REPLACE and the selected track's name, for an effect ADD TO. A plain click changes nothing. Pick an audio track and the shelf shows FX by itself. **Rest the mouse on an SWTD plugin**, here or in a plugin menu, and a small picture of its panel shows beside it (it comes from the homepage the first time, then it stays on your computer). Right-click a plugin: favourite, add to your own folders (BASS, PADS ...), hide it. Every plugin menu shows your folders first. **One missing? FIND PLUGINS** under the last tile opens the plugin search: SCAN FOR NEW looks for plugins of every maker (D4WN only looks for the SWTD ones by itself, also for those you install while it is open). A plugin that was skipped is named there, with a button to try it again. An SWTD plugin you have as VST3 and as Audio Unit is listed once; those of other makers twice, with AU or VST3 on them.

**NOTES, the note editor** (double-click a MIDI clip) works like the Key Editor in Cubase. Its tools stand at its left on top, with the numbers they have in TRACK:
**1 ARROW**: a click on nothing sets no note. Drag there: a frame selects, shift adds. Drag a note to move it (shift: without the grid, ctrl: one direction only, **alt: a copy**), its ends for the length. **Double-click**: a note, keep holding and drag for its length or, up and down, its velocity. **Alt** makes the arrow a pencil for a moment. **3 SCISSORS** cut on the grid, **4 GLUE** joins a note with the next one on its pitch, **5 ERASER** and **7 MUTE** sweep over notes, **6 ZOOM** clicks in, a frame fills the picture, alt-click out. **8 PENCIL**: click for a note, drag for its length. **9 LINE**: a run of notes, or a ramp in a lane below. Esc: back to the arrow. BEGINNER shows arrow, scissors, eraser and pencil.
**Right-click** opens the toolbox and the menu. **Alt + right-click** deletes a note, held and dragged every note on the way.
**Zoom**: the scroll bars on the right and below (drag their ends to zoom, double-click: everything fits), the small sliders in the corner, G / H and with shift the height, Z: the whole clip, ctrl + wheel and ctrl + shift + wheel. The **ruler** shows the song's bars: click puts the playhead there, drag down or up zooms.
**Lanes under the notes**: the velocity, and with **+ LANE** up to three more: the **automation** of volume, pan and every knob of the track's plugins (the same curve as under the track in TRACK), pitch bend, mod wheel, sustain and all other controllers of the clip. Click a lane's name to change what it shows. A click on the line sets a point, drag points or a frame around several, Del deletes. Pencil or alt draws a curve, LINE a straight ramp, right-click clears it. Drag the upper edge: taller lanes. Every track remembers its lanes.
Keys: Ctrl+A all, up / down transpose (shift: an octave), left / right go from note to note (shift: select on), ctrl + left / right move by a step, Q (or Ctrl+Q, Alt+Q) quantizes.

**CRATE**, at the bottom right beside CONTROL ROOM and INSTRUMENTS: every loop of the song like records in a crate, drums, notes and recordings. Nothing has to be put in. The same loop is there once, **x3** says how often it plays in the song. **Click**: you hear it, with its own synth and in the song's tempo, another click and it is quiet. **Drag** it over the song: you see where it will lie, on another track with a synth too. **Double-click**: give it a name, every copy gets it. **Right-click**: put it at the playhead, show all of them in the song. What you delete in the song stays in the crate (ONLY HERE) and is saved with the song, until you throw it out with a right-click. Change one of two copies and it is a loop of its own.

**QUANTIZE**, at the top of NOTES: the picked notes go onto the grid, or all notes of the clip when none is picked. The button beside it is the grid: 1/4 to 1/32, triplets, or the grid of the song. It is the same one AUTO Q uses for recordings. In TRACK, Q does it to the picked clips.

Key editor: a note is heard when you set, touch or move it, and the piano at the left plays: hold a key, slide to the next. The key of the note under the mouse is lit and shows its name, and every note with room for it carries its name. What you play lights up there too, its key and its row: from the computer keyboard (**KEYS**, its letters stand on the piano keys then), the on-screen KEYBOARD or a MIDI keyboard. **F** folds it to the pitches the clip uses, **I** is step input (play notes in one grid step at a time, right arrow = rest). Key editor extras: the scale lights up, **GHOSTS** in its header (what the other tracks play at the same time, faint, each in its track's colour; only to look at), move into the scale, humanize. Track right-click: duplicate, bounce to audio.

## Automation
**A** on a track header opens its automation lane. While it is on, turn any knob of that track and its lane shows up at once, in TRACK and in BEAT. Or click the name to pick a knob (volume, pan, any plugin knob). Click: a point, drag: move it, right-click: delete it. Shift: without the grid.

Ruler (like Cubase): click puts the playhead there; drag down to zoom in, up to zoom out, left / right to move the song (the bar you grabbed stays under the mouse); the mouse wheel over the ruler moves left / right; **Ctrl+drag** draws a new loop range; right-click inserts or deletes bars and changes the time signature. **The playhead** can be taken: by the small grip in the ruler, in TRACK by its line too. Drag it left or right; held at the edge the song moves along, all the way to 0 (shift: without the grid). While the song plays it jumps when you let go. Pull it down to zoom in on it, push it up to zoom out: it stands still while the song opens around it. **Home**: back to bar 1. **G / H / Z**: zoom out, in, fit.

A machine that moves its own knobs (its sequencer, a new pattern or kit) never touches your automation: your curve wins. AUTO writes only what your hand does, with the mouse, a controller or the phone.

## MOD
Modulators per track, like Bitwig: **LFO**, **STEPS** (draw them), **RANDOM**, **FOLLOW** (the track's loudness),
**KEYS** (the note played). **+ TARGET** picks any knob on the track - synth, effects, EQ, compressor, volume - each
with its own amount (left of the middle: the other way). In the song and in the export.

## NOTE FX
Devices that sit **in front of** the instrument and change the notes before it plays them (other programs call them MIDI effects). In the INSPECTOR above INSTRUMENT: **+ ADD**, or drag one from the shelf under **FX**. They run from top to bottom: ARP into NOTE ECHO is something else than NOTE ECHO into ARP. Drag them to change that, the dot switches one off. They work on every track with an instrument and on hardware tracks, not on BEAT.

| | |
|---|---|
| ARP | Hold a chord, it plays the notes one after another. **RATE**, **GATE** (length), **OCTAVES**, **SWING**, **CHANCE**, **ACCENT**, eight orders. **HOLD** keeps playing after you let go |
| SCALE | Wrong notes go to the nearest right one, or stay silent. **MOVE** shifts everything note by note of the key |
| NOTE ECHO | Every note comes back, quieter each time. **PITCH** lets the repeats climb or fall, in the key |
| HUMANIZE | Notes come a little late, louder or softer, shorter |
| T0X1C | Sixteen steps that climb from the lowest key you hold. **KEY**: the rows are the notes of the key. **CHORD**: the notes of your chord. NOTES, VEL, GATE, CHANCE, RATCHET and ACCUM are drawn into the grid (right-click: back to normal). **VARIATION** changes a few steps every round, **FREE** runs without a key |

| M1CR0 | Other tunings. Pick one of 27 scales (just intonation, maqam, gamelan, 31 notes per octave ...) or load your own **.scl** and **.kbm** files (drop them on the panel). The picture shows what each key plays and how many cents it is off the piano. **ROOT** is the key the scale starts on, **A4** the concert pitch. **MPE SYNTH** plays chords, on every synth that knows MPE. **MONO SYNTH** is for the others: one note at a time, with the same **BEND RANGE** as in the synth. It always sits last, right in front of the instrument, and every track can have its own scale |

**KEY: AUTO** takes the key from your song. Everything random is the same every time you play it, so the export sounds like what you heard.

**TO CLIP** writes what you hear into the clip as normal notes (the selected clip, or all of the track) and switches the NOTE FX off. Undo brings both back. M1CR0 stays on: a clip cannot hold a tuning.

## EXTERNAL SYNTH
A real synth beside the computer is a track like any other: **+ TRACK > External synth**, then its MIDI port. Or take **EXTERNAL SYNTH** from the shelf on the right. You play it, record its notes, edit them, put NOTE FX and CHORD MODE in front of it.

Its panel shows the two cables. A note runs out along the cold one, the sound comes back along the hot one. A cable that hangs down is missing.
- **MIDI PORT**: its own USB port, or the MIDI out of your interface. The same menu sends it the clock.
- **CHANNEL**: the same number as in the synth. **AS IT IS PLAYED** keeps the channels, for an MPE keyboard and an MPE synth.
- **SOUND IN**: the input its audio cable is in. Then it has its channel in the mixer, with EQ, compressor, effects and sends. **NONE**: it only gets notes and is heard outside of D4WN.
- **TIME**: a synth answers a few milliseconds late. **MEASURE** sends six notes, listens and sets it; D4WN makes up for it. Choose a short, hard sound on the synth first. Without a sound input the notes wait by themselves for what D4WN plays.
- **RECORD ITS SOUND**: an export can't hear a synth. This plays the song once and keeps what comes back, dry, on a track of its own with the same mixer settings. The synth is muted then. **LIVE** and **RECORDED** switch between the two. With **LOOP** on it asks: **the loop**, **the whole song**, or **from the playhead until STOP**. The last one is for a synth that plays its own sequencer, and what it does by itself on a track without notes. Record part after part: what lies elsewhere on the track stays, only the part you record again is new. FILE > Export asks you when a synth would be missing, and records all of them in one go.

The same settings are in the INSPECTOR, under IN and OUT.

### RECORD A SYNTH
All of its sounds, so that it can become a plugin. The tile on the start screen makes a song with your synth in it; in a song it is the second page of the panel, **ALL OF IT, FOR A PLUGIN**. The recording is done by **C0PYC4T**, a free plugin from P0RT4L.
- Set **MIDI PORT**, **CHANNEL** and **SOUND IN**, play a few keys on the panel: both cables have to light up.
- **WHICH SYNTH**: often D4WN knows it from the name of its port. Yours is not in the list? GENERIC CC, and teach C0PYC4T its knobs.
- **OPEN C0PYC4T** puts it on a track of its own, set to all that, and gives it the synth's MIDI port. Press CHECK there, then START, and leave the synth alone until it is done. It packs a ZIP.
- **DONE** takes C0PYC4T away, and the synth plays its track again.

## CHORD MODE (F6)
The **CHORDS** tab under the arrangement, next to NOTES.

Eight chords that belong together (a SET: EMOTIONAL, DARK, SYNTHWAVE, HOUSE, TRAP, LO-FI, CINEMATIC, TRANCE, SOUL,
TECHNO) on the white keys under the split (C3). Above the split the melody always fits: **FOLLOW SCALE** or
**FOLLOW CHORD** (only chord tones). CLOSE / WIDE voicing, BASS on or off. Pads can be clicked; right-click changes
a chord. What you record is what you heard, and the chords land in the chord track. **SETS / CODE**: save your set
as a file, copy it as text for Discord - and somewhere there are codes for hidden sets.

## LIVE
The clip launcher. Right-click a **scene**: store its **mix** (faders, pans, sends), its **chord set**, and its
**FLOW** (plays for N bars, then the next / a random / any scene / stop - drawn as arrows).
**SCENE MORPH**: pick A and B, the fader blends their mixes; **GLIDE** lets a scene's mix arrive over bars.
**REC SONG** writes what you play into the arrangement, sections included. **CAPTURE** keeps the last minutes you
played. Right-click a clip: **MUTATE** makes a variation.
**From LIVE into the arrangement**: right-click a clip or a scene > Into the arrangement: it goes to the next bar from the playhead on, behind what is there already. In a scene the short loops go round until the longest one ends. Or drag a clip over TRACK at the top and drop it where you want it. The clip in LIVE stays.

**The STAGE** is under the clips: twelve effects for the whole song. **FIELDS**: press one and move. Left-right and up-down are two
things of the effect, the line at the bottom says which. **PLAY**: it is there as long as you press. **HOLD**: it stays where you let
go. **LOOP**: your movement goes on by itself, in time. A click takes it away. The button beside them says how long it stays: while you
press, until you click, or 1 to 16 bars. **ALL OFF** lets everything go. Right-click a field: its settings, and a pad of your controller for it.

**GRID** has the same effects as rows over the bars. Click or drag to paint, pull the right edge, right-click takes a block away,
a click on a name plays the effect. The field on the right is the hand of the block you chose: drag it, or SHIFT + drag for a second
place, then it moves from A to B. **RUN** switches the grid on, **1 2 3 4** are four of them, 1 to 16 bars long. It is kept in the song and in the export.

**KEYS** opens the KEY EDITOR for the chosen clip, a double-click on a clip does too (on a drum pattern: its steps).

## MIX
Strips like Cubase's MixConsole: the EQ is grabbed on its curve, COMP with characters (GLUE, DRUMS, SYNTH, VOX/GTR),
drag a track's name onto a COMP to duck under it, **PUMP** (the sidechain feel in one click, right-click for rate/shape or all synths at once), REVERB and DELAY sends, **GATE** on voice and guitar tracks.
LOW CUT, GATE, COMP, PUMP and the sends are **lines**: click = on / off, drag left / right = how much, double-click = back, right-click = more (COMP: click its value for the character). Only what is on lights up. **LOW CUT** takes the rumble out (80 Hz; right-click: 40 to 300 Hz). **PRINT**, on tracks that record audio: recordings are always dry. With PRINT on, a new take is also written with GATE, EQ and COMP in it, on a track of its own right below ("VOICE PRINT") where those three are off. The dry take stays on its track, muted, so nothing is lost. Effects are not printed, they play along live. Both buttons are in the inspector too.
The **+** right of the last channel adds one: INSTRUMENT, AUDIO or DRUMS.
**Under every name**: ◂ and ▸ move the channel, the button between them folds it to a thin line (click the line to open it). Drag a channel's right edge to make it wider, double-click the edge for the usual width. FX REVERB and FX DELAY stand left of the MASTER, because all channels share them; right-click the name of one nobody sends to, to remove it.
**PRE** (click the word to open it, on all channels at once) comes before the inserts: GAIN, GATE, LOW, MID, HIGH. **WAVE** shows the sound of each channel rising in its colour: sharp is new, blurred is old. On tall screens it is there by itself; on a laptop click the word, then the EQ and the inserts make room for it. Another click hides it.
**AUTO GAIN** (MORE below the arrangement, or right-click a channel's name) brings every channel to the right level before you mix. Press PLAY and let the loudest part run: each channel is measured in front of its EQ and effects. **NORMAL -18** suits most effects, **HOT -14** drives them harder, **SOFT -23** leaves more room. Click a line to leave that channel out, then **SET LEVELS**. It turns the GAIN in PRE, the faders stay free. Mixed already? **KEEP MY MIX** moves the faders the other way and keeps the balance (it is on by itself once you have moved a fader). A channel with its COMP on is marked: the compressor hears the new level. Ctrl+Z takes all of it back.
**MATCH** (right-click an effect, in the inspector or in MIX): the effect comes out as loud as the sound went in. Louder always seems better at first, with MATCH you compare the sound: switch the effect off and on and only its character changes. Play the song, it listens for 3 seconds and then the level stays, so a compressor keeps its effect. Turn a knob of the effect and it listens again, **listen again** in the same menu does it by hand. The list shows how much it turns down or up (18 dB at most), and an export sounds the same. All effects of a track: Ctrl+K, type MATCH.
**The window.** Where the mixer is empty you look out onto the city. SETUP > LOOK > *City in the mixer* switches it off.
**FOLLOW**, in the corner of the EQ: a middle band goes along with the note that is played. A bass gets the same weight on every note, a voice keeps its body. Click it, then pull the ring up or down. Right-click the EQ to choose which of the two middle bands follows, and what: the note or its 2nd to 6th harmonic (the 2nd or 3rd brings a bass out on small speakers). It listens to the track, one note at a time. On chords and drums it waits: the ring is empty and the band is out.
Right-click a track name: **VCA** faders. The big **OPEN MASTERING** button on the master opens the mastering page (in the big MIX, F3).

**The MIX room.** The **MIX** tab under the arrangement is the quick mixer. **MIX** at the top opens a room of its own for
when the song is arranged and only mixing and mastering are left. The song's parts (INTRO, VERSE, DROP ...) sit above
the mixer: click one to jump there.

In **PRO**:

| Area | What it does |
|---|---|
| Left: the channel | The selected channel big: EQ, compressor, sends, inserts (click a name in the mixer) |
| LISTEN TO | **MIX** or **REFERENCE**: a song you like, at the same loudness as yours (right-click: another song) |
| MIX VERSION | **A** and **B**: two whole versions of the mix (faders, pan, mute/solo, sends, effects on/off, EQ, compressor). **COPY TO OTHER** copies the one you hear |
| SPEAKERS | **MAIN**, **ALT**, **PHONES**, each on its own output of your interface, with its own level (right-click) |
| CHECK | **MONO**, **DIM** (-20 dB), **L <> R** swapped, **PHASE R** (right side upside down: what cancels in mono) |
| Meters | Loudness in LUFS (momentary, short-term, integrated; starts again when you play from the start or press RESET), true peak, correlation |
| SCOPE / SPECTRUM | SCOPE: left against right as a glowing line. Straight up = mono, a cloud = wide, leaning = lopsided, lying sideways = cancels in mono. SPECTRUM: where the energy sits |
| V0LN4 | The SWTD visual on the master, in its own window (projector, livestream). Free in P0RT4L |

Nothing of the control room ends up in an export: a bounce is always the plain mix.

In **BEGINNER** the room is simple: big faders, and four steps - where people will hear the song (Spotify, YouTube,
club), a traffic light for the loudness (too quiet, good, too loud), **MONO CHECK** and **MY FAVOURITE SONG** to
compare, then **MASTER IT**.

**Effects by hand**: drag one from FX on the right onto the INSPECTOR, whatever tab is open. The light shows
where it lands: between two effects or at the end, never in front of the instrument. A mixer channel or a group takes it too.

## PHONE LINK
Your phone as a part of D4WN. Click **PHONE** at the bottom right and scan the code with the phone's camera. No app, no cable: the phone and the computer only have to be in the same Wi-Fi. If Windows or your Mac asks, allow it for private networks. Close the card, the line stays open.
- **MIX**: a fader with its meter for every track, **M** and **S**, the MASTER. Several fingers at once. Tap a fader twice: 0 dB. Tap a name: that track is picked, in D4WN too.
- **LIVE**: tap a clip or a scene to start it, an empty field stops its track. Below them the effects of the STAGE: hold one and move your finger, it is there as long as you touch it.
- **SOUND**: the knobs of the picked track's synth, the ones that matter first, **<** and **>** for the rest. Under them pads that stay in your scale (tap the key or the scale to change it), or a **PIANO**. On a drum track the pads are its drums. What you play is recorded like any keyboard.
- **REC**: the big button for beside the microphone, with the level that comes in, COUNT-IN, CLICK, LOOP and UNDO. **ONCE MORE** throws the take away and records again from where it began. Did you change something else since, it leaves the take alone. And SAY IT: type or dictate "bass 3 dB down", it tells you what it would do, DO IT does it.
- **SHOW**: for a phone on a stand. Your song as a skyline at dusk, as bars or as a wave, with bar, tempo, the part you are in, the chord, and what comes next. Tap for another picture.

On a phone's home screen it stays like an app (Share or menu > Add to Home Screen). Up to eight phones or tablets at once. If a phone drops out, whatever it held is let go.

**Who gets in**: only a phone that scanned your code, and only from your own network. Nothing goes over the internet. **NEW CODE** puts every phone out, **OFF** closes the line. **OTHER NETWORK** is there when your computer is in several networks: try it if the phone does not find D4WN. Guest Wi-Fi often keeps devices apart, use the normal one.

## STIMMBRUCH

The voice tuner that is built in: FX on the right, on an audio track or a clip. **RETUNE**: how fast a note is pulled right (soft keeps slides, HARD is at once), **VIBRATO** how much of the singer's vibrato stays: 0 % holds the note still, 100 % is as sung, 200 % twice as wide. **AMOUNT** how far it is tuned, **THROAT** the size of the singer, **LEAD** your own level.

**KEY**: AUTO hears the whole song before you play it: the chord lane, the notes of your synths, and the loops and recordings (not the drums, not the voices). When the song changes its key, STIMMBRUCH changes with it on that beat, in the export too. You load nothing and connect nothing. If the song says nothing yet, the voice itself is the hint. **HEARS**, below AUTO, narrows it down to one track: your synth, the bass, or a guide track (that one may be muted). The panel then says where the key is from. Wrong, or you want it otherwise: pick the key by hand. MAJOR, MINOR, EVERY NOTE, and more scales in the menu beside them, the oriental ones with their quarter tones too.

**HARMONY**: four voices, each counted in the key (click one or turn the wheel), NONE / DUO / TRIO / FULL set them for you, **FOLLOW CHORDS** puts them on the chord that is playing.

**BEND** is circuit bending for the voice. A little: now and then a note leaps or hangs. All the way up: it stutters, jumps and drags like a broken speech chip. It keeps to the sixteenths of your song, every leap lands on a note of the key, and the same place sounds the same each time, in the export too. OFF is off.

**STUDIO** looks ahead and tunes best; the delay is always made good. **LIVE** is under a millisecond late, for singing along. A track you hear yourself on (its speaker, or R) is LIVE by itself, an export is always STUDIO unless you pick LIVE. One voice at a time, as dry as you can record it.

## MASTERING
EQ, 3-band DYNAMICS, GLUE, EXCITER, WIDTH (bass stays mono), MAXIMIZER. Each is a machine behind glass that shows what it does right now: **EQ** the spectrum as a night horizon, the bright line above it is the curve. **DYNAMICS** three tubes: the higher the plasma, the louder the band; the piston pushes down as far as the band is held back. **GLUE** an eye that closes as it grips, the ring counts the dB. **EXCITER** more sparks, more sparkle. **WIDTH** the wider the cloud, the wider the song; the line in the middle is the bass. **MAXIMIZER** the song between two plates: where they glow, the limiter works. **BEFORE | AFTER** below them (on screens with the room for it): the song starts at the blade in the middle and runs out to both sides, your mix to the left, the same moment mastered to the right. *Punch* is the distance between peak and level: the smaller, the more squashed. 

**LISTEN AND MASTER**: play the loudest, fullest part. D4WN listens for 15 seconds (a shorter loop is fine too), finds out what it is - only drums, only a bass, a voice alone, one instrument alone, chords, drums and bass, or a whole song - and thinks for a few seconds: it tries several masters, holds each against your mix at the same loudness and keeps the one that is left with the bass and the punch of your mix. Sometimes that is your sound as it is, only at the right level. The report tells you what it found and what bass and punch are like afterwards. **HEARD** names what it took your music for: click it if that is wrong. **Ctrl+Z** takes the master back.
Targets **-14 / -10 / -8 LUFS**: it goes there as long as the music stands it. *LOUDER WOULD HURT IT* means it stopped before. A louder master starts with a mix that has fewer peaks. The CHARACTER buttons are a taste on top: after listening they think again with the same 15 seconds.
Songs you mastered before version 9.7 sound as they did, until you click LISTEN AND MASTER or a CHARACTER.

**REFERENCE**: load a song you like and switch A/B at the same
loudness. **PHONE**: hear the mix on your phone (STR34M1X).

## To another computer
A song keeps the sound of every plugin, also when you never saved it as a preset. Recordings and samples are files of their own, so send a pack: **FILE > Pack song for another computer** makes one file (.d4wnpack) with the song, its recordings and samples and, if you want, the presets you saved in its SWTD plugins. On the other computer: **FILE > Open**. It unpacks into a folder in your songs folder and never overwrites a preset you have. The plugins themselves have to be installed there, P0RT4L does that. Windows, Mac and Linux, VST3 and AU: it does not matter which.

## Export
FILE > Export song: a mastered WAV. Export stems: one WAV per track (32-bit float, nothing clips).

## Ear protection
Whatever happens, D4WN never plays louder than -3 dBFS, and broken numbers become silence. Exports go up to -1 dBFS.

## SETUP
The SETUP button opens a window with seven places, in BEGINNER and PRO. Every setting counts at once; the few that need a restart say so.
- **AUDIO**: sound card, input, sample rate, buffer. What STOP does with the playhead. It crackles: SAFE AUDIO. A note hangs: PANIC. ALL CHANNELS picks single ins, outs and MIDI inputs.
- **RECORDING**: your notes land late or early? EARLIER / LATER moves them. Learn and forget controller knobs.
- **PLUGINS**: find, hide, remove them; inside D4WN or in windows of their own.
- **CONTROLLERS**: which keyboards were found, teach their knobs and buttons, the MIDI inputs with a switch each, the MIDI monitor.
- **SONGS**: the folder new songs go to.
- **LOOK**: the size of everything, GRAPHITE, CALM LIGHTS, LIGHT GRAPHICS. TIPS AT THE MOUSE: what a button does pops up beside the mouse instead of in the line at the bottom.
- **HOLOGRAM**: show her, let her dance, let her talk, take the tour again.

The search on top finds every setting (Ctrl+F). Up / Down changes the place, Esc or a click beside the window closes it, Space still plays.

## Bugs and ideas
**BUG ?** at the bottom right sends a report straight into the Discord forum - no login.

## Old computer, many synths

- **LIGHT GRAPHICS** (SETUP): when your synths need the processor, D4WN stops the show by itself. The hologram stands still, the neon rests, the song scrolls with half the pictures. ALWAYS is right for an old laptop, NEVER keeps the show.
- **CALM LIGHTS** (SETUP > LOOK): softer, dimmer lights with less blue, no flicker and no pulsing - for long nights. Works with GRAPHITE too. After a restart; your songs keep their own colours.
- SETUP > LOOK > Draw with the graphics card (Mac, Linux) should be on. Without it the processor draws every picture.
- A bigger buffer in the audio settings gives the synths more time.

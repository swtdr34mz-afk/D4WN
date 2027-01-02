# Changes

## Unreleased

## 17.9
- PHONE LINK: knobs, faders and effects glide to where your finger is. Over a busy Wi-Fi the values arrive in big steps, and a plugin that does not smooth them itself could scratch
- Fixed: the FILTER of LIVE clicked when you pulled it over the middle, from low-pass to high-pass, with the mouse too
- The first knob on the phone and on your controller is the filter's cutoff now, also on synths whose oscillators have a frequency of their own (REEVES, KONSEQUENT 73, OBERBÜRGERMEISTER). Before it could be the pitch of an oscillator

## 17.8
- Fixed: a plugin's own window closed or went behind D4WN when you clicked on a track. It stays open and in front now, until you close it. OWN WINDOW, where a panel has no room, opens the same window as FLOAT: it remembers its place, and DOCK BACK brings it in again
- FLOAT and OWN WINDOW: SOUND stays open below, it does not jump to NOTES any more. Click through the tracks and each one shows its sound there. Close a plugin's window and it is back in D4WN at once
- BEAT: every drum's row can be hidden. Right-click its name > Hide this drum, or Drums shown for the whole list: a click shows or hides one. What is in a hidden row still plays. Before, a drum you had put there by mistake stayed

## 17.7
- PHONE LINK: your phone is part of D4WN now. Click PHONE at the bottom right, scan the code, done: no app, no cable, only the same Wi-Fi. It has five pages:
  - MIX: every fader with its meter, MUTE and SOLO, the MASTER. Use all your fingers at once
  - LIVE: start clips and scenes, and play the effects (filter, stutter, tape stop ...) with a finger that moves
  - SOUND: the knobs of the synth you are on, and pads or a piano to play it. On a drum track the pads are its drums. The pads stay in your scale
  - REC: a big record button to keep beside the microphone, with count-in, click, UNDO and ONCE MORE (throws the last take away and records again). You can also type or dictate what you want: "bass 3 dB down"
  - SHOW: put the phone on a stand and your song is a skyline at dusk that moves with the music, or bars, or a wave. With bar, part and chord, and what comes next
- PHONE LINK is off until you click it, stays in your own network and lets in only phones that scanned your code. Up to eight at once
- D4WN looks different: tidy, and lit like a city at night. Buttons that belong together share one dark field and have no frames. Only what is switched on glows, like a neon tube, and every function has its own colour
- The transport is at the bottom now, as in Cubase: PLAY, STOP, LOOP, REC, the display with position, tempo and CPU, then PRE, CLICK, AUTO Q, AUTO, DUCK and KEYS. They stay where they are, on or off. The small arrow beside a button opens a menu about this one button: what PLAY does while the song plays, where the playhead goes after STOP, how a recording lands, how long the count-in is ...
- The tools are in the bar at the top, in the middle, with SNAP, Q and FOLLOW. The song has one row less above it. FILE, SETUP and PRO are at the left, the rooms at the right
- WARP, a new tool at the top (key 0): a hit in a recording came too late? Take it and pull it where it belongs, the sound around it gives way and the pitch stays. Right-click a clip with it: every hit goes onto the grid at once. Double-click a pin and it is out again
- HAND (key 9): take the song and move it. The middle mouse button does the same with every tool, in BEAT too
- COLOUR: pick a colour in the bar, then click clips or sweep over them. Clips that are marked get a colour at once. 18 colours
- MUTE, SOLO, READ and WRITE for all tracks at once, over the track names. MUTE and SOLO are lit while a track is muted or on solo: one click and everything is heard, one more and it is as before. READ off: the automation waits and your knobs stay where you put them
- Recording audio is new inside. Recordings land where you played them, to the sample: in a loop, with a count-in, punched in while the song plays. Before, a recording in a loop could be late, doubled, in pieces or empty
- Recording audio in a LOOP: every round is kept and the newest one is heard, the older ones are in the lanes below the clip. One UNDO takes the whole recording back. Loops down to half a second work
- SETUP > RECORDING has AUDIO TIMING: some sound cards tell a wrong delay, then recordings are always late or early by the same amount. Move them, 2 ms a click
- EXTERNAL SYNTH, RECORD ITS SOUND: with LOOP on it asks what you want: the loop, the whole song, or from the playhead until you press STOP. The last one is for synths with a sequencer of their own. What you recorded elsewhere on the track stays, no more dragging clips into new tracks
- Fixed: a recording was lost when a MIDI device was plugged in or woke up in the middle of it
- Fixed: exports began 2 ms late, and recordings lay 2 ms beside the song, when the limiter of the MASTER was off
- Fixed: the mouse wheel did not scroll the pages of SETUP, only with the mouse on a button
- Stretched recordings (Alt + the right edge of a clip) sound better: D4WN has its own time stretch now. Every hit lands exactly where it belongs, before it could be up to 40 ms early or get lost
- Fixed: the colours in a clip's right-click menu did nothing
- Fixed: a trimmed recording showed and played a bit of what was cut off when it was stretched
- Fixed: an export right after stretching a clip could still have the old sound in it
- CRATE: every loop of your song in one place, like records in a crate. It is at the right, beside INSTRUMENTS and CONTROL ROOM. You see the notes of each loop, its name and how often it plays in the song. Click to hear it, drag it into the song, double-click to name it ("Verse Bass", "Hook Drums"), and every copy gets the name. What you delete in the song stays in the crate
- QUANTIZE has a button in NOTES, with the grid beside it. It takes the notes you picked, or all of them when none is picked. Q, Ctrl+Q and Alt+Q all do it. In TRACK the picked clips jump onto the grid, chopped audio too. Triplets are new: 1/8T and 1/16T
- AUTO Q puts recordings on 1/16 unless you choose another grid. Before, it took the grid of the song, and in a new song that is 1/4
- Dawn hears everything now. She dances to whatever comes out of D4WN, also when you press PLAY in a plugin like DICHT while the song stands still, or when you play yourself. She finds the tempo and the beat on her own
- Fixed: UNDO could get stuck when the MIX room had been opened just before

## 17.6
- K1T has a MASTER now: all lanes together through a filter and a compressor, at the bottom right of its panel. FILTER is one knob, the middle is off, to the left the highs go, to the right the lows. COMP holds the kit together, PUNCH says how much of each hit gets through first, MIX puts the dry kit beside it
- K1T: MASTER belongs to the kit. It is saved with it, goes along when you share a kit (.k1t), can be automated, and a right-click teaches a knob to your controller. Songs and kits from before sound exactly the same

## 17.5
- Fixed: hardware on D4WN's MIDI clock fell behind when you picked another track while the song played, and only STOP and PLAY brought it back. The clock lost ticks each time something in the song was rebuilt: another track, a new effect, a send. Now it goes on without a gap
- + TRACK > AUDIO INPUT (it was called MIC / GUITAR): MONO and STEREO are two pages now. Before, the stereo pairs stood behind all the single inputs, and on a big interface some or all of them were missing
- Fixed: after changing to another audio interface the inputs and outputs of the one before stayed in the lists, some of them twice

## 17.4
- BEAT: a track folds in and out with the little arrow before its name only. A click on the name selects the track and brings its synth, nothing jumps any more. Shift+click on the arrow folds every track

## 17.3
- Mac: DICHT, HEXER and PILSNER-23 stand under DRUM as Audio Units too, not under SYNTH <!-- no-announce -->

## 17.2
- Mac: 4AM, K1T, EXTERNAL SYNTH, STIMMBRUCH and the note and body effects are sharp on Retina screens now. Their panels were drawn in half the resolution, all text looked blurry. The same on Windows with a scaled screen (125 %, 150 % ...)
- Mac: D4WN keeps its own inner functions to itself now. Plugins of other makers that are built with the same toolkit could run D4WN's version instead of their own and take D4WN down with them

## 17.1
- Ctrl+K understands how people talk, in English and German: "the vocal sounds dull" opens ASSIST for it, "I can't hear the singer over the guitar", "the bass and the kick are fighting", "hats zu laut", "make the snare half as loud", "snare wieder mittig". It still shows what will happen before you press Enter, and it says which word it does not know
- Ctrl+K: several commands in one sentence, also without a second verb: "bass louder and pad quieter". "It" and "them" mean the tracks you just named: "mute the bass and pan it left"
- Ctrl+K fixed: "pan guitar hard left" goes all the way, "half the tempo" works, "turn the bass down to -12 db" sets -12 dB, and words like left or right inside a track's name are no command
- IDEA: say what you do not want: "no drums", "ohne Bass und Drums". "Double the tempo of 87" is 174 now. A place or a scene is enough for the genre: "bassline from a Berlin basement", "beats to study to". And it knows many more words, with their endings: trauriger, Klavierakkorde, a-Moll, 8-bar

## 17.0
- BEAT: with a synth open below, a click on a track's name brings that track's synth, as in TRACK. A click on one of the drums brings the drum machine. The next click on the same name folds the track, as before
- MIX: the word WAVE is there on laptop screens too, and a click on it shows the wave of every channel. The EQ and the inserts make room for it. Up to now it came only on tall screens, and a click on the word could do nothing at all
- Mac: my plugins are listed once now, also after you scanned the Audio Units. D4WN takes the VST3, or the Audio Unit if that is the only one you have. Songs open as they are. Plugins of other makers that are there in both formats say AU or VST3
- Take back what you taught your controller: SETUP > CONTROLLERS > Forget what you taught, or MORE > REMOTE > FORGET. One by one: a knob of this track, the controller's own knobs, PLAY, STOP, REC, LOOP, the mixer's faders
- Mac: the small pictures of other makers' plugins come for panels that draw on the graphics card too, and for Audio Units. Open the plugin once, next time you see it in the list

## 16.9
- Fixed: D4WN could crash as soon as 4AM played a sound with the WAVE engine, like Glass Cathedral, Concrete or Bubblegum Error. New in 16.8, please update

## 16.8
- 4AM, D4WN's own synth, has a new sound engine: a supersaw note is wide by itself (its seven saws from left to right) while the lows stay in the middle, drive and clipper stay clean in the high notes, 12 voices instead of 8
- 4AM: six big MACROS at the front, TONE, MOTION, SPACE, DIRT and the new PUNCH and BREAK. Each has a moving picture inside that follows the knob, your notes and the beat, and each sound decides what its macros do
- 4AM: right-click a macro or any other knob, turn a knob on your controller, done. Once taught, it works on every 4AM in every song. Double-click brings a knob back
- 4AM: new inside: an FM engine, eight banks of waves, UNISON, SUB, NOISE, two LFOs in time with the song, and a finish with BODY, AIR, GLUE and a limiter. All knobs are on the second page, SOUND. The factory sounds are remade for it, and there is a new one, Glass Rain
- Songs and presets made with the 4AM you know sound exactly as before. NEW SOUND at the top of its panel changes one over, undo brings it back
- Fixed: with SPREAD at full some single notes of 4AM played on one side only

## 16.7
- BEAT with another drum plugin: NOTES in the drum rack moves the notes of all drums at once. The arrows go up or down an octave (C1 to C3 in two clicks), the mouse wheel a semitone, a click opens more: the first drum on any C, one key after the other, or back to the usual notes
- D4WN remembers these notes for each drum plugin, single lanes you set by hand too. A new BEAT track with the same plugin starts with them, in every song
- Fixed: with 128 steps the button of the last page (113-128) was hidden under RACKS on smaller screens. The buttons move closer together now when there is little room

## 16.6
- STIMMBRUCH has a new knob, BEND: circuit bending for your voice. A little of it and now and then a note leaps or hangs, all the way up it stutters, jumps and drags like a broken speech chip. It goes in time with your song and every leap lands on a note of its key. The same place always sounds the same, in the export too. It starts at OFF, so your songs sound as before

## 16.5
- NOTES shows what you play: the keys at the left and their rows light up while you hold them, from the computer keyboard (KEYS), the on-screen KEYBOARD or any MIDI keyboard. With CHORD MODE you see the notes of the chord. Played above or below what you see: a small mark with the note's name at that edge
- NOTES: with KEYS on, the letters of your computer keyboard stand on the piano keys, and move along with Z / X

## 16.4
- Tips at the mouse: switch it on in SETUP > LOOK and what a button does pops up in a small balloon beside the mouse, instead of the line at the bottom

## 16.3
- Fixed: in the K1T drum synth the LFO always began again with every hit, even with RETRIG off. It runs on between the hits now, as on the hardware, so every hit catches it somewhere else. RETRIG on starts it anew, as before
- Fixed: LFO SYNC in the K1T drum synth follows the tempo of your song. It was stuck at 120 BPM

## 16.2
- MERGE: select two or more clips on a track and a MERGE button appears above the song. One click (or Ctrl+J, or right-click) makes them one clip, audio clips too now. Fades, gain and clip effects go in, gaps stay silent, and it sounds exactly as before. The track's plugins and fader stay adjustable, and undo brings the clips back
- The GLUE tool joins any two audio clips now, not only the two halves of a cut

## 16.1
- The mixer on any controller with faders: SETUP > CONTROLLERS, click FADERS and move them once from left to right. Pans, mutes, solos, REC, the MASTER and BANK buttons for more channels too, or right-click a fader in MIX for that channel alone. It is kept for every song, a small number shows which fader moves which channel, and nothing jumps: a fader waits until it meets the channel. The nanoKONTROL2 works at once
- LIVE: right-click a clip or a scene to put it into the arrangement, from the playhead on, behind what is there already

## 16.0
- NOTES works like the Key Editor in Cubase now. A click on nothing sets no note any more: the arrow selects, moves and drags lengths, a frame picks several notes, a double-click sets one. Tools of its own, on the keys 1 and 3 to 9: arrow, scissors, glue, eraser, zoom, mute, pencil and line. Alt makes the arrow a pencil, alt and drag copies
- NOTES: right-click opens the toolbox and the menu. Deleting is alt + right-click now, held and dragged every note on the way
- NOTES zooms in height too: scroll bars on the right and below, small zoom sliders in the corner, ctrl + shift + mouse wheel, shift + G / H. And a ruler with the song's bars: click it and the playhead goes there
- Automation under the notes: + LANE shows volume, pan or any knob of the track's plugins, the same curve as in TRACK, and pitch bend, mod wheel, sustain and every other controller. Up to four lanes, draw with the pencil or pull a straight ramp with the line
- Fixed: in NOTES, the bars and the playhead were wrong for a clip whose left end had been cut off

## 15.9
- Fixed: changing between two tracks with the plugins open made the panels flicker, and it could take many clicks until one stood still. Panels stay ready now and are swapped at once
- Fixed: after a click on a track's name with its plugin open, Space did nothing. It plays now, wherever you clicked
- FLOAT: the plugin's window goes anywhere, onto your second screen too. Drag it by its title, size it at its corner, and it opens there again next time
- A plugin below can stand LEFT or RIGHT now, not only in the MIDDLE: press the button beside FLOAT. The song goes on beside it down to the tabs, to see and to work in, made for smaller screens. Pull it up and it gets wider; when only a strip is left, it takes the whole width
- IDEA with LOOP on lands on the first beat of the loop, wherever the playhead is. If your track has something there already, behind its last clip. All parts begin together

## 15.8
- New program icon: the D and the neon 4 of the start screen

## 15.7
- The area at the bottom stays as tall as you pull it. Before, a panel pulled up high got smaller again when you clicked another track
- IDEA has a line to type in again: "punk drums and bass, 8 bars", "sad grunge chords in e minor", "metal drums 160 bpm", in English or German. The tags light up while you type, and what it does not know it says
- IDEA plays guitar music: Rock, Hard Rock, Indie Rock, Punk, Grunge, Metal, Metalcore and Stoner Rock, with power chords, palm mutes, gallops, breakdowns and real drum beats. If you have LUFTGITARRE, BRUMMBÄR and BADUMTSSS, it plays them
- IDEA looks at the track you are on: a bass gets a bass line, drums get a beat, a guitar chords, a flute a melody, written right onto that track for its own instrument. More parts get tracks of their own

## 15.6
- Fixed: recorded MIDI notes landed late. With a count-in at the start of the song it was a whole 16th (audio too), everywhere else your sound card's delay, enough for AUTO Q to pull them onto the next 16th. They lie where you played them now. If you had moved them by hand in SETUP, set that back to 0
- Fixed: a short hit right on the first beat could get lost when a recording began. Now it is always there
- Recording in a LOOP: play as many rounds as you like, everything goes into the one clip, as long as the loop. Kick and snare first, hats in the next round, or stop, press REC again later and play on top: no second clip, nothing replaced. On a drum track with steps your hits become steps. (REPLACE and STACKED are still there: right-click REC)
- Fixed: REC could write into the track you had recorded before. It is always the track you are on now, except you picked others with R
- Drag clips from one track to another, drum tracks too, one or several at once. A drum pattern dropped on another track becomes notes
- Click a clip and NOTES shows that clip: the notes of a MIDI clip, the steps of a pattern. A double-click opens it. Right-click a pattern > Steps into notes, for the key editor

## 15.5
- Play several synths at once from one keyboard: right-click a track > Layer with track. It was there before, but hidden behind "Keyboard, notes from" <!-- no-announce -->

## 15.4
- Fixed on the Mac: the Bluetooth MIDI button in SETUP closed D4WN. Now macOS asks once if D4WN may use Bluetooth, and the list opens

## 15.3
- See any plugin before you load it: rest the mouse on a plugin of another maker, in the INSTRUMENTS list or in a plugin menu, and a picture of its panel opens beside it, as you know it from mine. D4WN takes the picture by itself the first time you open the plugin, the icons stay as they are. You don't like the picture? Right-click the plugin > Take a new picture of it. The pictures stay on your computer

## 15.2
- DUCK stays in the top bar once you have used it. One click off, one click on again, with the same microphone and everything as you left it. You don't want it there? Right-click it <!-- no-announce -->
- Your own templates: FILE > Save as template keeps your song as the start of the next ones, with its tracks, synths, effects, sends, mixer and mastering. ONLY THE TRACKS leaves out what you played, THE CLIPS TOO keeps everything. On the start screen they wait under MINE: one click is a new song, the template stays as it is. Samples are kept inside it, so it still works when the old song is gone

## 15.1
- Hold the playhead and pull the mouse down: TRACK and BEAT zoom in right there, softly, and the playhead stands still. Push it up to zoom out. Sideways moves it, as before, also in the same hold <!-- no-announce -->
- Zooming and scrolling in TRACK are much smoother in big songs: a picture of 18 tracks with 384 clips took 33 ms, now 5 <!-- no-announce -->

## 15.0
- VOICE DUCK: talk over your song, for a video or a stream, and the music steps back while you do. It is in the menu of the small arrow beside REC: pick your microphone and how far down. Your voice can run through a track of its own in D4WN, with EQ, compressor and gate, and stays up while everything else goes down. D4WN is as quick as your sound card here, so your headphones and OBS get the same thing. Exports are never touched

## 14.9
- Take the playhead with the mouse and drag it, by the small grip in the ruler or by its line in TRACK. Hold it at the edge and the song moves along, all the way back to 0. In BEAT by the grip <!-- no-announce -->

## 14.8
- Time signatures: 3/4, 5/4, 6/8, 7/8, 12/8 or your own. Click 4/4 in the display on top and pick one. Grid, metronome, count-in, BEAT, LIVE, IDEA and your plugins all count along
- Mixed meter: right-click a bar in the ruler and change the time signature from there on, or for that one bar only. Your clips stay where they are
- A page of steps is one bar now: 14 steps in 7/8, 12 in 3/4, 16 in 4/4 as before

## 14.7
- A crash report now holds more of what happened, so I can find the cause faster <!-- no-announce -->

## 14.6
- No more crackle when you change something while the song plays: put an effect in or take one out, open the first send to REVERB or DELAY, delete a track, use an effect that looks ahead (a limiter for example). D4WN now fades over the moment for a few milliseconds instead of cutting through the wave
- No more dropout from a short moment of high load: a whole block of sound was silenced, although the sound card had enough in store
- Smoother: a new drum track is there at once, and TRACK has less to draw while the song plays <!-- no-announce -->

## 14.5
- Plugins of other makers with a panel of a fixed size are only made smaller by whole pixels now. At an odd size Addictive Drums 2 stumbled over half a pixel and took D4WN down with it, this should be over. If no such size fits, the panel at the bottom opens taller, or OWN WINDOW is offered <!-- no-announce -->

## 14.4
- CONTROL ROOM, a button at the bottom next to INSTRUMENTS: the channel of the track you picked, with everything on it (inserts, EQ, compressor, sends, fader), and the MASTER at the very right, always in view in TRACK and BEAT. It stands in the place of the INSTRUMENTS, so the song keeps its room: one click switches between the two, the same button again closes it <!-- no-announce -->
- OPEN MASTERING stands where you mix: in the big MIX. The MIX tab under the song leaves it out, and its MASTER too while the CONTROL ROOM shows it, so more channels fit <!-- no-announce -->
- MONITOR is the new name of the right side of the big MIX (speakers, mono check, mix versions A and B, loudness), so there is only one CONTROL ROOM <!-- no-announce -->
- Fixed: PRE and WAVE in the mixer opened only after the window had changed its size <!-- no-announce -->

## 14.3
- Key editor: you see which note it is now. The key of the note under the mouse lights up with its name (F#2), and every note with room for it carries its name

## 14.2
- Key editor: hold a key on the piano at the left and you hear it, slide from one to the next. A note is heard wherever you touch it, at its ends too, and also while the song plays (before: only in its middle, and only with the song stopped)
- A crash on Windows leaves a note one can work with now (which plugin was being loaded or opened, what went wrong where), and a crash.dmp in Documents/D4WN that stays on your computer <!-- no-announce -->

## 14.1
- No more crackle when you pick another track, open an instrument from its track or put in or take out an effect while the song plays: with an instrument in the song that comes a few milliseconds late (many do), the other tracks lost a moment of sound every time

## 14.0
- A small synth on every track with an instrument, in TRACK and BEAT: one click opens its panel below, once more closes it and brings back what was there <!-- no-announce -->
- KEYBOARD, a button at the bottom next to INSTRUMENTS: a piano you play with the mouse, for everyone without a MIDI keyboard. It plays the selected track, REC records it. Further down on a key is louder, right-click holds a key for chords. A S D F there lets your computer keyboard play too <!-- no-announce -->
- CHORDS has its own tab below, next to NOTES, no longer under MORE. F6 as before <!-- no-announce -->

## 13.9
- GHOSTS, a button in the key editor next to STEP: what the other tracks play at the same time, faint behind your notes, now in each track's colour. It was hidden in the Ctrl + right-click menu before <!-- no-announce -->

## 13.8
- Fixed: a new instrument found with SCAN FOR NEW stood under SYNTH until D4WN was started again. It goes to INSTR at once now <!-- no-announce -->

## 13.7
- Three switches left of TRACK open and close what is around your song: the INSPECTOR on the left, the panel at the bottom (it comes back with the tab you had), the INSTRUMENTS on the right. D4WN remembers left and right <!-- no-announce -->
- Closing the INSPECTOR just closes it. Dawn no longer takes D4WN with her <!-- no-announce -->

## 13.6
- STIMMBRUCH: HEARS, below AUTO, picks whose key it takes: the whole song as before, or one track, like your synth or a guide track (that one may be muted) <!-- no-announce -->

## 13.5
- PRO is a button in the top bar again, between MIX and FILE, in pink: lit = everything is there, dark = BEGINNER <!-- no-announce -->
- OPEN MASTERING is a window now, on the MASTER in BEGINNER and in PRO: behind the glass your song runs in light, before in orange, mastered in blue. It moves with the music, and the blade follows your mouse <!-- no-announce -->

## 13.4
- MATCH, with a right-click on any effect: it comes out as loud as the sound went in, so you hear if it is better and not just louder. It listens for 3 seconds, then the level stays. Turn a knob and it listens again <!-- no-announce -->
- MATCH for all effects of a track at once: Ctrl+K, type MATCH <!-- no-announce -->

## 13.3
- STIMMBRUCH says why STUDIO does not light up: while you hear yourself (the track's speaker or R is on) it is LIVE by itself. Switch them off and it is STUDIO again. Exports are STUDIO, unless you picked LIVE yourself <!-- no-announce -->

## 13.2
- AUTO GAIN: play the loudest part of your song and every channel gets the right level before its EQ and effects. You see what it measures and what it would do, nothing changes before SET LEVELS. In MORE, with a right-click on a channel's name in MIX, or Ctrl+K <!-- no-announce -->
- AUTO GAIN on a finished mix: KEEP MY MIX moves the faders the other way, so the balance stays <!-- no-announce -->
- Fixed: PRE on an external synth's track came before its sound and did nothing <!-- no-announce -->
- Fixed: a mix version (A / B) from before PRE was used kept the PRE of the other one <!-- no-announce -->

## 13.1
- Tidied up: 34 buttons that are always there instead of 46, and they are bigger. Nothing is gone. What belongs to recording is behind the small arrow beside REC (count-in, AUTO Q, KEYS, AUTO, how a take lands, CAPTURE, R3W1ND). Whatever is on stands lit beside the display <!-- no-announce -->
- Played something good without REC? She asks you: KEEP IT <!-- no-announce -->
- Four tabs below instead of eight, and they go with the selected track: MIX, NOTES (on a drum track the steps), SOUND, SAMPLES. MORE has CHORDS, the SAMPLER, MODS and REMOTE <!-- no-announce -->
- BEGINNER is really small now: 25 buttons. Switch in FILE or SETUP > LOOK <!-- no-announce -->
- FULL is Shift+F, Q and COLOUR are in the right-click menu of a clip, the bug button is at the bottom right <!-- no-announce -->
- Fixed: D4WN could hang or crash when the song was started or stopped while the MASTERING was on <!-- no-announce -->
- Fixed: an interface with very many inputs at a high sample rate could use up the memory <!-- no-announce -->

## 13.0
- The shelf on the right: a plain click changes nothing any more. Drag a plugin into the song, or right-click it: ADD NEW TRACK, or REPLACE with the name of the track it is about. The notes stay <!-- no-announce -->
- Effects the same way: drag them, or right-click: ADD TO and the track's name. A new effect opens at once <!-- no-announce -->
- + TRACK asks with four tiles: SYNTH, DRUMS, MIC / GUITAR, EXTERNAL SYNTH. The whole list is one click further <!-- no-announce -->
- A new audio track asks which input it is, with a level for each one: the one that moves <!-- no-announce -->
- Pick an audio track and the shelf shows FX by itself <!-- no-announce -->
- Swapping a synth keeps the name you gave the track, and UNDO brings the old synth back as it sounded <!-- no-announce -->
- A plugin that is open below no longer covers D4WN's own cards <!-- no-announce -->

## 12.9
- STIMMBRUCH is in the effects list once, also when you installed the plugin for other DAWs. It is the built-in one, which knows the key of your song <!-- no-announce -->

## 12.8
- A song brought back after a crash counted as saved a moment later: closing D4WN did not ask, and the song was gone. Now it asks <!-- no-announce -->
- Del on a track selects the next one, so Del again deletes that one too <!-- no-announce -->
- BEAT: the waves of audio clips could stay empty until something changed <!-- no-announce -->
- Recording audio: you see the wave while it is recorded, in TRACK, in BEAT and in the slots of LIVE. Too loud is bright red <!-- no-announce -->
- One click on a track only selects it. A double-click on its name opens its synth below, another one closes the panel <!-- no-announce -->
- The INSPECTOR has an arrow to close it. Dawn lives there, so think twice <!-- no-announce -->
- Right-click PLAY or STOP: each has its own answer to where the playhead goes. PLAY can pause while STOP goes back <!-- no-announce -->

## 12.7
- STIMMBRUCH, the voice tuner that is built in, has a completely new engine. More notes land where they belong, voices stay clearer up high and sound less like a machine when you do not want them to <!-- no-announce -->
- STIMMBRUCH hears the key of your song by itself, from your synths, your chords, and now also from loops and recordings. When the song changes its key, the tuning changes with it, on that beat. Nothing to load, nothing to connect <!-- no-announce -->
- STIMMBRUCH: new knob VIBRATO. 0 % holds the note still, 100 % is as sung, 200 % twice as wide <!-- no-announce -->
- STIMMBRUCH: STUDIO looks ahead and tunes best, LIVE is under a millisecond late. A track you hear yourself on (its speaker, or R) is LIVE by itself. They replace LOW, MID and HIGH <!-- no-announce -->
- STIMMBRUCH: twelve more scales, among them HIJAZ, RAST and BAYATI with their quarter tones <!-- no-announce -->

## 12.6
- Takes: drag over a part of a take and only that part plays from it, no scissors needed. Click TAKE 1 for the whole take <!-- no-announce -->
- Deleting a take takes all of its pieces with it, and its lane goes too. New: Delete the takes that do not play <!-- no-announce -->
- A sample dragged into the song lands exactly where the mouse is, and you see it there before you let go. Without a track under the mouse it gets a new one, mono or stereo <!-- no-announce -->
- Linux: with everything drawn bigger (SETUP > LOOK), dropped files landed on the wrong track and too early <!-- no-announce -->
- MONITOR: the speaker on an audio track lets you hear its input, with the track's effects and sends <!-- no-announce -->
- Every input of your interface can be used on its own, mono, not only in pairs <!-- no-announce -->
- A track can play the notes of another track: right-click it > Keyboard, notes from. Also from the drum rack, also when that one is muted <!-- no-announce -->
- BEAT: KIT > Other plugins puts any instrument on the drum rack, and right-click on a lane sets the note it plays <!-- no-announce -->
- Del deletes the track whose name you clicked. A clip dropped under the last track makes a new one <!-- no-announce -->
- Double-click a track's name: the panel below closes and opens <!-- no-announce -->
- CLICK sits beside the tempo and has six sounds. Right-click STOP: what happens when you stop <!-- no-announce -->
- Dawn does not light up any more when the music stops <!-- no-announce -->

## 12.5
- D4WN is much smaller: the Windows download went from 94 to about 37 MB. Dawn still has all of her 29 clips, they are packed as real video now <!-- no-announce -->
- Linux: on a fine screen D4WN no longer starts tiny. It picks a size that fits the screen by itself, until you choose one in SETUP > LOOK <!-- no-announce -->
- The tour is easier to read: bigger text, and A - / A + right there make all of D4WN smaller or bigger <!-- no-announce -->

## 12.4
- A keyboard that sends on another MIDI channel than 1 plays every synth now, live and in a recording. Before, a synth with parts, one per channel, stayed silent under the keys, but played the clips you drew
- MPE keyboards, split keyboards and pads on channel 10 keep their channels <!-- no-announce -->

## 12.3
- Dawn has seven new clips for quiet moments. You see them when the song rests and in calm passages. Her clips are downloaded once with this update, so it is a bigger one <!-- no-announce -->

## 12.2
- A song that was saved with SOLO on opened silent, and nothing said why. Now D4WN tells you when it opens one
- While a track is on SOLO the display shows a yellow lamp with its name, wherever the track is. One click on it and everything plays again

## 12.1
- The Discord links go to an invite that never expires (the old one ends on 28 December) <!-- no-announce -->

## 12.0
- The loading screen is a quieter one now: only the sign on black, as on the homepage, with a thin line of light that shows how far D4WN is. Glitches, the 4 that strikes, SETUP > LOOK and the click that skips it stay <!-- no-announce -->

## 11.9
- HEULSUSE stands on the SYNTH shelf now, not under INSTR <!-- no-announce -->

## 11.8
- D4WN has a loading screen: the sign over the city at 4 in the morning. While D4WN loads the sky turns to dawn, the sign comes together out of torn lines, the 4 strikes, and at the end the whole window flies apart in front of your projects <!-- no-announce -->
- It takes about four and a half seconds, a click or a key skips it. SETUP > LOOK switches it off. With CALM LIGHTS nothing flickers or tears <!-- no-announce -->
- Closing D4WN while it is still starting doesn't lose the place of its window <!-- no-announce -->

## 11.7
- EXTERNAL SYNTH: your own hardware synth as a track (+ TRACK, or the shelf on the right). Choose its MIDI port, channel and sound input, and play, record and mix it like a plugin <!-- no-announce -->
- Its panel shows both cables: the notes that go out and the sound that comes back, so you see at once which one is missing <!-- no-announce -->
- MEASURE finds out how late the synth answers and keeps it in time with everything else <!-- no-announce -->
- RECORD ITS SOUND plays the song once and keeps the synth's sound on a track of its own. An export asks for it, because it can't hear a synth beside the computer <!-- no-announce -->
- RECORD A SYNTH (start screen, or the synth's panel): D4WN hands your synth over to C0PYC4T, set to its port, channel, sound input and model. C0PYC4T plays it through all of its knobs and records it, so that it can become a plugin <!-- no-announce -->
- Notes to a MIDI port: the first note after a loop starts again is not cut off any more <!-- no-announce -->
- Crash fixed: the effects of the STAGE and PERFORM after a change to a lower sample rate, and TAPE STOP in one unlucky moment <!-- no-announce -->
- More rare crashes fixed: the mouse on BEAT while a track is deleted, a song that closes under an open menu, opening another song while an export runs (the export stops now), R3W1ND on a track that plays its LIVE clips, and the DUCK TO KICK tip of a track that was just deleted <!-- no-announce -->
- Windows: D4WN really stays open now when a plugin hands it a broken message (BazzISM 2). The fix from 11.3 was not active <!-- no-announce -->

## 11.6
-  LIVE has a STAGE now: twelve effects, each a field you play with the mouse. Left-right and up-down are two things of the effect, and every field is a little night scene made of the sound that runs right now <!-- no-announce -->
- PLAY keeps an effect as long as you press, HOLD until you click it away, LOOP repeats your movement in time. HOLD and LOOP can end by themselves after 1, 2, 4, 8 or 16 bars <!-- no-announce -->
- GRID: paint the effects into the bars, twelve rows, four grids of 1 to 16 bars. Every block has its place on the field, and can move from A to B. It is kept in the song and in the export <!-- no-announce -->
- The clips in LIVE show what is in them, and what plays glows. The KEY EDITOR opens with KEYS or a double-click <!-- no-announce -->

## 11.5
- SETUP > CONTROLLERS: every MIDI input has three switches now. NOTES plays your tracks, KNOBS turns things in D4WN, SYNC makes D4WN follow the device: its tempo, START, STOP and CONTINUE <!-- no-announce -->
- It shows which device sends a clock, and how fast, before you switch SYNC on <!-- no-announce -->
- Every MIDI output has a CLOCK switch there: D4WN sends its tempo, START and STOP <!-- no-announce -->

## 11.4
- Windows: the panel pictures beside the instrument lists are there now. The small window was a see-through one, and Windows left the picture out of it

## 11.3
- Windows: D4WN no longer closes when a plugin hands it a broken message while its window opens (BazzISM 2).
- Panel pictures: each one writes a line into the log, so a bug report shows where it stops <!-- no-announce -->

## 11.2
- BEAT: a clip that gets a pattern of its own never lands on a pattern of the drum machine that BEAT can't show. Before it could write over it. The other half is in the new versions of the machines <!-- no-announce -->

## 11.1
- Windows: the panel pictures in the instrument lists show up now (11.0 still showed some of them empty).

## 11.0
- Windows: the panel pictures beside the instrument lists show the panel again instead of an empty frame.

## 10.9
- K1T, STIMMBRUCH and the NOTE FX: the picture is clean now, as in 4AM. The noise, the shifted colours, the torn lines and the scratches are gone, everything else looks as before

## 10.8
- 4AM: the picture is clean now. The noise, the shifted colours, the torn lines and the scratches are gone, everything else looks as before
- 4AM has its picture in the instrument list too

## 10.7
- See an instrument before you load it: rest the mouse on an SWTD plugin in the list for a new track, in the effect menus, in BEAT's KIT menu or on the shelf on the right, and a small picture of its panel shows beside it. The arrow keys do it too. The pictures come from the homepage the first time (internet needed) and stay on your computer; a plugin with a new look brings its new picture by itself
- Linux: BUG and SHARE send straight to Discord now. Before, D4WN had no secure connection there and could only put the text on the clipboard

## 10.6
- Fixed crashes: changing the sample rate or the audio interface with 4AM in the song; opening another song while the big channel in MIX was showing; taking a plugin away while MODS, H4ND, 3Y3, T1LT or a controller still had one of its knobs; moving the tempo twice in a row with audio in the song; closing a song with H4ND, 3Y3 or T1LT in it
- UNDO takes back one thing you did, all of it. After a new BEAT track, IDEA, another drum machine or a drum on its own track it used to leave a track without its sound. REDO brings all of it back
- In a new song UNDO stops where the song began. It used to go on and take away the tracks' sounds and faders
- R3W1ND on interfaces with very many inputs: no more gigabytes of memory. With very many it keeps less than two minutes, but at least 20 seconds; nothing changes for the others

## 10.5
- New SWTD plugins tell D4WN themselves what they are: shelf, colours, letters on the tile, pitch bend, what Dawn says about them. They stand in the right place at once, D4WN needs no update for them any more. A new kind of plugin gets a shelf of its own

## 10.4
- Two keyboards, two tracks: pick a keyboard for a track under IN in the INSPECTOR (or right-click the track > Keyboard). It then plays that track, whichever one is selected; the others keep following the selected track. Saved with the song
- SETUP > CONTROLLERS: every MIDI input has a switch now and says what it plays, and all controllers are listed, not only the first

## 10.3
- BEAT: steps you had before you put a drum machine on the track stay. Some could vanish when the machine had an old pattern in that place

## 10.2
- BEAT: the switch DAWLESS | DAW on HEXENKESSEL, HD-0815, T000R!, PILSNER-23, DAMPF and MF FRANZBÄR works in D4WN now. On DAWLESS the machine plays its own patterns and BEAT is quiet, before that both played at once. PLAYS in BEAT stays where you put it too, it jumped back
- WÜSTENWIND, the ney, stands under INSTR now, and M1CR0 can tune it

## 10.1
- New NOTE FX: H4ND. Play any synth with your hand in front of the webcam: height, distance and side turn the knobs you pick, the fingers play chords in the key of your song, a fist freezes everything. START opens the camera page in your browser, D4WN finds it by itself, no MIDI port needed. The picture stays on your computer
- New NOTE FX: 3Y3. Play a track with your eyes and your voice, no hands needed: look at a field to play its chord or note, hum a melody, and let mouth, voice, head and brows turn the knobs you pick. Chords land on the beat. The picture stays on your computer
- New NOTE FX: T1LT. Your phone is the controller: scan a code, no app needed. Tilt, turn, spin and shake it to turn the knobs you pick, its eight pads play notes or chords in the key of your song. Phone and computer have to be in the same WiFi

## 10.0
- T34CH, the lessons beside 4AM and U-BOOT, is gone again

## 9.9
- MIX: the city behind the mixer is a dark one now. Black towers, a few signs, small lights far away, and no more grey veil on the glass
- MIX: no more traffic rushing past while you mix. Only now and then the lights of one car, very far away, each time on another way
- MIX: the window has no hard edge any more. The city sinks into the dark, its light falls on the channels next to it, and it goes on behind the FX channels
- MIX: there is depth behind the glass. Move the mouse and the city shifts a little while the drops stay where they are. When your song plays, the channels mirror softly in the window. And every few minutes there is light in the clouds, far away

## 9.8
- D1GG3R in SAMPLES: click the two waves on any sample and your folders are sorted by what sounds like it, best match first. It listens to the files themselves, so names don't matter, and neither does how loud they are. The first time takes a moment for big folders, after that it remembers. Folders, tags and search still narrow it down, ESC brings your list back
- BL1ND in the CONTROL ROOM (MIX): your mix versions A and B, or any two files, equally loud and in random order. Six rounds, then it tells you which one you really prefer, how likely that is by pure luck, and which mix was simply louder
- F1N1SH next to IDEA: turns your loop into a whole song. CLUB, SONG, SHORT or SLOW - you see the plan first, every track in every part. Click a field to switch it on or off, OTHER VERSION for another idea, BUILD IT writes it into the arrangement with named parts. Drums are taken apart (kick, snare, hats), and they stop for a bar before the drop. One CTRL+Z brings the loop back
- T34CH beside 4AM and U-BOOT: short lessons on the real knobs. It says what to turn, waits until you are there and then explains what you hear. SHOW ME turns it for you. 4AM teaches how a synth works, U-BOOT its shadows and polyrhythms. Your sound comes back afterwards, or you keep the new one

## 9.7
- Fixed: LISTEN AND MASTER could take the bass out of a beat and press it flat. It measured every sound against a finished song, and a beat alone is not one. The mastering is new from the ground up. A song you already mastered keeps its sound until you click LISTEN AND MASTER or a character again
- LISTEN AND MASTER knows what it hears: only drums, only a bass, a voice alone, one instrument alone, chords, drums and bass, or a whole song. It also asks your tracks which of them are sounding. Wrong? Click HEARD and tell it
- LISTEN AND MASTER tries several masters on your music, compares each with your mix at the same loudness and keeps the best. If a change doesn't help, it leaves your sound alone, and it stops getting louder where the music would suffer. The report shows what bass and punch are like afterwards
- MASTERING: new DYNAMICS and GLUE that give back what they take and no longer duck to the kick, a cleaner EXCITER, a MAXIMIZER that keeps the punch
- MASTERING: undo and redo work on every change
- Ctrl+K understands sentences, in English and German: "group kick, snare and hats", "duck the bass to the kick", "mute alles ausser drums", "reverb on the vocals". You see what will happen before you press Enter, it asks when two tracks could be meant, and one undo takes all of it back. Works without internet

## 9.6
- FOLLOW in the channel EQ: a middle band goes along with the note that is played, so a bass has the same weight on every note and a voice keeps its body. One click in the corner of the EQ, then pull the ring up or down. Right-click: which band, and the note itself or its 2nd to 6th harmonic. On chords and drums it waits, it never jumps around
- MIX: where the mixer is empty there is a window now: a city at night behind wet glass. Signs that all glow a little differently, some with a letter that is on its way out, rooms that go dark after a while, traffic in the air, and drops that run. SETUP > LOOK > City in the mixer switches it off, CALM LIGHTS calms it
- MIX: channels fold to a thin line (the middle button under the name), one by one, and open again with a click. Drag a channel's right edge to make it wider, double-click it for the usual width. The arrows under the name move a channel left and right
- MIX: FX REVERB and FX DELAY belong to all channels, so they stand left of the MASTER now, and fold too. Right-click the name to remove one nobody sends to
- MIX: PRE, in front of the inserts: GAIN, GATE, LOW, MID, HIGH. Closed until you open it
- MIX: WAVE on tall screens: the sound of every channel rises in its colour like light in smoke, sharp where it is new, out of focus where it is old. Click the word to hide it
- MIX: the little machine right of the last channel adds one: instrument, audio track or drum machine
- MASTERING: six machines behind glass that show what they do to your song. EQ is a night horizon made of its spectrum, DYNAMICS three pressure tubes, GLUE an eye that closes as it grips, EXCITER sparks from a hot wire, WIDTH a cloud of light, MAXIMIZER a furnace. They strike one after the other when you switch the master on. Bigger knobs, and lamps for loudness, peak and limiter
- MASTERING: BEFORE | AFTER. Your mix runs out to the left, the same moment mastered to the right, with level, peak and punch, and how much louder it got

## 9.5
- KAVIAR is called PEQUOD now: it keeps its place under INSTR

## 9.4
- KAVIAR stands under INSTR, with the other instruments

## 9.3
- Fixed: instruments that stayed missing for good. If D4WN was closed while it was still looking through the plugins, the one it was at counted as crashed and never came back. Those get a second look now, and so does every skipped plugin after an update
- Installed something while D4WN is open? Switch back to D4WN and it shows up, no restart
- "One missing? FIND PLUGINS" at the end of every instrument shelf. The plugin window tells you which ones were skipped, with a button to try them again

## 9.2
- PRINT on tracks that record audio (mixer and inspector): new takes are also written with GATE, EQ and COMP in them, on a track of their own right below. The dry take is kept, muted
- MIX is tidier: LOW CUT (new), GATE, COMP, PUMP, REVERB and DELAY are quiet lines now, like the insert slots. A lamp, the name, the value, and the light along the bottom is the control. Click: on / off, drag: how much, right-click: more. Only what is on lights up, and the EQ got more room

## 9.1
-  **SETUP is a window of its own now.** The long menu is gone: seven places on the left (AUDIO, RECORDING, PLUGINS, CONTROLLERS, SONGS, LOOK, HOLOGRAM), one at a time on the right, with a line that says what each setting does
- SETUP > AUDIO: sound card, input, sample rate and buffer right there, no second window. SAFE AUDIO and PANIC sit next to them
- SETUP has a search: type "buffer" or "size" and there it is
- SETUP is in BEGINNER too now
- The hologram is always her now, the HIM figure is gone

## 9.0
- New NOTE FX: M1CR0. Other tunings right in the track: 27 scales (just intonation, maqam, gamelan, 31 notes per octave ...) or your own .scl and .kbm files, dropped on the panel. The picture shows what each key plays. Chords on every synth that knows MPE, one note at a time on the others, and every track can have its own scale
- Fixed: 4AM forgot a pitch bend that came just before its note. MPE keyboards start in tune now

## 8.9
- SETUP > LOOK: CALM LIGHTS for long nights. The neon gets softer, dimmer and less blue, and nothing flickers or pulses. Goes together with GRAPHITE. Takes effect after a restart, your songs keep their own colours

## 8.8
- HEILANDZACK, the organ, stands on the INSTR shelf now instead of SYNTH

## 8.7
- Plugin search made safer: a plugin that crashes while D4WN looks at it can no longer take D4WN down at the very end of its helper, gets a second look before it is skipped, and on a Mac no more "quit unexpectedly" message for it
- Plugin search: FOLDER looks at one format after the other (on a Mac the VST3 search was cut off), REMOVE ALL also gives plugins that failed once a new chance

## 8.6
-  Several drum machines at once: a second one gets its own BEAT track with its own pattern instead of replacing the first. To swap a machine, drag the new one onto its track. An empty BEAT track is used first
- Switching between BEAT tracks takes the link to the drum machine along, and BEAT follows the machine window you click

## 8.5
- The LOOP button (the round arrow) is there in the simple view too, not only in PRO. It has a tooltip and a key now: O (or / on the number block, like in Cubase). Without a loop range yet it takes four bars from the playhead

## 8.4
- Fixed: a drum machine or synth that moves its own knobs while the song plays (its sequencer, a new pattern or kit) no longer overwrites your automation or switches it off. Your curve wins, AUTO writes only what your hand does, and the lane opened with A stays on the knob you picked. Thanks to BUSHRADIO
- Fixed: OPEN MASTERING in the MIX view was missing when the window was not tall enough, on most MacBooks. It is always there now
- Fixed: in LIVE the KEY EDITOR covered the PERFORM and MUTATE pads in a low window. Rows and pads get flatter now
- Fixed: INSTRUMENTS at the bottom and some buttons on the MASTERING page were cut off in a narrow window
- Fixed: newer SWTD plugins that sit loose in the VST3 folder (that is where the Mac installer puts them) are found by themselves now, without a search
- Mac: shortcuts are shown with Cmd instead of Ctrl

## 8.3
- Dawn has four new quiet poses. You see them when the song rests and in calm passages

## 8.2
-  Mac and Linux: the graphics card draws D4WN again. Since 3.5 a check at the start went wrong and the processor had to draw everything, on every Mac. That is the power your synths were missing
- LIGHT GRAPHICS: when the synths need the processor, the show steps back by itself. The hologram stands still and the neon rests until there is room again. SETUP > Light graphics: AUTO, ALWAYS or NEVER
- The hologram takes less work to draw, also without a graphics card and on Retina screens

## 8.1
- FILE > Pack song for another computer: one file with the song, its recordings, its samples (the ones inside a drum machine too) and, if you want, the presets you saved in its SWTD plugins. Open it there like any song
- A song made on Windows keeps its sounds on a Mac that has the plugin only as an AU, and the other way round. Before, the plugin opened with its INIT sound
- K1T finds its samples again when a song comes from Windows to a Mac
- D4WN tells you which plugins, recordings and samples a song needs that this computer does not have
-  NOTE FX: devices that sit in front of the instrument and change the notes before it plays them. In the INSPECTOR above INSTRUMENT, on the shelf under FX, or Ctrl+K
- ARP makes a pattern out of a chord, SCALE lets no wrong note through, NOTE ECHO brings notes back, HUMANIZE plays less like a machine. Each one shows you what comes out of it
- T0X1C, the small one: sixteen steps that climb from the key you hold, with ratchets, chance, accumulators, RANDOM and MUTATE
- TO CLIP writes what the NOTE FX play into the clip as normal notes
- NOTE FX work in front of your hardware synths too

## 8.0
- The shelf on the right has four tabs now: SYNTH, INSTR, DRUM and FX. INSTR is new: what plays like a real instrument - NACHTEULE, HEULSUSE, GRAIN PIANO, and pianos and samplers from other makers
- The search on the shelf looks through all four tabs at once
- The instrument menu of a new track is sorted the same way

## 7.9
- Automation: with A on for a track, touch any knob of it and its lane shows up at once, in TRACK and in BEAT. Before, you had to pick it in the list or write with AUTO first
- Automation in BEAT draws its curve, not only the points
- The line at the bottom tells you how to zoom while your mouse is over the song or the notes: Ctrl + mouse wheel, and Ctrl + Shift + wheel for the track heights

## 7.8
- STEP with CHORD MODE writes the chords you hear. Before, it wrote the single keys you pressed. The big chord pads work with STEP, too
- STEP: the next chord starts the next step even while a finger still lies on the last one. Before, both landed in one step
- REC with CHORD MODE: chords recorded into a clip that was already there, or round after round in a loop, are the chords you heard. So are MIDI CAPTURE and LIVE recordings

## 7.7
- BEAT with a linked drum machine: picking another pattern on the machine no longer copies the rack into it (every pattern ended up the same).

## 7.6
- MIDI import: the first imported clip opens in the KEY EDITOR right away.

## 7.5
- BEAT: a step counts for the bar you click now. New songs start that way, so four bars are four bars. REPEAT (the two arrows next to a drum track's A, M and S) lets the first bars run round and round like before, with the copies drawn darker. Old songs stay as they are
- REPEAT off writes every round out, so it sounds the same and each bar is yours to change. The pattern grows along when you make the clip longer
- A pattern whose left part was cut off shows the steps you hear, in BEAT and in TRACK
- SETUP > Size of everything: 100 to 200 %, fonts, buttons, menus and all. For laptops and small screens. On a narrow window the top bar keeps TRACK, BEAT, LIVE and MIX readable; what makes room for them is in Ctrl+K

## 7.4
- FOLLOW is smooth now, in TRACK and in BEAT: the playhead stands still in the middle and the song glides past it, as often as your screen can show it. No more page turning. Scroll by hand and it waits, then swings back. A loop you can see as a whole stays where it is
- The playhead itself runs smoothly too, with FOLLOW off as well
- The display on top can count minutes and seconds: right-click the position and pick TIME. It shows how long the song is, too

## 7.3
- BEAT is as complete as TRACK now. Every track shows its clips in the row with its name: move, shorten, copy, cut and draw them right there, with the same tools, SNAP and grid
- BEAT: + TRACK, and drag instruments, effects, samples and clips in. ARRANGER and CHORDS are on top. A shows a track's automation, R arms it, a name dragged up or down moves the track, a row's lower edge makes it higher
- BEAT and DICHT (1.1 or newer) are one now: its whole song is laid out in BEAT, part by part. Change a step on either side, both show the same. Nothing plays twice any more
- BEAT: M and S of a drum count for the whole song, not only for its first pattern

## 7.2
- BEAT moves like TRACK now: a scroll bar for the song on top and one for the rows on the right. Drag them, or drag an end of the top one to zoom
- BEAT: the ruler is taller and does what TRACK's does. Click for the playhead, hold and pull down or up to zoom, left or right to move the song, Ctrl+drag for a new loop. The loop can be dragged by its ends or its middle, a right-click has the bar menu
- BEAT: Z, Home and Shift+F, and for a clip you clicked the usual keys: delete, copy, cut, paste, duplicate, split, mute

## 7.1
- No more clicks when you switch an effect on or off while something plays: every insert, built in or a plugin, now fades over in a few milliseconds

## 7.0
- Instrument and effects moved to the INSPECTOR on the left, as one list: the instrument on top, its effects under it, in the order the sound runs through them. Click one and it opens big below, the dot switches it on and off, drag it up or down to change the order
- The strip at the bottom is gone, so there is a lot more room for the arrangement and the plugins
- The effect you clicked shows its first four knobs right in the list, with the rest one click away
- Drag an effect from EFFECTS on the right straight into the list, whatever tab is open: a light shows where it lands. The mixer's channels and groups take it too
- The INSPECTOR has sends for REVERB and DELAY now. NEXT STEP only pops up when there is a tip, then it goes away again
- A track takes twice as many effects as before

## 6.9
- Loop recording: the takes stay on their own track as lanes (they spilled into the next tracks) and the crash right after recording is gone

## 6.8
- Plugin scan: no more crash on the Mac when the scan ended or ran on several threads while a plugin was still being checked

## 6.7
-  STIMMBRUCH: a voice tuner that is built in (EFFECTS, on any track or a single clip). RETUNE goes from a gentle help that leaves your vibrato alone to HARD, straight onto the note
- STIMMBRUCH sings along: up to four harmony voices, a third, a fourth, a fifth or an octave up or down. They stay in the key, and with FOLLOW CHORDS on they take the notes of the chord that is playing
- It takes the key from your song (the chord lane and the notes), and if there is none, from the voice itself. Or pick it by hand
- You see what you sing and what comes out, on the notes of the key. THROAT makes the singer bigger or smaller without touching the note

## 6.6
- Much smaller updates: Dawn's dance clips are a file of their own now, so P0RT4L (2.7 or newer) no longer downloads them again with every update - about 12 MB instead of 62 on Windows, 30 instead of 136 on the Mac. This one is the last big one
- The whole Mac download is smaller too: 83 MB instead of 136
- D4WN needs less memory: the clips stay on the disk until she dances

## 6.5
- TRACK: the scroll bar through the song sits on top, above the ruler. The edge below only sizes the two areas now and has a grip you can see
- TRACK: the ruler is taller, so there is room to click above the loop. Click between two bars, hold and pull down: it zooms into exactly that place, up zooms out - now also when you start on the loop

## 6.4
-  K1T: sound locks. Right-click a step in its panel and every knob you turn counts for that step only (orange) - another pitch, decay or drive on a single hit. Right-click it again and the knobs are the lane's
- K1T: four new analog-style machines - KICK, SNARE, HAT and NOISE - with a DRIVE that gets dirty without losing the low end, and a ready ANALOG KIT
- K1T: PITCH, DECAY, TONE and DRIVE are big knobs with their value in them, and the lane's steps sit right in the panel: click or sweep to set them, a light runs along
- K1T: KITS opens all ready-made kits (ANALOG, ERROR KIT, FM KIT)
- K1T: a duplicated lane keeps the pan, pitch and knobs of each step, and patterns up to 128 steps have them everywhere

## 6.3
- ASSIST: say what a channel is (vocals, guitar, bass, drums, synth), play the loudest part, and after 8 seconds its EQ, compressor and gate are set. It only touches what is wrong - rumble, mud, a ringing tone, harshness, big jumps in level, noise in the pauses - and leaves a good channel alone
- ASSIST: AMOUNT turns it down or up, BEFORE / AFTER compare at the same loudness, and everything it does is a normal setting you can change by hand
- MIX: an ASSIST button on every channel switches it on and off - off is exactly the sound from before
- Fixed: Dawn stuttered while nothing played. She moves smoothly again
- UNDO brings back faders, EQ and compressor so you hear it too - until now only the song file changed, not the sound
- A file with a whole collection in it (like Waves' WaveShell) dropped on a track no longer loads every plugin at once: they are added to the list, pick the one you want there

## 6.2
- BEAT: the dark steps are easier to see, the first one of every beat clearly so. The light behind the playhead runs out smoothly now, without rings
- BEAT: right-click a drum - POPULATE it with one click: every 1/4, 1/8 or 1/16, offbeat, on 2 and 4, every bar, or clear
- BEAT: every track and every drum is a field of its own now, with lines from the name right through its steps
- BEAT: click a track's name (the little arrow) and all its steps fold in or out - folded, you still see the pattern in small. Shift + click: every track
- BEAT: drag the edge of the names for more room (then they are written out), ctrl + shift + wheel or shift + G / H makes the rows higher
- BEAT: a drum machine played by MIDI always shows kick, snare, clap and hats, also while they have no notes; more drums with a right-click
- TRACK: while the song plays, the playhead drags its light behind it, and the notes, drums and waves it plays flare up
- TRACK: scroll bars. Drag their ends to zoom, double-click for the whole song
- TRACK: every track has its own height - drag the lower edge of its header (ctrl: all tracks), shift + G / H or ctrl + shift + wheel. G / H zoom around the playhead
- Fixed: Space did not stop the song after a click in BEAT, it went into the plugin search instead. Space now plays and stops wherever you clicked

## 6.1
- BEAT is a view of its own now: your whole song on one timeline, drums as big steps, synths as notes, audio as waves, automation under its track. Every step is a window at night and its light tells you what it does - the blind is the velocity (drag up / down), a flickering lamp is chance, light reaching into the next window is length
- BEAT: mute a drum and its lights go out, solo a track and everyone else sits in the dark; what plays flares up and glows for as long as the drum rings
- BEAT: ctrl + wheel zooms from two steps to the whole song, FOLLOW turns the page, FLICKER can be switched off; the old step rack is still there as DRUMS

## 6.0
- Fixed: a crash when a track was deleted while it was being bounced in place
- Fixed: opening another song right after a recording could quantise or move that song's clips
- Fixed: LIVE gives the metronome back exactly as you had it set after recording into a slot, and STOP at the very end of an audio loop no longer handles the take twice
- Fixed: a Launchkey plugged in again gets its clip pad lights back

## 5.9
- LIVE: record straight into a slot - every empty one has a red dot. Click it (or press its pad): it starts on the bar, records 1, 2, 4 or 8 bars or as long as you like, and loops by itself. Synths, drums and audio inputs; from a standstill the click counts you in
- LIVE on the Launchkey MK4: its pads are the clips, 8 tracks x 2 scenes, lit in the tracks' colours - playing ones pulse, waiting ones flash. An empty pad records on the selected track and stops any other one, the arrows move the window, the two buttons beside the pads start scenes. PADS switches back to drums
- LIVE: drag a clip to another slot (ctrl: a copy), or over TRACK at the top into the arrangement - and from the arrangement over LIVE into a slot
- Fixed: audio recorded into a brand-new song that was never saved stayed silent (D4WN looked for it one folder too high); saving a song into another folder keeps its audio
- LIVE: a scene no longer changes the track your keyboard plays

## 5.8
- Much lighter on the processor: D4WN's hologram took more computing than all the rest of the window together. She looks the same and needs far less now, and behind another window she rests
- LIVE: a scene started from a standstill begins on every track at the same moment (the first track used to run ahead of the others)
- LIVE: START - clips and scenes start at once, on the next beat, 2 beats, 1, 2 or 4 bars
- LIVE: any number of tracks - the columns get narrower, then the mouse wheel scrolls them and the scenes stay in sight. The line in a playing clip shows where that clip really is
- LIVE: the grid is only drawn again where something changes; the mastering uses less processor time, too

## 5.7
- MASTERING is off until you switch it on: it used to work in every song all by itself. New songs go out exactly as you mixed them (only the ear protection stays). MASTER ON / OFF on the MASTERING page, a character, a knob, LISTEN AND MASTER or AUTO LOUDNESS switch it on. Songs you already saved keep their sound
- Delete an instrument (or its track) and its panel goes with it; drag another one onto the track and the new one's panel opens in place of the old - docked, floating or in its own window
- AUTO LOUDNESS no longer switches itself on after LISTEN AND MASTER

## 5.6
- DRUMS: big steps - they fill the whole width now. The voices' knobs are behind SOUND; right-click a step and its own knobs show
- On a laptop-sized window TRACK, BEAT, LIVE and MIX were missing in the top bar - they always fit now
- On a low window the lower zone no longer covers its own tabs (MIX, EDIT, DRUMS ...)

## 5.5
- A Launchkey's knobs reach the plugin again (KNOBS: to the plugin), so the plugin's MIDI Learn works with them

## 5.4
- Windows without a working graphics driver (only Microsoft's Basic Render Driver): D4WN draws in software there instead of crashing

## 5.3
- New REC mode ONE TAKE (right-click REC): with LOOP on, one round is recorded, then recording stops and the take keeps playing in the loop
- The key editor shows a clip's notes right away, however high or low they were played - no scrolling to find them, also right after a take
- Multitrack MIDI files: every MIDI track now gets its own track with its name, all clips start at the same spot (a single-track file is split by its MIDI channels)

## 5.2
- A plugin window keeps its size: close it and open it again, and it comes back as big as you left it (also in the song and for new copies of the same plugin)

## 5.1
- PO16 (Intech Studio): plugged in, it gets its own PO16 tab - its 16 pots as on the device; right-click a pot to put it on the selected track's instrument, volume or pan, a plugin on one track, or the master; "wrong pot" re-learns which pot is which

## 5.0
- Launchkey 49 / 61: the faders drive the mixer - faders 1-8 the first eight tracks' volume, fader 9 the master

## 4.9
- Ctrl+S saves even while a plugin window has the keyboard, and says so ("Saved: ...")
- Two Launchkeys at once (e.g. a Mini and a 61): the transport and workflow buttons work on both

## 4.8
- AUTO Q in the top bar: what you record lands on the grid by itself (right-click: the editor's grid or 1/4 to 1/32) - only the new notes move
- MIDI recordings land where you heard them: the sound card's delay is taken off by itself (you play to a click you hear late); SETUP > MIDI recording timing for an extra few ms
- Launchkey: METRONOME switches the click, QUANTISE quantizes the selection or the last take, CAPTURE MIDI and UNDO work too

## 4.7
- The tour (SETUP > Tour) is new: it shows FULL, right-click and CLIP FX, the playhead on the grid, the KEY EDITOR with STEP and zoom at the mouse, and the songs folder

## 4.6
- Plugins listed only by the file inside their bundle (Steinberg and others) stay in the list: they no longer need a new scan at every start

## 4.5
- CLIP FX: effects on one clip only - right-click an audio clip or sample, CLIP FX, add an effect (an FX tag shows on the clip); a MIDI clip gets its own track with the same instrument, so its inserts work on that clip alone

## 4.4
- Arrangement clips into the live slots: right click a clip (or several), Into the live slots - each lands in the first free slot of its track.

## 4.3
- FULL next to UNDO / REDO (or Shift+F): the arrangement jumps back to the whole song, start to end, from the first track

## 4.2
- Windows: pinned to the taskbar, the D4WN icon keeps its full size (the program icon now carries every size from 16 to 256 px)

## 4.1
- Step sequencer: a fast swipe over the steps no longer skips any (left drag paints on, right drag clears).

## 4.0
- SNAP on: a click in the ruler puts the playhead on the nearest grid line, so a click just before a bar starts right on it (drum machines with their own patterns start in time)
- Launchkey: PLAY, STOP and REC start D4WN again (its DAW port reaches the selected track for its buttons, its notes still play nothing)
- Key editor: ghost notes of the other tracks are off by default (right-click menu turns them on)
- Key editor: STEP writes chords from your keyboard while the song stands still - hold a chord, it lands on the marker, let go and the marker moves on; step length 1/1 to 1/16 (1/4 by default), VEL on/off, space for a rest, backspace takes the last chord out
- Key editor: ctrl + mouse wheel zooms around the mouse, not from the start

## 3.9
- MIDI files can be dropped into the arrangement: a pattern dragged out of a drum machine (the MIDI button) becomes a MIDI clip where you let go.
- Instrument tiles: long names break where the words do - SUPER / GEMEIN, SOLARIUM / 23A, GELENK / BUSFAHRER, DRECK / SCHLEUDER, OBERBÜRGER / MEISTER
- ENDEGELÄNDE gets its own tile: gold on gunmetal, END, the name on two lines (ENDE / GELÄNDE); the dot type now knows Ä, Ö and Ü.

## 3.8
- SETUP > Songs folder: choose where new songs go by default (Documents/D4WN until you change it); the start screen shows the folder
- Closing D4WN while a synth's window is open works again: the save question now sits on top of everything, plugin windows included (before it hid behind the synth and every click on X only darkened the screen more)

## 3.7
- A new song you never save leaves no trace: closed untouched (or with DON'T SAVE), its file and folder go again and it stays off the start screen; old empty "Song 2026-..." entries no longer fill the list

## 3.6
- A new instrument opens at once: pick one from the list on the right (or drop it, or add it with + / the command palette) and its panel shows up straight away, like in other DAWs - SETUP > "Open an instrument when I add it" switches it off

## 3.5
- Computers without a real graphics card (Windows Sandbox, remote desktop, virtual machines) no longer show a black window: D4WN notices the card can't draw it and draws without it
- The save question (and "bring your song back?" after a crash) can't be missed any more: D4WN goes dark behind it and it sits in a Blade Runner style panel - a muted red neon frame that flickers now and then like a tired tube; Enter = Save, Esc = Cancel

## 3.4
- SWTD plugins open again after P0RT4L sorted them into SYNTHS, DRUMS, FX and TOOLS: D4WN looks in those folders now and forgets plugins that are no longer where they were

## 3.3
- FLOAT: a floating plugin window follows the mouse all the way while you drag it by its title - it no longer stops after a few centimetres when the plugin's own window slides under the mouse
- FLOAT: the button that puts it back is called DOCK BACK now (double-clicking the title bar does the same)
- Instrument tiles: long names break where the words do - SUPER / GEMEIN, SOLARIUM / 23A, GELENK / BUSFAHRER, DRECK / SCHLEUDER, OBERBÜRGER / MEISTER
- ENDEGELÄNDE gets its own tile: gold on gunmetal, END, the name on two lines (ENDE / GELÄNDE); the dot type now knows Ä, Ö and Ü.

## 3.2
- SAMPLES: a VOL control for the preview (drag, mouse wheel, double-click = -12 dB) and AUTO LEVEL, which plays every sample at about the same loudness; a limiter keeps the preview below -1 dBFS, so a hot sample can't blast your ears any more

## 3.1
- IDEA: the menu is split into coloured segments (genre, what, section, mood, energy, length, key, tempo)
- IDEA: more sections - verse (held back), pre-chorus (lifts), chorus (everything, with a hook), bridge (another place in the chords, half the groove) and main

## 3.0
- IDEA has a menu now: pick the genre (18 of them, from Synthwave, House and Techno to Amapiano, Phonk, UK Garage and Hyperpop), then what you want - chords, pad, bass, lead, hook, counter-melody, arp, drums, percussion, a fill, a riser, as many as you like, each on its own track with a fitting 4AM sound and a K1T kit of the genre
- IDEA: also a section (intro, build-up, drop, break, outro), a mood (dark, euphoric, melancholic, dreamy, aggressive), the energy, 1 to 8 bars, the key and the genre's tempo if you like; it keeps your choice, every MAKE IT is a new variation, DICE surprises you, AGAIN (or right-click IDEA) swaps the last one

## 2.9
- Fixed: changing the tempo while a beat played could freeze D4WN (4AM, the kit and the FX read the tempo in a way that could lock up)
- Dawn, the hologram, comes alive: while the song plays she is cut together live like a music video - takes from her dance clips, entered somewhere in the middle, a glitch cut on a bar line every 1 to 8 bars; how busy the drums are and the tempo set the mood, but with surprises (a long take in a busy beat, a quick cut in a calm one); ambient tracks flow; stop and she glitches back to standing; leave D4WN alone for a while and now and then she turns or waves (SETUP > THE HOLOGRAM to switch it off)

## 2.7
- Mastering: LISTEN ON - hear your master on a phone speaker, earbuds, a laptop, in a car or a club (only while listening, never in the export)
- Mastering: STREAMING - hear it the way Spotify, YouTube, Apple Music or Tidal play it after their loudness normalisation, with how many dB they take off
- Mastering: true-peak limiter (catches the peaks between the samples) and a TRUE PEAK meter; the master export gets 24-bit dither
- Mastering: LISTEN AND MASTER also says how the bass survives a phone and a car

## 2.6
- Right-click a track: Change instrument ... swaps the synth and keeps clips, effects and mixer settings
- The last drum track can be deleted now (+ BEAT makes a new one any time)

## 2.5
- Bug report: after sending, OPEN MY REPORT takes you straight to your report's thread on Discord, and with your Discord name filled in you get a ping there when I answer

## 2.4
- No more droning note when a song opens: D4WN sends all notes off to every track after loading, and a controller's DAW port (pad lights) no longer plays instruments

## 2.3
- Windows installer: refreshes the icon cache, so a pinned D4WN shows the new icon after an update

## 2.2
- audio files (WAV, AIFF, FLAC, MP3, OGG) dragged from the file explorer or SAMPLES onto a track land as a clip where they are let go; below the tracks or on an instrument track they get a new audio track, several files one track each
- FILE > Import audio ...: at the playhead, on the selected audio track or new ones
- dragging a sample over D4WN no longer shows a drop it then ignores

## 2.1
- Automation: a knob with automation, turned by hand while AUTO is off or the song is stopped, now stays where you put it (its automation steps aside, as in other DAWs). Right-click AUTO: "Automation back on". With AUTO lit and the song playing, every knob you turn is written - also into automation you switched off before

## 2.0
- New app icon: D4 in cyan neon, easy to spot in the taskbar
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.9
- A new song starts at 120 BPM

## 1.8
- SETUP menu in groups with headings (AUDIO, PLUGINS, CONTROLLERS AND MIDI, LOOK, THE HOLOGRAM); all menus have a bigger font
- Fixed a crash after deleting a track while the mixer showed its channel in detail (1.6)
- FLOAT (next to the PLUGIN tab, was OWN WINDOW): a plugin in a window inside D4WN - drag it by its title, size it at its corner, DOCK (or a double-click on the title) puts it back. Works for 4AM, K1T and other plugins; right-click FLOAT still gives a window of its own for a second screen

## 1.7
- MIDI CAPTURE (top bar next to R3W1ND, or Ctrl+Shift+R): D4WN now hears every note you play on a keyboard, REC or not. Played something good without recording? Press CAPTURE and the last thing you played lands as a MIDI clip on the selected instrument track - where you played it if the song was running, otherwise from the bar the playhead stands in. In an empty song D4WN takes the tempo from your playing. The sustain pedal comes along, a pause of 4 seconds starts a new take

## 1.6
- KEYS now really plays: the computer keyboard's input is routed to the selected track like any MIDI keyboard (1.5 left it out)
- A note could hang after loading a synth (e.g. 4AM) - a new instrument now starts silent, and a note heard in the key editor always gets its note-off
- KEYS on Windows: the note letters no longer reach a plugin's own shortcuts while its panel has the focus - play the keys and turn the plugin's knobs with the mouse at the same time

## 1.5
- KEYS (top bar, or M): play with the computer keyboard when no MIDI keyboard is around - A W S E D F T G Y H U J K O L P are the notes like piano keys, Z / X octave down / up, C / V softer / harder. The selected track plays it and REC records it

## 1.4
- Start screen: hover a song under PROJECTS and click its X to take it off the list; right-click for Open, Show in folder, Remove from the list or Delete the song (moves it to the trash)

## 1.3
- Recording: the notes you play now show live in the take while REC runs (the engine was never told which song is open)
- REC modes (right-click REC): MERGE plays over what is there, REPLACE overwrites it, STACKED puts every take in its own lane under the track and the newest plays
- Loop recording: with LOOP on, REC starts at the left loop marker and records round after round; in MERGE every round is heard in the next one right away
- Top bar: a button that lights up or goes out by itself (CLICK during the count-in) no longer keeps half of its old light
- K1T and 4AM: a SIZE button next to the PLUGIN tab - FIT fills the zone, or a fixed size (75 to 150 %) that stays readable on a 1920x1080 screen (scroll if the zone is smaller); K1T now opens the lower zone taller
- Automation lanes: the parameter menu lists what is already automated on the track first and lights it (plugins with automation too)
- Mac: the app now carries a proper signature, so macOS remembers "allow access" and the microphone answer instead of asking at every start and for every plugin during the scan
- No more microphone popups: D4WN opens the mic and interface inputs only when a song needs them (an audio track, recording audio, a hardware track). Making music with synths and beats never asks for the mic.

## 1.2
- BEAT hands the playing to a linked machine (e.g. HERZRASEN) when its pattern has locks or conditions, so they are heard; PLAYS switches back
- samples from SAMPLES onto a docked drum machine: drag them over the DRUMS tab, then onto the machine - or right-click a sample: To <machine>

## 1.1
- SPACE plays also when a docked plugin (e.g. HERZRASEN's panel) holds the keyboard on Windows - D4WN now watches the key itself

## 1.0.22
- BEAT with a SWTD drum machine (HERZRASEN): steps clicked in D4WN now also show up on the machine's panel and SEQ view - both sides stay the same
- AUTO (automation writing) is off when D4WN starts and when a song is opened
- SPACE plays and stops also while you work on a plugin docked in the lower zone (e.g. clicking steps in a drum machine's panel)

## 1.0.21
- An instrument can no longer land in a track's effects (a second drum machine next to the first on BEAT): on BEAT it replaces the drum machine
- Devices: right-click an instrument (also a drum machine on BEAT) -> Remove, e.g. one added twice by mistake

## 1.0.20
- Plugins are scanned in a helper process: a plugin that crashes while being scanned (seen with Loopcloud Sounds and Scaler 2 on Mac) is skipped and D4WN keeps running
- Fixed a crash when starting a new song (or opening one) while the old song played and AUTO was writing automation

## 1.0.19
- Crash with old graphics drivers (old Intel HD): after a crash inside the graphics driver D4WN draws without the graphics card from then on. SETUP has a switch "Draw with the graphics card"
- Audio guard: if D4WN closes while an audio interface is being opened (an ASIO driver crash), the next start uses the standard device instead of crashing again, and says so
- 4AM: the preset menu opens right under the preset display, not in the top corner

## 1.0.18
- 4AM and the drum kit glow like the original sketch: the neon blooms, VHS colour shift, a few torn lines, fine grain
- The drum kit is now called K1T
- 4AM: "Load a preset file ..." in the preset menu, K1T: LOAD - for sounds you got from someone else

## 1.0.17
- The D4WN KIT has its own big panel in the lower zone, in the 4AM night look: lanes as tabs, machine, sound, play, shape, LFO and velocity on one page. The inspector is free again.
- Docked plugins sit on a device surface (powder coat, vents, screws, fine neon lines) instead of black bars
- BEAT: setting a step no longer plays the sound (click the lane's name to hear it)
- BEAT: a new look - empty steps are only their outline, set steps light up like the faders (brighter with velocity, flaring on the playhead), step numbers over the grid, the value bars on the right as clear segmented meters with name and number
- 4AM has its own panel: click 4AM and it opens in the lower zone (night-city look, worn neon, two skins: CYAN and PURPLE), every knob on one page
- 4AM: VOICES POLY / MONO / LEGATO with GLIDE (808 slides), two new oscillators COWBELL (phonk) and LOG DRUM (amapiano), CLIPPER
- 4AM: LO-FI / DREAMCORE - WOBBLE (tape wow and flutter), CRUSH, SHIMMER (octave-up hall), HAZE (VHS)
- 4AM: CHOP / GLITCHPOP - a 16-step chop pattern (1/8, 1/16, 1/32, triplets, in time with the song), GLITCH stutters, PITCH STEP jumps, FORMANT (it talks on the grid)
- 4AM: three new SIGNATURE presets - PHONK (Drift Cowbell), SUPERSAW (Hyperlead), GLITCHPOP (Bubblegum Error)

## 1.0.16
- 4AM: four macros up front (TONE, MOTION, SPACE, DIRT), each moving several knobs at once around where they stand
- 4AM: presets - Init and three SIGNATURE sounds (Neon Poly, Glass Cathedral, Concrete); save your own (click the 4AM title); kept in Documents/D4WN/Presets/4AM
- 4AM: MPE - every note bends, presses and slides on its own (Osmose, Seaboard, LinnStrument ...); CC74 on a normal keyboard moves the cutoff around its knob

## 1.0.15
- 4AM is now D4WN's own synth, a Frankenstein of my synths: per oscillator ANALOG (PROBLEM 6), SUPERSAW (YR-1998) or WAVE (DURST-style wavetable), POLY MOD (PROBLEM 6), four filters to switch (CRUISE ladder, KONSEQUENT 73 with MULTIDRIVE, PROBLEM 6 with its high-pass, OBERBUERGERMEISTER's SEM from low-pass through notch to high-pass), and DRIVE, CHORUS, DELAY, HALL (TIMEZONE-style) and PUMP built in. 32 knobs on four pages; every new synth track gets it. Songs that use the old built-in synth keep it as 4AM CLASSIC
- MIX: a fifth compressor character, CHANNEL: the one-knob channel compressor of a modern compact British desk (2:1, attack 8 to 30 ms depending on the material, release about 300 ms)
- MIX: an 18 dB/oct high-pass in every channel EQ (the small triangle at the bottom left of the curve: drag it right, double-click turns it off)
- MIX: in new songs the channel compressor has the console's dynamics (soft knee, release that slows down under sustained squeeze); turning AMOUNT during playback no longer steps the level
- LIVE: every PERFORM pad has its own settings (right-click a pad > Settings): time, size, feedback, speed, depth and more. They are kept for all songs, so everyone can tune the pads to their own style
- MIX: new songs sound like a classic British 80s console: every channel and the mix bus get its amp and VCA character (a touch of harmonics, soft round-off when driven), and the channel EQ curves like the console EQ (bells narrow as they boost, shelves with a small dip before the lift). Older songs keep their clean sound
- LIVE: six new PERFORM pads in a second row: ERODE, MORPH, ENTANGLE and RIPPLE (the MUTATE ideas from COLLAPSE, on the whole mix), GATE and CRUSH
- LIVE: STUTTER and TAPE STOP no longer click when pressed or let go
- MASTER: turning a knob or switching a stage on or off during playback no longer crackles; every setting glides over about 10 ms
- New voices FM DRUM (the FM drum of DRUMFRUIT) and PHYS (a struck resonator: strings, wood, metal, bells) - in the ERROR kits they take the Rim and Bell lanes
- ERROR KIT: load LXR-02 kits (.SND) from the KIT menu - seven voices, every setting as on the hardware, LFO and velocity modulation included
- ERROR KIT lanes: LEVEL and VELO on SHAPE, LFO and velocity modulation on PLAY
- ERROR KIT filter type OFF
- D4WN KIT: no more crackle when turning knobs fast while it plays (every knob glides, on samples, FM and ERROR voices)
- ERROR KIT voices now follow the hardware more closely: voice volume, velocity on or off, an LFO and velocity modulation per voice
- The built-in synth is now called 4AM
- After a crash, D4WN offers the bug report by itself at the next start, with the crash already in it
- Bug reports carry the last crash and remember your Discord name, so I can ask back; the log records every ASIO step
- New ERROR KIT: the drum engine of the open-source LXR-02 firmware in D4WN KIT, the new default sound for the BEAT
- ERROR KIT voices: DRUM (kick, tom, cowbell), SN/CLP (snare, clap), CYMBAL, HIHAT, each with its full set of knobs: FM, pitch sweep, click samples, 7 filter types, drive, distortion, sample rate reduction
- ERROR KIT kits: ERROR HOUSE, ERROR 808, ERROR TECHNO, ERROR ELECTRO, ERROR GLITCH in the KIT menu of BEAT
- The FM machines stay as FM KIT, with their five kits in the KIT menu
- D4WN KIT machines rebuilt as real FM: four operators with feedback, COLOR/SHAPE/SWEEP/CONTOUR per machine like an FM groovebox
- Ratio knobs have sweet spots: they settle on musical FM ratios, in between it gets wild
- PITCH spans +-24 semitones on every machine, hats go much higher
- New CLAP machine: four hands, spread, filter sweep and FM ring, pitchable down and up
- Kick with click, sub and drive for house and EDM
- Kit sounds HOUSE, TECH HOUSE, FUTURE, BIG ROOM, AFRO in the KIT menu of BEAT
- MASTERING modules come alive: each has its own colour, glows the harder it works and shows what it does - EQ its curve, DYNAMICS the three bands holding back, GLUE a needle, EXCITER sparks, WIDTH the stereo picture, MAXIMIZER the flattened output and the dB it takes off.
- NEXT STEP always offers QUICK FX - in TRACK, BEAT, LIVE and MIX, for the selected clip's, lane's or track's sound. Up to four buttons.
- MASTERING: BYPASS next to LISTEN AND MASTER - hear before and after. The knobs sit in the middle of their modules.

## 1.0.14
- Right-click a track's name: Colour - twelve colours for the track, its clips and its mixer strip.

## 1.0.13
- Count-in: the first click is heard too - REC with 1 bar gives four clicks, then the take.

## 1.0.12
- MASTERING: the values under the knobs stay inside their module, the modules' names and texts sit tighter.

## 1.0.11
- MASTERING sounds clean now: the limiter looks 5 ms ahead and moves its gain smoothly (no clicks, no crackle), DYNAMICS and GLUE work gently with a soft knee, the exciter is subtler, and LISTEN AND MASTER drives at most 8 dB.
- MASTERING: the knob names sit above the knobs, EQ's two knobs side by side.
- Count-in takes land where they belong: on the 1, not a bar later. Notes played up to a 16th early are pulled onto the 1.
- SAMPLES (new tab at the bottom): your samples like on Splice - play button, waveform, name with tags (kick, snare, loop ...), format, key, BPM and a star for FAVOURITES. DOWN plays the next one at once, LEFT stops. Add your own folders (Splice, Downloads ...), drag a sample onto a track, a BEAT lane or the SAMPLER.
- PRE: the count-in is D4WN's own now - REC with PRE lit plays 1 beat to 2 bars before with the click (COUNT 4 3 2 1 in the display) and records exactly from the 1. REC or STOP during the count-in cancels it.
- The area at the bottom always starts small again; a height you drag is kept per tab until D4WN closes.
- Piano roll: right-click deletes a note (hold and drag to delete more), ctrl+right-click opens the menu, both ends of a note can be dragged, and while stopped you hear the note you set or move.

## 1.0.10
- AUTO works for knobs moved in a plugin's own window: with AUTO lit every track writes, and PLAY + moving a knob records it.
- PLAY stops again while recording or counting in.
- BEAT: right-click a step and the bars next to its row set that step - velocity, chance, length, pan, pitch, and on SWTD drum machines their knobs as sound locks (orange). Right-click it again to go back.
- Mac: D4WN keeps its folder in Music instead of Documents, so macOS no longer asks for permission over and over.

## 1.0.9
- BEAT's buttons in colour groups with symbols: length (blue), actions (orange), what the pads show (purple), view (teal).
- SAMPLER: drop a sample on it and it goes onto the selected lane.
- BEAT looks and works like the SEQ page of the drum machines: voice code and name, M / S per lane, 16 steps per page (1-16, 17-32 ...), the voice's knobs as value bars next to its steps; more lanes than fit: scroll.
- SWTD drum machines (HERZRASEN, DAUERWELLE, DAMPF, COLLAPSE ...) on the beat: BEAT is the main sequencer and shows their voices and pattern.
- Edit the pattern in the machine's own window and BEAT takes it over a moment later.
- Drop a SWTD drum machine on any track and it becomes the BEAT machine.

## 1.0.8
- MIDI recording shows the notes live on the track while you play, not only after STOP.
- QUICK FX under NEXT STEP: DUCK TO KICK, DUCK TO BEAT, PUMP, SPACE, ECHO, DIRT and LOW CUT, one click each.
- DUCK TO KICK: the track dips on every kick of the beat - and stays full in the breaks.
- Click D4WN and she says something: cheeky, dry, and now and then something that does not quite add up.
- The hologram flickers like a real projection: wandering light bands, tear lines, dust in the beam.
- UNDO and REDO next to the display: a take that was no good, a clip deleted by mistake.
- REC while recording stops the recording and the song plays on (STOP stops it).
- A clip deleted or muted while it plays no longer leaves its note hanging.

## 1.0.7
- Automation: AUTO in the top bar writes every knob you turn while the song plays; when you stop, its lane opens under the track. Controller knobs you taught with LEARN are written too; nothing is mapped by itself. The pencil draws curves freehand in a lane.
- A new start screen: templates on the left with COMMUNITY links (Discord, homepage, Ko-fi); PROJECTS on the right - EMPTY first, then your last five songs; where a new song is saved and what it is called; CLOSE D4WN.
- No more "D4WN did not close properly" after a normal close (a song saved under a new name left its old autosave behind). Restoring a song after a real crash goes straight into the song, without the start card over it.
- D4WN KIT is a drum machine now: every lane can be one of six synthesized machines - KICK, SNARE, METAL, PERC, TONE, CHORD - with six direct knobs (PITCH, DECAY, COLOR, SHAPE, SWEEP, CONTOUR), or a SAMPLE as before. A new kit starts with eight machine voices. Click a lane in BEAT: the inspector shows its MACHINE and knobs.
- D4WN starts with the mixer at the bottom and the devices below it; the lower zone opens at a third of the height for every tab (a double-click on a tab still makes it big). Back from BEAT you land on MIX.
- The pattern length (16, 32, 64, 128) is there in BEGINNER mode too.

## 1.0.6
- A new song starts empty: no demo beat, no demo chords.
- The reverb send runs through TIMEZONE when it is installed. V0LN4 is no longer in the effect list (it lives in the MIX room).
- D·4·W·N - Dark 4ngel. Wired. Neural. She (or he) says so on the first start.

## 1.0.5
- ROUTING in the inspector: IN (keyboards or the interface input), OUT (master or a group - new DRUMS, SYNTHS, BASS ... groups right from the menu), sends and ducking at a glance.
- D4WN as her or him: the first start asks who you want in there with you, SETUP switches any time.
- D4WN, the hologram, has a new look: hands behind her back, hair that catches the wind, the same strong cyan shimmer.

## 1.0.4
- D4WN knows the SWTD instruments: a new track with the plain 4OSC, or one named bass, pad, lead, keys ..., and she suggests the synth that fits - with LOAD IT when it's installed, else where to get it (P0RT4L).
- A tour for the first start: everything goes dark but one spot, D4WN stands next to it and explains it, you do the clicking (a new track, IDEA, PLAY, a beat, the mixer ...). SETUP > Tour with D4WN starts it again.
- The hologram has her name: D4WN. Her speech bubble and the SETUP switch say so now.

## 1.0.3
- N0VA, the hologram, talks now and then: compliments, mixing tips from what she hears (mud, harsh top, thin low end, clipping), and questions to get to know you. Never while recording; SETUP > N0VA talks switches her quiet.
- The hologram floats a hair, her head bows and rises, her hair moves in a wind.

## 1.0.2
- SETUP > Look: GRAPHITE - a lighter, neutral grey look (#191919) instead of the night blue; the lights stay the same. Takes effect after a restart.
- A hologram stands in the inspector's empty space: barely there, it breathes, scanlines run down it, now and then the projection glitches. SETUP switches it off.
- The lower zone keeps the height you dragged it to: also when BEAT opens it, and after a restart.
- Glow: knobs light up with a soft arc that fades outwards, lit pads spill light onto the panel, the dot-matrix tiles bloom.

## 1.0.1
- Controller knobs go to the plugin as MIDI by default, so a plugin's own right-click MIDI learn works. REMOTE > KNOBS TO PLUGIN off: D4WN puts the plugin's main knobs on them (as before); knobs taught with LEARN always stay with D4WN.
- Safer mixer: a track deleted while the mixer shows it can no longer crash D4WN.
- REC with no track armed: the selected track records (an instrument from your MIDI keyboard) instead of an error.
- BEAT: 64 and 128 steps. Steps that don't fit go into pages (buttons 1-8 under the steps, * marks the page that plays) - 32 steps on a small screen too.
- BEAT without a beat track: a big + BEAT button (the + CHANNEL it pointed to was hidden in the simple mode); no empty step panel.
- Windows: a real installer (D4WN-...-windows-setup.exe) - installs to Program Files, start menu and desktop icon, uninstall in the Windows settings.
- Linux: a .deb package - D4WN in the app menu, removable like any program.
- Mac: also as a zip, so P0RT4L can install and update D4WN.

## 1.0.0
First release. A free DAW with every SWTD instrument and effect built in, for Windows, Mac and Linux.
- Arrangement with tools on keys 1-8, arranger and chord lanes, takes and comping, fades, folder tracks and groups.
- Step racks like FL Studio with pan and pitch per step; clip launcher for live sets.
- Key editor, sampler and chord mode with chord pads.
- IDEA: type "synthwave drums" or "dnb bass" and get an editable part - offline, no account. On a track with your own synth, that synth plays it.
- MIX room: control room with speaker sets, mono/dim/L-R checks, LUFS, true peak, correlation, scope and spectrum; A/B mix versions; a simple mode for beginners.
- Mixer with groups, sends, VCA, sidechain by drag and a mastering chain on the master.
- Modulation on any knob, plugins too.
- Any VST3 loads; plugin list sorted by maker; open or drop a single plugin file without a full scan.
- R3W1ND keeps the last minutes of every input; the time machine keeps the version before every save.
- Bug button: reports go straight to the Discord.

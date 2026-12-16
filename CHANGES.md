# Changes

## Unreleased
- No more microphone popups: D4WN opens the mic and interface inputs only when a song needs them (an audio track, recording audio, a hardware track). Making music with synths and beats never asks for the mic.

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

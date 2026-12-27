# HANDOFF - D4WN, what 11.7 brought (27.12.2026)

## EXTERNAL SYNTH
- src/External.cpp (track, ports, `tendExternals` 10x a second, MEASURE, RECORD ITS SOUND), src/ui/ExternalView.h (the panel), src/ui/ExternalMenus.h (port, channel, sound in: same menus
  everywhere). A track is one when it holds the engine's `InsertPlugin` (`Session::isHardware`); that plugin says `isSynth` now. RIG stays hidden.
- What the engine does not do by itself is in tools/engine_patch.cmake, "External synths": notes without a sound input, the channel, the end of every note (STOP, a jump, mute, another
  channel: `InsertSendNode::d4wnSend`), no live input in an export, MIDI that waits by the wall clock, a stand-in port for tests.
- TIME = `manualAdjustMs`. With a sound input the engine delays everything else; without one the notes wait (`d4wnLater`: the card's output delay + the graph's + TIME).
- RECORD ITS SOUND writes what comes in, dry, from the song's first beat; it lands on a copy of the channel (`d4wnSoundOf`), the synth is muted.
- Self-test `external` (every build, Linux and Windows) on src/TestCard.h: a sound card and a synth that are not there, in real time. `extpics`: pictures.
- The engine keeps M and S out of UNDO; here the mute is on the list (`muteWithUndo`), or UNDO after a recording leaves a silent synth.
- Not tried with a real synth yet. No program change, no knobs of the synth from D4WN.

## RECORD A SYNTH
- src/Copycat.h (reads and changes the SYNTH element in C0PYC4T's state; the synth by the name of its port), src/Copycat.cpp (over to it and back), the second page of ExternalView.h, the tile in
  StartCard (MainView.cpp). C0PYC4T itself needed no change (tried with 3.1): `outPort`, `inPort`, `channel` in its state, the synths are its programs.
- C0PYC4T opens the port itself, and on Windows a port is open once only: as long as a C0PYC4T is in the song its ports are lent (`te::IODevice::d4wnLend`, engine patch "lent ports": closed here,
  nothing saved). `tendCopycat` looks every 3 s which ones it is set to, also for one you put on a track by hand. The synth's own track sleeps (`d4wnWithCopycat`).
- Test: part of `external`. `D4WN_COPYCAT=<C0PYC4T.vst3>` runs it with the real plugin (built from its repo: `Copycat_VST3`), without it only what D4WN does. Not tried: Windows with a real port, a real synth.


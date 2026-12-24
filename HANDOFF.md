# HANDOFF - D4WN

> **Releases (since 21.12.2026):** open the PR and stop. `automerge` merges it once the build (Mac included) is green and
> starts `release` without a version: the next one (4.4 -> 4.5, x.9 -> (x+1).0, `[major]` -> (x+1).0). Notes only under
> `## Unreleased`; nothing there = no release. Don't run `release` by hand for a merged PR (double version). The label
> `hold` stops a merge. The Discord post (announcements/ on the homepage) is still made by hand after the build.

> **Bugs from Discord:** at the start of every session, list the open D4WN bugs the bug bot logged:
> `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`
> The diagnosis is in each issue's comments. Fix them first; put `Fixes swtdr34mz-afk/swtdr34mz-afk.github.io#N` in the
> commit or PR text, the bot then closes the issue and tells the reporter on Discord.


## START HERE - state on 24.12.2026 (12:15)
- 9.1 (SETUP window, no HIM figure): 9 files, homepage, manual and Discord post finished by the old D4WN chat, which is CLOSED now (24.12.).
- 9.3 (missing instruments): 9 files, homepage, manual and Discord post done.
- 9.2 (LOW CUT, PRINT, quiet MIX lines): 9 files, homepage, manual and Discord post done.
- SETUP window: not tried on a real Windows / Mac yet (ASIO switching, menus in front of the window, plugin windows behind it).
- 9.0: M1CR0 as a NOTE FX. 8.9: 9 files, homepage, manual and Discord post done. 8.9 CALM LIGHTS (SETUP > LOOK, theme::calm / lamp / calmed, lights.txt; new
  colours go through theme::lamp), 8.8 HEILANDZACK on the INSTR shelf. 8.4 Mac/small-window fixes + automation only written by hand, 8.5 LOOP button in
  Beginner too (arrow only, no word: his decision), 8.6 several drum machines (one BEAT track each), 8.7 safer plugin search.
- Waiting for an answer: jeshuahaparua (Discord) - crash while scanning VST3s. NOT reproduced; system, plugin name and crash.txt asked for.
- Not tested on a real Mac: drawing load (2015 MacBook), song from a PC, recording, plugin search. Only Linux was measured.
- Next (weekly plan): FOLLOW switch in the channel EQ (29.12.). BEAT link + MIDI drag for the other
  drum machines (drums-beat-link, 28.12.): only after his okay on ENDEGELAENDE 2.4, HERZRASEN first, together with UNDO|REDO, one PR per repo.
  d4wn-paid-check is open.
- Idea, not planned: 15 synths show a wrong preset name when the preset file is missing on that computer (the sound is right).
- Decided: CONSOLE sound is always on. Silent synths are not put to sleep (risk for machines with their own sequencer).
- Branch `wip/holo-groove`: an unfinished hologram experiment, kept only so it is not lost. Don't merge.
- Discord post only when the release has all 9 files AND the "Update website" log shows the new version.
- CALM LIGHTS is not checked with plugin windows.

## Six new parts (chosen 24.12.2026), in this order
1. D1GG3R - built, PR `digg3r` (labels test + hold: waits for his ears on real folders, then hold off). src/SampleMatch.h (plain C++, tests/samplematch_test.cpp),
   Digger in src/ui/SampleBrowser.h, self-test `digger`. Only tested with made-up kicks, snares and hats; weights are in samplematch::distance. Changed how it listens = new `magic`.
2. BL1ND - two mixes blind and equally loud. A/B is there (Session::selectMixVersion), loudness too (Loudness.h). New: random order, match the level, several rounds, then the answer.
3. F1N1SH - a song from an 8-bar loop: builds intro / build / drop / break / outro out of the loop's own clips, as an arrangement you can undo; drums, bass, chords are told apart by role.
4. T34CH - lessons that turn the real knobs, step by step (Tour.h is the base). First U-BOOT inside D4WN; the plugins on their own later through swtd-common.
5. V1BR4 - feel the music: a bass-shaker output and big light per track; the phone as a vibration pad (Android). Needs someone who is deaf or hard of hearing to try it.
6. 3Y3 - play with eyes and voice: a browser app like H4ND that plays D4WN over MIDI (big fields, dwell time; a webcam is not precise). Own repo.

## Missing instruments (24.12.2026, issue #369)
- D4WN closed in the middle of the plugin search = the plugin of that moment was on JUCE's skip list for ever (reproduced with 9.2). `pluginscan::secondChance`
  gives every skipped plugin one more look per file version and D4WN version (plugin-second-look.txt in the D4WN folder).
- `MainView::FolderWatch`: back in front, new .vst3 files start a search. "One missing? FIND PLUGINS" under the shelves, TRY n SKIPPED AGAIN in the plugin window.
- Test `secondlook` (D4WN_NEW=<vst3> installs one while it runs, D4WN_PIC=<png> draws the plugin window). Not tried on a real Windows / Mac.
- Only SWTD plugins are searched by themselves; other makers need FIND PLUGINS > SCAN FOR NEW.

## PRINT, LOW CUT and the quiet MIX lines (24.12.2026)
- src/Print.cpp: after a take, gate / EQ / comp are rendered offline into "<file> PRINT.wav" on a track "<name> PRINT" right below; the dry clip
  stays, muted. Called from Session::recTick after afterTake(). Loop rounds are sorted by itemID, the newest wins.
- src/ui/ChannelRows.h: the lines (LOW CUT, GATE, COMP, PUMP, REVERB, DELAY) for mixer and channel; ChannelButtons.h: LOW CUT / PRINT in the inspector.
- Tests: `rows`, `print` (ctest app_rows, app_print), `printrec` by hand with an ALSA null device. Not tried with a real audio interface.
- P0RT4L: hub.json only carries notes up to the release that is offered (homepage tools/hub_catalog.py, shown_history).

## M1CR0 as a NOTE FX (24.12.2026)
- src/MicroTune.h (retuner, plain C++, tests/microtune_test.cpp), src/micro/Tuning.* (copied unchanged from the M1CR0 repo's core/), kind TUNING in
  NoteFx.h, NoteFxPlugin::retune, panel in NoteFxView (drawTuning). Always the last NOTE FX (Session::tuneLast), one per track, not on drums, TO CLIP leaves it on.
- MPE (channels 2-16, +-48) or MONO (channel 1, the synth's bend range). microtune::fits() lists which SWTD synths have MPE / only mono / no bend: keep it up to date.
- The MPE set-up goes out one message group per block: a VST3 host keeps only the last value of a controller per block.
- `D4WN --tunetest <plugin.vst3|builtin> [mono] [folder/]` plays a chord with it off and on and measures the cents (runs in CI on Linux).
- Next: MTS-ESP in the synths themselves (weekly plan, 31.12.).

## SETUP window (24.12.2026)
- src/ui/SetupWindow.h/.cpp: a desktop window (a plugin's editor would cover a panel). `build (page)` lists cards and rows; a new setting = one row there
  (title, hint, search words, control Seg/Switch/Push/Drop/Pick/Info). The search and the self-test `setup` (pictures in /tmp/setup) take it from there.
- What opens another window closes SETUP first (`leaveFor`), else it would sit behind it. The old JUCE window is still there as ALL CHANNELS.
- HIM (the male figure) is gone: pictures, setting and the tour's question.

## Soft switching of inserts (22.12.2026)
- Tracktion switched plugins from one block to the next (and reset them at that moment): every insert clicked. tools/engine_patch.cmake
  (included by CMakeLists.txt, runs once per engine checkout) changes three engine files: crossfade of 15 ms against the input, after the
  plugin's latency has passed; no reset while fading out. It stops with an error if an engine update no longer fits.
- `D4WN --switchtest [plugin.vst3]` listens for clicks: export, standing still, playing (src/SwitchTest.h; runs in CI on Linux).

## Latest (18.12.2026 morning) - MIDI CAPTURE (merged, PR #7)
- Discord wish (Batchme): src/MidiCapture.h keeps every live note + CC64 (hook in ChordModePlugin, also pad-mapped notes), Session::captureMidi puts the last phrase (4 s silence = new take) on the selected instrument track: song positions if it ran, else from the playhead's bar (no overlap), empty song guesses BPM (guessBpm). TopBar CAPTURE + Ctrl+Shift+R + palette. tests/capture_test.cpp.
- Open: release 1.7 (workflow release, version 1.7), then homepage + Discord post. Not tested on real hardware.

## Later (17.12.2026 night) - D4WN 1.4 to 1.6
- 1.4: start screen X / right-click to remove or delete recent songs. 1.5: KEYS (M) computer keyboard via virtual
  MIDI input "D4WN KEYS". 1.6: KEYS routed (Session::isKeyboard - 1.5 only routed physical inputs), Windows hook
  drops note letters for plugin windows while KEYS is on, hushLater() after loading an instrument, piano-roll
  audition note-off goes to the same track. Mac: plugin panels still get the KEYS letters.
- Wish (for the next days): plugin windows as floating panels INSIDE the D4WN window (draggable, like a window),
  instead of OWN WINDOW as a separate OS window.

## Latest (17.12.2026 evening) - D4WN 1.3
- Released 1.1, 1.2 (other chat: SWTD Link locks), 1.3: K1T/4AM SIZE button, automated params lit, Mac ad-hoc
  codesign + inputs only when needed (#179-#181 closed), live notes while recording (UIBehaviour now returns the
  open edit via focusedEdit()), REC modes MERGE/REPLACE/STACKED (right-click REC, Session::recMode), loop recording
  (MERGE re-punches at each loop round in Session::recTick), half-lit buttons fixed (CapButton::litBefore).
- Tested by the user: SPACE in HERZRASEN panel works; recording + modes work.
- Open: once a note played right on the 1 after the count-in went silent (not reproducible) - punch-in is a 16th
  early in countInTick. #173 waits for crash.txt. Plugins' two-number versions: proposed, not started.
  d4wn::inputs::ensure tries to open inputs again on every call if it fails (no input device) - add a once-guard.

## Earlier (16.12.2026 night) - ERROR KIT
- New default drum engine: ERROR KIT = the voices of the open-source Erica Synths LXR-02 firmware (GPL-3.0-only, github.com/erica-synths/lxr-desktop-app). Name "LXR"/"Erica Synths" must not appear as a product name (NOTICE.md trademark term); credit line in README + third_party/lxr/README.md is fine.
- third_party/lxr: firmware sound modules unchanged (src/, inc/), shims (shim/: STM32 header with ARM intrinsics in C, config.h at 44.1 kHz), d4wn/lxrVoice.c = one voice per object (DRUM, SN/CLP, CYMBAL, HIHAT) following DrumVoice.c/Snare.c/CymbalVoice.c/HiHat.c, no LFO. CMake target D4wnLxr (C11).
- KitDsp.h: machines M_EDRUM..M_EHAT (KitMachines.h), knobs EWAVE..ECRUSH, errorParams() maps knobs to firmware 0..127 values (6 main knobs = most played params, so rack bars + locks work), renderError() runs 64-sample blocks at 44.1 kHz and resamples (Hermite); ERROR voices are mono per lane.
- src/ErrorKits.h: ERROR HOUSE, 808, TECHNO, ELECTRO, GLITCH (Session::applyErrorKit, new kits start as ERROR HOUSE). FM machines stay as FM KIT (KIT menu: ERROR KIT / FM KIT submenus).
- Lane editor: SOUND = machine rows (SAMPLE + ERROR, FM KIT row) + 6 main knobs; SHAPE = the ERROR voice's deeper knobs (no D4WN filter/env for ERROR lanes). Self-test args errsound / errshape (with tab4).
- Tests: kit_test checks every ERROR kit lane (audible, < 0 dBFS, dies away) and every E knob (finite, <= 1.2 because Hermite overshoots on clipped waves). D4WN_ERRORDEMO=<file.raw> writes a demo.
- Open: swtdr34mz listens to the kits and says which lanes to retune. Not released yet. Not checked: MSVC/Mac compile of the C code until CI is green, sound by ear.

## Earlier (16.12.2026)
- Released 1.0.7 (P0RT4L shows v1.0.7, Discord post sent): KIT machines (src/KitMachines.h, lane editor MACHINE page, inspector shows the lane in BEAT), start screen (StartCard: templates, community, projects with EMPTY, save location/name, recent.txt via Session::noteRecent), automation (AUTO = te AutomationRecordManager writing, Arrange::watchAutomation opens the lane, pencil = Arrange::drawAuto; only LEARNed controller knobs are written), MIX at the bottom on start (lowerH2, share 0.36, mixer min 290), autosave fix.
- Released 1.0.3 (6 assets, Discord post sent): the hologram talks (src/ui/NovaLines.h, ~130 lines + 8 questions, bubble + tap answers, SETUP switch), floats, nods, hair wind (Hologram.cpp drawFigure).
- On main, not released yet (Unreleased in CHANGES.md):
  - The hologram's name is D4WN (bubble label, SETUP item). Meaning of the letters still open (Wochenplan 19.12., favourite "Designation 4: Wave Navigator").
  - Tour for the first start (src/ui/Tour.h/.cpp, steps in MainView::buildTour): dark overlay with one lit spot, clicks only into the spot (Tour::hitTest), steps wait for the real action, SETUP > Tour with D4WN, uiSetting tour.offered/tour.done, self-test arg `tour` (/tmp/tour/stepNN.png).
  - Synth tips (src/ui/SynthTips.h, Hologram::synthTip): which SWTD instrument for a track (4OSC track or name bass/pad/lead ...), LOAD IT swaps via Session::setInstrument, else "Free in P0RT4L". Lines researched per original. Self-test arg `synthtip`.
- Sends: FX REVERB return uses TIMEZONE if installed (Session::returnTrack), FX DELAY still te's DelayPlugin. When the SWTD delay pedal (own chat) is out: pick it there by name, like TIMEZONE.
- Released 1.0.4, 1.0.5, 1.0.6 (16.12.), one Discord post for all three (announcements/2026-12-d4wn-1.0.6.md): name D4WN (Dark 4ngel. Wired. Neural.), new look, her/him (Hologram::setMale, hologram_who.txt), tour, synth tips, ROUTING block (Frame.h Inspector inMenu/outMenu), reverb send = TIMEZONE, new songs empty (Session::starterContent only for tests).
- Open: swtdr34mz tests tour clicks + LOAD IT + routing on Windows. Delay send: plug in REPLIKANT (delay pedal from its own chat) in Session::returnTrack.

## State (14.12.2026, end of day 1)
- Desktop app on Tracktion Engine 3.5 (GPL-3.0) + JUCE 8. CI green on Linux + Windows (Mac with label `mac`); CI runs the safety test, screenshots and an offline render test.
- Start screen: WHAT DO YOU WANT TO MAKE (BEATS, SYNTHS, VOICE, GUITAR/BASS, HARDWARE) + BEGINNER/PRO -> Session::setupSong builds the tracks, top bar shows only those workspaces (Session::shows).
- Workspaces: BEAT (channel rack with STEPS/VELOCITY/CHANCE/LENGTH lanes + playlist), TRACK (arrangement, lower zone EDITOR/MIXER), MIX (MixConsole-style strips: EQ to grab on the curve, COMP with GLUE/DRUMS/SYNTH/VOX-GTR, inserts, ~1/3-height fader, meter, readouts, track colour names; MASTER = MASTERING chain EQ, GLUE, STR34M1X), RIG (DAWless: W1R3D device library res/devices.json, hardware tracks via te::InsertPlugin, clock out per port, W1R3D setup import).
- R3W1ND button: retrospective record (last 120 s of every input) -> clips.
- Bug button: BugReport.h -> relay (tools/bug-relay/worker.js, Cloudflare) -> Discord forum thread "D4WN · title". Relay not deployed yet: needs a webhook in the bug-reports forum + Cloudflare account; build flag DAW_BUG_RELAY. Without it: copy + open Discord.
- Ear protection: SafetyPlugin always last on the master (NaN/Inf, DC, brickwall -3 dBFS), tests/safety_test.cpp.
- SWTD plugins: found automatically in <VST3>/SWTDR34MZ (P0RT4L's folder), listed first everywhere. Verified: a song with the real HERZRASEN VST3 renders with sound (`D4WN --render <plugin.vst3> out.wav`).
- Look: near-black machined panels, chamfered corners, Chakra Petch, one glow colour, track colours, dawn line under the top bar, minimal logo (half disc on the horizon; docs/brand/*.svg). Help line at the bottom says what is under the mouse.
- LIVE (F5, PRO): clip launcher (te::ClipSlot/LaunchHandle), 8 scenes, launch on next bar, stop per track, BACK TO ARRANGEMENT, PianoRoll for the selected clip below.
- Look v3 (swtdr34mz 14.12. 08:50): no textures at all (plain dark like the SWTD plugin studio views), rounded shapes (theme::chamfer now rounds), small transport icons, softer buttons, OpenGL context on the window.
- Step panel + SOUND LOCKS (Session::setLock/applyLocks: locks become step automation on the BEAT instrument), KIT chooser, knob search. Our drum machines dock their own editor into BEAT (DockedPlugin, tabs D4WN RACK / PLUGIN); native plugin windows don't show in --shot, check in the real app.
- SWTD Link v1 done (src/SwtdLink.h = swtd-common PR #32; pilot HERZRASEN PR #13): Session::connectLink reads SWTDLINK from the plugin state (hosted VST3 state is unwrapped from VST3PluginState/IComponent), renames rack lanes + notes, imports the pattern if it has trigs, sets the plugin's DAW mode once; lock knobs show only the selected voice's knobs. Kit menu: 'SWTD LINK: take the machine's pattern'. Next: roll SwtdLink out to the other drum machines, two-way pattern edit later.
- Old plan (14.12.): 'SWTD Link' via swtd-common - drum machines tell D4WN their voices/steps/knobs, D4WN's rack edits the plugin's pattern both ways, locks per voice; pilot HERZRASEN, then all drum machines in one pass.
- D4WN MASTER (src/MasterDsp.h, MasterPlugin.h, ui/MasterPage.cpp): Ozone-style chain (low/air EQ, 3-band dynamics, glue, exciter, width with mono bass, maximizer), LISTEN AND MASTER assistant (15 s analysis -> suggestMaster), targets -14/-10/-8 LUFS. Listening ceiling -3 dBFS, exports -1 dBFS (isRendering). tests/master_test.cpp.
- Sends: FX REVERB / FX DELAY return tracks (AuxSend/AuxReturn), knobs per strip. Sidechain ducking: drag a strip name onto a COMP, or menu "Duck under".
- Arranger lane under the ruler (te::ArrangerTrack): double-click adds a section, click loops it, right-click duplicate / move earlier/later / rename / delete - moves everything inside. Shot test option `arranger`.
- 14.12. midday: StripEq.h (own SVF EQ, settings glide: no crackle) replaces te::EqualiserPlugin in the strip; RIG tab + HARDWARE tile hidden (code stays); clip editing in Session (selection, te::Clipboard::Clips copy/paste, duplicate/repeat, split, glue via mergeMidiClips, mute, quantize, transpose, legato) + Arrange menu/shortcuts/frame select/alt-drag copy; PianoRoll selection (ctrl+drag frame, ctrl+A, menu, arrows); right zone InstrumentZone with icons (ui/InstrumentIcons.h: shape + colours per plugin, `D4WN --icons out.png` preview), click = new track, drag onto a track = swap (Session::setInstrument). Bug relay address built in (CMake default).
- Chord track (Session::chords in edit state D4WN_CHORDS, lane under the arranger lane, chordClip with voice leading, fitClipsToChords). VCA (Vca.h VcaGainPlugin hidden before the track fader, groups in D4WN_VCAS, member = track property d4wnVca, VcaStrip in MixView). SWTD Link: machine plays by default (rack step clip muted, seqView opens SEQ), PLAYS switch = D4WN rack (DAW mode, original value kept in beat track state).
- CHORD MODE (ChordMode.h pure + ChordModePlugin before the instrument of the selected track, live source ids only; takes rendered after recording via renderTake; ui/ChordBar.cpp, F6). LIVE: PerformFx.h/PerformPlugin (master, before mastering), scene mixes + morph + glide + FLOW in Session (edit state D4WN_SCENES) and LiveView. Tests: ChordTest, PerformTest.
- Done 14.12. afternoon: LIVE part 2 (REC SONG, CAPTURE, MUTATE, chords per scene, controller learn for PERFORM pads via the input plugin), MOD (ui/ModView.cpp on te modifiers), GATE (Gate.h, audio tracks), REFERENCE + PHONE in mastering, packaging in build.yml, manual release.yml (VERSION + CHANGES + tag + build on the tag), docs/MANUAL.md, homepage card as draft PR #145 (goes live with the first release).
- Done 14.12. later: PUMP (Pump.h/PumpDsp.h, mixer), plugin shelf with folders/favourites/hide (PluginLibrary.h, InstrumentZone), save as + unsaved prompt + autosave/restore, window state, GL fallback D4WN_NO_GL, controller automatic (Surface.h, ChordModePlugin hook, Session::surface*), export song/stems + bounce (Session export queue; stems via solo because te single-track renders came out silent), duplicate track, metronome/count-in/tap, CPU meter, key editor scale/ghosts/humanize, Ctrl+K palette (ui/CommandPalette.h), homepage manual (draft PR #145, manuals/d4wn).
- Not testable here: real controllers (Launchkey MK4 DAW-port names Win/Mac), autosave restore dialog, Mac/Windows GUI.
- Wochenplan 16.12: Drum Racks (several BEAT racks, split outs to mixer group).
- Done 14.12. evening: snap/grid, clip edge resize, draggable sections/chords, automation lanes (A on header), velocity lane, MIDI tools, ruler loop bar + time commands, zoom G/H/Z, mixer/track drag reorder, app icon, ASIO, MIDI monitor, controller fixes (Launchkey Mini MK4 recognised, network ports ignored, transport CC/MMC/teach, PLAY toggles), stop behaviour setting, black dot-font instrument tiles (ui/DotFont.h). swtdr34mz tested on Windows: Launchkey pads/keys/PLAY work.
- Open: DAWless in the launcher (needs RIG back), the manual page on the homepage (tools/manuals), first release when swtdr34mz says so (Actions > release > version, never 0.0.0).
- Old next list: LIVE part 2 (performance -> arrangement with R3W1ND, DAWless in the launcher, MUTATE, CHORD MODE per scene), Bitwig-style modulation, zones in all views, gate on VOICE, STR34M1X phone link, mastering reference, then release prep.
- Pushing straight to main while there is no release (no automerge/auto-release yet).

## Open / next
**RELEASE 1.0.0 (swtdr34mz decided 15.12.: version 1.0.0, own section at the top of the homepage, goes out AFTER swtdr34mz's Windows test):**
1. Actions > release > Run workflow, version 1.0.0 (notes = "## Unreleased" of CHANGES.md; build.yml then attaches Windows zip, Mac .pkg, Linux tar - Mac build verified 15.12., run 49535410757).
2. When all three files are on the release: mark homepage PR #151 (branch d4wn-release: section #d4wn, img/d4wn.jpg, manuals/d4wn/, announcements/2026-12-d4wn-1.0.0.md) ready and merge it.
3. Discord post: homepage workflow "Discord post" with announcements/2026-12-d4wn-1.0.0.md.
Before step 1: fixes from swtdr34mz's Windows test; maybe a nicer screenshot for img/d4wn.jpg.

**NEXT SESSION (from 15.12., swtdr34mz: "mach den kompletten Rest") - do in this order:**
1. ROADMAP.md: table up to date (LIVE launcher, MOD, chord/arranger lanes, VCA, folder tracks/groups, takes, fades, step lanes PAN/PITCH, drum racks, IDEA, time machine, track presets, fold, step input = done).
2. First release prep: automerge.yml + auto-release.yml from SCHALL-RAUM/DRECKSCHLEUDER (0.0.0 guard!), first release with [major] only if swtdr34mz wants 1.0.0; Mac build (macos-15, Universal) + .pkg installer; homepage card (Audio-Tools or own category, 200-255 chars) + manual page from docs/MANUAL.md; Discord post in first person, no names. Ask swtdr34mz before actually publishing.
3. Group channels: real insert slots like MixStrip (now only "+ FX" and a list).
4. IDEA stage 2 (optional, ask swtdr34mz): chat AI with the user's own API key or a local model.
5. swtdr34mz tests on Windows: docked VSTs, Space in plugin windows, Launchkey + LEARN, RME buffer, loop recording -> takes, sound of IDEA/swing/fades/PAN/PITCH. Fix what he reports first.
Plugin items left from 14./15.12. are in the week plan (moved to 16.12.): DURST screen-reader tooltips, JEIN tone link, HERZRASEN stage 2, Mac pluginval test, toggle-switch fix rollout, JUCE 8.0.15 rollout, CL0N3 PR #3 (swtdr34mz decides), checklist with swtdr34mz. Each in its own repo/chat per swtdr34mz's rule (one chat per project).

- swtdr34mz tests the Windows build (Actions -> newest green run -> artifact D4WN-windows).
- Bug relay: swtdr34mz creates the webhook; deploy worker; set repo variable BUG_RELAY and pass it in build.yml.
- Week plan (docs/ROADMAP.md): modulation on any parameter (Bitwig), chord track, VCA, SWTD Link pilot HERZRASEN, zones in all views, mastering reference mode, gate on VOICE input, STR34M1X phone link in MASTERING, H4ND, song time machine, plugin scanning out of process.
- NEW (15.12., Discord wish, swtdr34mz: yes): AI helper "make me a bass / synthwave drums / DnB drums".
  Stage 1 first: built-in pattern generator - text field, keywords -> genre + instrument, rule sets per genre
  (tempo, kick/snare patterns, groove, swing), output = normal editable MIDI part on SWTD instruments
  (e.g. DAUERWELLE/HERZRASEN for drums); bass follows key/chords of the song (ties into CHORD MODE);
  "again" = next variation; optional one-line "why this is typical" (learning concept). Free, offline, no API cost.
  Stage 2 optional later: real chat AI with user's own API key or local model (costs nothing for swtdr34mz).
- Before first release: automerge/auto-release workflows (from SCHALL-RAUM), first release with [major] only if wanted, Windows/Mac packaging (.pkg), homepage card, manual.

## Build
```
tools/get_engine.sh deps/tracktion_engine
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDAW_TE_DIR=$PWD/deps/tracktion_engine
cmake --build build -j
```

## 14.12. evening (late)
- Ruler like Cubase (drag up/down zoom, left/right move, wheel over ruler scrolls, Ctrl+drag loop, Home = bar 1); tile names one size (long ones on two lines).
- SWTD Link now also in HERZRASEN (merged), DAUERWELLE (merged), DAMPF (PR #40, waiting for Mac build). Machines with link: COLLAPSE, DRUMFRUIT, HD-0815, HEXENKESSEL, MF FRANZBAER, PILSNER-23, T000R!, HERZRASEN, DAUERWELLE, DAMPF.
- Vendor folder: P0RT4L already installs into VST3/SWTDR34MZ, all checked plugins report manufacturer "swtdr34mz" - nothing to do.
- Next: test the rack with DAUERWELLE once its release is out; Wochenplan 16.12 Drum Racks.

## 14.12. night
- D4WN KIT (src/KitDsp.h, src/KitPlugin.h): own drum sampler replaces te::SamplerPlugin on the BEAT track; old songs convert on load (Session::ensureKit).
- Rack panel pages STEP/SAMPLE/SHAPE/PLAY (src/ui/LaneEdit.h), slicer window, drop files on the rack, lane menu (fill, rename, duplicate, own track).
- Checks: KitTest (ctest), `--shot x.png 0 1600 900 x slice` (slicer picture + 8 lanes on steps 0..14), `--export out` (now only cleans its own folder).
- Not yet: sound locks for D4WN KIT pads; lane colours; piano roll from a lane.
- Frame (src/ui/Frame.h): Inspector (left 250 px, F7) and DeviceStrip (bottom 190 px, F8, hidden in MIX/RIG) in MainView; rack panel keeps STEP only (lane pages moved to the inspector, Session::beatLane). Design reference: Claude design canvas "D4WN – neuer Aufbau".
- Next: inspector for notes selected in the key editor; NEXT STEP ideas after recording (comping) and after slicing.

## 14.12. late night - safety pass
- Done: atomic save + 10 backups per song (Session::save), samples collected to Documents/D4WN/Samples and relinked by name (KitPlugin::collect/refresh), missing samples reported on load, PANIC, audio-device watch with restart, crash trace in the log, LEARN (controller knob <-> any plugin param, track state d4wnKnob0..7), plugins docked in TRACK's lower zone (OWN WINDOW, SETUP switch), Windows Space hook (src/WinKeys.cpp), mastering layout, uniform tiles.
- Self-tests: ctest (7), `--export out` (run from an empty folder!), `--shot x.png 0 1600 900 x slice` (slice + save/reopen round trip), `x learn`, `x icons`.
- Not testable here (Windows/hardware): docked VST editors, Space hook, Launchkey LEARN with PROBLEM 6.
- Next ideas: undo for kit knob edits, notes in the inspector, run the self-tests in CI, sample-accurate swing test.
- 14.12. midnight: kit edits undoable (KitPlugin::um, Watch listener refreshes on any state change), inspector NOTES mode (Session::noteSelection), app self-tests in ctest (app_roundtrip, app_learn; Linux with xvfb, fail the build on errors).
- 15.12. morning: lifetime audit - every UI part that holds song pointers lets go in Session::beforeSongChange (MixView, ModView, Inspector::forget, DeviceStrip::forget, Session::releaseSongPointers); MixStrip holds Track::Ptr + meter plugin Ptr, drops a replaced playback context; PianoRoll::prune clears drag/bandToggle/bandBase; Session::focusKnobs is a ReferenceCountedArray. Audio: never restarted by D4WN itself (the old auto-restart likely upset an RME driver resetting after a buffer change). Test runs may start beside a running D4WN (moreThanOneInstanceAllowed for --shot/--export/--render).


## 15.12. - the Cubase layout
- Tools 1-8 in `Arrange` (TrackView.cpp: `setTool`, `toolIcon`, `sweep`, range/draw/stretch state in Views.h); tool bar `TrackView::Tools`. Session: `splitClipsAt`, `glueToNext` (heals split halves, MIDI merges), `stretchClip`, `range*`, `colourClips` (clip state `d4wnCol`), `follow()` (`d4wnFollow`, default off). Clip `setEnd` must use preserveSync=true (false moves the offset).
- PRE button in TopBar (count-in, remembers `d4wnPreLen`).
- Groups = te submix FolderTracks: `Session::makeGroup / addToGroup / leaveGroup / ungroup / dropEmptyGroups`, `endOfSong()` for new tracks. Arrange rows: `headBefore`, `hidden`, `groupRect`. Mixer `GroupStrip` (MixView.cpp).
- ArtKnob paints the SWTD segment ring (Theme.cpp) - every knob in D4WN.
- One main view: TrackView lower tabs `editT, mixT, modsT, pluginT, drumsT, samplerT, chordsT, remoteT`; MainView's BeatView (embed()) and MixView are adopted into the lower zone; setView(0/2) opens DRUMS/MIX. Old chord bar unused (toggleChords opens the tab).
- Self-tests: `x tools`, `x groups` (ctest app_tools, app_groups).
- Nested groups: `Session::groupChain`, Arrange `headsBefore / blockTop / groupShown`. Mixer `order` puts each GroupStrip after its last track. BeatView `embedded`: no own tabs, beat instrument docks in TrackView's PLUGIN tab.
- SWTD look: `theme::cap` flat two-colour buttons, ArtFader segment ladder, ArtKnob segment ring.
- 15.12. afternoon: drum racks (`beatTrack()` = selected rack, `rackSel`, `newDrumRack`, `rackToChannels` -> group), `Session::after()` replaces te's TrackInsertPoint(t,false) (it inserts BEFORE a first track), track presets (Documents/D4WN/Track Presets/*.d4track), time machine (FILE menu, `songVersions/restoreVersion`), clip swing, key editor FOLD (F) + STEP INPUT (I, polls surface::Shared monitor), IDEA (src/Ideas.cpp, `makeIdea`; careful: Session has enum values named `drums` etc. - use Part:: names). Self-tests: racks, presets, fold, ideas.
- Done later the same day: PAN / PITCH lanes (channel state `d4wnPan`/`d4wnPitch`, `Session::pushStepExtras` -> `KitPlugin::setStepGrid/setStepExtras`, voices get tuneOff/panOff) and TAKES (track `d4wnTakes`, clip `d4wnTake` lane, `showTakes`, `compTake`, Arrange `takeLanes/takeH/takeAt`).

## 15.12. evening - MIX room, look, plugin files, fixes
- MIX at the top is its own room (MixRoom in MixView.cpp): PRO = control room (speakers, mono/dim/swap, scope, spectrum, V0LN4, LUFS/true peak/correlation via MonitorPlugin in src/Monitor.h), A/B mix versions (edit state "D4WN_MIXAB"), channel detail; BEGINNER = simple strips. Mixer strips in fixed segments like Cubase.
- Look: glowing light-pipe faders/meters, per-lamp variance + dust (theme lampLevel/lampTint/dust), neon breathing + rare flicker (NeonClock), boot curtain, mastering scan log. Rain, haze and Easter eggs were rejected - do not bring back.
- Plugin files: FILE > Open a plugin file, or drag .vst3/.dll/.clap onto arrange/main view (Session::usePluginFiles). Plugin dialog: folders per maker.
- te EditLimits: master plugins raised to 32 (Main.cpp EngineBehaviour) - default 4 silently dropped plugins.
- Windows start crash fixed (neon asked hidden buttons; master strip mute/solo had no track). CI now starts D4WN.exe on Windows (D4WN_SMOKE) and fails on a crash; crash.txt in Documents/D4WN; PDB artifact for symbols.
- BEAT from TRACK fixed; IDEA writes onto the selected instrument track (AGAIN swaps only that clip, Session::ideaClip); clips drag up/down onto other tracks.

### Next
1. swtdr34mz tests the latest Windows build (D4WN actions, newest run).
2. Homepage proposal (draft PR #151, branch d4wn-release): "home for the synths" band + section after the plugins - waiting for swtdr34mz's yes/no.
3. Release 1.0.0 only after swtdr34mz's test and OK.
- 15.12. 21:10: RELEASED 1.0.0 (Win zip, Mac pkg, Linux tar). Homepage PR #151 merged (band under hero + section #d4wn after the plugins), Discord post sent (vst channel). release.yml now has actions: write so it can start the tag build itself.
- 16.12. 00:25: RELEASED 1.0.1 (Win setup+zip, Mac pkg+zip, Linux tar+deb), Discord post sent. New since 1.0.0: installers, REC arms the selected track, controller knobs pass to the plugin (REMOTE > KNOBS TO PLUGIN), 64/128 steps with pages, + BEAT button, IDEA onto own synth track, clips across tracks. CI: real start test on Win/Mac/Linux, clickall/delcheck tests; build.yml workflow_dispatch input release_tag rebuilds files into an existing release.
- Open: swtdr34mz tests Launchkey MIDI learn + REC with real hardware in 1.0.1. Week plan: code signing (Windows/Mac warnings) to decide.
- 16.12. 10:45: RELEASED 1.0.2 (GRAPHITE look in SETUP, hologram in the inspector = res/hologram*.png + src/ui/Hologram.*, glow rework, lower zone height kept). Discord posted. Week plan: D4WN KIT drum engine (Syntakt direction) on 22.12.

## 16.12.2026 afternoon (after 1.0.7, not released yet)
- Done: UNDO/REDO in the top bar; REC again = punch-out, song plays on; no hanging notes when a playing clip is deleted/muted;
  QUICK FX under NEXT STEP (PUMP source TEMPO/KICK/BEAT, hits pushed by Session::pushKeys from the rack pattern);
  hologram: wandering light bands, flicker, tear lines, dust; click lines (clicked / snark / glitch thread, progress in Documents/D4WN/hologram_trace.txt);
  live MIDI take drawing (Arrange::paintLive, te MidiKeyChangeDispatcher).
- Not checked on screen: the live take drawing (needs real MIDI input) and the QUICK FX menu.
- Next: release 1.0.8 when the owner says so; REPLIKANT into the delay return.

## 16.12.2026 evening
- Released 1.0.8, 1.0.9, 1.0.10. Since then on main (not released): own count-in (Session::countInTick), piano roll right-click delete / ctrl+right menu / left-edge resize / audition,
  lower zone starts small (tabH per tab, session only), SAMPLES tab (src/ui/SampleBrowser.h: folders in d4wnHome()/sample-folders.txt, favourites in sample-favourites.txt,
  background scan + lazy waveform peaks, preview via its own AudioSourcePlayer on the device manager, drag = external file drag).
- Mac: d4wnHome() = ~/Music/D4WN (Documents is TCC-protected), elsewhere Documents/D4WN.
- Asked for next: sample slicing in the SAMPLER with slices playable as MIDI steps, audio clips cut/move like MIDI clips, stretch shown as a clip.

## 17.12.2026
- MASTER: every knob and on/off glides sample by sample (MasterDsp sm[]); master_test turns each knob between its extremes every block and checks for clicks.
- LIVE: 12 PERFORM pads in two rows (PerformFx): ERODE, MORPH, ENTANGLE, RIPPLE (COLLAPSE's MUTATE ideas on the mix audio), GATE, CRUSH; STUTTER/TAPE STOP crossfade in and out. perform_test checks press/release for clicks. padMap/padHeld now 12.
- MIX console sound (Console.h + StripEq console curves): hidden ConsolePlugin in every strip before the fader and at the start of the master chain; song flag d4wnConsoleSound set in newSong(), old songs stay clean (console plugin added disabled, EQ without "console" property). No UI switch yet. Console songs use ConsoleCompPlugin (subclass of te::CompressorPlugin, same params/UI, own DSP ConsoleCompDsp). StripEq has hpFreq (18 dB/oct, 20 = off), node 4 in the mixer EQ curve. LIVE pad settings: PerformFx::setting(fx,k), 2 per pad, saved in perform-settings.txt, right-click pad > Settings (CallOutBox, not visible in --shot).
- Earlier today/16.12 (not in the section above): ERROR KIT LXR .SND import, FM DRUM + PHYS machines, knob smoothing in KIT voices, 4OSC renamed 4AM, crash report offer (crash.txt).
- 4AM (FourAmDsp.h + FourAmPlugin.h, type d4wn4am): own synth for new synth tracks (Session uses FourAmPlugin::xmlTypeName); old 4OSC shows as "4AM CLASSIC". Ported from the repos: CRUISE ladder, YR-1998 supersaw tables, OB SEM svf, K73 resonance curve/MULTIDRIVE, P6 VCO shapes. FX are compact own versions in the style of DRECKSCHLEUDER/YR chorus/CRUISE delay/TIMEZONE/PUMP. tests/fouram_test.cpp (levels, release, fast-knob clicks, CPU). Since 1.0.16: macros TONE/MOTION/SPACE/DIRT (Engine::macros), MPE (ch 2-16 per note, ch 1 global), presets (fouram::factoryPresets + user .4am files, menu on the card title).
- 17.12. later: 4AM panel src/ui/FourAmView.h (docked via DockedPlugin::own, fallback DialogWindow; skins CYAN/PURPLE in Documents/D4WN/4am-skin.txt; Anton font = theme::poster). 4AM features VMODE/GLIDE/CLIP/WOBBLE/CRUSH/SHIMMER/HAZE/CHOP/CRATE/GLITCH/PSTEP/FORMANT, engines COWBELL/LOGDRUM, 6 SIGNATURE presets. BEAT rack: silent step clicks, outline/light-pipe steps, HUD value bars. Shot: `--shot x.png 1 2800 1700 fouram|fourampurple`.
- Open (user wishes 17.12.): city view behind docked plugins (mockup D4WN-City-Background sent, waiting OK); D4WN KIT / ERROR KIT sound editor as a big panel in the lower zone like 4AM (instead of the inspector); 4AM look still to compare with mockup B3. Not released since 1.0.16.

## SHARE (on hold, 17.12.)
- SHARE for 4AM and K1T is built but switched off (no button): src/ui/ShareCard.h (share::open), worker route /share in
  tools/bug-relay/worker.js, one-click setup = homepage repo workflow "D4WN share setup" (needs secret CLOUDFLARE_API_TOKEN).
  To switch on: add the Share control back in FourAmView::build and the Btn id 20 in KitView::build.

## Dawn's live edit (19.12.2026, branch d4wn/hologram-dance, draft PR #21)
- res/hologram_clips.bin: the 18 long (15 s) clips, RGB JPEGs at 8 fps, 240x636, the visible middle of the still
  (x 0.18..0.82, y 0..0.80); baked by a script from the uploaded clips (original colours, only the black grain removed)
- src/ui/HoloDirector.h: the director (pure C++, tests/holo_test.cpp): takes enter mid-clip, cut on bar lines with a
  glitch, moods flow/normal/frenzy picked from drums + tempo with surprises; idle scenes when stopped
- Hologram.cpp: her own beat counter (song loops do not restart takes), frame blending, glitch cut effect
- Also on this branch: the audio thread reads the tempo from songBpm() (Common.h) - dragging the BPM while a beat
  played froze D4WN; uncaught exceptions write crash.txt; the log says "D4WN closed normally"
- Next: the user tests the Windows build; then merge PR #21 and release 2.8 (the short clips are left out for now)

- 19.12.2026: Dawn live edit + tempo freeze fix released as 2.9 (PR #21). An early release run left an empty release v2.8 without files (this session may not delete releases): delete it by hand on GitHub if wanted. Dawn is seen down to just below the knees (danceArea fit 0.80); clips: tools/bake.py, 396x578, 15 fps, pack in four pieces res/hologram_clips_1..4.bin. Since 22.12.2026 they are no longer compiled in: CMake joins them to dance-<hash>.pack next to the program (Mac: Resources), releases carry D4WN-x.y-update-<W|M|L>-<hash> without it, P0RT4L keeps the installed pack (homepage tools/hub_catalog.py pick_updates).
- 19.12.2026: IDEA menu released as 3.0 (PR #22): src/Ideas.cpp (18 genres as data: drum rows, bass/chord styles, lead rhythm, kit style, mood, 4AM sound), Session::IdeaChoice, IdeaPanel in TrackView.cpp (choice saved in Documents/D4WN/idea.txt), self-test x ideas (+ ideamenu writes /tmp/ideamenu.png).
- 20.12.2026: released up to 3.7. NEXT (Mo 21.12., first thing): songs folder settable - SETUP > "Songs folder…" as the default for new songs (Session::songsFolder() is fixed Documents/D4WN today), start screen shows the path under DEFAULT. Then VST/AU "as is" (bug bot reply, homepage + Discord line).

## BEAT mit TRACKs Haenden, DICHT (22.12.2026)
- `src/ui/BeatHands.cpp`: BEAT leiht sich ein unsichtbares `Arrange` (`geo` = BEATs Geometrie). Clips, Werkzeuge, ARRANGER, CHORDS, + TRACK, Drag & Drop laufen dadurch mit demselben Code wie in TRACK. Neues in TRACK kommt in BEAT meist von selbst mit; `beatgrid` testet beides.
- SWTD Link mit Song: `syncLinkPatterns`, `layOutLinkSong` in Session.cpp. Clip-Properties `d4wnPat` (Pattern der Maschine), `d4wnOff` (stumme Stimmen des Teils). Noten auf MIDI-Kanal = Pattern + 1. Test: `D4WN_KIT=<DICHT.vst3> ... --shot x.png 0 1600 900 x songlink` mit virtueller Soundkarte.
- Naechster Schritt: dieselbe Verbindung in die anderen Drum Machines (Maschine schreibt `swtd::link::whole`, versteht `readHost`, ergaenzt Details selbst).

## 23.12.2026: 8.1, 8.2, four poses
- 8.1: NOTE FX (src/NoteFx.h engine, NoteFxPlugin.h, ui/NoteFxView.h), song packs (src/SongPack.cpp), VST3 <-> AU state (src/StateBridge.h + engine patch `d4wnStateBridge`).
- 8.2: the OpenGL check asks only once the context is there (since 3.5 every Mac/Linux drew on the CPU); LIGHT GRAPHICS (ui/Light.h, ui/LightJudge.h, tests/light_test.cpp); the inspector no longer redraws the hologram. Load test: `D4WN_MOVE=load:6 D4WN_MOVER=<vst3> ... --shot`.
- Four quiet poses: `tools/addclips.py` adds clips to the pack without touching the old ones; pool flag 32 = own pose (glitch in and out). Picture: `--shot x.png 1 1200 800 x holoposes`.
- Not tested on a real Mac: the graphics card fix, AU songs.

## 23.12.2026 evening: automation by hand
- `Session::byHand` + engine patch `d4wnHand` / `d4wnByItself`: a knob the plugin moves by itself (sequencer, pattern, kit) never writes automation, never switches it off, never moves the A lane. A hand = a gesture of the plugin, a controller's CC in the last 500 ms, or (plugins without gestures) a pressed mouse button. Test: `D4WN_MOVER=<vst3> ... --shot x.png 1 1200 800 x autoself` (`oldway` = the behaviour before).
- Small windows (MacBook): check every view with `--shot x.png <view> 1280 690 x` and 1100 640. LIVE: `LiveView::room()`. Mac texts: `theme::keys` turns Ctrl into Cmd in print() and menus.
- The LOOP button keeps its arrow (no word on it), shown in the simple view too, key O / numpad divide (`Session::toggleLoop`). Test: hook `loopbutton`.

## 23.12.2026 night: several drum machines
- `Session::addMachine`: a machine goes into a free rack (`rackIsFree`: K1T without a step), else a BEAT track of its own. The SWTD Link belongs to the selected rack: `rackPicked` relinks on every change (`linkMemory` keeps hashes of the others), `rackInFront` follows the machine window in use. Test: `D4WN_MACHINES=<vst3>:<vst3> ... --shot x.png 0 1600 960 x machines`.

## 24.12.2026: plugin search
- `src/PluginScan.h`: helper connection closed before its members go, second look in a fresh helper, no stale answers after a cancel, helper ends quietly outside Windows. FOLDER scans formats one by one. Test: `D4WN_BAD=<folder of broken vst3> D4WN_GOOD=<vst3> ... scanstress`. The reported crash (no system or plugin named) was not reproduced on Linux: ask for crash.txt.

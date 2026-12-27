# HANDOFF - D4WN, up to 11.6 (kept for where things live; the state is in the HANDOFF.md of the repository)

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge, `test` builds
> Windows only. The Discord post: announcements/queue/ on the homepage with `<!-- wait: D4WN >10.5 -->` (queue/README.txt), the postman sends it.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Where every part lives (city, mixer, mastering, SAY IT, FOLLOW, BodyFx, D1GG3R, BL1ND, F1N1SH, cards, two keyboards, plugin search): docs/history/HANDOFF-to-10.5.md.
Everything older: docs/history/HANDOFF-to-9.2.md.

## State, 25.12.2026
- 10.7 (panel pictures, wish #393; https on Linux) is out.

## The panel pictures
- src/ui/PanelPics.h: hovering over one of our plugins (menus through `addPluginItem`, the shelf) shows its panel. The list and the pictures are the homepage's (hub.json, as P0RT4L), so a new plugin
  or a new GUI needs nothing in here. Kept small in the app folder (`panels`). No web, no picture. Self-test `panels`; with real pictures: `panels panelspic`, D4WN_PANELS=<a hub.json>.
- Windows, empty up to 11.3: without `setOpaque (true)` the card showed its frame on the SCREEN but not the picture (JUCE 9 + Direct2D), while every snapshot was right. Changing how the picture is
  made (11.0, 11.1) could not help. Why JUCE does it is not known; SETUP is see-through too and is fine there (looked at on the screen). Measured on a real Windows screen, nine variants; WinGpu.cpp `d4wnColourOnScreen` is the test for it (`panels`, runs on Windows in every build).
- 4AM draws its own (`PanelPics::own`, MainView::draw4am), so it always shows the look it has now.

## The panels without the noise (25.12.2026): 4AM in 10.8, K1T / STIMMBRUCH / NOTE FX in the version after it
- Decided: the design of 4AM, K1T, STIMMBRUCH and the NOTE FX STAYS (a new look for 4AM was turned down). Only grain, colour shift, torn lines and scratches are gone (NightLook.h: `nightBloom`).
  Pictures: `D4WN_4AMRAW=x.png D4WN --shot y.png 1 1600 1000 fouram|fourampurple [concrete] [allon]`, `x kitpanel`, `x voicepanel`, `x notefx nfx0`.
- The real hub.json and its pictures were loaded on a Windows runner on 26.12.: works.
- Linux has https now (NEEDS_CURL, looked for at run time); before, BUG and SHARE ended on the clipboard there.

## The BEAT link: which patterns are free (26.12.2026)
- A machine says in `taken` (SwtdLink.h) which patterns no clip may get: they fit no grid, or it has fewer than 16. `Session::freeLinkPattern` skips them. Untouched factory patterns count as free
  (MF FRANZBAER, HEXENKESSEL, DRUMFRUIT; `hostUses` keeps those a clip plays). New versions of eight machines, branch `d4wn-link` in each repo.
- Tests: self-test `beatlink` here (with and without `beatfresh`, D4WN_KIT=<the .vst3>), group `link` in swtd-common's standard test. HERZRASEN, ENDEGELAENDE, DICHT, PILSNER-23 needed nothing.
- Linux only so far, with a null sound card. Once, on the first start of DAUERWELLE, `beatlink` found the clip without a pattern; eight runs after that were fine.

## MIDI ports: NOTES | KNOBS | SYNC (26.12.2026, wish: like the MPC's MIDI / Sync page)
- src/ClockIn.h: which switch lets which message in, and the reading of a clock (a line through the last 96 ticks). The engine asks before a message goes to the tracks
  (tools/engine_patch.cmake, `PhysicalMidiInputDevice::d4wnFilter`, `d4wnUse`). Kept in controllers.txt as `use:<port>`, the master as `clockFrom`; `off:<port>` from before still counts.
- `Session::ClockFollow` (Session.cpp): START plays from the beat, never cutting off the first kick, and catches up with the engine's speed compensation; more than 150 ms off: it jumps. A song with tempo
  changes follows START / STOP only. While recording nothing is pulled.
- Self-tests: `midiuse` (in every build), `midiuse follow` (needs a sound card in real time: pulseaudio with a null sink; 7 ms at the most), `midiuse midipic` (pictures of the page in /tmp).
- Not tried with a real device. No offset in ms yet, if a device should sound early or late.

## The STAGE of the LIVE page (26.12.2026)
- src/ui/LiveStage: FIELDS, twelve XY fields (PerformFx.h: what X and Y do, `reading`), PLAY / HOLD / LOOP, `until`: the beat an effect lets go by itself. src/ui/StageRows: GRID, the rows. src/StageGrid.h: its blocks as text,
  kept in PerformPlugin's state (`stageGrid`, `stageOn`, `stageBank`). Who holds an effect (mouse, grid, controller pad) is decided in ONE place, PerformPlugin::hold, in the audio.
- The look (decided 26.12.: "more Blade Runner, not a toy"): two lamps for the whole page, `LiveStage::cold()` and `hot()`. Cold is at rest, sodium orange is held or playing, clips included. No candy colours, no round
  corners, no neon outlines. src/ui/StageLight.h draws the twelve scenes as light, pure C++: `tools/stage_scenes.cpp` shows them all in a second, without D4WN.
- The stage's beat (`PerformPlugin::beat`) goes on when the song goes round its loop, so a grid of 16 bars works over a loop of 4; a jump without a loop takes the song's place.
- Tests: `perform` (sound, grid as text), self-test `livegrid` (mouse, bars, painting, UNDO, in time, export). In time only with a sound card. Pictures: `livegrid livestage livestay [fxgrid | keys]`.

## The robot (endurance test)
- `src/Robot.h`: `D4WN --robot seed=7 steps=3000 [plugins=/folder/with/vst3s] [only=hand|song|undo]`. Real mouse and keys on whatever is on the screen, mixed with
  what the buttons call. A mistake: a crash, a hang (90 s), a track without fader or EQ, a song that is not the same after saving and opening.
  `only=undo`: every action has to be one UNDO and one REDO. New parts of D4WN get a line in `buildSongSide()`.
- `tools/robot.sh <D4WN> <first seed> <how many> <steps> [...]`: a home folder of its own, no browser, no file dialog, no Discord (`robotOn()` in RobotOn.h). Never as root on a real home.
- It needs the memory checker (`-fsanitize=address`, clang, about 3 GB per robot): most of what it found does not crash every time. On GitHub: Actions > endurance (by hand, hours, four machines).
- ALSA's null device runs faster than real time: self-tests blind, glide and ideas fail with it. Without any sound card (as on GitHub) all 52 pass. For the robot: pulseaudio with a null sink.
- Rules from what it found: no plain pointer to a track, plugin or knob in a view that has a timer (`te::SafeSelectable`, or held + `getPlugin() == nullptr`); what one click does
  gets one `OneUndoStep` (Common.h), `newUndoStep` inside it instead of `beginNewTransaction`; the engine's own mistakes are fixed in tools/engine_patch.cmake.
- After the last fix: six robots, 2500 steps each, three of them with HERZRASEN, DICHT, KONSEQUENT 73 and TIMEZONE. Only Linux so far, drawn without a graphics card.
- 4AM wrote behind its delay lines after a change to a lower sample rate. The SWTD plugins have not been looked at for the same mistake (a write position that `prepare` does not set back).

## Next: EXTERNAL SYNTH, then RECORD A SYNTH (both agreed on 26.12.2026)
1. **External synth.** RIG stays hidden. `+ TRACK > External synth` (MainView showInstrumentMenu, the empty track's menu in MixView, Ctrl+K) calls `Session::addHardware` with a plain device. In the INSPECTOR (Frame.h, mode
   track) a row more when `isHardware`: MIDI port, channel, sound in (NONE is allowed: then it only sends notes). `setHardwareOut / In`, `setChannel`, latency (`manualAdjustMs`) are there already.
   Found while reading the engine, not fixed yet:
   - Without a sound input no note goes out: `createInsertReturnNode` gives nothing, so no InsertNode is made and the send has no input. Return `makeNode<SilentNode> (2)` there (tools/engine_patch.cmake).
   - The channel sits only on the clips. Live keys go out on the keyboard's channel: change it in `InsertSendNode::process`.
   - `setHardwareOut` has to switch the port on (`setEnabled (true)`), and CONTROLLERS may use the same port for CLOCK.
   - An export can't hear an external synth: say so, and offer to record its sound first.
   - No MIDI port exists on the build machines: the test needs a stand-in output device that keeps what it gets.
2. **RECORD A SYNTH**, a tile on the start screen for everyone: choose the synth, its MIDI port and the sound input, press REC once. D4WN plays every note itself, records, and packs the files as C0PYC4T needs them. Built on 1.
   First read C0PYC4T (add the repo to the chat): its TWIN SCAN plan (which notes, how long) and its file format; share that code instead of writing it again. Show the plan before building. First test: a Take 5.

## Open
- H4ND has the same crash when it is closed (LinkServer): fixed on branch `fix-close` there, no pull request yet. third_party/h4nd here has the fix already.
- Not tried on a real Windows / Mac: two keyboards, the plugin's card with P0RT4L, H4ND / 3Y3 / T1LT with a real camera or phone, how evenly the city runs.
- F1N1SH doesn't do yet: automation inside the loop, fills. Decided against: T34CH, V1BR4, RIG for now.
- Waiting: jeshuahaparua (crash while scanning VST3s, not reproduced). d4wn-paid-check is open. `wip/holo-groove`: don't merge.

# HANDOFF - D4WN

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge, `test` builds
> Windows only. The Discord post (announcements/ on the homepage) goes out by hand when the release has all 9 files AND the website shows it.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Everything about older parts (SETUP window, PRINT, M1CR0, NOTE FX, SWTD Link, engine patches, self-tests ...): docs/history/HANDOFF-to-9.2.md.

## State, 24.12.2026 late evening
- PR #94 becomes 9.6 (9.5 was PEQUOD). It was approved at 17:35, then WAVE / BEFORE | AFTER / MASTERING were redone on request: approved again at 18:47.
  Homepage part (pictures, manual, announcements/2026-12-d4wn-9.6.md) waits on the homepage branch `d4wn-9.5`: merge it when the release has 9 files, then run "Discord post".
- In it: FOLLOW, city window, folding / wider / moving channels, FX channels by the MASTER, PRE, WAVE, + machine, BEFORE | AFTER, six mastering machines.
- Not tried on a real Windows / Mac: how evenly city, WAVE, machines and BEFORE | AFTER run there, dragging by hand.

## Where things are
- FOLLOW: src/NoteFollow.h (ear + FollowBand), StripEq.h (`follow1/2`: 0 off, 1..6 harmonic), EqDisplay in MixView.cpp. ASSIST leaves a following band alone.
- City: src/ui/CityWindow.*, baked by tools/citywindow (sprites.py, `gcc -O3 -march=native -ffast-math bake.c -o bake -lm`, `./bake 1 24`,
  `pack.py res/city.bin`). Every switchable light is a patch with its "off" picture: 1 room, 2 red eye, 3 big sign, 4 small sign, 5 one letter.
  Decided: no fish, no street, no figure of D4WN in it. Only in the MIX room, from 420 px height. Drops on the glass are wanted here (only here).
- Mixer: MixStrip `foldID` / `wideID` in the track's state, `docked` = FX channels, AddMachine, `MixView::selfCheck()`. PRE = src/PrePlugin.h, made on first use.
- Light: src/ui/LightWave.h (one number per point -> `Lamp` colours it; `across` = one moment of sound, `Sheet::bloom`, `Beat` = screen clock, `Tube` = WAVE).
- MASTERING: src/ui/MasterUnits.h (six machines, 30 pictures a second, at most 27000 points each), metal in MasterPage::paintRack, `MasterPage::check()` in the self-test `duel`.
- BEFORE | AFTER: src/DuelTap.h (audio side, only while watched), src/ui/MasterDuel.h.
- Self-tests: ctest (39); pictures `--shot x.png 2 2000 1300 x mixer2 preopen addopen foldone | city | duel | follow`, film: `city cityfilm` -> /tmp/film.

## Six new parts (chosen 24.12.2026), in this order
1. D1GG3R - built, PR `digg3r` (labels test + hold: waits for his ears on real folders, then hold off). src/SampleMatch.h (plain C++, tests/samplematch_test.cpp),
   Digger in src/ui/SampleBrowser.h, self-test `digger`. Only tested with made-up kicks, snares and hats; weights are in samplematch::distance. Changed how it listens = new `magic`.
2. BL1ND - built, same PR. src/Blind.h (rules, tests/blind_test.cpp), src/ui/BlindWindow.h, button in the CONTROL ROOM (MIX), Session::renderPiece, self-test `blind`.
   Plays straight to the interface's first pair (like the sample preview), not through ALT / PHONES or the speaker trim.
   All six go into this one PR and out as one release when he says so. After every part: push, new Windows test build.
3. F1N1SH - built, same PR. src/Finish.h (the plan: forms, roles, drum lanes; tests/finish_test.cpp), src/SongFinish.cpp (reads the loop, writes the clips),
   src/ui/FinishWindow.h, button next to IDEA + FILE menu entry, self-test `finish`. Repeating patterns and one-clip MIDI get longer, everything else is copied loop by loop.
   Doesn't do yet: automation inside the loop (stays where it was), machines on their own sequencer (the window says so), new notes or fills.
4. T34CH - built, same PR. src/Lessons.h (plain data: a new synth = a new block), src/ui/LessonWindow.h, button beside the docked synth, LEARN in the palette,
   self-test `teach` (D4WN_TEACH=<path to a .vst3> runs its lessons on the real plugin and measures that they sound; done with U-BOOT 1.6 on Linux).
   U-BOOT's cables are not touched by a lesson: a patched cable can change what you hear. Lessons in the plugins themselves: later, through swtd-common.
5. V1BR4 - feel the music: a bass-shaker output and big light per track; the phone as a vibration pad (Android). Needs someone who is deaf or hard of hearing to try it.
6. 3Y3 - play with eyes and voice: a browser app like H4ND that plays D4WN over MIDI (big fields, dwell time; a webcam is not precise). Own repo.

## Missing instruments (24.12.2026, issue #369)
- D4WN closed in the middle of the plugin search = the plugin of that moment was on JUCE's skip list for ever (reproduced with 9.2). `pluginscan::secondChance`
  gives every skipped plugin one more look per file version and D4WN version (plugin-second-look.txt in the D4WN folder).
- `MainView::FolderWatch`: back in front, new .vst3 files start a search. "One missing? FIND PLUGINS" under the shelves, TRY n SKIPPED AGAIN in the plugin window.
- Test `secondlook` (D4WN_NEW=<vst3> installs one while it runs, D4WN_PIC=<png> draws the plugin window). Not tried on a real Windows / Mac.
- Only SWTD plugins are searched by themselves; other makers need FIND PLUGINS > SCAN FOR NEW.

## Open
- BEAT link checked with the released machines (songlink + ALSA null device): HERZRASEN 2.4 passes all. DRUMFRUIT 2.7: steps, own patterns, DAW switch work,
  it has no song and knows no step loudness in between. COLLAPSE 1.6 keeps its state differently, this test can't read it: try by hand. The other six: not checked.
- FOLLOW from MIDI instead of listening (exact, chords): idea, not planned.
- Waiting: jeshuahaparua (crash while scanning VST3s, not reproduced). d4wn-paid-check is open. `wip/holo-groove`: don't merge.

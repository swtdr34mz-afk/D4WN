# HANDOFF - D4WN

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge, `test` builds
> Windows only. The Discord post (announcements/ on the homepage) goes out by hand when the release has all 9 files AND the website shows it.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Everything about older parts (SETUP window, PRINT, M1CR0, NOTE FX, SWTD Link, engine patches, self-tests ...): docs/history/HANDOFF-to-9.2.md.

## State, 24.12.2026 late evening
- PR #98 (new mastering + SAY IT) was approved 24.12. at 21:46 and becomes the version after 9.6. Homepage part: branch `d4wn-9.7` there (manual, MASTERING picture,
  announcement); merge it when the release has 9 files, then run "Discord post" once and close the week plan item d4wn-say-it.
- In 9.6: FOLLOW, city window, folding / wider / moving channels, FX channels by the MASTER, PRE, WAVE, + machine, BEFORE | AFTER, six mastering machines.
- Not tried on a real Windows / Mac: how evenly city, WAVE, machines and BEFORE | AFTER run there, dragging by hand.

## Where things are
- FOLLOW: src/NoteFollow.h (ear + FollowBand), StripEq.h (`follow1/2`: 0 off, 1..6 harmonic), EqDisplay in MixView.cpp. ASSIST leaves a following band alone.
- City: src/ui/CityWindow.*, baked by tools/citywindow (sprites.py, `gcc -O3 -march=native -ffast-math bake.c -o bake -lm`, `./bake 1 24`,
  `pack.py res/city.bin`). Every switchable light is a patch with its "off" picture: 1 room, 2 red eye, 3 big sign, 4 small sign, 5 one letter.
  Decided: no fish, no street, no figure of D4WN in it. Only in the MIX room, from 420 px height. Drops on the glass are wanted here (only here).
- Mixer: MixStrip `foldID` / `wideID` in the track's state, `docked` = FX channels, AddMachine, `MixView::selfCheck()`. PRE = src/PrePlugin.h, made on first use.
- Light: src/ui/LightWave.h (one number per point -> `Lamp` colours it; `across` = one moment of sound, `Sheet::bloom`, `Beat` = screen clock, `Tube` = WAVE).
- MASTERING: src/ui/MasterUnits.h (six machines, 30 pictures a second, at most 27000 points each), metal in MasterPage::paintRack, `MasterPage::check()` in the self-test `duel`.
- LISTEN AND MASTER: src/MasterEar.h (measures) -> MasterMind.h (`materialOf`, `rules`, `settle` = closed loop on 15 s of the mix, three hands compete) -> MasterDsp.h
  (chain, engine 2). MasterClassic.h = the chain up to 9.6 (engine 1), frozen, only for songs mastered with it. `MasterPage::Ears` = which tracks sound.
  Rule: the bass and the punch of the mix must be there afterwards. tests/mind_test.cpp, self-test `listen` (D4WN_WAV=<file> listens to that file).
  Measured with real beats, speech, songs made with IDEA; not with sung vocals or real wind recordings beyond one trumpet.
- SAY IT: src/Say.* (`understand`, no JUCE GUI), src/SayDo.* (look, run), CommandPalette.h; tests/say_test.cpp (203 sentences), self-test `sayit` (D4WN_SAY=<text>).
- BEFORE | AFTER: src/DuelTap.h (audio side, only while watched), src/ui/MasterDuel.h.
- Self-tests: ctest (43); pictures `--shot x.png 2 2000 1300 x mixer2 preopen addopen foldone | city | duel | follow`, film: `city cityfilm` -> /tmp/film.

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

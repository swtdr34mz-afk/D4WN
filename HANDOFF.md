# HANDOFF - D4WN

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge, `test` builds
> Windows only. The Discord post: put it into announcements/queue/ on the homepage with
> `<!-- wait: D4WN >10.2 -->` (queue/README.txt), the postman sends it once the page shows that version.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Everything about older parts (SETUP window, PRINT, M1CR0, NOTE FX, SWTD Link, engine patches, self-tests ...): docs/history/HANDOFF-to-9.2.md.

## State, 25.12.2026
- 9.7 (new mastering + SAY IT) is out everywhere: release with 9 files, homepage (manual, MASTERING pictures), Discord. Nothing of it waits.
- 9.8 (F1N1SH, D1GG3R, BL1ND) is out everywhere: release with 9 files, manual, Discord. Watch for: F1N1SH with real loops, D1GG3R with big real folders.
- Watch for: what people say about LISTEN AND MASTER with sung vocals, wind instruments and dense mixes (tested least).
- In 9.6: FOLLOW, city window, folding / wider / moving channels, FX channels by the MASTER, PRE, WAVE, + machine, BEFORE | AFTER, six mastering machines.
- Not tried on a real Windows / Mac: how evenly city, WAVE, machines and BEFORE | AFTER run there, dragging by hand.

- 9.9 (the darker city) and 10.0 (T34CH gone) are out everywhere: release with 9 files, mixer pictures, manual, one Discord post for both. The homepage tour.mp4 still shows the older city.
- 10.2 to 10.5 are out everywhere: release with 9 files, manual, Discord. 10.4 = two keyboards, 10.5 = the plugin's card (both below).
  Next: what is left on the machines' side, see Open (weekly plan, 8.1.).

## Where things are
- FOLLOW: src/NoteFollow.h (ear + FollowBand), StripEq.h (`follow1/2`: 0 off, 1..6 harmonic), EqDisplay in MixView.cpp. ASSIST leaves a following band alone.
- City: src/ui/CityWindow.*, baked by tools/citywindow (sprites.py, `gcc -O3 -march=native -ffast-math bake.c -o bake -lm`, `./bake 1 24`, `pack.py res/city.bin`).
  Pictures are kept as 255*(v/255)^0.55 (no blocks in the dark), `Pack::night` undoes it. City, drops (own layer), light in the clouds (2), patches = one light off each.
  Drawn: city -> patches -> `paintStorm` -> fades -> drops -> `paintMirrors`. `shine()` = its light on the channels, called after coat().
  Decided: no fish, no street, no traffic (not even far away), only the lights of one car, tiny and far away, every 30 to 90 s on a way of its own (`takeOff`, hidden by towers via `Pack::seen`), no figure, dark (self-test `city`: under 30 of 255 on average), nothing fast in front. Only in the MIX room, from 420 px height.
  Pictures: `x mixer2 city citystorm citysound`, film: `city citysound cityfilm citylook` -> /tmp/film.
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

## Played with the body (chosen 25.12.2026): H4ND, 3Y3, T1LT as NOTE FX - out in 10.1 (25.12.2026)
- src/BodyFx.h: Hub (one socket for the program, 127.0.0.1:47861-47868, third_party/h4nd unchanged), Player (notes, audio thread, silent in an export), Movers (4 movements turn
  knobs, message thread; `to/lo/hi<m>` in the plugin's state). src/ui/BodyFxView.h. Kinds >= notefx::HAND (`isBody`). Self-test `notefx` (+ `h4ndshot` leaves the panel open).
- The page is the published H4ND app, opened with `?d4wn` (branch `d4wn-page` in H4ND: no WHERE TO choice, "your hand plays in D4WN"; has to be live before the release).
  D4WN answers like H4ND LINK does. Self-test with a real browser: `h4ndpage`. Its notes go into MidiCapture (CAPTURE / KEEP THE NOTES).
- 3Y3: page = repo 3Y3, START opens /3Y3/?d4wn. T1LT: page = /t1lt/ on the homepage + tools/t1lt-link
  (Cloudflare Worker, only the meeting point), both online since 25.12.2026. Tests there: tools/t1lt_test.mjs, tools/t1lt_page_test.py, and the page as it is online: workflow "T1LT live check".
- Messages: {"type":"look"|"tilt","v":[4 x 0..1],"chord","pick","hum","pads","freeze","on"}, at least 5 a second; D4WN answers with product "D4WN" and the words for the pads.
- Not tried with a real camera, a real phone, a real browser permission prompt yet; Windows and Mac only built.

## New parts (chosen 24.12.2026): D1GG3R, BL1ND, F1N1SH out in 9.8; 3Y3 is an app of its own
1. D1GG3R - built. src/SampleMatch.h (plain C++, tests/samplematch_test.cpp),
   Digger in src/ui/SampleBrowser.h, self-test `digger`. Only tested with made-up kicks, snares and hats; weights are in samplematch::distance. Changed how it listens = new `magic`.
2. BL1ND - built. src/Blind.h (rules, tests/blind_test.cpp), src/ui/BlindWindow.h, button in the CONTROL ROOM (MIX), Session::renderPiece, self-test `blind`.
   Plays straight to the interface's first pair (like the sample preview), not through ALT / PHONES or the speaker trim.
3. F1N1SH - built. src/Finish.h (the plan: forms, roles, drum lanes; tests/finish_test.cpp), src/SongFinish.cpp (reads the loop, writes the clips),
   src/ui/FinishWindow.h, button next to IDEA + FILE menu entry, self-test `finish`. Repeating patterns and one-clip MIDI get longer, everything else is copied loop by loop.
   Doesn't do yet: automation inside the loop (stays where it was), machines on their own sequencer (the window says so), new notes or fills.
4. T34CH - was in 9.8 only, taken out again on request (24.12.2026 23:55). Don't suggest it again.
5. V1BR4 - dropped (24.12.2026), nothing was built. Don't suggest it again.
6. 3Y3 - play with eyes and voice: a browser app like H4ND that plays D4WN over MIDI (big fields, dwell time; a webcam is not precise). Own repo.

## The plugin's card (25.12.2026)
- A plugin says itself what it is: `swtd-card.json` in the VST3, Contents/Resources. Format, template, check: swtd-common `card/README.md`. src/Card.h reads it (`Session::readCards`: at the
  start, after a search, when D4WN comes back to the front). Only SWTD plugins, by the plugin's name. What is written there counts before every list.
- **No new names in the lists any more** (InstrumentIcons.h, MicroTune.h, SynthTips.h, MasterPage `winds`, `looksSwtd`, `isLinkMachine`, TrigStrip): they are for plugins without a card. A new plugin brings a card,
  an old one gets it with its next normal update, no round over all repositories.
- Shelves are names now (`icons::shelvesOf`): SYNTH INSTR DRUM, the new ones by alphabet, FX. More than fit go on a second row. An empty new shelf goes away.
- Self-test `cards` (made-up plugins with real files; `cardspic2` shows INSTR). First plugin with one: TRAUERKLOSS. Not tried: an update by P0RT4L on a real Windows / Mac.

## Two keyboards (25.12.2026)
- A track can have a keyboard for itself: property `d4wnKeyboard`, `Session::routeKeyboards` (who plays what), `keysMenu` in Frame.h, switches in SETUP (`Ports`, off = `off:<name>` in controllers.txt).
- Self-test `twokeys` (two made-up Launchkeys). Not tried with two real ones on Windows: their names there, and which one shows up as the controller with knobs and pads.

## Missing instruments (24.12.2026, issue #369)
- D4WN closed in the middle of the plugin search = the plugin of that moment was on JUCE's skip list for ever (reproduced with 9.2). `pluginscan::secondChance`
  gives every skipped plugin one more look per file version and D4WN version (plugin-second-look.txt in the D4WN folder).
- `MainView::FolderWatch`: back in front, new .vst3 files start a search. "One missing? FIND PLUGINS" under the shelves, TRY n SKIPPED AGAIN in the plugin window.
- Test `secondlook` (D4WN_NEW=<vst3> installs one while it runs, D4WN_PIC=<png> draws the plugin window). Not tried on a real Windows / Mac.
- Only SWTD plugins are searched by themselves; other makers need FIND PLUGINS > SCAN FOR NEW.

## Open
- Wish from the bug forum (#393, 25.12.2026, approved): in the list for adding a track, hovering over an instrument shows a small picture of its panel. Use the panel pictures that already exist for the homepage and P0RT4L (no new ones), so a new GUI changes it along the same chain.
- BEAT link: all machines checked, 25.12.2026. Self-test `beatlink` (every voice both ways, sound, own pattern, both switches), needs a sound card: `~/.asoundrc` with
  `pcm.!default { type null }`, then `D4WN_KIT=<x.vst3> xvfb-run -a D4WN --shot x.png 0 1600 900 x beatlink beatfresh` (without `beatfresh`: a song that has steps already).
  In a new song all pass: DAMPF, DAUERWELLE, HD-0815, HEXENKESSEL, PILSNER-23, T000R!, HERZRASEN and DRUMFRUIT (songlink). They know normal / accent only: 71 comes back as 100.
  COLLAPSE plays its own patterns itself, on purpose: its tracks have odd lengths that fit no grid.
  Left, in the machines (planned with their next joint update):
  1. A pattern that fits no grid (triplets, random) is not reported, D4WN takes it for a free one and writes over it (HEXENKESSEL 14 + 15, HD-0815 2, T000R!). It has to be
     reported as taken (SwtdLink.h, then `freeLinkPattern`). A song that has steps before the machine comes lands there too: it sounds right and BEAT keeps every step (`yours` in syncLinkPatterns), but they don't show on the panel.
  2. MF FRANZBAER: all 16 factory patterns count as used, so no clip can get a pattern of its own. Untouched ones should count as free (as COLLAPSE does it).
  3. DAMPF: ignores steps for a set that was never used (`setUsed`).
- FOLLOW from MIDI instead of listening (exact, chords): idea, not planned.
- Waiting: jeshuahaparua (crash while scanning VST3s, not reproduced). d4wn-paid-check is open. `wip/holo-groove`: don't merge.

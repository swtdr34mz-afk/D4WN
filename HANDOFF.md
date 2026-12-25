# HANDOFF - D4WN

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge, `test` builds
> Windows only. The Discord post: announcements/queue/ on the homepage with `<!-- wait: D4WN >10.5 -->` (queue/README.txt), the postman sends it.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Where every part lives (city, mixer, mastering, SAY IT, FOLLOW, BodyFx, D1GG3R, BL1ND, F1N1SH, cards, two keyboards, plugin search): docs/history/HANDOFF-to-10.5.md.
Everything older: docs/history/HANDOFF-to-9.2.md.

## State, 25.12.2026
- 10.6 (the endurance test's fixes) went out by itself; its Discord post waits in the homepage's queue.
- The panel pictures (wish #393): branch `d4wn/panel-pictures`, goes out as the next version by itself.

## The panel pictures
- src/ui/PanelPics.h: hovering over one of our plugins (menus through `addPluginItem`, the shelf) shows its panel. The list and the pictures are the homepage's (hub.json, as P0RT4L), so a new plugin
  or a new GUI needs nothing in here. Kept small in the app folder (`panels`). No web, no picture. Self-test `panels`; with real pictures: `panels panelspic`, D4WN_PANELS=<a hub.json>.
- 4AM draws its own (`PanelPics::own`, MainView::draw4am), so it always shows the look it has now.

## 4AM without the noise (25.12.2026), branch `d4wn/4am-look`, PR #109 on `test` + `hold` until approved
- Decided: 4AM's design STAYS (a new look was turned down). Only grain, colour shift, torn lines and scratches are gone (`nightBloom` instead of `nightPost`).
  Pictures: `D4WN_4AMRAW=x.png D4WN --shot y.png 1 1600 1000 fouram|fourampurple [concrete] [allon]`.
- When approved: take off `test` and `hold`; new pictures where 4AM is seen (homepage, manual). K1T, STIMMBRUCH, NOTE FX still have the noise.

- The real hub.json was not reachable from here (tried with files, and https with another page): look once in the finished 10.7.
- Linux has https now (NEEDS_CURL, looked for at run time); before, BUG and SHARE ended on the clipboard there.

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

## Open
- BEAT link, left in the machines (weekly plan, 8.1.): 1. a pattern that fits no grid is not reported, D4WN writes over it (HEXENKESSEL, HD-0815, T000R!); 2. MF FRANZBAER: untouched
  factory patterns should count as free; 3. DAMPF ignores steps for a set never used. Details: docs/history/HANDOFF-to-10.5.md, "Open".
- H4ND has the same crash when it is closed (LinkServer): fixed on branch `fix-close` there, no pull request yet. third_party/h4nd here has the fix already.
- Not tried on a real Windows / Mac: two keyboards, the plugin's card with P0RT4L, H4ND / 3Y3 / T1LT with a real camera or phone, how evenly the city runs.
- F1N1SH doesn't do yet: automation inside the loop, fills. Decided against: T34CH, V1BR4, RIG for now.
- Waiting: jeshuahaparua (crash while scanning VST3s, not reproduced). d4wn-paid-check is open. `wip/holo-groove`: don't merge.

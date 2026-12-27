# HANDOFF - D4WN

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge (a PR's first
> build always makes all three systems). The Discord post: announcements/queue/ on the homepage with `<!-- wait: D4WN >10.5 -->`, the postman sends it.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Where every part lives: docs/history/HANDOFF-to-11.6.md (panel pictures, BEAT link, MIDI ports and SYNC, the STAGE of LIVE, the robot), HANDOFF-to-10.5.md
(city, mixer, mastering, SAY IT, FOLLOW, BodyFx, D1GG3R, BL1ND, F1N1SH, cards, two keyboards, plugin search), HANDOFF-to-9.2.md (older).

## State, 27.12.2026
- 11.7 brings EXTERNAL SYNTH and RECORD A SYNTH (PR #120, given free on 27.12.2026). Its Discord post waits in announcements/queue/ on the homepage, the online manual in a draft PR there (`after-release`).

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

## Open
- Next: nothing agreed.
- Small, found by the robot (undo only, seed 975669, step 2060): REDO after moving the ARRANGER's sections leaves a muted clip 16 beats long that was 12. No crash. Not looked at yet.
- The guard against a plugin's broken message (BazzISM 2) was not in 11.3 to 11.6: the patch looked in a file JUCE 9 no longer has, and only warned. In 11.7 it is there, and a miss stops the build.
- H4ND has a crash when it is closed (LinkServer): fixed on branch `fix-close` there, no pull request yet. third_party/h4nd here has the fix.
- Not tried on a real Windows / Mac: two keyboards, the plugin's card with P0RT4L, H4ND / 3Y3 / T1LT with a real camera or phone, how evenly the city runs, SYNC with a real device.
- F1N1SH doesn't do yet: automation inside the loop, fills. Decided against: T34CH, V1BR4, RIG for now.
- Waiting: "no volume" (#398, asked back), a crash while scanning VST3s (not reproduced). d4wn-paid-check is open. `wip/holo-groove`: don't merge.

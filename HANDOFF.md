# HANDOFF - D4WN

> **Releases:** open the PR and stop. `automerge` merges once the build (Mac included) is green and starts `release` (4.4 -> 4.5, x.9 -> (x+1).0).
> Notes only under `## Unreleased`; nothing there = no release. Never run `release` by hand for a merged PR. Label `hold` stops a merge (a PR's first
> build always makes all three systems). The Discord post: announcements/queue/ on the homepage with `<!-- wait: D4WN >10.5 -->`, the postman sends it.

> **Bugs:** `gh api "repos/swtdr34mz-afk/swtdr34mz-afk.github.io/issues?labels=bug&state=open&per_page=50" --jq '.[]|select(.title|test("D4WN";"i"))|[.number,.title]'`

Where every part lives: docs/history/HANDOFF-to-11.7.md (EXTERNAL SYNTH, RECORD A SYNTH with C0PYC4T, lent MIDI ports), HANDOFF-to-11.6.md (panel pictures, BEAT link, MIDI ports and SYNC, the STAGE of LIVE, the robot), HANDOFF-to-10.5.md
(city, mixer, mastering, SAY IT, FOLLOW, BodyFx, D1GG3R, BL1ND, F1N1SH, cards, two keyboards, plugin search), HANDOFF-to-9.2.md (older).

## State, 2.1.2027
- 17.7 is out: PHONE LINK, CRATE, the two bars, WARP / HAND / COLOUR, recording audio, external synths. Not tried: a real sound card, a real external synth, a real phone.
- Next, offered: the keys inside MIX, LIVE and the inspector in the look of the bars (`theme::cap` still has the halo); PHONE easier to find, it is only a small word at the bottom right.

## State, 28.12.2026
- 11.7 (EXTERNAL SYNTH, RECORD A SYNTH) is out, with its post and the online manual.
- After 12.7: the wave while recording (src/ui/LiveWave.h, in TRACK `paintLiveWave`, BEAT, LIVE slots), one click on a track only selects, double-click opens its synth (`openLower`), PLAY and STOP each with its own answer (`onPlayMode`), Del goes on to the next track, songs brought back stay "not saved" (`restoreAutosave`).
- LEFT | BOTTOM | RIGHT, three switches left of TRACK (`paneL/B/R`, `MainView::toggleZone`; dark in rooms without that side). Closing the inspector just closes it: Dawn's exit (Goodbye.h, 12.8 - 13.6) was taken out on 28 Dec, do not bring it back.
- After 12.5: comping by dragging (`compRange`, `mendTakes`, cuts of its own marked `d4wnCut`), `setNotesFrom` (engine patch: Send/Return before the plugins), monitor (`d4wnMonitor`, engine patch) and mono inputs (`describeWaveDevices` in Main.cpp), drops at the mouse (JUCE patch), test `hands` (TestTakes.h).
- Time signatures (after 14.6, asked for by two users): `src/Bars.h` is the only place that knows bars. NEVER divide beats by 4 to find a bar: `bars::at / floorTo / ceilTo / snap / lines / span`. A beat is a quarter in every signature (`lengthOfOneBeatDependsOnTimeSignature` false + engine patch "bars in quarters"), changes only on bar lines (`bars::write`), the audio thread reads `SongBars`. A page of steps = `Session::barSteps()`. IDEA thinks in 4/4 and is folded into the bar. DICHT's laid-out song stays 4/4. Test `bars` (TestBars.h).
- The playhead can be dragged (`src/ui/HeadHand.h`, `Arrange::onHead`, `BeatGrid::onPlayhead`): clip edges, fades, takes and curves under its line win, a click without moving goes on to what lies under it. In BEAT only by its grip, the steps want the mouse. Down / up zooms around it (`glide`, driven by the drag repeat and `frame`; after letting go it runs out, `coast`).
- A picture of TRACK looks its rows up once (`Arrange::allRows`, `rowsNow`): never call `s.tracks()` or `findClipForID` per clip in `paint`. Test `zoomcost` prints the ms per picture.
- MY TEMPLATES (FILE > Save as template, MINE on the start screen): the end of src/SongPack.cpp, src/ui/TemplateCard.h, `StartCard` in MainView.cpp. A template is a pack (`writePack`) called .d4wntemplate in D4WN's folder, `about.txt` in it is what its tile shows. ONLY THE TRACKS strips a copy of the song's tree (`emptyTheTracks`, one empty pattern per drum track), never the song. A new song nobody saves takes its samples with it (`freshAudio`). Test `templates` (TestTemplates.h).
- D4WN has no homepage card, so its releases are never announced by themselves: write a post into the homepage's `announcements/queue/`.
- Decided against (asked for by a user): a second tool while Ctrl is held (Ctrl zooms and selects).
- After 12.3: Dawn's clips are AV1 (`res/dawn_clips.bin`, 23 MB for 29 clips instead of 99; `tools/addclips.py`, `src/ui/DawnClips.h`, decoder `third_party/dav1d` in plain C, test `clips`). Linux picks its size by the dpi of the screen (`uiSizeByDpi`), the tour has A - / A +.
- 11.8 brought the loading screen, 12.0 makes it minimal: the sign on black, no city (the city version is in v11.8). Post and manual picture: draft PR on the homepage (`after-release`).

## 4AM (1.1.2027)
- Two engines: src/FourAmFirst.h = the one up to 16.7, frozen (songs and presets without `sound` in their state), src/FourAmDsp.h = today's (`sound` 2). Defaults in `info()` are part of songs: never change one. New knobs need a default that only matters for `sound` 2.
- Macros: `fouram::Map` (up to 8 knobs each, by how much, and the home place), text in the state as `macros`, per factory sound in `factoryPresets()`, else `usualMap()`.
- Panel: FourAmView.h, pages MACROS and SOUND; the look (sheet B3) stays. Macro pictures are drawn over the finished panel (`drawMacro`) and only while something sounds, turns or learns.
- LEARN on a 4AM knob is kept in the controller settings (`4amKnob0..7`), not in the song. Self-test `fouramtest` (app_4am) writes 4am-*.png.

## PROGRAM ICON
- `python3 tools/app_icon.py` writes resources/d4wn-icon.png and d4wn.ico from the shapes of the start screen (StartPicture.h); `--sheet x.png` shows all sizes. Never scale one picture down: small sizes are drawn thicker. (`--appicon` in Main.cpp is the old sun.)

## THE BARS (1 Jan 2027, asked for: tidy, transport at the bottom as in Cubase, Blade Runner colours)
- `TopBar` owns all buttons. `resized` = the bar at the top (FILE SETUP PRO, UNDO, rooms), its `middle` is for `TrackView::Tools` (placed by `MainView::resized`, laid out in `Tools::lay`). `TopBar::dock` = the transport and the display at the bottom (`layDock`, `paintDock`).
- The look: `CapButton::flat` + `theme::group` (one dark field for what belongs together) + `theme::flat` / `flatInk` (a neon sign only while it is on). Colours: SODIUM tools, PRE, CLICK, the position; VIOLET loop; TEAL play; RUST automation; MAGENTA PRO, KEYS, IDEA; GLOW the rest. New buttons in the bars: never `cap`, never a frame of their own.
- Every button that can do more has an arrow with a menu about itself (`mores`, `playMenu` ... `autoMenu`). Nobody finds a right-click: never put something only there. Nothing disappears when it is switched off. Everything fits from 1100 px on (test `hands`, "the bars at").
- The sign at the left is the program's icon (res/mark.png). No sun, no name.
- One quantize grid for AUTO Q and QUANTIZE (`autoQuantizeGrid`, `addQuantizeGrids`), `Session::quantizeNotes` does the work, `isQuantizeKey` = Q, Ctrl+Q, Alt+Q.

## WARP, HAND, COLOUR, and MUTE / SOLO / READ / WRITE for all tracks
- Tools: `Arrange::Tool`, hand = 10, pull = WARP, tint = COLOUR (9 is NOTES' line); order in the bar: `allTools()`, room: `Tools::lay` (small windows lose HAND and WARP first, keys 9 and 0 stay). The four switches: `allSwitch` / `pressAll`, drawn in the corner over the track names.
- WARP: src/Warp.h/.cpp, the engine's warp markers in the clip. `base` adds a pin at both visible ends. `write` makes the engine's marker list itself before the engine looks: made by the engine it is an UNDO step, and taken back the engine wrote into a list of no song.
- Time stretch: src/StretchDsp.h (own, no JUCE, tests/stretch_test.cpp), put in by src/Stretch.cpp through `d4wnStretch` (tools/engine_patch.cmake). All stretched, warped and tempo-following clips go through it, only clips with another pitch use the engine's.
- Waves in TRACK and BEAT are drawn from the recording, pin by pin (src/ui/ClipWave.h). An export waits for files that are still being made (`stillMaking`).
- Test `handtools` listens to all of it. Next wish from the same message: nothing open, Cubase's other tools were not asked for.

## CRATE (asked for: the song's patterns beside the instruments, but not FL's look or word)
- src/Crate.h/.cpp: `look` reads the song, two clips are one record when they sound the same on the same track (`signature`). `keep` is called where a person deletes (`deleteClips`, `eraseClip`), it lies in the song as D4WNCRATE and goes away with UNDO. src/ui/CrateView.h: cards and hearing one (`Ear`). Drag id `crate:<sig>`, `Arrange::crateOver`. Test `crate`.
- The right side is `TrackView::side`: 0 INSTRUMENTS, 1 CONTROL ROOM, 2 CRATE.
- Known: a plugin's panel opened for the first time shows itself for up to 0.2 s in its own size before it takes D4WN's (Windows, every size but the one it opens with). The film test lets the first swap pass.

## DAWN HEARS (src/Ears.h)
- `ears::In::feed` in the last plugin of the master (Safety.h) measures, `ears::Ears` in Hologram.cpp finds music, tempo and beat. While the song plays she keeps the song's beat; while it stands she dances to what she hears. Tests: `ears` (ears_test.cpp), `dawnhears` (TestEars.h).

## IDEA
- src/Ideas.cpp: `Genre` table (new genres at the END, the saved choice is an index), `ideaWords` reads what is typed (words it does not know come back, never guess in silence), `ideaFit` / `ideaOnto` = the track one is on, `partFor` = what an instrument is for (its card, SynthTips, a table). Guitar music (`rock`): lane 2 is the ride, 7 the crash; LUFTGITARRE and MOLLOCH get key switches (24 open, 25 palm mute).
- A genre's name always wins; `scenes` (a place, a time) only count when no name is there. Ruled out (`no drums`): `no` and `gone` in `ideaWords`. `isWord` takes a word with its endings, so lists need the stem only.
- Self-tests: in `ideas` (TestIdea.h); `ideareal plugins=/folder` plays every guitar genre on the real plugins and writes WAVs.
- The bottom area: a height pulled by hand is kept to the pixel (`byHand`, `heightOf`: NOTES is one tab). Tests: `hands`, "bottom:".

## SAY IT, sentences in Ctrl+K (Say.h understands, SayDo.cpp does, tests/say_test.cpp)
- Decided (1.1.2027): no AI in D4WN, the rules do it. Three models on the user's own computer were tried, the best got 22 of 30 free sentences, the rules now 29 (docs/AI-TEST.md).
- A wrong plan is worse than none: one unknown word may be left over and is shown, two are refused, `remove` takes none. A new rule needs its sentence in say_test.cpp AND one that must stay a search ("mud", "space").
- `Song::last` = what "it" means in the second half of a sentence. Names of several words are made one word first, so "Gitarre links" is no direction. Verb::assist is done by the window (`openPalette`), not by SayDo.

## PANELS OF PLUGINS BELOW
- `DockedPlugin` keeps up to 6 panels hidden (`kept`) and swaps them; the one before goes only when the next one stands. A plugin has ONE panel: whoever opens it elsewhere calls `DockedPlugin::letGo`; the engine calls it before it unloads a plugin (engine patch `d4wnUnloads`). A panel is sized again only when its room changed (`Fit`): never ask it for its shape again, a pixel is lost each time.
- Keys: `TrackView::keysStayHere` gives the keyboard back after a panel opened; WinKeys.cpp `isDeaf` = windows where JUCE hears nothing (also the frame it makes for a VST3).
- FLOAT = `FloatPanel::goOut`, a desktop window owned by D4WN's (floats.txt keeps its place). `openPluginWindow` asks `floatFrontHook` first.
- Self-test `panelswap plugins=/folder` films the screen while tracks are clicked; it runs in every pull request on Windows and Linux with BRUMMBAER and BADUMTSSS.
- LEFT / RIGHT (`placeBeside`): the arrangement keeps its whole height and the panel stands on it; `coveredBelow` gives the rows room to be pulled out from behind it. Less than 180 px beside it: the whole width. Not in BEAT.

## NOTES, the note editor (`PianoRoll`; asked for: behave like Cubase's Key Editor)
- src/ui/NoteEditor.cpp (picture, selected notes), NoteHands.cpp (tools, mouse, keys, bars, zoom, ruler), NoteLanes.cpp (velocity, controllers, automation). Tool numbers are TRACK's, 9 is LINE.
- Decided: the arrow never draws by a click (double-click or alt does), right-click = toolbox and menu, **alt + right-click deletes**, held and dragged too.
- Beats in there are the clip's own: `span()` says where they lie in the song (a clip cut on its left, a looped clip). Never use the clip's start for that.
- Lanes are kept with the track (`d4wnNoteLanes`); a knob's lane IS the track's automation curve. Self-test `notetools` (TestNotes.h), in the app tests as app_notes; `D4WN_MENU=1` opens a real window for a picture of the menu.

## THE MIXER ON ANY CONTROLLER (asked for on Discord)
- src/MixMap.h: the table the MIDI threads read (ClockIn.h `take`, every message of a real port, whatever track is selected). src/MixMap.cpp: teaching, settings (`mixer` in the controller settings, by the device's name, not in the song), pick-up, banks. Launchkey 49 / 61 faders still come through Surface.h.
- Known layouts only when they are documented: nanoKONTROL2. Not driven: motor faders, lamps. Not tried with real hardware. Self-test `mixfaders` (app_faders), also `Session::slotsToArrangement` (LIVE's clips and scenes into the arrangement).

## PHONE LINK (after 16.8)
- src/PhoneServer.h the line (one port from 47720 on, HTTP page + WebSocket, key in the QR code, knows nothing of D4WN), src/PhoneLink.* what the phone is told (25 Hz) and what its hands do, res/phone.html the page (all five), src/ui/PhoneCard.h the card.
- Values from a finger walk to their new place (`PhoneLink::walk / step`), as long as the finger took to get there; discrete ones are set at once. Test `phoneglide` listens for scratches: `phoneraw` = also as they came in, `plugins=/folder` = with VST3s, `synths` = only those.
- Which eight knobs a phone and a controller get: `bestKnobs` in Session.cpp, word by word, the best word first. "eq" is in "frequency".
- Everything a phone holds (notes, effects) is let go when it is gone or another song comes. A new action = one line in `PhoneLink::handle` and a button in the page. Fields that come from the phone are never trusted (ranges, track ids).
- Test `phonelink` (TestPhone.h, app_phone); `phoneserve=90` plays a little song for a real browser, address in phone-url.txt. Not tried on a real phone: screen staying awake, firewalls of Windows and Mac.
- `Session::monitor()` is an undo step of its own ("monitor") and `stepBack` goes past it.
## REAL SYNTHS ON THE INTERFACE
- The MIDI clock counts on when the graph is built anew (engine patch "the clock goes on"): never let `MidiOutputDeviceInstance::prepareToPlay` reset it. Self-test `inputs` (TestInputs.h, app_inputs): ticks and live sound while tracks are picked, and the card + TRACK > AUDIO INPUT with 32 inputs.

## PICTURES OF THE ROOMS
- `D4WN --shot x.png 1 1600 960 x docpics` makes all of them in one go, of the same song (src/TestDocPics.h): docs/*.png here, manuals/d4wn on the homepage. Run it after every change to the look.

## LIT KEYS OF THE BARS
- All drawn by `theme::flat` (Theme.cpp): no light around the key, the tube 3 to 4 px above the lower edge (wanted, 2.1.2027). Don't bring the halo back.
- `theme::print` draws the menu arrow for a text that ends in " v". INSTRUMENTS has the keys of CRATE. Still in the old look (`theme::cap`, filled, with a halo): the keys inside MIX, LIVE, the inspector.

## RECORDING AUDIO (1.1.2027, a user's report: wild things in a loop, late, external synth overwrites)
- The engine cut looped takes from the playhead and the blocks' time, several ways wrong; all in tools/engine_patch.cmake (WaveInputDevice.cpp: `d4wnLead`, `d4wnRounds`, first block, punch-in in a loop). Never correct a place once more in Session.cpp.
- `Session::afterTake()` sorts the takes (newest heard, older in lanes, REPLACE / ONE TAKE remove), its UNDO step stays open for the engine's late changes (`afterTakeStep`, `stepBack`).
- A new list of MIDI devices waits for the end of a take (patch in DeviceManager.cpp): it took the graph and the recording with it.
- External synths: `ExternalPart` (song, loop, open until STOP), `placeExternalSound` leaves what lies elsewhere.
- Self-test `audiorec` (TestAudioRec.h, 5 min): a sound card whose output is cabled into its input (`TestCard::cable`), every mode, sample by sample. Run it after every change to recording, loop, count-in or the master. Not tried with a real sound card. Other cards: `D4WN_CARD="44100 441"` (rate, buffer); ran with 64 to 2048 samples and 44.1 to 96 kHz, all exact.

## RECORDING MIDI
- A take that begins before 0 (count-in at bar 1, punch-in a 16th early) was a 16th late in the engine: engine patch "no clip starts before the song". Never correct it once more in Session.cpp.
- The engine stamps notes one output delay late, one block early: `applyMidiTiming` takes both off, plus the delay one hears with. `midiTimingMs` is only the last of them.
- With PRE the recording runs from the first count on (`countInTick`: its start can take a second on a busy screen, then the first hit was lost), `snapTake` cuts it back; with an audio track armed only a 16th before (the engine cuts looped takes from where the file began); engine patch "a hit just before the 1 is the 1".
- MERGE: `Session::landTake()` puts what was played into the one clip, at every round and at the end; over a pattern with steps it becomes steps. `armForRecord()`: the track one is on, unless R was pressed (`autoArmed` = REC's own arming).
- Self-test `miditake` plays keys while the song runs (Linux with ALSA's null card, see CMakeLists.txt): run it after every change to recording, count-in or loop. Clips from track to track: in `hands`, lines "clips:".

## PHOTOS of other makers' plugins (30.12.2026, asked for on YouTube)
- src/ui/PluginPhotos.h: the card of the panel pictures (PanelPics.h) for plugins that are not ours; `pictureOf (desc)` says which. Own photo first (app folder, `photos`), else the maker's Snapshots in the VST3. Taken once, 1.2 s after its panel opened, when two looks are alike and not empty (src/PhotoJudge.h, test `photo`); a newer plugin file: again. Icons on the shelf stay icons: wanted.
- The look itself, `grabPanel`: Windows from the screen (WinKeys.cpp; sees OpenGL, nothing may lie over it), Mac the view draws itself (MacGrab.mm; no screen recording right wanted, so panels on the graphics card stay without a photo), Linux XGrab.cpp.
- Seen on the way, not touched: `ExternalPlugin::createEditor` makes the ENGINE's AudioProcessorEditorContentComp, so ours in PluginWindow.h (`fitToScreen`, `restoreEditorSize`) is never used for a window of its own.
- Self-test `photos plugins=/folder`, in every pull request's build with free plugins; the photos are in the build's files (shots/photos).

- Mac, panels on the graphics card and Audio Units v3: `fromOwnWindow` reads D4WN's OWN window (CGWindowListCreateImage, no question from macOS for that; never ScreenCaptureKit, any call to it asks). Not from macOS 27 on. The Mac build tries it with a panel on the graphics card and counts macOS's questions (0 on 1.1.2027); not seen on a user's Mac yet.

## ONE PLUGIN, TWO FORMATS; FORGET; WAVE ON A LAPTOP (1.1.2027, two users' reports)
- `pick` in Session.cpp: ours once (`formatRank`: VST3, AU, LV2; one hidden by hand comes last), others both with `formatIfTwice`. Test in `shelves`.
- `forgetMenu` (TrackView.cpp) lists only what was taught (`controllerTaught`, `forgetController`; "off" in the settings = do not learn knobs by yourself again). Test in `learn`.
- WAVE: setting 1 = by itself on tall screens, 2 = clicked, then EQ and inserts give room (`waveLeast`). `pressFold` goes by what one sees. Test `waveTest` in `hands`, 740 to 1200 high.
- BEAT: `BeatGrid::showSynth`. Test in `hands`, lines "BEAT:".

## STIMMBRUCH (built in, and a plugin of its own: github.com/swtdr34mz-afk/STIMMBRUCH)
- The engine is third_party/stimmbruch (Tuner.h tunes, KeyEar.h hears keys, Bend.h is the BEND knob: what happens is drawn from the place in the song, so it repeats): the same files as in the plugin's `dsp/`. Fix there, copy here. Tests: tests/voice_test.cpp, self-test `voicetune`.
- The key: `Session::feedVoices()` lays chords, MIDI notes and what src/SongEar.h heard in the audio files (background thread, once per file) along the beats, `voice::keysOf` finds the way through the keys. Tracks with STIMMBRUCH are left out, drum notes too. HEARS (state `hears`, `hearsTrack()`): one track alone, muted or not; gone track = the whole song. An export waits for the ear.
- Old songs: no `vibrato` in the song: 0 if RETUNE was HARD, else 1. `range` (LOW/MID/HIGH) is gone.
- The panel still has the night look; the plugin has one of its own.

## START SCREEN (called "loading screen" in D4WN and in public texts: "start screen" is the one with the projects)
- src/ui/StartPicture.h: D, W, N, their shadows and cuts are the layers of the SVG on the homepage (index.html, `d4xL`): change both together. Only a picture, `render (image, seconds, how far, line, done)`, same seconds = same picture, about 11 ms on one slow core at 1120 x 560. 
- src/ui/StartScreen.h: the loading in steps (`startWithScreen` in Main.cpp) on the message thread, the picture on its own thread. The bar never runs ahead of the loading. Whatever happens, `open()` comes.
- Windows: that thread owns a layered window (src/WinStart.cpp). Mac, Linux: a JUCE window; its clock waits while the message thread loads.
- D4WN's own window goes on the desktop in `Window::open()`, not before: JUCE shows it as soon as it is resizable. Messages after the start go through `afterOpening` (Common.h), or they land in front of the start screen.
- Not with `--shot`, `--robot`, `--export` ... Start test: `D4WN_SMOKE=12` ends with 4 if the window isn't open or the screen wasn't there; Windows takes pictures of the real screen (shots/ in the build's files). Self-test `startpic`.

## A song somebody sent
- `D4WN --song <song.d4wn> <out.wav> [folder with vst3s] [nosolo]` (with xvfb-run): what it lacks, who is on solo or mute, and how loud the export is every ten seconds. The Linux plugins come from their releases. The bug bot's mode `files` fetches what is attached to a bug.
- #442 "opens, but no sound" was a track left on SOLO. Since then: SoloLamp in the display (Views.h), a line when such a song opens, self-test `sololamp`.

## MIDI channels of a keyboard
- src/OneChannel.h (test: tests/onechannel_test.cpp), called for every message of a real MIDI port (ClockIn.h `take`): a keyboard with one channel goes to channel 1, live and into recordings, as drawn clips do. MPE, splits, channel 10, DAW ports and a hardware synth on AS IT IS PLAYED keep theirs.
- Came from #446 (ASYX on a Mac: drawn clips play, keys and REC are silent). Not tried with ASYX itself, the reporter was asked for his channel.
## VOICE DUCK
- src/VoiceDuckDsp.h (who talks, the glide; tests/voiceduck_test.cpp), src/VoiceDuck.h (a second callback on the sound card hears the microphone; settings in voiceduck.settings, not in the song), `Session::tendDuck` (which faders go down), engine patch "voice duck" (the glide in VolumeAndPanPlugin). Returns, groups, the master and the track one hears the microphone through (`isVoiceTrack`) are spared. Its button stays in the top bar once used, on or off (`isKept`), first of the chips so nothing moves it: wanted, do not hide it when it is off. Self-test: in `hands`. Made for: RME Babyface over ASIO, voice on a track, OBS records only D4WN. Not tried with a real interface yet.
## AUTO GAIN
- src/GainMeter.h (the ear, plain C++, tests/gain_test.cpp), src/GainStager (plan and set), src/ui/GainWindow.h. Self-tests `autogain`, `autogainlive` (needs a sound card, ALSA's null will do).
- It listens in the channel's EQ (`lendEar`: an EQ that is off is on for the time being and lets everything through, `d4wnLent` in its state; a copy or a saved song turns it off again) and sets PRE's GAIN. Measured behind PRE, so doing it twice changes nothing.
- Loud parts to -14 / -18 / -23 dB, no peak over target + 12. KEEP MY MIX: the faders go the other way; if one would pass +6 dB, all go down together.
## MATCH
- src/EffectMatch.h (the sums, tests/match_test.cpp), src/Match.cpp (switch and gain are in the plugin's state: `d4wnMatch`, `d4wnMatchDb`; `Tender` runs with tendExternals). Engine patch "match": `d4wnAround` in Plugin::applyToBufferWithAutomation, `d4wnPrepare` makes it, also in the copy an export plays. Self-test `matching`.
- It measures 3 s and stops on purpose: a gain that follows would undo compressors. Knobs with automation or that the plugin moves itself do not start it again. AUTO GAIN does.
- Not tried with bought plugins (Waves, iZotope ...) yet.
## CRACKLE while clicking around
- Picking a track moves the keyboard input and the ChordModePlugin, so the engine builds its graph anew. A plugin node's id was made of everything before it: new ids, the delay lines that line up the tracks (latency) started empty, a gap. Engine patch "ids that stay" (tools/engine_patch.cmake): a plugin's id is its own. Self-test `crackle` (src/TestCrackle.h, `plugins=/folder` for real VST3s; also shows how long the sound card waits).
- Where the old and the new graph do not meet (an effect in or out, a first send, a track deleted, other latency), the engine fades: patch "soft swap" (old graph out over 4 ms, change, shut until the delays are full, in over 8 ms). src/SoftSwap.h says when: never for picking a track or for plugins that are a straight wire (`unheard`: add a new one of that kind there). "soft sends": GainNode ramps over 512 samples. New plugins hear their first 5 ms rising.
- `crackle` now goes through about 50 things one does while playing (views, CONTROL ROOM, windows, new tracks, effects, sends, UNDO): hardest edge under -56 dB each, mostly under -90; and shows how long the picture stands still. A new feature that changes the graph belongs in its list.
- The engine's emergency brake (`setCpuLimitBeforeMuting`, a block of silence at 98 % load) is off: it made a crack out of every short peak.
- How much each room draws: `--shot u.png 1 1600 1000 x ideas uiload` (also `again`, `trackplay`).
## A crash on Windows
- Documents/D4WN: crash.txt (what it wanted to do, on which thread, every address on the stack that lies in a module), crash.dmp (for a debugger; stays there, the bug report does not take it along), d4wn.log (`PLUGIN: loading ...`, `opening the window of ...` before it happens). The build crashes D4WN on purpose (`--crashtest`) and reads them.
- **Addictive Drums 2 (XLN 2.5.2)**: read from the dump of 14.3: on its own drawing thread it hands the NVIDIA driver a picture of 1236 x 736 from memory that is one line or one column short, at the scale 0.8519 that `DockedPlugin` had asked for. Now src/PluginFit.h (`plugfit::into`, test `plugfit`): foreign plugins get exact eighths and whole pixels only, else a taller zone (`heightWanted`) or OWN WINDOW; the log says size and scale. Check with real plugins: `--shot s.png 1 1580 900 x zoneplugins plugins=/folder`. Not confirmed on the real plugin yet; if it still crashes, read the scale in d4wn.log first.
## Open
- "make it better" and the like say nothing in Ctrl+K: there is no plan for it yet.
- **The fresh look at D4WN** (docs/plan/OVERHAUL.md, with pictures) is built, all four steps. 13.0: src/ui/NewTrack.h (+ TRACK, `askInput`), the shelf's right-click (`menuOf`; a plain click must never change the song), `followTrack`, `DockedPlugin::covered`. 13.1: TopBar (`recMore`, `chipMask`: what is on is seen), tabs NOTES / SOUND / MORE (`notesNow`, `openSound`, `takeClip`), `Inspector::heardSomething` (KEEP IT), BEGINNER (`toolShown`, `Tools::item`). The test counts the buttons: 41 and 32. (CONTROL ROOM, `ChannelRoom` in MixView.cpp, `TrackView::showSide`: the right side holds it or the INSTRUMENTS, never both; its strips are the mixer's `MixStrip` with `alone`. The right side of the MIX room is called MONITOR: speakers, loudness. CHORDS has its own tab and each instrument track a small synth in its header, `soundChip` / `pressSound`, KEYBOARD is `ui/PlayKeys.h`: wished for by users, wanted.) A new feature gets a place in a menu, not another button.
- **PRO** is a button in the top bar (pink, between MIX and FILE): decided, do not hide it in a menu again. **OPEN MASTERING** is src/ui/MasterGate.h (picture as frames: `--shot n.png 2 1600 960 x city gatefilm`, /tmp/gate).
- MasterPlugin::reset only sets a flag (`wipe`), the audio side empties: the limiter's queue ran in circles otherwise (robot, seed 778003).
- **Next: nothing agreed.** The film on the homepage still shows the old top bar (tools/film).
- Small, found by the robot (undo only, seed 975669, step 2060): REDO after moving the ARRANGER's sections leaves a muted clip 16 beats long that was 12. No crash. Not looked at yet.
- The guard against a plugin's broken message (BazzISM 2) was not in 11.3 to 11.6: the patch looked in a file JUCE 9 no longer has, and only warned. In 11.7 it is there, and a miss stops the build.
- H4ND has a crash when it is closed (LinkServer): fixed on branch `fix-close` there, no pull request yet. third_party/h4nd here has the fix.
- Not tried on a real Windows / Mac: EXTERNAL SYNTH and RECORD A SYNTH with a real synth, two keyboards, the plugin's card with P0RT4L, H4ND / 3Y3 / T1LT with a real camera or phone, how evenly the city runs, SYNC with a real device.
- F1N1SH doesn't do yet: automation inside the loop, fills. Decided against: T34CH, V1BR4, RIG for now.
- Waiting: "no volume" (#398, asked back), a crash while scanning VST3s (not reproduced). d4wn-paid-check is open. `wip/holo-groove`: don't merge.

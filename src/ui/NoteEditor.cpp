/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The note editor (NOTES): its picture, and what can be done with the selected notes. The mouse and the tools are in
   NoteHands.cpp, the lanes under the notes in NoteLanes.cpp. */
#include "../ChordModePlugin.h"
#include "Views.h"

/* ============================================================================ PianoRoll === */
PianoRoll::PianoRoll (Session& se) : s (se)
{
    setWantsKeyboardFocus (true);
    loadStepPrefs();
    noteH = jlimit (minRow, maxRow, (float) s.uiSetting ("noteRowH", 130) / 10.0f);
    laneSize = jlimit (30, 240, s.uiSetting ("noteLaneH", 70));
    for (Component* c : { (Component*) &hBar, (Component*) &vBar, (Component*) &hZoom, (Component*) &vZoom }) { addAndMakeVisible (*c); c->setWantsKeyboardFocus (false); }
    hBar.setTooltip ("Drag: left / right through the clip  |  drag an end: zoom  |  double-click: the whole clip  |  click beside it: a page further");
    vBar.setTooltip ("Drag: up / down through the notes  |  drag an end: zoom  |  double-click: all notes of the clip");
    hZoom.setTooltip ("Zoom, wider or narrower (G and H, ctrl + mouse wheel)");
    vZoom.setTooltip ("Zoom, higher or lower rows (shift+G and shift+H, ctrl + shift + mouse wheel)");
    hBar.onScroll = [this] (double b) { scrollBeats = b; moved(); };
    hBar.onZoom = [this] (double b, double len) { pxPerBeat = jlimit (minPx, maxPx, viewW() / (float) jmax (0.01, len)); scrollBeats = jmax (0.0, b); moved(); };
    hBar.onFit = [this] { const auto sp = span(); pxPerBeat = jlimit (minPx, maxPx, (viewW() - 4.0f) / (float) jmax (1.0, sp.to - sp.from)); scrollBeats = sp.from; moved(); };
    vBar.onScroll = [this] (double r) { topNote = (float) (rowCount() - 1 - r); moved(); };
    vBar.onZoom = [this] (double r, double len) { noteH = jlimit (minRow, maxRow, viewH() / (float) jmax (1.0, len)); topNote = (float) (rowCount() - 1 - r); keepRowH(); moved(); };
    vBar.onFit = [this] { fitAll(); };
    hZoom.onMove = [this] (double v) { zoomX (headOrMiddle(), minPx * std::pow (maxPx / minPx, (float) v)); };
    vZoom.onMove = [this] (double v) { zoomY ((float) top() + viewH() * 0.5f, minRow * std::pow (maxRow / minRow, (float) v)); };
    s.noteSelection = &sel;
    s.addChangeListener (this);
    startTimerHz (30);
}

PianoRoll::~PianoRoll() { holdKey (-1); s.removeChangeListener (this); }

void PianoRoll::changeListenerCallback (ChangeBroadcaster*)
{
    auto* c = s.selectedClip();
    auto id = c != nullptr ? c->itemID : te::EditItemID();
    if (id != shownClip) { holdKey (-1); played.forget(); shownClip = id; sel.clear(); ptSel.clear(); mode = none; drag = nullptr; banding = false; lanesOf = {}; stepPos = span().from; stepDone.clear(); stepChord.clear(); stepHeld.clear(); if (folded) refold(); needFit = true; autoFit(); }
    else if (folded) refold();
    loadLanes();
    repaint();
}

void PianoRoll::refold()
{
    rows.clear();
    if (auto* c = s.selectedClip())
        for (auto* n : c->getSequence().getNotes()) rows.push_back (n->getNoteNumber());
    std::sort (rows.begin(), rows.end());
    rows.erase (std::unique (rows.begin(), rows.end()), rows.end());
    if (rows.empty()) { folded = false; return; }
}

void PianoRoll::stepTick()
{
    auto& sf = surface::Shared::get();
    const int head = sf.noteHead.load();
    while (seenNote < head)
    {
        const int64_t v = sf.notes[(size_t) (seenNote & 255)].load();
        if ((int) (v >> 32) != seenNote + 1)
        {
            if (head - seenNote > 256) { seenNote = head; break; }   /* fell behind a whole ring: start fresh */
            break;                                                    /* not written yet: next tick */
        }
        ++seenNote;
        const int msg = (int) (v & 0xffffff), status = (msg >> 16) & 0xf0, note = (msg >> 8) & 0x7f, vel = msg & 0x7f;
        auto* c = s.selectedClip();
        if (c == nullptr || s.edit->getTransport().isPlaying()) { stepHeld.clear(); stepChord.clear(); stepSplit = stepMade = false; continue; }
        if (status == surface::newChord) { if (stepMade) stepNext(); stepMade = true; continue; }
        if (status == 0x90 && vel > 0)
        {
            /* the next chord while fingers of the last one still lie on the keys: it is the next step, not more of this one */
            if (stepSplit && ! stepChord.empty()) stepNext();
            if (std::find (stepHeld.begin(), stepHeld.end(), note) != stepHeld.end()) continue;   /* the same key twice (two tracks) */
            stepHeld.push_back (note);
            if (std::find (stepChord.begin(), stepChord.end(), note) != stepChord.end()) continue;
            /* past the clip's end: it grows by whole bars */
            const double need = stepPos + stepLen, len = c->getLengthInBeats().inBeats();
            if (need > len + 1.0e-6)
            {
                const double from = c->getStartBeat().inBeats(), grown = bars::ceilTo (*s.edit, from + need) - from;
                c->setEnd (s.edit->tempoSequence.toTime (c->getStartBeat() + te::BeatDuration::fromBeats (grown)), true);
            }
            c->getSequence().addNote (note, te::BeatPosition::fromBeats (stepPos), te::BeatDuration::fromBeats (stepLen * 0.95),
                                      stepVel ? vel : 100, 0, &s.edit->getUndoManager());
            stepChord.push_back (note);
            if (folded) refold();
        }
        else if (status == 0x80 || (status == 0x90 && vel == 0))
        {
            const auto had = stepHeld.size();
            stepHeld.erase (std::remove (stepHeld.begin(), stepHeld.end(), note), stepHeld.end());
            if (stepHeld.size() < had && ! stepChord.empty()) stepSplit = true;
            if (stepHeld.empty() && ! stepChord.empty())   /* every key up: the chord is done, the marker moves on */
            {
                stepNext();
            }
        }
        repaint();
    }
}

/* played through the real CHORD MODE, note by note as the engine would hand them over */
String PianoRoll::stepTest()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return "no clip";
    auto& sh = chordmode::Shared::get();
    auto& seq = c->getSequence();
    te::Plugin::Ptr made = s.edit->getPluginCache().createNewPlugin (ChordModePlugin::xmlTypeName, {});
    auto* cm = dynamic_cast<ChordModePlugin*> (made.get());
    if (cm == nullptr) return "no CHORD MODE";
    const bool on0 = sh.on.load(), step0 = stepInput; const double len0 = stepLen, pos0 = stepPos; const auto id0 = sh.liveIds[15].load();
    sh.liveIds[15] = 0x7e57u;
    auto play = [&] (std::vector<std::pair<int, bool>> keys) {
        for (auto [n, down] : keys)
        {
            tracktion::MidiMessageArray m;
            m.addMidiMessage (down ? MidiMessage::noteOn (1, n, (uint8) 90) : MidiMessage::noteOff (1, n), 0.0, 0x7e57u);
            cm->applyToBuffer (te::PluginRenderContext (nullptr, 0, 64, &m, 0.0, {}, false, false, false, false));
            if (stepInput) stepTick();
        } };
    auto at = [&] (double b) { std::vector<int> v; for (auto* n : seq.getNotes()) if (std::abs (n->getStartBeat().inBeats() - b) < 1.0e-4) v.push_back (n->getNoteNumber()); std::sort (v.begin(), v.end()); return v; };
    auto wanted = [&] (int key) { auto v = chordmode::voice (sh.set().chords[(size_t) chordmode::slotOf (key, sh.split.load())], sh.centre.load(), sh.wide.load(), sh.bass.load()); std::sort (v.begin(), v.end()); return v; };
    auto run = [&]() -> String {
        seenNote = surface::Shared::get().noteHead.load();
        seq.clear (nullptr);
        stepInput = true; stepLen = 1.0; stepPos = 0; stepDone.clear(); stepNext(); stepChord.clear(); stepPos = 0;
        const int a = sh.split.load() - 12, b = a + 5, d = a + 7;   /* three white keys under the split */
        sh.on = true;
        play ({ { a, true }, { a, false }, { b, true }, { b, false } });
        if (at (0) != wanted (a) || at (1) != wanted (b)) return "CHORD MODE: STEP does not write the chords you hear";
        play ({ { a, true }, { d, true }, { a, false }, { d, false } });      /* tied: the next key before the last is up */
        if (at (2) != wanted (a) || at (3) != wanted (d)) return "CHORD MODE: two chords tied together land in one step";
        if (std::abs (stepPos - 4.0) > 1.0e-6) return "the marker is at " + String (stepPos, 2);
        sh.on = false;
        play ({ { 60, true }, { 64, true }, { 67, true }, { 60, false }, { 65, true }, { 64, false }, { 69, true }, { 67, false }, { 65, false }, { 69, false } });
        if (at (4) != std::vector<int> { 60, 64, 67 }) return "a chord played by hand is not what was played";
        if (at (5) != std::vector<int> { 65 } && at (5) != std::vector<int> { 65, 69 }) return "the chord after it does not begin on the next step";
        play ({ { 60, true }, { 64, true }, { 64, false }, { 60, false } });
        return {}; };
    const String err = run();
    sh.on = on0; sh.liveIds[15] = id0; stepInput = step0; stepLen = len0; stepPos = pos0; stepNext(); stepDone.clear(); stepPos = pos0;
    seq.clear (nullptr);
    return err;
}

/* the chord is done, the marker moves on */
void PianoRoll::stepNext()
{
    stepSplit = stepMade = false;
    stepHeld.clear();
    if (stepChord.empty()) return;
    stepDone.push_back ({ stepPos, stepChord });
    stepChord.clear();
    stepPos += stepLen;
    /* keep the marker in view */
    const float x = beatToX (stepPos + stepLen);
    if (x > (float) getWidth() - 20.0f) scrollBeats = (float) jmax (0.0, stepPos + stepLen - (getWidth() - keyW - 40) / pxPerBeat);
}

void PianoRoll::stepRest()
{
    stepSplit = stepMade = false;
    stepHeld.clear(); stepChord.clear();
    stepDone.push_back ({ stepPos, {} });
    stepPos += stepLen;
    repaint();
}

/* BACKSPACE in STEP: the last chord (or rest) comes out again and the marker goes back */
void PianoRoll::stepUndo()
{
    if (stepDone.empty()) return;
    const auto last = stepDone.back();
    stepDone.pop_back();
    if (auto* c = s.selectedClip())
    {
        Array<te::MidiNote*> gone;
        for (auto* n : c->getSequence().getNotes())
            if (std::abs (n->getStartBeat().inBeats() - last.first) < 1.0e-4
                && std::find (last.second.begin(), last.second.end(), n->getNoteNumber()) != last.second.end())
                gone.add (n);
        sel.removeIf ([&gone] (te::MidiNote* n) { return gone.contains (n); });
        for (auto* n : gone) c->getSequence().removeNote (*n, &s.edit->getUndoManager());
        if (folded) refold();
    }
    stepPos = last.first;
    stepSplit = stepMade = false;
    stepChord.clear();
    repaint();
}

void PianoRoll::loadStepPrefs()
{
    const auto t = StringArray::fromTokens (d4wnHome().getChildFile ("step-input.txt").loadFileAsString(), " ", "");
    if (t.size() >= 2) { stepLen = jlimit (0.25, 4.0, t[0].getDoubleValue()); stepVel = t[1].getIntValue() != 0; }
}

void PianoRoll::saveStepPrefs() const
{
    d4wnHome().getChildFile ("step-input.txt").replaceWithText (String (stepLen) + " " + String (stepVel ? 1 : 0));
}

void PianoRoll::stepLengthMenu()
{
    PopupMenu m;
    m.addSectionHeader ("STEP LENGTH");
    const std::pair<const char*, double> lens[] = { { "1/1", 4.0 }, { "1/2", 2.0 }, { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 } };
    for (auto& l : lens)
    {
        const double b = l.second;
        m.addItem (l.first, true, std::abs (stepLen - b) < 1.0e-6, [this, b] { stepLen = b; saveStepPrefs(); repaint(); });
    }
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (lenBtn)));
}

/* undo can take notes away: keep only those still in the clip */
void PianoRoll::prune()
{
    auto* c = s.selectedClip();
    if (c == nullptr) { sel.clear(); bandBase.clear(); drag = nullptr; bandToggle = nullptr; return; }
    auto& notes = c->getSequence().getNotes();
    sel.removeIf ([&notes] (te::MidiNote* n) { return ! notes.contains (n); });
    bandBase.removeIf ([&notes] (te::MidiNote* n) { return ! notes.contains (n); });
    if (drag != nullptr && ! notes.contains (drag)) drag = nullptr;
    if (bandToggle != nullptr && ! notes.contains (bandToggle)) bandToggle = nullptr;
}

PianoRoll::Span PianoRoll::span() const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return {};
    const double start = c->getStartBeat().inBeats(), off = c->getOffsetInBeats().inBeats(), len = c->getLengthInBeats().inBeats();
    if (c->isLooping())
        if (const double from = c->getLoopStartBeats().inBeats(), round = c->getLoopLengthBeats().inBeats(); round > 1.0e-6)
            return { start - off - from, from, from + round, round };
    return { start - off, off, off + len, 0.0 };
}

double PianoRoll::headHere() const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return -1.0;
    const auto sp = span();
    const double b = s.beatsNow(), start = c->getStartBeat().inBeats();
    if (b < start - 1.0e-9 || b > start + c->getLengthInBeats().inBeats()) return -1.0;
    return sp.loop > 0 ? sp.from + std::fmod (jmax (0.0, b - sp.home - sp.from), sp.loop) : b - sp.home;
}

/* a new clip: its beginning at a size one can work with, its notes in the middle */
void PianoRoll::fitToClip()
{
    auto* c = s.selectedClip();
    if (c == nullptr || getWidth() <= keyW) return;
    const auto sp = span();
    pxPerBeat = jlimit (12.0f, 200.0f, (viewW() - 4.0f) / (float) jmax (4.0, sp.to - sp.from));
    scrollBeats = sp.from;
    int hi = 0, lo = 127;
    for (auto* n : c->getSequence().getNotes()) { hi = jmax (hi, n->getNoteNumber()); lo = jmin (lo, n->getNoteNumber()); }
    topNote = hi > 0 ? (float) ((hi + lo) / 2) + viewH() / noteH * 0.5f : 84.0f;
    if (folded) { refold(); topNote = (float) this->rows.size() - 0.5f; }
    clampView(); syncBars();
}

/* everything at once: the whole clip, and rows as high as its notes allow */
void PianoRoll::fitAll()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    int hi = 0, lo = 127;
    for (auto* n : c->getSequence().getNotes()) { hi = jmax (hi, n->getNoteNumber()); lo = jmin (lo, n->getNoteNumber()); }
    if (hi > 0) { const float all = folded ? (float) rows.size() : (float) jmax (12, hi - lo + 5); noteH = jlimit (minRow, 24.0f, viewH() / all); keepRowH(); }
    fitToClip();
    if (hBar.onFit != nullptr) hBar.onFit();
}

bool PianoRoll::notesInView() const
{
    auto* c = s.selectedClip();
    if (c == nullptr || c->getSequence().getNotes().isEmpty()) return true;
    const float above = (float) top(), bottom = (float) noteBottom();
    for (auto* n : c->getSequence().getNotes())
    {
        const float y = noteToY (n->getNoteNumber());
        if (y >= above - 1.0f && y + noteH <= bottom + 1.0f) return true;
    }
    return false;
}

void PianoRoll::autoFit()
{
    auto* c = s.selectedClip();
    if (c == nullptr || getWidth() <= keyW || getHeight() <= top() + lanesH() + SongBar::thick || ! isShowing()) return;
    const int count = c->getSequence().getNotes().size();
    if (needFit || (count != fitNotes && ! notesInView()))
    {
        fitToClip();
        needFit = false;
        repaint();
    }
    fitNotes = count;
}

te::MidiNote* PianoRoll::noteAt (Point<float> p) const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return nullptr;
    for (auto* n : c->getSequence().getNotes())
    {
        Rectangle<float> r (beatToX (n->getStartBeat().inBeats()), noteToY (n->getNoteNumber()),
                            (float) n->getLengthBeats().inBeats() * pxPerBeat, noteH);
        if (r.contains (p)) return n;
    }
    return nullptr;
}

/* the song's scale for the key editor: off, the CHORD MODE set's key, or a key of your own (kept in the song) */
static int scaleSetting (Session& s) { return (int) s.edit->state.getProperty ("d4wnScale", 100); }
static bool inScale (Session& s, int note, bool& isRoot)
{
    int v = scaleSetting (s), key = 0;
    bool minor = false;
    isRoot = false;
    if (v < 0) return false;
    if (v == 100) { const auto& set = chordmode::Shared::get().set(); key = set.key; minor = set.minor; }
    else { key = v % 12; minor = v >= 12; }
    static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, min[7] = { 0, 2, 3, 5, 7, 8, 10 };
    const int pc = ((note - key) % 12 + 12) % 12;
    isRoot = pc == 0;
    for (int i = 0; i < 7; ++i) if ((minor ? min : maj)[i] == pc) return true;
    return false;
}

void PianoRoll::paint (Graphics& g)
{
    followGrid();
    prune();
    using namespace theme;
    auto window = getTopLevelComponent()->getLocalBounds();
    auto a = area();
    auto* c = s.selectedClip();

    coat (g, getLocalBounds().withHeight (headH), window, 27, theme::dark (0xff1d2025));
    g.setColour (WELL);
    g.fillRect (a);

    if (c == nullptr)
    {
        paintTools (g);
        print (g, "KEY EDITOR", getLocalBounds().withHeight (headH).toFloat().withTrimmedLeft ((float) toolsEnd()), Justification::centredLeft, 13.0f, DIM);
        print (g, "Pick a MIDI clip above, or double-click a lane to make one", a.toFloat(), Justification::centred, 15.0f, DIM);
        return;
    }
    const auto sp = span();
    paintTools (g);
    const String title = c->getTrack()->getName() + "  /  " + c->getName();
    {
        /* GHOSTS  STEP  [1/4]  [x] VEL  at the right of the header; the hints to their left */
        auto h = getLocalBounds().withHeight (headH).reduced (8, 4);
        velBtn = h.removeFromRight (62);
        h.removeFromRight (6);
        lenBtn = h.removeFromRight (46);
        h.removeFromRight (6);
        stepBtn = h.removeFromRight (58);
        h.removeFromRight (10);
        ghostBtn = h.removeFromRight (66);
        group (g, ghostBtn.expanded (3, 1).toFloat()); group (g, stepBtn.getUnion (velBtn).expanded (3, 1).toFloat());
        flat (g, ghostBtn.toFloat(), ghosts(), false, GLOW);
        /* QUANTIZE [1/16 v] behind the tools: for notes that are there already (AUTO Q at the top is for the next ones) */
        {
            const bool roomy = h.getRight() - toolsEnd() > 300; const int qx = toolsEnd() - 6;
            quantBtn = { qx + 6, 4, roomy ? 74 : 26, headH - 8 }; quantMore = { quantBtn.getRight() + 1, 4, 50, headH - 8 };
            const auto m = getMouseXYRelative(); group (g, quantBtn.getUnion (quantMore).expanded (3, 1).toFloat());
            flat (g, quantBtn.toFloat(), false, quantBtn.contains (m), GLOW); print (g, roomy ? "QUANTIZE" : "Q", quantBtn.toFloat(), Justification::centred, 11.0f, TEXT.withAlpha (quantBtn.contains (m) ? 1.0f : 0.8f));
            flat (g, quantMore.toFloat(), false, quantMore.contains (m), GLOW); print (g, Session::gridName (s.autoQuantizeGrid()) + " v", quantMore.toFloat(), Justification::centred, 10.5f, TEXT.withAlpha (quantMore.contains (m) ? 1.0f : 0.72f));
        }
        print (g, "GHOSTS", ghostBtn.toFloat(), Justification::centred, 11.0f, flatInk (ghosts(), false, GLOW));
        flat (g, stepBtn.toFloat(), stepInput, false, SODIUM);
        print (g, "STEP", stepBtn.toFloat(), Justification::centred, 11.0f, flatInk (stepInput, false, SODIUM));
        well (g, lenBtn.toFloat());
        const double lens[] = { 4.0, 2.0, 1.0, 0.5, 0.25 };
        const char* names[] = { "1/1", "1/2", "1/4", "1/8", "1/16" };
        String ln = "1/4";
        for (int k = 0; k < 5; ++k) if (std::abs (stepLen - lens[k]) < 1.0e-6) ln = names[k];
        print (g, ln, lenBtn.toFloat(), Justification::centred, 11.0f, stepInput ? TEXT : DIM);
        auto box = velBtn.toFloat().withWidth (14.0f).withSizeKeepingCentre (14.0f, 14.0f).withX ((float) velBtn.getX() + 2);
        well (g, box, 2.0f);
        if (stepVel) { g.setColour (WARN); g.fillRoundedRectangle (box.reduced (3.5f), 1.5f); }
        print (g, "VEL", velBtn.toFloat().withTrimmedLeft (20), Justification::centredLeft, 11.0f, stepVel ? TEXT : DIM);
        /* the clip's name behind the tools, then what the tool does: whole or not at all */
        auto wide = [] (const String& x, float size) { GlyphArrangement ga; ga.addLineOfText (theme::font (size), x, 0, 0); return ga.getBoundingBox (0, -1, true).getWidth() + 4.0f; };
        const float x0 = (float) quantMore.getRight() + 12.0f, room = (float) h.getRight() - 10.0f - x0;
        const float named = jmin (room, wide (title, 13.0f));
        if (room > 40.0f) print (g, title, Rectangle<float> (x0, 0.0f, named, (float) headH), Justification::centredLeft, 13.0f);
        const auto hints = stepInput ? String ("STEP: play a chord, let go - next step   space: rest   backspace: take the last one out") : toolName (tool);
        const String brief = stepInput ? String ("STEP: play a chord, let go") : toolName (tool).upToFirstOccurrenceOf (":", false, false);
        const float left = room - named - 18.0f;
        const String say = left >= wide (hints, 11.0f) ? hints : left >= wide (brief, 11.0f) ? brief : String();
        print (g, say, h.toFloat().withTrimmedRight (10), Justification::centredRight, 11.0f, stepInput ? WARN : DIM);
    }

    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (a);
        /* rows: black keys darker, every C marked */
        for (int n = yToNote ((float) a.getBottom()); n <= yToNote ((float) a.getY()) + 1; ++n)
        {
            if (! shown (n)) continue;
            const int pc = ((n % 12) + 12) % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            g.setColour (black ? theme::dark (0xff121418) : WELL_HI);
            g.fillRect ((float) a.getX(), noteToY (n), (float) a.getWidth(), noteH);
            /* the scale's notes lit a little, the root a little more (FL Studio / Ableton style) */
            bool root = false;
            if (inScale (s, n, root))
            {
                g.setColour (GLOW.withAlpha (root ? 0.11f : 0.065f));
                g.fillRect ((float) a.getX(), noteToY (n), (float) a.getWidth(), noteH);
            }
            g.setColour (Colour (pc == 0 ? 0x30ffffff : 0x0cffffff));
            g.drawHorizontalLine ((int) (noteToY (n) + noteH), (float) a.getX(), (float) a.getRight());
        }
        paintPlayedRows (g);
        /* the grid */
        const double song = sp.home;
        bars::lines (*s.edit, song + scrollBeats, song + xToBeat ((float) a.getRight()), pxPerBeat, grid, [&] (double b, int k)
        {
            if (b < -1.0e-6) return;
            g.setColour (Colour (k <= 1 ? 0x30ffffff : k == 2 ? 0x18ffffff : 0x09ffffff));
            g.drawVerticalLine ((int) beatToX (b - song), (float) a.getY(), (float) a.getBottom());
        });
        /* outside the clip: dimmed */
        g.setColour (Colour (0x70000000));
        g.fillRect (Rectangle<float> (beatToX (sp.to), (float) a.getY(), jmax (0.0f, (float) a.getRight() - beatToX (sp.to)), (float) a.getHeight()));
        if (sp.from > scrollBeats) g.fillRect (Rectangle<float> ((float) a.getX(), (float) a.getY(), beatToX (sp.from) - (float) a.getX(), (float) a.getHeight()));

        /* ghost notes: what the other MIDI clips play at the same time, faint, so parts fit together */
        if (ghosts())
            eachGhost ([&] (double b, te::MidiNote& n, Colour tint)
            {
                if (! shown (n.getNoteNumber())) return;      /* (folded: only the rows that are there) */
                Rectangle<float> r (beatToX (b), noteToY (n.getNoteNumber()), jmax (3.0f, (float) n.getLengthBeats().inBeats() * pxPerBeat - 1), noteH - 1);
                g.setColour (tint.withAlpha (0.24f));
                g.fillRoundedRectangle (r, 2.0f);
                g.setColour (tint.withAlpha (0.55f));
                g.drawRoundedRectangle (r, 2.0f, 0.8f);
            });
        /* the notes: lit, brighter with velocity */
        for (auto* n : c->getSequence().getNotes())
        {
            Rectangle<float> r (beatToX (n->getStartBeat().inBeats()), noteToY (n->getNoteNumber()),
                                jmax (3.0f, (float) n->getLengthBeats().inBeats() * pxPerBeat - 1), noteH - 1);
            const float v = (float) n->getVelocity() / 127.0f;
            /* every note its own lamp: a little brighter or dimmer, a touch of a different tint */
            if (n->isMute())      /* the mute tool: only its shape, it does not sound */
            {
                g.setColour (Colour (0x18ffffff)); g.fillRoundedRectangle (r, 2.5f);
                g.setColour (sel.contains (n) ? Colours::white : Colour (0x60ffffff)); g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, sel.contains (n) ? 1.6f : 1.0f);
                if (noteH >= 11.0f && r.getWidth() > 24.0f) print (g, noteName (n->getNoteNumber()), r.withLeft (jmax (r.getX(), (float) keyW)).reduced (4.0f, 0), Justification::centredLeft, jmin (11.0f, noteH - 3.0f), Colour (0x60ffffff));
                continue;
            }
            const Colour lamp = lampTint (GLOW.withSaturation (GLOW.getSaturation() * 0.8f), (uint32) (n->getNoteNumber() * 131 + roundToInt (n->getStartBeat().inBeats() * 97)), 0);
            g.setColour (lamp.withAlpha (0.16f));
            g.fillRoundedRectangle (r.expanded (1.5f), 3.0f);
            g.setGradientFill (ColourGradient (lamp.interpolatedWith (Colours::white, 0.35f * v), r.getX(), r.getY(),
                                               lamp.darker (0.6f - 0.3f * v), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 2.5f);
            const bool on = sel.contains (n);
            g.setColour (on ? Colours::white : Colour (0x90000000));
            g.drawRoundedRectangle (r, 2.5f, on ? 1.6f : 1.0f);
            /* its name, where there is room for all of it (a note that begins left of what is seen: at the edge) */
            if (noteH >= 11.0f)
            {
                const auto label = r.withLeft (jmax (r.getX(), (float) keyW)).reduced (4.0f, 0); const auto name = noteName (n->getNoteNumber());
                if (label.getWidth() >= (float) name.length() * 6.0f + 1.0f) print (g, name, label, Justification::centredLeft, jmin (11.0f, noteH - 3.0f), v < 0.5f ? Colours::white.withAlpha (0.8f) : Colours::black.withAlpha (0.75f));
            }
        }

        /* the playhead, inside the clip */
        if (const double rel = headHere(); rel >= 0)
        {
            g.setColour (GLOW.interpolatedWith (Colours::white, 0.4f));
            g.drawVerticalLine ((int) beatToX (rel), (float) a.getY(), (float) a.getBottom());
        }
    }

    paintRuler (g, sp);
    paintLanes (g);

    /* the keyboard */
    auto keys = Rectangle<int> (0, top(), keyW, noteBottom() - top());
    g.setColour (Colour (0xffe9e6dc));
    g.fillRect (keys);
    {
    Graphics::ScopedSaveState keysOnly (g);   /* a half-hidden top key does not cover the title */
    g.reduceClipRegion (keys);
    const int lit = litKey(), named = lit >= 0 ? lit : overRow;
    for (int n = yToNote ((float) keys.getBottom()); n <= yToNote ((float) keys.getY()) + 1; ++n)
    {
        if (! shown (n)) continue;
        const int pc = ((n % 12) + 12) % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const float y = noteToY (n);
        if (black)
        {
            g.setColour (theme::dark (0xff1b1c1f));
            g.fillRoundedRectangle (0.0f, y + 1, (float) keyW * 0.62f, noteH - 2, 2.0f);
            if (n == lit || glows (n)) { g.setColour (theme::GLOW.withAlpha (0.85f)); g.fillRoundedRectangle (0.0f, y + 1, (float) keyW * 0.62f, noteH - 2, 2.0f); }
        }
        else
        {
            if (n == lit || glows (n)) { g.setColour (theme::GLOW.withAlpha (0.7f)); g.fillRect (0.0f, y + 1, (float) keyW - 1.0f, noteH - 1); }
            g.setColour (Colour (0x30000000));
            g.drawHorizontalLine ((int) (y + noteH), 0, (float) keyW);
        }
        const bool sayName = ! folded && (n == named || glows (n));
        if (noteH >= 10.0f && ! (black && sayName))
            if (const auto l = letterOf (n); l.isNotEmpty())
                theme::print (g, l, Rectangle<float> (4.0f, y, 14.0f, noteH), Justification::centredLeft, jmin (11.0f, noteH - 2.0f), black && ! glows (n) ? theme::TEXT : Colours::black.withAlpha (0.8f));
        if (folded)
        {
            /* folded: every row is named, the rows between are gone */
            g.setColour (black ? theme::TEXT : Colour (0xff4a4d52));
            g.setFont (font (10.0f));
            g.drawText (MidiMessage::getMidiNoteName (n, true, true, 3), keys.getX() + 2, (int) y, keyW - 6, (int) noteH, Justification::centredRight);
            g.setColour (Colour (0x30000000));
            g.drawHorizontalLine ((int) (y + noteH), 0, (float) keyW);
        }
        else if (sayName)
        {
            /* the row the mouse is at: a black key's name stands on the key */
            const auto box = black ? Rectangle<float> (0, y, (float) keyW * 0.62f, noteH) : Rectangle<float> ((float) keyW * 0.62f - 6.0f, y, (float) keyW * 0.38f + 2.0f, noteH);
            theme::print (g, noteName (n), box, Justification::centred, 11.0f, black && n != lit && ! glows (n) ? theme::TEXT : Colours::black);
        }
        else if (pc == 0)
        {
            g.setColour (Colour (0xff4a4d52));
            g.setFont (font (10.0f));
            g.drawText ("C" + String (n / 12 - 2), keys.getX() + keyW - 26, (int) y, 22, (int) noteH, Justification::centredRight);
        }
    }
    paintPlayedBeyond (g);
    }
    g.setColour (Colour (0xb0000000));
    g.drawVerticalLine (keyW - 1, (float) headH, (float) getHeight());
    g.setColour (theme::dark (0xff0c0d10)); g.fillRect (getWidth() - SongBar::thick, getHeight() - SongBar::thick, (int) SongBar::thick, (int) SongBar::thick); g.fillRect (getWidth() - SongBar::thick, (int) headH, (int) SongBar::thick, (int) rulerH);
}

/* ---- what is played right now ---- */
void PianoRoll::watchKeys()
{
    /* another track gets the keyboard: the end of a held note goes there, or nowhere at all */
    auto* t = s.selectedTrack();
    if (const auto id = t != nullptr ? t->itemID : te::EditItemID(); id != playedOn) { playedOn = id; played.forget(); }
    played.read();
    auto now = played.down;
    /* KEYS and KEYBOARD at once, also with no sound card running. With CHORD MODE the notes of its chord count, not the key that made it */
    if (! s.chordModeOn()) for (size_t n = 0; n < 128; ++n) if (s.keysDown[n]) now.set (n);
    if (now == glowing) return;
    glowing = now;
    repaint();
}

String PianoRoll::letterOf (int note) const
{
    static const char* map = "AWSEDFTGYHUJKOLP;'";      /* MainView's keysMap */
    const int i = note - (s.keysOctave * 12 + 12);
    return s.computerKeys && i >= 0 && i < 18 ? String::charToString ((juce_wchar) map[i]) : String();
}

/* its row, strongest at the keys. Folded and the clip has no such note: a line where its row would be */
void PianoRoll::paintPlayedRows (Graphics& g)
{
    const auto a = area().toFloat();
    for (int n = 0; n < 128; ++n)
    {
        if (! glows (n)) continue;
        const auto row = shown (n) ? Rectangle<float> (a.getX(), noteToY (n), a.getWidth(), noteH) : Rectangle<float> (a.getX(), noteToY (n) + noteH - 1.0f, a.getWidth(), 2.0f);
        g.setGradientFill (ColourGradient (theme::GLOW.withAlpha (shown (n) ? 0.42f : 0.8f), row.getX(), 0, theme::GLOW.withAlpha (shown (n) ? 0.12f : 0.2f), row.getX() + jmin (420.0f, row.getWidth()), 0, false));
        g.fillRect (row);
    }
}

/* played above or below what is in view: its name at that edge of the keys, with an arrow */
void PianoRoll::paintPlayedBeyond (Graphics& g)
{
    int above = -1, below = -1;       /* of several, the ones nearest to the picture */
    for (int n = 0; n < 128; ++n)
        if (glows (n))
        {
            const float mid = noteToY (n) + noteH * 0.5f;
            if (mid < (float) top()) { if (above < 0) above = n; }
            else if (mid > (float) noteBottom()) below = n;
        }
    auto mark = [&] (int n, bool up)
    {
        if (n < 0) return;
        const auto r = Rectangle<float> (0.0f, up ? (float) top() : (float) noteBottom() - 15.0f, (float) keyW - 1.0f, 15.0f);
        g.setColour (theme::GLOW); g.fillRect (r);
        Path p; const float x = 11.0f, y = r.getCentreY(), d = up ? -3.5f : 3.5f;
        p.addTriangle (x - 4.5f, y - d, x + 4.5f, y - d, x, y + d);
        g.setColour (Colours::black.withAlpha (0.85f)); g.fillPath (p);
        theme::print (g, noteName (n), r.withTrimmedLeft (20.0f), Justification::centredLeft, 11.0f, Colours::black);
    };
    mark (above, true); mark (below, false);
}

/* the keys on the left: held, they play the clip's track, and slide from one to the next */
int PianoRoll::keyAt (Point<float> p) const
{
    if (s.selectedClip() == nullptr || p.x < 0.0f || p.x >= (float) keyW || p.y < (float) top() || p.y >= (float) noteBottom()) return -1;
    const int n = yToNote (p.y);
    return n >= 0 && n < 128 ? n : -1;
}

void PianoRoll::holdKey (int note)
{
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    if (keyDown >= 0 && s.edit != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, keyTrack))) t->injectLiveMidiMessage (MidiMessage::noteOff (1, keyDown), src);
    keyDown = -1;
    if (auto* c = s.selectedClip(); note >= 0 && c != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack())) { keyDown = note; keyTrack = t->itemID; t->injectLiveMidiMessage (MidiMessage::noteOn (1, note, (uint8) 100), src); }
    repaint();
}

/* a short hit of the note on the clip's track, so you hear what you touch - unless the song plays just this note now */
void PianoRoll::audition (int note)
{
    lastHeard = note;
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    if (s.edit->getTransport().isPlaying())
    {
        const double at = playheadInClip();
        for (auto* n : c->getSequence().getNotes())
            if (n->getNoteNumber() == note && at >= n->getStartBeat().inBeats() - 0.5 && at < (n->getStartBeat() + n->getLengthBeats()).inBeats()) return;
    }
    auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack());
    if (t == nullptr) return;
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    t->injectLiveMidiMessage (MidiMessage::noteOn (1, note, (uint8) 100), src);
    /* the note-off goes to the same track, even if another clip or track is selected by then (else the note hangs) */
    Component::SafePointer<PianoRoll> self (this);
    Timer::callAfterDelay (260, [self, note, id = t->itemID] {
        if (self == nullptr || self->s.edit == nullptr) return;
        if (auto* tr = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*self->s.edit, id))) tr->injectLiveMidiMessage (MidiMessage::noteOff (1, note), src);
    });
}

void PianoRoll::paintOverChildren (Graphics& g)
{
    if (s.selectedClip() == nullptr) return;
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (Rectangle<int> (keyW, headH, jmax (0, getWidth() - keyW - SongBar::thick), jmax (0, getHeight() - headH - SongBar::thick)));
    if (stepInput)
    {
        /* the step position: where the next played note goes */
        const float x = beatToX (stepPos);
        g.setColour (theme::WARN.withAlpha (0.18f)); g.fillRect (x, (float) top(), (float) stepLen * pxPerBeat, viewH());
        g.setColour (theme::WARN); g.fillRect (x - 1.0f, (float) top(), 2.0f, (float) (getHeight() - top()));
        theme::print (g, "STEP", Rectangle<float> (x + 4, (float) top() + 2, 60, 14), Justification::centredLeft, 10.5f, theme::WARN);
    }
    if (mode == line)
    {
        g.setColour (theme::GLOW); g.drawLine (Line<float> (lineA, lineB), 1.6f);
        for (auto p : { lineA, lineB }) g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (p));
    }
    if (! banding) return;
    g.setColour (theme::GLOW.withAlpha (0.12f)); g.fillRect (band);
    g.setColour (theme::GLOW.withAlpha (0.8f)); g.drawRect (band, 1.0f);
}

/* ------- editing the selected notes ------- */
void PianoRoll::selectAll()
{
    sel.clear();
    if (auto* c = s.selectedClip()) for (auto* n : c->getSequence().getNotes()) sel.add (n);
    repaint();
}

void PianoRoll::deleteSelected()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    for (auto* n : sel) c->getSequence().removeNote (*n, &s.edit->getUndoManager());
    sel.clear();
    repaint();
}

void PianoRoll::copySelected()
{
    noteClip.clear();
    double first = 1.0e9;
    for (auto* n : sel) first = jmin (first, n->getStartBeat().inBeats());
    for (auto* n : sel) noteClip.add ({ n->getStartBeat().inBeats() - first, n->getLengthBeats().inBeats(), n->getNoteNumber(), n->getVelocity() });
}

void PianoRoll::paste (double at)
{
    auto* c = s.selectedClip();
    if (c == nullptr || noteClip.isEmpty()) return;
    auto* um = &s.edit->getUndoManager();
    sel.clear();
    for (auto& n : noteClip)
        if (at + n.start < span().to)
            sel.add (c->getSequence().addNote (n.note, te::BeatPosition::fromBeats (at + n.start), te::BeatDuration::fromBeats (n.len), n.vel, 0, um));
    repaint();
}

double PianoRoll::selectionEnd() const
{
    double e = 0;
    for (auto* n : sel) e = jmax (e, (n->getStartBeat() + n->getLengthBeats()).inBeats());
    return bars::snapUp (*s.edit, e + songOf(), grid) - songOf();
}

double PianoRoll::selectionStart() const
{
    double b = 1.0e9;
    for (auto* n : sel) b = jmin (b, n->getStartBeat().inBeats());
    return b;
}

void PianoRoll::transposeSelected (int st)
{
    for (auto* n : sel) n->setNoteNumber (jlimit (0, 127, n->getNoteNumber() + st), &s.edit->getUndoManager());
    repaint();
}

void PianoRoll::nudgeSelected (double beats)
{
    for (auto* n : sel) if (n->getStartBeat().inBeats() + beats < 0) return;
    for (auto* n : sel) n->setStartAndLength (n->getStartBeat() + te::BeatDuration::fromBeats (beats), n->getLengthBeats(), &s.edit->getUndoManager());
    repaint();
}

/* QUANTIZE, Q, Ctrl + Q, Alt + Q: the picked notes, or all of them when none is picked */
void PianoRoll::quantizeSelected()
{
    prune();
    auto* m = dynamic_cast<te::MidiClip*> (s.selectedClip()); if (m == nullptr) { s.say ("QUANTIZE: pick a clip with notes first"); return; }
    Array<te::MidiNote*> all = sel; if (all.isEmpty()) for (auto* n : m->getSequence().getNotes()) all.add (n);
    const double g = s.autoQuantizeGrid(); newUndoStep (*s.edit, "Quantize");
    const int moved = s.quantizeNotes (*m, all, g);
    s.say (all.isEmpty() ? String ("QUANTIZE: there are no notes in this clip") : moved == 0 ? "QUANTIZE: " + String (sel.isEmpty() ? "every note is" : "these notes are") + " on " + Session::gridName (g) + " already"
                         : "QUANTIZE: " + String (moved) + (moved == 1 ? " note onto " : " notes onto ") + Session::gridName (g) + (sel.isEmpty() ? "" : " (only the picked ones)"));
    s.changed(); repaint();
}

void PianoRoll::setVelocity (int v)
{
    for (auto* n : sel) n->setVelocity (v, &s.edit->getUndoManager());
    repaint();
}

/* what the other MIDI clips play while this one sounds: the beat in this clip, the note, the track's colour */
void PianoRoll::eachGhost (const std::function<void (double, te::MidiNote&, Colour)>& f) const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    const double cs = beatOf (*s.edit, c->getEditTimeRange().getStart()), ce = cs + c->getLengthInBeats().inBeats();
    for (auto* t : s.tracks())
        for (auto* oc0 : t->getClips())
        {
            auto* oc = dynamic_cast<te::MidiClip*> (oc0);
            if (oc == nullptr || oc == c) continue;
            const double os = beatOf (*s.edit, oc->getEditTimeRange().getStart()), oe = os + oc->getLengthInBeats().inBeats();
            if (oe <= cs || os >= ce) continue;
            const double off = oc->getOffsetInBeats().inBeats();
            const Colour tint = theme::lamp (t->getColour()).interpolatedWith (Colours::white, 0.35f);
            for (auto* n : oc->getSequence().getNotes())
                if (const double b = os + n->getStartBeat().inBeats() - off; b >= os && b < oe) f (b - songOf(), *n, tint);
        }
}

void PianoRoll::toggleGhosts()
{
    s.edit->state.setProperty ("d4wnGhosts", ! ghosts(), nullptr);
    /* they may well play above or below what you see */
    int all = 0, seen = 0, above = 0;
    if (ghosts()) eachGhost ([&] (double, te::MidiNote& n, Colour) { ++all; const float y = noteToY (n.getNoteNumber()); if (y + noteH > (float) top() && y < (float) noteBottom()) ++seen; else if (y < (float) top()) ++above; });
    s.say (! ghosts() ? "GHOSTS off" : all == 0 ? "GHOSTS on: no other track plays notes at this place" : seen > 0 ? "GHOSTS: what the other tracks play here, faint, in their colours"
           : above * 2 > all ? "GHOSTS on: the other tracks play higher, scroll up to see them" : "GHOSTS on: the other tracks play lower, scroll down to see them");
    repaint();
}

/* the tools at the mouse, on top of the right-click menu */
struct ToolBox : PopupMenu::CustomComponent
{
    explicit ToolBox (PianoRoll& r) : CustomComponent (false), roll (&r) { for (int t = 1; t <= PianoRoll::lineTool; ++t) if (r.toolShown (t)) all.add (t); }
    void getIdealSize (int& w, int& h) override { w = all.size() * 30 + 10; h = 32; }
    Rectangle<int> at (int i) const { return { 5 + i * 30, 2, 28, 28 }; }
    void paint (Graphics& g) override
    {
        if (roll == nullptr) return;
        for (int i = 0; i < all.size(); ++i)
        {
            const bool on = roll->tool == all[i], over = at (i).contains (getMouseXYRelative());
            if (on || over) { g.setColour (on ? theme::GLOW : theme::GLOW.withAlpha (0.2f)); g.fillRoundedRectangle (at (i).toFloat(), 4.0f); }
            Arrange::toolIcon (g, all[i], at (i).toFloat().reduced (4.0f), on ? theme::dark (0xff050607) : theme::TEXT);
        }
    }
    void mouseMove (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
    void mouseUp (const MouseEvent& e) override { for (int i = 0; i < all.size(); ++i) if (at (i).contains (e.getPosition())) { if (roll != nullptr) roll->setTool (all[i]); triggerMenuItem(); return; } }
    Component::SafePointer<PianoRoll> roll; Array<int> all;
};

void PianoRoll::noteMenu()
{
    prune();
    const bool any = ! sel.isEmpty();
    PopupMenu m;
    m.addCustomItem (4711, std::make_unique<ToolBox> (*this));      /* Cubase's toolbox */
    m.addSeparator();
    m.addItem ("Select all\tCtrl+A", [this] { selectAll(); });
    m.addSeparator();
    m.addItem ("Cut\tCtrl+X", any, false, [this] { copySelected(); deleteSelected(); });
    m.addItem ("Copy\tCtrl+C", any, false, [this] { copySelected(); });
    m.addItem ("Paste at playhead\tCtrl+V", ! noteClip.isEmpty(), false, [this] { paste (playheadInClip()); });
    m.addItem ("Duplicate\tCtrl+D", any, false, [this] { copySelected(); paste (selectionEnd()); });
    m.addItem ("Delete\tDel", any, false, [this] { deleteSelected(); });
    m.addSeparator();
    m.addItem (String (any ? "Quantize the picked notes" : "Quantize all notes") + " onto " + Session::gridName (s.autoQuantizeGrid()) + "\tQ", [this] { quantizeSelected(); });
    { PopupMenu q; addQuantizeGrids (q, s); m.addSubMenu ("Quantize: which grid", q); }
    m.addItem ("Fold: only the notes it uses\tF", true, folded, [this] { toggleFold(); });
    m.addItem ("STEP: play chords in, one step each\tI", true, stepInput, [this] { toggleStepInput(); });
    PopupMenu tr;
    for (int st : { 12, 7, 5, 1, -1, -5, -7, -12 }) tr.addItem ((st > 0 ? "+" : "") + String (st), [this, st] { transposeSelected (st); });
    m.addSubMenu ("Transpose", tr, any);
    PopupMenu vel;
    for (int v : { 127, 110, 100, 80, 60, 40 }) vel.addItem (String (v), [this, v] { setVelocity (v); });
    m.addSubMenu ("Velocity", vel, any);
    PopupMenu gr;
    for (auto [name, g] : { std::pair<const char*, double> { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 } })
        gr.addItem (name, true, s.snapOn() && grid == g, [this, g] { s.setGrid (g); repaint(); });
    gr.addItem ("Free (no grid)", true, ! s.snapOn(), [this] { s.setSnap (false); repaint(); });
    m.addSeparator();
    m.addSubMenu ("Grid", gr);
    PopupMenu sc;
    static const char* keys[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int cur = scaleSetting (s);
    auto setScale = [this] (int v) { s.edit->state.setProperty ("d4wnScale", v, &s.edit->getUndoManager()); repaint(); };
    sc.addItem ("Off", true, cur < 0, [setScale] { setScale (-1); });
    sc.addItem ("Like the CHORD MODE set", true, cur == 100, [setScale] { setScale (100); });
    PopupMenu majors, minors;
    for (int k = 0; k < 12; ++k) { majors.addItem (keys[k], true, cur == k, [setScale, k] { setScale (k); }); minors.addItem (String (keys[k]) + "m", true, cur == 12 + k, [setScale, k] { setScale (12 + k); }); }
    sc.addSubMenu ("Major", majors);
    sc.addSubMenu ("Minor", minors);
    m.addSubMenu ("Scale", sc);
    m.addItem ("Move notes into the scale", any && cur >= 0, false, [this] { fitToScale(); });
    m.addItem ("Humanize (timing and velocity, a little)", any, false, [this] { humanize(); });
    /* the MIDI tools of Ableton 12 and FL Studio that matter most, on the selected notes (or all of them) */
    PopupMenu tools;
    for (auto [name, id] : { std::pair<const char*, int> { "Chop (into the grid)", 1 }, { "Strum up", 2 }, { "Strum down", 3 }, { "Arpeggiate up", 4 },
                             { "Arpeggiate down", 5 }, { "Flam", 6 }, { "Reverse", 7 }, { "Invert (upside down)", 8 }, { "Double speed", 9 },
                             { "Half speed", 10 }, { "Legato (each note to the next)", 11 }, { "Random velocity", 12 }, { "Octave up on every 2nd note", 13 } })
        tools.addItem (name, [this, id = id] { change (id); });
    m.addSubMenu ("Tools", tools);
    m.addItem ("Ghost notes of the other tracks", true, ghosts(), [this] { toggleGhosts(); });
    m.showMenuAsync ({});
}

void PianoRoll::change (int id)
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    auto& seq = c->getSequence();
    Array<te::MidiNote*> ns;
    if (sel.isEmpty()) for (auto* n : seq.getNotes()) ns.add (n); else ns = sel;
    if (ns.isEmpty()) return;
    std::sort (ns.begin(), ns.end(), [] (te::MidiNote* a, te::MidiNote* b) {
        return a->getStartBeat() != b->getStartBeat() ? a->getStartBeat() < b->getStartBeat() : a->getNoteNumber() < b->getNoteNumber(); });
    auto st = [] (te::MidiNote* n) { return n->getStartBeat().inBeats(); };
    auto len = [] (te::MidiNote* n) { return n->getLengthBeats().inBeats(); };
    auto set = [um] (te::MidiNote* n, double s0, double l) { n->setStartAndLength (te::BeatPosition::fromBeats (jmax (0.0, s0)), te::BeatDuration::fromBeats (jmax (1.0 / 64, l)), um); };
    double first = 1e9, last = 0;
    for (auto* n : ns) { first = jmin (first, st (n)); last = jmax (last, st (n) + len (n)); }
    /* chords: notes that start together */
    auto chords = [&] {
        Array<Array<te::MidiNote*>> out;
        for (auto* n : ns)
            if (! out.isEmpty() && std::abs (st (out.getLast().getFirst()) - st (n)) < 1.0e-6) out.getReference (out.size() - 1).add (n);
            else out.add ({ n });
        return out;
    };
    Random rnd;
    switch (id)
    {
        case 1:   /* chop */
            for (auto* n : ns)
            {
                const double s0 = st (n), l = len (n);
                if (l <= grid + 1.0e-6) continue;
                set (n, s0, grid);
                for (double b = s0 + grid; b < s0 + l - 1.0e-6; b += grid)
                    sel.add (seq.addNote (n->getNoteNumber(), te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (jmin (grid, s0 + l - b)), n->getVelocity(), 0, um));
            }
            break;
        case 2: case 3:   /* strum: each note of a chord a 1/64 later, low to high or high to low */
            for (auto& ch : chords())
                for (int i = 0; i < ch.size(); ++i)
                {
                    auto* n = ch[id == 2 ? i : ch.size() - 1 - i];
                    set (n, st (n) + i / 64.0 * 2.0, len (n) - i / 64.0 * 2.0);
                }
            break;
        case 4: case 5:   /* arpeggiate: a chord becomes its notes one after the other in the grid */
            for (auto& ch : chords())
            {
                const double s0 = st (ch[0]), span = len (ch[0]);
                int k = 0;
                for (double b = s0; b < s0 + span - 1.0e-6; b += grid, ++k)
                {
                    auto* src = ch[id == 4 ? k % ch.size() : ch.size() - 1 - k % ch.size()];
                    if (k < ch.size()) set (src, b, grid);
                    else sel.add (seq.addNote (src->getNoteNumber(), te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (grid), src->getVelocity(), 0, um));
                }
            }
            break;
        case 6:   /* flam: a quiet note just before */
            for (auto* n : ns)
                seq.addNote (n->getNoteNumber(), te::BeatPosition::fromBeats (jmax (0.0, st (n) - 1.0 / 32)), te::BeatDuration::fromBeats (1.0 / 32), jmax (1, n->getVelocity() / 2), 0, um);
            break;
        case 7:   /* reverse: the time mirrored */
            for (auto* n : ns) set (n, first + last - (st (n) + len (n)), len (n));
            break;
        case 8:   /* invert: the pitches mirrored around the middle */
        {
            int lo = 127, hi = 0;
            for (auto* n : ns) { lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber()); }
            for (auto* n : ns) n->setNoteNumber (lo + hi - n->getNoteNumber(), um);
            break;
        }
        case 9: case 10:   /* double / half speed */
        {
            const double f = id == 9 ? 0.5 : 2.0;
            for (auto* n : ns) set (n, first + (st (n) - first) * f, len (n) * f);
            break;
        }
        case 11:   /* legato */
            for (int i = 0; i < ns.size(); ++i)
            {
                double next = -1;
                for (int j = i + 1; j < ns.size(); ++j) if (st (ns[j]) > st (ns[i]) + 1.0e-6) { next = st (ns[j]); break; }
                if (next > 0) set (ns[i], st (ns[i]), next - st (ns[i]));
            }
            break;
        case 12:
            for (auto* n : ns) n->setVelocity (jlimit (1, 127, 70 + rnd.nextInt (57)), um);
            break;
        case 13:
            for (int i = 1; i < ns.size(); i += 2) ns[i]->setNoteNumber (jmin (127, ns[i]->getNoteNumber() + 12), um);
            break;
        default: break;
    }
    repaint();
}

void PianoRoll::fitToScale()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    for (auto* n : sel)
    {
        bool r = false;
        int p = n->getNoteNumber();
        for (int d = 0; d < 6; ++d)
        {
            if (inScale (s, p - d, r)) { p -= d; break; }
            if (inScale (s, p + d, r)) { p += d; break; }
        }
        if (p != n->getNoteNumber()) n->setNoteNumber (jlimit (0, 127, p), um);
    }
    repaint();
}

/* a little life: timing within +-1/64, velocity +-8 - like a player, not a machine */
void PianoRoll::humanize()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    Random rnd;
    for (auto* n : sel)
    {
        const double st = jmax (0.0, n->getStartBeat().inBeats() + (rnd.nextDouble() - 0.5) * 0.03125);
        n->setStartAndLength (te::BeatPosition::fromBeats (st), n->getLengthBeats(), um);
        n->setVelocity (jlimit (1, 127, n->getVelocity() + rnd.nextInt ({ -8, 9 })), um);
    }
    repaint();
}

double PianoRoll::playheadInClip() const
{
    if (s.selectedClip() == nullptr) return 0;
    const auto sp = span();
    const double here = headHere();
    return jlimit (sp.from, sp.to, snap (here >= 0 ? here : s.beatsNow() - sp.home));
}

void PianoRoll::lookAt (Point<float> p)
{
    const bool here = s.selectedClip() != nullptr && area().toFloat().contains (p);
    auto* n = here ? noteAt (p) : nullptr;
    const int row = here ? n != nullptr ? n->getNoteNumber() : jlimit (0, 127, yToNote (p.y)) : keyAt (p);
    if (row == overRow && overNote == (n != nullptr)) return;
    overRow = row; overNote = n != nullptr; repaint (0, 0, keyW, noteBottom());
}


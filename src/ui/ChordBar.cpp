/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The CHORD MODE bar: a set of eight chords as big pads, how the melody follows, the split, the voicing, the sets
 * (built in, your own as files to share, hidden ones behind a code). */
#include "Views.h"

using namespace theme;
namespace cm = chordmode;

static File setsFolder() { return d4wnHome().getChildFile ("Chord Sets"); }

/* a set as a small text file: name, mood, key, then the eight chords by name ("Am F C G ...") */
static String setToText (const cm::Set& s)
{
    String t;
    t << "D4WN CHORD SET\nname: " << s.name << "\nmood: " << s.mood << "\nkey: " << cm::chordName ({ s.key, s.minor ? 1 : 0 }) << "\nchords:";
    for (auto& c : s.chords) t << " " << cm::chordName (c);
    return t + "\n";
}

static bool parseChord (const String& txt, cm::Chord& out)
{
    static const char* roots[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    static const char* alt[] = { "", "Db", "", "D#", "", "", "Gb", "", "G#", "", "A#", "" };
    int root = -1, len = 0;
    for (int r = 0; r < 12; ++r)
        for (auto* n : { roots[r], alt[r] })
            if (*n && txt.startsWith (n) && (int) strlen (n) > len) { root = r; len = (int) strlen (n); }
    if (root < 0) return false;
    static const char* qs[] = { "", "m", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug" };
    const String rest = txt.substring (len);
    for (int q = 8; q >= 0; --q) if (rest == qs[q]) { out = { root, q }; return true; }
    return false;
}

static bool textToSet (const String& text, cm::Set& s)
{
    auto lines = StringArray::fromLines (text);
    if (! lines[0].startsWith ("D4WN CHORD SET")) return false;
    for (auto& l : lines)
    {
        if (l.startsWith ("name:")) s.name = l.fromFirstOccurrenceOf (":", false, false).trim().toStdString();
        if (l.startsWith ("mood:")) s.mood = l.fromFirstOccurrenceOf (":", false, false).trim().toStdString();
        if (l.startsWith ("key:")) { cm::Chord k; if (parseChord (l.fromFirstOccurrenceOf (":", false, false).trim(), k)) { s.key = k.root; s.minor = k.quality == 1; } }
        if (l.startsWith ("chords:"))
        {
            auto cs = StringArray::fromTokens (l.fromFirstOccurrenceOf (":", false, false), " ", "");
            cs.removeEmptyStrings();
            for (int i = 0; i < jmin (8, cs.size()); ++i) parseChord (cs[i], s.chords[(size_t) i]);
        }
    }
    return true;
}

ChordBar::ChordBar (Session& se) : s (se)
{
    for (auto* b : { &onBtn, &setBtn, &followBtn, &splitBtn, &voiceBtn, &bassBtn, &setsMenu }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    onBtn.isOn = [this] { return s.chordModeOn(); };
    onBtn.onClick = [this] { s.setChordMode (! s.chordModeOn()); repaint(); };
    onBtn.setTooltip ("CHORD MODE on the selected track: white keys under the split play the set's chords, the keys above follow them");
    setBtn.onClick = [this] { setMenu(); };
    setBtn.setTooltip ("Pick a set: eight chords that belong together");
    followBtn.onClick = [this] { auto& sh = cm::Shared::get(); sh.followMode = (sh.followMode.load() + 1) % 3; refresh(); };
    followBtn.setTooltip ("How the right hand follows the chord: OFF, SCALE (its scale) or CHORD (only its notes: nothing can go wrong)");
    splitBtn.onClick = [this] {
        PopupMenu m;
        for (int n : { 48, 53, 55, 60, 65, 67, 72 })
            m.addItem (MidiMessage::getMidiNoteName (n, true, true, 3), true, cm::Shared::get().split.load() == n, [this, n] { cm::Shared::get().split = n; refresh(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (splitBtn));
    };
    splitBtn.setTooltip ("Where the chords end and the melody starts");
    voiceBtn.onClick = [this] { auto& sh = cm::Shared::get(); sh.wide = ! sh.wide.load(); refresh(); };
    voiceBtn.setTooltip ("CLOSE: chords close together | WIDE: spread like a pad");
    bassBtn.isOn = [] { return cm::Shared::get().bass.load(); };
    bassBtn.onClick = [this] { auto& sh = cm::Shared::get(); sh.bass = ! sh.bass.load(); refresh(); };
    bassBtn.setTooltip ("The chord's root an octave down");
    setsMenu.onClick = [this] { fileMenu(); };
    setsMenu.setTooltip ("Save your set as a file to share on Discord, load one, or type a code");
    for (int i = 0; i < 8; ++i)
    {
        auto* p = pads.add (new Pad (*this, i));
        addAndMakeVisible (p);
    }
    refresh();
    startTimerHz (30);
}

void ChordBar::refresh()
{
    auto& sh = cm::Shared::get();
    const auto& set = sh.set();
    setBtn.text = String (set.name) + "  -  " + String (set.mood).toUpperCase();
    static const char* fm[] = { "FOLLOW: OFF", "FOLLOW: SCALE", "FOLLOW: CHORD" };
    followBtn.text = fm[jlimit (0, 2, sh.followMode.load())];
    splitBtn.text = "SPLIT " + MidiMessage::getMidiNoteName (sh.split.load(), true, true, 3);
    voiceBtn.text = sh.wide.load() ? "WIDE" : "CLOSE";
    repaint();
    for (auto* p : pads) p->repaint();
}

void ChordBar::timerCallback()
{
    auto& sh = cm::Shared::get();
    /* a take: remember the clips before it, turn the new ones into what was heard afterwards */
    const bool rec = s.edit->getTransport().isRecording();
    if (rec && ! wasRecording)
    {
        clipsBefore.clear();
        for (auto* t : s.tracks()) for (auto* c : t->getClips()) clipsBefore.add (c->itemID);
        takeStartSlot = sh.current.load();
    }
    if (! rec && wasRecording && s.chordModeOn())
        Timer::callAfterDelay (300, [sp = Component::SafePointer<ChordBar> (this)] { if (sp != nullptr) sp->s.chordModeTakes (sp->clipsBefore, sp->takeStartSlot); });
    wasRecording = rec;
    if (sh.current.load() != shownCurrent) { shownCurrent = sh.current.load(); for (auto* p : pads) p->repaint(); }
    if (const auto n = sh.pressCount.load(); n != seenPresses)
    {
        seenPresses = n;
        if (sh.lastPressed.load() >= 0) s.recordChordPress (sh.lastPressed.load());
    }
}

void ChordBar::setMenu()
{
    PopupMenu m;
    const auto& sets = cm::builtInSets();
    for (size_t i = 0; i < sets.size(); ++i)
    {
        if (sets[i].hidden && ! unlocked.contains (String (sets[i].code))) continue;
        String label = String (sets[i].name) + "   " + String (sets[i].mood);
        m.addItem (label, [this, i] { cm::Shared::get().setSet (cm::builtInSets()[i]); refresh(); });
    }
    auto mine = setsFolder().findChildFiles (File::findFiles, false, "*.chords");
    if (! mine.isEmpty())
    {
        m.addSeparator();
        m.addSectionHeader ("YOUR SETS");
        for (auto& f : mine)
            m.addItem (f.getFileNameWithoutExtension(), [this, f] { cm::Set st; if (textToSet (f.loadFileAsString(), st)) { cm::Shared::get().setSet (st); refresh(); } });
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (setBtn));
}

void ChordBar::fileMenu()
{
    PopupMenu m;
    m.addItem ("Save this set ...", [this] {
        auto* w = new AlertWindow ("Save chord set", "A name for your set (it goes to Documents/D4WN/Chord Sets - share the file on Discord)", MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", String (cm::Shared::get().set().name));
        w->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r) {
            if (r != 1) return;
            auto st = cm::Shared::get().set();
            st.name = w->getTextEditorContents ("n").trim().toUpperCase().toStdString();
            st.hidden = false;
            setsFolder().createDirectory();
            setsFolder().getChildFile (File::createLegalFileName (String (st.name)) + ".chords").replaceWithText (setToText (st));
            cm::Shared::get().setSet (st);
            refresh();
        }), true);
    });
    m.addItem ("Show the sets folder", [] { setsFolder().createDirectory(); setsFolder().revealToUser(); });
    m.addItem ("Copy this set as text (to paste on Discord)", [] { SystemClipboard::copyTextToClipboard (setToText (cm::Shared::get().set())); });
    m.addItem ("Paste a set from text", [this] { cm::Set st; if (textToSet (SystemClipboard::getTextFromClipboard(), st)) { cm::Shared::get().setSet (st); refresh(); } });
    m.addSeparator();
    m.addItem ("Enter a code ...", [this] {
        auto* w = new AlertWindow ("Code", "Heard of a secret set? Type its code.", MessageBoxIconType::NoIcon);
        w->addTextEditor ("c", {});
        w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r) {
            if (r != 1) return;
            const String code = w->getTextEditorContents ("c").trim().toUpperCase();
            for (auto& st : cm::builtInSets())
                if (st.hidden && code == String (st.code))
                {
                    unlocked.addIfNotAlreadyThere (code);
                    cm::Shared::get().setSet (st);
                    toast = "UNLOCKED: " + String (st.name);
                    toastUntil = Time::getMillisecondCounter() + 3000;
                    refresh();
                    return;
                }
            toast = "Nothing behind that code ...";
            toastUntil = Time::getMillisecondCounter() + 2000;
            repaint();
        }), true);
    });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (setsMenu));
}

void ChordBar::paint (Graphics& g)
{
    g.fillAll (theme::dark (0xff0b0c0f));
    g.setColour (GLOW.withAlpha (0.35f));
    g.drawHorizontalLine (0, 0, (float) getWidth());
    auto head = getLocalBounds().removeFromLeft (230).reduced (14, 8).toFloat();
    print (g, "CHORD MODE", head.removeFromTop (20), Justification::centredLeft, 13.0f, TEXT);
    if (Time::getMillisecondCounter() < toastUntil)
        print (g, toast, getLocalBounds().toFloat().withTrimmedLeft (240).withHeight (14).translated (0, 2), Justification::centredLeft, 10.5f, WARN);
}

void ChordBar::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto left = r.removeFromLeft (216);
    left.removeFromTop (22);
    auto row1 = left.removeFromTop (30);
    onBtn.setBounds (row1.removeFromLeft (60));
    row1.removeFromLeft (6);
    setBtn.setBounds (row1);
    left.removeFromTop (6);
    auto row2 = left.removeFromTop (30);
    setsMenu.setBounds (row2.removeFromLeft (100));
    auto right = r.removeFromRight (250);
    right.removeFromTop (jlimit (0, 22, right.getHeight() - 66));
    auto a = right.removeFromTop (jmin (32, right.getHeight() / 2)).reduced (0, 2);
    followBtn.setBounds (a.removeFromLeft (140)); a.removeFromLeft (6); splitBtn.setBounds (a);
    right.removeFromTop (4);
    auto b = right.removeFromTop (jmin (32, right.getHeight())).reduced (0, 2);
    voiceBtn.setBounds (b.removeFromLeft (120)); b.removeFromLeft (6); bassBtn.setBounds (b);
    r.reduce (14, 0);
    /* pads keep a sensible size: a bigger zone doesn't make giant keys */
    const int w = jmin (r.getWidth() / 8, 124), h = jmin (r.getHeight(), 84);
    const int x0 = r.getX() + (r.getWidth() - w * 8) / 2;
    for (int i = 0; i < 8; ++i) pads[i]->setBounds (x0 + i * w, r.getY(), w - 6, h);
}

/* ---- a pad: the chord's name big, its key below; hold it to hear it; right-click: change the chord ---- */
void ChordBar::Pad::paint (Graphics& g)
{
    auto& sh = cm::Shared::get();
    const auto& c = sh.set().chords[(size_t) slot];
    const bool lit = sh.current.load() == slot;
    auto r = getLocalBounds().toFloat().reduced (1);
    g.setColour (lit ? GLOW.withAlpha (0.22f) : theme::dark (0xff15171b));
    g.fillRoundedRectangle (r, 8);
    g.setColour (lit ? GLOW : Colour (0x22ffffff));
    g.drawRoundedRectangle (r, 8, lit ? 2.0f : 1.0f);
    print (g, cm::chordName (c), r.withTrimmedBottom (r.getHeight() * 0.3f), Justification::centred, jmin (24.0f, r.getHeight() * 0.32f), lit ? Colours::white : TEXT);
    static const char* keys[] = { "C", "D", "E", "F", "G", "A", "B", "LOW B" };
    print (g, String (slot + 1) + "   " + keys[slot], r.withTop (r.getBottom() - r.getHeight() * 0.32f), Justification::centred, 10.0f, DIM);
}

void ChordBar::Pad::mouseDown (const MouseEvent& e)
{
    auto& sh = cm::Shared::get();
    if (e.mods.isPopupMenu())
    {
        static const char* roots[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        static const char* qn[] = { "major", "minor", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug" };
        PopupMenu m, root, q;
        const auto cur = sh.set().chords[(size_t) slot];
        auto change = [this] (int r, int k) {
            auto st = cm::Shared::get().set();
            auto& c = st.chords[(size_t) slot];
            if (r >= 0) c.root = r;
            if (k >= 0) c.quality = k;
            if (st.name.rfind ("MY ", 0) != 0) st.name = "MY " + st.name;
            cm::Shared::get().setSet (st);
            bar.refresh();
        };
        for (int r = 0; r < 12; ++r) root.addItem (roots[r], true, cur.root == r, [change, r] { change (r, -1); });
        for (int k = 0; k < 9; ++k) q.addItem (qn[k], true, cur.quality == k, [change, k] { change (-1, k); });
        m.addSubMenu ("Root", root);
        m.addSubMenu ("Type", q);
        m.showMenuAsync ({});
        return;
    }
    if (! s().chordModeOn()) s().setChordMode (true);
    sh.padEvent = slot + 1;
    repaint();
}

void ChordBar::Pad::mouseUp (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) cm::Shared::get().padEvent = -(slot + 1);
}

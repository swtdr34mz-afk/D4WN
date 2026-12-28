/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* KEYBOARD, above the tabs: a piano for the mouse, for everyone without a MIDI keyboard. It plays through the same input as KEYS
 * (Session::keysNote): the selected track hears it, REC records it, CHORD MODE makes chords of its low keys.
 *   press          a note, further down on the key: louder; slide: the next one
 *   right-click    the key stays down (and once more: up), so one mouse can hold a chord */
#pragma once
#include "Theme.h"
#include "../Session.h"
#include "../ChordMode.h"

te::Plugin* soundOf (te::AudioTrack&);

class PlayKeys : public Component, public TooltipClient, private Timer
{
public:
    static constexpr int tall = 92, sideW = 104;
    explicit PlayKeys (Session& x) : s (x)
    {
        setOpaque (true); setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false);
        for (auto* b : { &down, &up, &letters }) { addAndMakeVisible (b); b->textHeight = 11.0f; b->setMouseClickGrabsKeyboardFocus (false); }
        down.onClick = [this] { move (-1); }; up.onClick = [this] { move (1); };
        letters.isOn = [this] { return s.computerKeys; };
        letters.onClick = [this] { s.setComputerKeys (! s.computerKeys); repaint(); };
        down.setTooltip ("An octave lower"); up.setTooltip ("An octave higher");
        letters.setTooltip ("KEYS: the letters of your computer keyboard play too, they stand on the keys (M). Z / X: octave, C / V: softer / harder");
        first = jlimit (0, 96, s.uiSetting ("playKeysFirst", -1) >= 0 ? s.uiSetting ("playKeysFirst", 36) : -12);
        placed = s.uiSetting ("playKeysFirst", -1) >= 0;
    }
    ~PlayKeys() override { letGo (true); }

    void open (bool on) { setVisible (on); if (on) { s.wantKeysInput(); startTimerHz (30); } else { letGo (true); stopTimer(); } }
    /* every key up: the mouse's, and with all the held ones */
    void letGo (bool all)
    {
        if (hand >= 0) { const int n = hand; hand = -1; if (! held[(size_t) n]) play (n, false); }
        if (all) for (int n = 0; n < 128; ++n) if (held[(size_t) n]) { held[(size_t) n] = false; play (n, false); }
    }

    /* ---- places: white keys share the width, as many octaves as stay easy to hit ---- */
    int octaves() const { return jlimit (1, 8, (int) ((float) keyArea().getWidth() / (7.0f * 23.0f))); }
    int lowest() const { return jlimit (0, jmax (0, 120 - 12 * octaves()), first); }
    int highest() const { return jmin (127, lowest() + 12 * octaves()); }      /* the C on top of the last one */
    static bool black (int n) { const int p = n % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }
    Rectangle<float> keyRect (int n) const
    {
        static const int white[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
        static const float lean[12] = { 0, -0.08f, 0, 0.08f, 0, 0, -0.1f, 0, 0, 0, 0.1f, 0 };
        const auto a = keyArea().toFloat(); const float w = a.getWidth() / (float) (7 * octaves() + 1);
        const int d = n - lowest(), i = d / 12 * 7 + white[d % 12];
        if (! black (n)) return { a.getX() + (float) i * w, a.getY(), w, a.getHeight() };
        const float bw = w * 0.62f; return { a.getX() + ((float) i + 1.0f + lean[d % 12]) * w - bw * 0.5f, a.getY(), bw, a.getHeight() * 0.62f };
    }
    int keyAt (Point<float> p) const
    {
        if (! keyArea().toFloat().contains (p)) return -1;
        for (int n = lowest(); n <= highest(); ++n) if (black (n) && keyRect (n).contains (p)) return n;
        for (int n = lowest(); n <= highest(); ++n) if (! black (n) && keyRect (n).contains (p)) return n;
        return -1;
    }
    bool isHeld (int n) const { return held[(size_t) n]; }

    void resized() override
    {
        auto a = getLocalBounds().withWidth (sideW).reduced (8, 9); auto top = a.removeFromTop ((a.getHeight() - 4) / 2); a.removeFromTop (4);
        down.setBounds (top.removeFromLeft (top.getWidth() / 2 - 2)); top.removeFromLeft (4); up.setBounds (top); letters.setBounds (a);
        if (! placed) { first = 60 - 12 * (octaves() / 2); }      /* middle C in the middle */
    }
    void mouseDown (const MouseEvent& e) override
    {
        const int n = keyAt (e.position); if (n < 0) return;
        if (e.mods.isPopupMenu())
        {
            held[(size_t) n] = ! held[(size_t) n]; play (n, held[(size_t) n], force (n, e.position));
            repaint(); return;
        }
        if (held[(size_t) n]) { held[(size_t) n] = false; play (n, false); }      /* a held one: struck anew */
        hand = n; play (n, true, force (n, e.position));
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (hand < 0) return;
        const auto a = keyArea().toFloat(); const int n = keyAt (a.reduced (1).getConstrainedPoint (e.position));
        if (n < 0 || n == hand) return;
        if (! held[(size_t) hand]) play (hand, false);
        hand = n; if (! held[(size_t) n]) play (n, true, force (n, e.position));
    }
    void mouseUp (const MouseEvent&) override { letGo (false); repaint(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { roll += w.deltaY; if (std::abs (roll) > 0.2f) { move (roll > 0 ? 1 : -1); roll = 0; } }
    String getTooltip() override { return "Play with the mouse: further down on a key is louder, slide over the keys  |  right-click: the key stays down, for chords  |  wheel: octaves"; }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto* t = s.selectedTrack(); const Colour lit = t != nullptr ? s.colourOf (*t) : GLOW;
        g.fillAll (dark (0xff08090b)); g.setColour (Colour (0x18ffffff)); g.fillRect (0, 0, getWidth(), 1);
        auto& ch = chordmode::Shared::get(); const bool chords = s.chordModeOn(); const int split = ch.split.load();
        const auto a = keyArea().toFloat();
        static const char* map = "AWSEDFTGYHUJKOLP;'"; const int base = s.keysOctave * 12 + 12;
        auto letter = [&] (int n) { return s.computerKeys && n >= base && n < base + 18 ? String::charToString ((juce_wchar) map[n - base]) : String(); };
        for (int pass = 0; pass < 2; ++pass)
            for (int n = lowest(); n <= highest(); ++n)
            {
                if (black (n) != (pass == 1)) continue;
                const bool on = s.keysDown[(size_t) n]; const float give = on ? 0.0f : 3.0f;       /* a pressed key lies deeper: its front edge is gone */
                auto r = keyRect (n);
                if (pass == 0)
                {
                    r = r.reduced (0.75f, 0); const auto face = r.withTrimmedBottom (give);
                    /* worn a little, no two the same */
                    const float age = (float) ((n * 37) % 11) / 11.0f; const Colour bone = Colour (0xffcfcabd).withMultipliedBrightness (0.86f + 0.08f * age);
                    g.setColour (Colour (0xff6d6a62)); g.fillRoundedRectangle (r, 2.5f);
                    g.setGradientFill (ColourGradient (bone.darker (0.55f), 0, r.getY(), bone, 0, r.getY() + r.getHeight() * 0.32f, false)); g.fillRoundedRectangle (face, 2.5f);
                    if (chords && n < split) { g.setColour (GLOW.withAlpha (0.16f)); g.fillRoundedRectangle (face, 2.5f); }
                    if (on)
                    {
                        g.setGradientFill (ColourGradient (lit.withAlpha (0.25f), 0, r.getY(), lit.withAlpha (0.95f), 0, r.getBottom(), false)); g.fillRoundedRectangle (face, 2.5f);
                    }
                    else { g.setColour (Colours::white.withAlpha (0.20f)); g.fillRect (face.getX() + 1.5f, face.getBottom() - 1.5f, face.getWidth() - 3.0f, 1.0f); }
                    const Colour ink (0xff34363a); const auto foot = face.withTop (face.getBottom() - 17.0f);
                    const int slot = chords && n < split && n >= split - 13 ? chordmode::slotOf (n, split) : -1;
                    if (const auto l = letter (n); l.isNotEmpty()) print (g, l, foot, Justification::centred, 11.5f, Colours::black);
                    else if (slot >= 0) print (g, String (chordmode::chordName (ch.set().chords[(size_t) slot])), foot, Justification::centred, 9.5f, Colours::black);
                    else if (n % 12 == 0) print (g, "C" + String (n / 12 - 2), foot, Justification::centred, 9.5f, ink);
                }
                else
                {
                    g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (1.5f, on ? 0.5f : 2.0f).expanded (0.5f, 0.5f), 2.5f);
                    g.setColour (dark (0xff050506)); g.fillRoundedRectangle (r, 2.0f);
                    const auto face = r.reduced (1.6f, 0).withTrimmedBottom (on ? 2.0f : 6.0f);
                    g.setGradientFill (ColourGradient (Colour (0xff17181b), 0, r.getY(), on ? lit : Colour (0xff34363b), 0, face.getBottom(), false)); g.fillRoundedRectangle (face, 1.5f);
                    g.setColour (Colours::white.withAlpha (on ? 0.35f : 0.13f)); g.fillRect (face.getX() + 1.5f, face.getBottom() - 1.0f, face.getWidth() - 3.0f, 1.0f);
                    if (const auto l = letter (n); l.isNotEmpty()) print (g, l, face.withTop (face.getBottom() - 15.0f), Justification::centred, 10.5f, on ? Colours::black : TEXT);
                }
                if (held[(size_t) n]) { g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (5, 5).withCentre ({ r.getCentreX(), r.getY() + 9.0f })); }     /* it stays down */
            }
        /* the lid throws its shadow on the keys */
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.55f), 0, a.getY(), Colours::transparentBlack, 0, a.getY() + 9.0f, false)); g.fillRect (a.withHeight (9.0f));
        if (t == nullptr || soundOf (*t) == nullptr)
        {
            g.setColour (dark (0xff08090b).withAlpha (0.78f)); g.fillRect (a);
            print (g, "Click a track with an instrument, then play it here", a, Justification::centred, 13.0f, TEXT);
        }
    }

private:
    Session& s; int first = 36, hand = -1; bool placed = false; float roll = 0;
    std::array<bool, 128> held {}, shown {};
    te::EditItemID on, seen; int64 look = 0;
    CapButton down { "<", 163 }, up { ">", 164 }, letters { "A S D F", 165 };

    Rectangle<int> keyArea() const { return getLocalBounds().withTrimmedLeft (sideW).withTrimmedRight (8).withTrimmedTop (6).withTrimmedBottom (4); }
    int force (int n, Point<float> p) const { const auto r = keyRect (n); return jlimit (40, 127, roundToInt (45.0f + 80.0f * (p.y - r.getY()) / jmax (1.0f, r.getHeight()))); }
    void move (int by) { const int was = lowest(); letGo (false); first = jlimit (0, jmax (0, 120 - 12 * octaves()), was + 12 * by); placed = true; s.setUiSetting ("playKeysFirst", first); repaint(); }
    void play (int n, bool down1, int vel = 100) { s.keysNote (n, down1, vel); repaint(); }
    void timerCallback() override
    {
        /* another track: what was held there ends there */
        auto* t = s.selectedTrack(); const auto id = t != nullptr ? t->itemID : te::EditItemID();
        if (id != seen)
        {
            if (auto* old = s.edit != nullptr ? dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, seen)) : nullptr)
                for (int n = 0; n < 128; ++n) if (held[(size_t) n] || n == hand) old->injectLiveMidiMessage (MidiMessage::noteOff (1, n), {});
            letGo (true); seen = id; repaint();
        }
        auto& ch = chordmode::Shared::get();
        const int64 now = (int64) s.chordModeOn() | ((int64) ch.split.load() << 1) | ((int64) s.computerKeys << 10) | ((int64) s.keysOctave << 11) | ((int64) ch.live.load() << 16) | ((int64) (t != nullptr ? (int) s.colourOf (*t).getARGB() : 0) << 20);
        if (now != look || shown != s.keysDown) { look = now; shown = s.keysDown; repaint(); }
    }
};

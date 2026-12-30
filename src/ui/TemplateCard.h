/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* FILE > Save as template: a name and what goes along. A template by that name is replaced, and the button says so first. */
#pragma once
#include "Theme.h"
#include "../Session.h"

class TemplateCard : public Component
{
public:
    std::function<void()> onClose;      /* deletes this */
    std::function<void()> onSaved;

    explicit TemplateCard (Session& se) : s (se)
    {
        for (auto& t : Session::templates()) there.add (File::createLegalFileName (t.name));
        for (auto* b : { &ok, &no }) { addAndMakeVisible (*b); b->textHeight = 14.0f; }
        ok.isOn = [this] { return legal().isNotEmpty(); };
        ok.onClick = [this] { save(); };
        no.onClick = [this] { gone(); };
        addAndMakeVisible (name);
        name.setFont (theme::font (17.0f));
        name.setColour (TextEditor::backgroundColourId, theme::dark (0xff0b0c0f));
        name.setColour (TextEditor::outlineColourId, theme::LINE_HI);
        name.setColour (TextEditor::focusedOutlineColourId, theme::GLOW);
        name.setColour (TextEditor::textColourId, theme::TEXT);
        name.setJustification (Justification::centredLeft);
        name.setInputRestrictions (60);
        const auto from = s.templateOfSong();       /* started from one: most likely that one gets better */
        const auto song = s.file.getFileNameWithoutExtension();
        name.setText (from.isNotEmpty() ? from : s.isUntitled() || song.matchesWildcard ("Song ????-??-?? ??-??*", true) ? String ("My setup") : song, false);
        name.onTextChange = [this] { look(); };
        name.onReturnKey = [this] { save(); };
        name.onEscapeKey = [this] { gone(); };
        look();
        setWantsKeyboardFocus (true);
    }

    void start() { name.grabKeyboardFocus(); name.selectAll(); }
    void type (const String& t) { name.setText (t); look(); }
    void take (bool withClips) { clips = withClips; repaint(); }
    bool replaces() const { return there.contains (legal(), true); }
    String shownName() const { return name.getText(); }
    void save()
    {
        if (legal().isEmpty()) return;
        if (! s.saveTemplate (name.getText(), clips)) return;      /* (the line at the bottom says why) */
        if (onSaved) onSaved();
        gone();
    }

    void resized() override
    {
        auto c = inner();
        name.setBounds (c.withTrimmedTop (56).withHeight (38));
        auto row = c.removeFromBottom (42);
        ok.setBounds (row.removeFromLeft (200)); row.removeFromLeft (12);
        no.setBounds (row.removeFromLeft (140));
    }
    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (Colours::black.withAlpha (0.6f));
        const auto c = card().toFloat();
        g.setColour (theme::dark (0xff090c10)); g.fillPath (chamfer (c, 14));
        g.setColour (GLOW.withAlpha (0.7f)); g.strokePath (chamfer (c.reduced (0.5f), 14), PathStrokeType (1.2f));
        auto r = inner().toFloat();
        print (g, "SAVE AS TEMPLATE", r.removeFromTop (20), Justification::centredLeft, 14.0f, GLOW);
        print (g, "The next song can start with everything you have set up here.", r.removeFromTop (28), Justification::centredLeft, 13.0f, DIM);
        static const char* names[] = { "ONLY THE TRACKS", "THE CLIPS TOO" };
        static const char* subs[] = { "Synths, effects, sends, mixer and mastering. No notes, no recordings, no automation",
                                      "Everything as it is now, with beats, notes and recordings" };
        for (int i = 0; i < 2; ++i)
        {
            const auto b = tile (i).toFloat();
            const bool on = (i == 1) == clips, over = i == hover;
            g.setColour (on ? GLOW.withAlpha (0.12f) : theme::dark (0xff0b0c0f)); g.fillPath (chamfer (b, 10));
            g.setColour (on ? GLOW : over ? TEXT.withAlpha (0.5f) : LINE_HI); g.strokePath (chamfer (b.reduced (0.5f), 10), PathStrokeType (on ? 1.8f : 1.1f));
            const auto t = b.reduced (16, 12);
            print (g, names[i], t.withHeight (20), Justification::centredLeft, 14.5f, on ? TEXT : TEXT.withAlpha (0.75f));
            print (g, subs[i], t.withTrimmedTop (24), Justification::topLeft, 12.0f, DIM, 3);
        }
        if (replaces()) print (g, "There is a template by this name. Your songs from it stay as they are.", { b0(), (float) ok.getY() - 28, r.getWidth(), 20 }, Justification::centredLeft, 12.0f, Colour (0xffffb545));
    }
    void mouseMove (const MouseEvent& e) override
    {
        int h = -1; for (int i = 0; i < 2; ++i) if (tile (i).contains (e.getPosition())) h = i;
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseDown (const MouseEvent& e) override
    {
        for (int i = 0; i < 2; ++i) if (tile (i).contains (e.getPosition())) { take (i == 1); return; }
        if (! card().contains (e.getPosition())) gone();
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey) { gone(); return true; }
        if (k == KeyPress::returnKey) { save(); return true; }
        return false;
    }
    Rectangle<int> tile (int i) const
    {
        const auto c = inner();
        const int w = (c.getWidth() - 14) / 2;
        return { c.getX() + i * (w + 14), c.getY() + 108, w, 92 };
    }
    /* "": everything has its place */
    String misfit() const
    {
        if (! getLocalBounds().contains (card())) return "the card is bigger than the window";
        for (int i = 0; i < 2; ++i) if (! card().contains (tile (i)) || tile (i).intersects (name.getBounds()) || tile (i).getBottom() > ok.getY() - 28) return "tile " + String (i);
        return card().contains (ok.getBounds()) && card().contains (no.getBounds()) ? String() : String ("the buttons");
    }

private:
    Session& s;
    CapButton ok { "SAVE", 985 }, no { "CANCEL", 986 };
    TextEditor name;
    StringArray there;
    bool clips = false;
    int hover = -1;

    String legal() const { return File::createLegalFileName (name.getText().trim()); }
    void look() { ok.text = replaces() ? "REPLACE IT" : "SAVE"; ok.repaint(); repaint(); }
    Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (jmin (660, getWidth() - 20), jmin (322, getHeight() - 20)); }
    Rectangle<int> inner() const { return card().reduced (24, 18); }
    float b0() const { return (float) inner().getX(); }
    void gone() { MessageManager::callAsync ([f = onClose] { if (f) f(); }); }
};

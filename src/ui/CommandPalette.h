/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Ctrl+K: type what you want, Enter does it. Every command, every instrument and effect, with its key next to it -
   so this is also the list of all shortcuts (?). Like Bitwig's and Ableton 12's search, but for doing things.
   Or say it: a sentence ("duck bass to kick") is understood by Say.h; what will happen stands on top before Enter. */
#pragma once
#include "Theme.h"
#include "../Say.h"

class CommandPalette : public Component, private TextEditor::Listener, private KeyListener
{
public:
    struct Cmd { String name, key, group; std::function<void()> run; };

    using Picks = std::vector<std::vector<int>>;
    std::function<say::Answer (const String&, const Picks&)> understand;
    std::function<void (const std::vector<say::Action>&, const String& preview)> doIt;

    CommandPalette (Array<Cmd> all, std::function<void()> close) : cmds (std::move (all)), onClose (std::move (close))
    {
        addAndMakeVisible (field);
        field.setFont (theme::font (17.0f));
        field.setTextToShowWhenEmpty ("Search, or say it: export, chords, mute vocals ...", theme::DIM);
        field.setColour (TextEditor::backgroundColourId, theme::dark (0xff0b0c0f));
        field.setColour (TextEditor::outlineColourId, theme::GLOW.withAlpha (0.5f));
        field.setColour (TextEditor::focusedOutlineColourId, theme::GLOW);
        field.addListener (this);
        field.addKeyListener (this);
        filter();
    }
    void type (const String& t) { field.setText (t, false); picks.clear(); filter(); }
    /* self-test: Enter; what stands on top */
    void enter() { runSelected(); }
    void next() { move (1); }
    String topLine() const { return said.isEmpty() ? String() : said[0].text; }
    int numAnswers() const { int n = 0; for (auto& r : said) n += r.can ? 1 : 0; return n; }
    void visibilityChanged() override { if (isVisible()) field.grabKeyboardFocus(); }
    void parentHierarchyChanged() override { field.grabKeyboardFocus(); }

    void resized() override
    {
        box = getLocalBounds().withSizeKeepingCentre (jmin (680, getWidth() - 40), jmin (520, getHeight() - 80)).withY (90);
        field.setBounds (box.reduced (14).removeFromTop (38));
    }
    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0x99000000));
        g.setColour (theme::dark (0xff15171b));
        g.fillRoundedRectangle (box.toFloat(), 10.0f);
        g.setColour (theme::GLOW.withAlpha (0.35f));
        g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 10.0f, 1.0f);
        auto list = box.reduced (14).withTrimmedTop (48);
        for (int i = 0; i < said.size(); ++i)
        {
            auto& c = said.getReference (i);
            auto r = list.removeFromTop (sayH).toFloat().reduced (0, 1);
            const Colour lamp = c.kind == Said::go ? theme::GLOW : c.kind == Said::no ? theme::WARN : theme::DIM;
            if (c.can) { g.setColour (theme::GLOW.withAlpha (i == sel ? 0.20f : 0.06f)); g.fillRoundedRectangle (r, 5.0f); }
            if (c.kind != Said::hint) { g.setColour (lamp.withAlpha (c.can && i != sel ? 0.35f : 0.9f)); g.fillRoundedRectangle (r.withWidth (3.0f).reduced (0, 5), 1.5f); }
            theme::print (g, c.group, r.removeFromLeft (110).reduced (12, 0), Justification::centredLeft, 10.5f, lamp);
            if (c.can && i == sel) theme::print (g, "Enter", r.removeFromRight (56).reduced (8, 0), Justification::centredRight, 11.5f, theme::GLOW.withAlpha (0.8f));
            theme::print (g, c.text, r.reduced (4, 0), Justification::centredLeft, c.kind == Said::hint ? 12.0f : 14.0f, c.kind == Said::hint ? theme::DIM : theme::TEXT, 2);
        }
        if (! said.isEmpty()) list.removeFromTop (6);
        const int rows = list.getHeight() / rowH, at = sel - said.size();
        top = jlimit (0, jmax (0, shown.size() - rows), at < 0 ? 0 : jlimit (at - rows + 1, at, top));
        for (int i = 0; i < rows && top + i < shown.size(); ++i)
        {
            auto& c = cmds.getReference (shown[top + i]);
            auto r = list.removeFromTop (rowH).toFloat();
            const bool on = top + i == at;
            if (on) { g.setColour (theme::GLOW.withAlpha (0.18f)); g.fillRoundedRectangle (r, 5.0f); }
            theme::print (g, c.group, r.removeFromLeft (110).reduced (8, 0), Justification::centredLeft, 10.5f, theme::DIM);
            theme::print (g, c.key, r.removeFromRight (150).reduced (8, 0), Justification::centredRight, 11.5f, theme::GLOW.withAlpha (0.8f));
            theme::print (g, c.name, r.reduced (4, 0), Justification::centredLeft, 14.0f, on ? theme::TEXT : theme::TEXT.withAlpha (0.8f));
        }
        if (shown.isEmpty() && said.isEmpty()) theme::print (g, "Nothing with that name", list.toFloat(), Justification::centredTop, 13.0f, theme::DIM);
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (! box.contains (e.getPosition())) { onClose(); return; }
        int y = e.y - (box.getY() + 14 + 48);
        if (y < 0) return;
        if (y < said.size() * sayH) { const int i = y / sayH; if (said[i].can) { sel = i; runSelected(); } return; }
        y -= said.size() * sayH + (said.isEmpty() ? 0 : 6);
        if (const int i = top + y / rowH; y >= 0 && isPositiveAndBelow (i, shown.size())) { sel = said.size() + i; runSelected(); }
    }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { move (- (int) (w.deltaY * 12)); }

private:
    Array<Cmd> cmds;
    Array<int> shown;
    std::function<void()> onClose;
    TextEditor field;
    Rectangle<int> box;
    int sel = 0, top = 0;
    static constexpr int rowH = 30, sayH = 38;

    /* what a sentence means: the plan (Enter does it), a question with its answers, or why it can't be done */
    struct Said { enum Kind { go, ask, no, hint } kind; String group, text; bool can; std::vector<say::Action> actions; Picks picks; };
    Array<Said> said;
    Picks picks;
    void think()
    {
        said.clear();
        const auto t = field.getText().trim();
        if (understand == nullptr) return;
        if (t.isEmpty()) { said.add ({ Said::hint, "SAY IT", "group drums  |  duck bass to kick  |  mute vocals  |  the vocal sounds dull  |  tempo 128", false, {}, {} }); return; }
        auto a = understand (t, picks);
        if (a.state == say::Answer::ready) said.add ({ Said::go, "DO IT", a.text, true, a.actions, {} });
        if (a.state == say::Answer::problem) said.add ({ Said::no, "NOT YET", a.text, false, {}, {} });
        if (a.state == say::Answer::choose)
        {
            said.add ({ Said::ask, "WHICH ONE", a.text, false, {}, {} });
            for (auto& c : a.choices) said.add ({ Said::go, String (said.size()), c.label, true, c.actions, c.picks });
        }
    }
    int count() const { return said.size() + shown.size(); }
    /* only what Enter can do gets the light */
    void move (int by)
    {
        int s = jlimit (0, jmax (0, count() - 1), sel + by);
        const int step = by < 0 ? -1 : 1;
        while (isPositiveAndBelow (s, said.size()) && ! said[s].can) { if (! isPositiveAndBelow (s + step, count())) return; s += step; }
        sel = s; repaint();
    }

    /* every word must appear somewhere in the name or the group; names that start with the text come first */
    void filter()
    {
        const auto words = StringArray::fromTokens (field.getText().toLowerCase(), " ", {});
        Array<std::pair<int, int>> scored;
        for (int i = 0; i < cmds.size(); ++i)
        {
            const auto hay = (cmds[i].name + " " + cmds[i].group + " " + cmds[i].key).toLowerCase();
            bool all = true;
            for (auto& w : words) all = all && hay.contains (w);
            if (! all) continue;
            const int score = words.isEmpty() ? 0 : (cmds[i].name.toLowerCase().startsWith (words[0]) ? 0 : 1);
            scored.add ({ score, i });
        }
        std::stable_sort (scored.begin(), scored.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        shown.clear();
        for (auto& p : scored) shown.add (p.second);
        think();
        sel = 0; top = 0;
        /* a question: the first answer. An empty field: the first command. A refusal keeps the light: Enter must not do something else instead */
        if (! said.isEmpty() && ! said[0].can && said[0].kind != Said::no) sel = jmin (1, jmax (0, count() - 1));
        repaint();
    }
    void runSelected()
    {
        if (isPositiveAndBelow (sel, said.size()))
        {
            const auto r = said[sel];
            if (! r.can) return;
            if (r.actions.empty()) { picks = r.picks; filter(); return; }      /* one more question */
            String what = r.text;
            if (understand != nullptr && ! r.picks.empty()) if (auto a = understand (field.getText().trim(), r.picks); a.state == say::Answer::ready) what = a.text;
            auto go = doIt;
            onClose();
            if (go) go (r.actions, what);
            return;
        }
        if (! isPositiveAndBelow (sel - said.size(), shown.size())) return;
        auto run = cmds[shown[sel - said.size()]].run;
        onClose();          /* closes (deletes) this first */
        if (run) run();
    }
    void textEditorTextChanged (TextEditor&) override { picks.clear(); filter(); }
    void textEditorReturnKeyPressed (TextEditor&) override { runSelected(); }
    void textEditorEscapeKeyPressed (TextEditor&) override { onClose(); }
    bool keyPressed (const KeyPress& k, Component*) override { return keyPressed (k); }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::downKey) { move (1); return true; }
        if (k == KeyPress::upKey) { move (-1); return true; }
        if (k == KeyPress::escapeKey) { onClose(); return true; }
        return false;
    }
};

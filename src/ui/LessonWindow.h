/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* T34CH: a small window beside the synth. It says what to turn, watches the real knobs, and explains what happened.
   The sound from before is kept and comes back unless you want the new one. The lessons are in ../Lessons.h. */
#pragma once
#include "../Lessons.h"
#include "../Session.h"
#include "../FourAmPlugin.h"
#include "Theme.h"

class LessonWindow : public Component, private Timer
{
public:
    LessonWindow (Session& se, te::Plugin& p, const lessons::Course& c) : s (se), plugin (&p), course (c)
    {
        for (int i = 0; i < p.getNumAutomatableParameters(); ++i) if (auto a = p.getAutomatableParameter (i)) before.push_back ({ a, a->getCurrentValue() });
        setWantsKeyboardFocus (true);
        for (auto* b : { &show, &next, &back, &close, &keep }) { b->textHeight = 11.0f; addChildComponent (b); }
        show.onClick = [this] { showMe(); };
        next.onClick = [this] { goOn(); };
        back.onClick = [this] { menu(); };
        keep.onClick = [this] { kept = true; shut(); };
        close.onClick = [this] { shut(); };
        StringArray notes = StringArray::fromTokens (c.phrase, " ", "");
        for (auto& n : notes) phrase.push_back (n == "-" ? -1 : n.getIntValue());
        load();
        menu();
        startTimerHz (30);
    }
    ~LessonWindow() override { stopTimer(); quiet(); if (! kept) giveBack(); }
    std::function<void()> onClosed;                     /* the owner deletes it once the click is over */
    void open (Component& over)
    {
        const auto a = over.getTopLevelComponent()->getScreenBounds();
        const int w = jmin (430, a.getWidth() - 16), h = jmin (400, a.getHeight() - 16);
        setBounds (a.getRight() - w - 24, a.getY() + jmax (8, (int) ((float) a.getHeight() * 0.12f)), w, h);   /* top right: the synth's panel stays free */
        addToDesktop (ComponentPeer::windowIsTemporary, nullptr);
        setAlwaysOnTop (true);
        setVisible (true);
        toFront (true);
    }
    void shut()
    {
        if (closing) return;
        closing = true;
        stopTimer(); quiet();
        if (! kept) giveBack();
        kept = true;
        setVisible (false);
        if (onClosed) onClosed();
    }

    /* for the self-test */
    int lesson = -1, step = 0;
    bool solved = false;
    bool finished() const { return lesson >= 0 && step >= (int) now().steps.size(); }
    const lessons::Lesson& now() const { return course.list[(size_t) lesson]; }
    te::AutomatableParameter::Ptr knob (const char* name) const
    {
        for (auto& [p, v] : before) { ignoreUnused (v); if (p->getParameterName().trim() == name) return p; }
        return {};
    }
    static float way (te::AutomatableParameter& p) { return p.valueRange.convertTo0to1 (jlimit (p.valueRange.start, p.valueRange.end, p.getCurrentValue())); }
    static void put (te::AutomatableParameter& p, float w) { p.setParameter (p.valueRange.snapToLegalValue (p.valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, w))), sendNotification); }
    bool there (const lessons::Goal& g) const { auto p = knob (g.knob); if (p == nullptr) return true; const float w = way (*p); return w >= g.lo - 1.0e-3f && w <= g.hi + 1.0e-3f; }
    bool allThere() const { if (lesson < 0 || finished()) return false; for (auto& g : now().steps[(size_t) step].goals) if (! there (g)) return false; return true; }
    void begin (int l)
    {
        lesson = jlimit (0, (int) course.list.size() - 1, l); step = 0; solved = false; held = 0; moving = false;
        reset();
        for (auto& [name, w] : now().start) if (auto p = knob (name)) put (*p, w);
        place();
    }
    void goOn()
    {
        if (lesson < 0) return;
        if (finished()) { menu(); return; }
        if (! solved) return;
        ++step; solved = false; held = 0; moving = false;
        if (finished()) { done.addIfNotAlreadyThere (key (lesson)); save(); }
        place();
    }
    void showMe() { if (lesson >= 0 && ! finished() && ! solved) moving = true; }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        g.fillAll (dark (0xff0c0d10));
        g.setColour (GLOW.withAlpha (0.45f)); g.drawRect (r, 1.0f);
        print (g, "T34CH", { 20, 14, 120, 26 }, Justification::centredLeft, 20.0f, TEXT);
        print (g, course.plugin, { r.getWidth() - 170, 14, 150, 26 }, Justification::centredRight, 12.0f, GLOW);
        if (gone()) { words (g, "The synth is gone, so this lesson is over.", { 20, 60, r.getWidth() - 40, 60 }, 14.0f, TEXT); return; }
        if (lesson < 0)
        {
            print (g, course.title, { 20, 44, r.getWidth() - 40, 18 }, Justification::centredLeft, 11.0f, DIM);
            for (int i = 0; i < (int) course.list.size(); ++i)
            {
                auto c = card (i);
                const bool over = c.contains (getMouseXYRelative().toFloat()), was = done.contains (key (i));
                g.setColour (over ? Colour (0xff17232a) : Colour (0xff14161a)); g.fillRoundedRectangle (c, 4);
                g.setColour (over ? GLOW.withAlpha (0.7f) : Colour (0xff2c3038)); g.drawRoundedRectangle (c.reduced (0.5f), 4, 1);
                print (g, String (i + 1), c.withWidth (34), Justification::centred, 15.0f, was ? GLOW : DIM);
                auto t = c.withTrimmedLeft (38).withTrimmedRight (was ? 52.0f : 8.0f);
                print (g, course.list[(size_t) i].title, t.removeFromTop (c.getHeight() * 0.55f), Justification::bottomLeft, 13.0f, TEXT);
                print (g, course.list[(size_t) i].about, t, Justification::topLeft, 9.5f, DIM);
                if (was) print (g, "DONE", c.removeFromRight (46), Justification::centred, 9.0f, GLOW);
            }
            return;
        }
        print (g, now().title, { 20, 44, r.getWidth() - 130, 18 }, Justification::centredLeft, 12.0f, DIM);
        for (int i = 0; i < (int) now().steps.size(); ++i)   /* one dash per step */
        {
            Rectangle<float> d (r.getWidth() - 20.0f - 22.0f * (float) ((int) now().steps.size() - i), 51, 18, 3);
            g.setColour (i < step || (i == step && solved) ? GLOW : i == step ? GLOW.withAlpha (0.4f) : Colour (0xff2c3038)); g.fillRect (d);
        }
        if (finished())
        {
            words (g, "That was it. The knobs are where you left them: play with them, then keep the sound or get the one from before back.", { 20, 84, r.getWidth() - 40, 90 }, 15.0f, TEXT);
            return;
        }
        const auto& st = now().steps[(size_t) step];
        words (g, st.todo, { 20, 74, r.getWidth() - 40, 62 }, 15.0f, TEXT);
        float y = 144.0f;
        for (auto& go : st.goals)
        {
            auto p = knob (go.knob);
            const bool ok = there (go);
            print (g, go.panel != nullptr ? go.panel : go.knob, { 20, y, 150, 22 }, Justification::centredLeft, 11.0f, ok ? GLOW : TEXT);
            Rectangle<float> bar (176, y + 8, r.getWidth() - 176 - 96, 6);
            g.setColour (Colour (0xff1c1f25)); g.fillRect (bar);
            const float x0 = bar.getX() + bar.getWidth() * jlimit (0.0f, 1.0f, go.lo), x1 = bar.getX() + bar.getWidth() * jlimit (0.0f, 1.0f, go.hi);
            g.setColour (GLOW.withAlpha (ok ? 0.75f : 0.35f)); g.fillRect (x0, bar.getY() - 2, jmax (5.0f, x1 - x0), bar.getHeight() + 4);
            if (p != nullptr) { g.setColour (Colours::white); g.fillRect (bar.getX() + bar.getWidth() * way (*p) - 1.5f, bar.getY() - 6, 3.0f, bar.getHeight() + 12); }
            print (g, ok ? String ("there") : String (go.where), { r.getWidth() - 88, y, 68, 22 }, Justification::centredRight, 10.5f, ok ? GLOW : DIM);
            y += 26.0f;
        }
        if (solved) words (g, st.why, { 20, jmax (y + 8.0f, 208.0f), r.getWidth() - 40, r.getHeight() - 56 - jmax (y + 8.0f, 208.0f) }, 13.5f, GLOW.interpolatedWith (Colours::white, 0.55f));
    }
    void resized() override
    {
        auto f = getLocalBounds().reduced (20, 0).removeFromBottom (48).withTrimmedBottom (16);
        close.setBounds (f.removeFromRight (84)); f.removeFromRight (6);
        next.setBounds (f.removeFromRight (84));
        back.setBounds (f.removeFromLeft (84)); f.removeFromLeft (6);
        show.setBounds (f.withWidth (jmin (96, f.getWidth() - 6)));
        keep.setBounds (show.getBounds());
    }
    void mouseDown (const MouseEvent& e) override
    {
        dragging = true;
        if (lesson < 0 && ! gone()) for (int i = 0; i < (int) course.list.size(); ++i) if (card (i).contains (e.position)) { dragging = false; begin (i); return; }
        dragger.startDraggingComponent (this, e);
    }
    void mouseDrag (const MouseEvent& e) override { if (dragging) dragger.dragComponent (this, e, nullptr); }
    void mouseMove (const MouseEvent&) override { if (lesson < 0) repaint(); }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey) { shut(); return true; }
        if (k == KeyPress::returnKey) { goOn(); return true; }
        return false;
    }

private:
    Session& s;
    te::Plugin::Ptr plugin;
    const lessons::Course& course;
    std::vector<std::pair<te::AutomatableParameter::Ptr, float>> before;
    std::vector<int> phrase;
    StringArray done;
    CapButton show { "SHOW ME", 1760 }, next { "NEXT", 1761 }, back { "LESSONS", 1762 }, close { "CLOSE", 1763 }, keep { "KEEP SOUND", 1764 };
    ComponentDragger dragger;
    bool closing = false, dragging = false, kept = false, moving = false;
    int held = 0, beat = 0, sounding = -1;
    uint32 nextNote = 0;

    bool gone() const { return plugin == nullptr || plugin->getOwnerTrack() == nullptr; }
    static File doneFile() { return d4wnHome().getChildFile ("lessons.txt"); }
    String key (int l) const { return String (course.plugin) + "/" + course.list[(size_t) l].title; }
    void load() { done = StringArray::fromLines (doneFile().loadFileAsString()); done.removeEmptyStrings(); }
    void save() { d4wnHome().createDirectory(); doneFile().replaceWithText (done.joinIntoString ("\n")); }
    Rectangle<float> card (int i) const
    {
        const float top = 70.0f, h = jmin (52.0f, ((float) getHeight() - top - 56.0f) / (float) jmax (1, (int) course.list.size()) - 6.0f);
        return { 20.0f, top + (h + 6.0f) * (float) i, (float) getWidth() - 40.0f, h };
    }
    static void words (Graphics& g, const String& t, Rectangle<float> r, float size, Colour c)
    {
        AttributedString a; a.append (t, theme::font (size), c); a.setLineSpacing (2.0f); a.setWordWrap (AttributedString::byWord); a.draw (g, r);
    }
    void menu() { lesson = -1; step = 0; solved = false; moving = false; quiet(); if (! gone()) for (auto& [p, v] : before) p->setParameter (v, sendNotification); place(); }
    void place()
    {
        const bool in = lesson >= 0 && ! gone();
        close.setVisible (true);
        back.setVisible (in);
        show.setVisible (in && ! finished());
        keep.setVisible (in && finished());
        next.setVisible (in && ! finished());
        next.setAlpha (solved ? 1.0f : 0.35f);
        show.setAlpha (solved ? 0.35f : 1.0f);
        repaint();
    }
    void giveBack() { if (! gone()) for (auto& [p, v] : before) p->setParameter (v, sendNotification); }
    /* every knob at the plugin's own default: a lesson never depends on what was there */
    void reset()
    {
        auto* ext = dynamic_cast<te::ExternalPlugin*> (plugin.get());
        auto* inst = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
        for (auto& [p, v] : before)
        {
            if (inst != nullptr)
            {
                for (auto* q : inst->getParameters()) if (q->getName (512).trim() == p->getParameterName().trim()) { put (*p, q->getDefaultValue()); break; }
            }
            else if (dynamic_cast<FourAmPlugin*> (plugin.get()) != nullptr)
                for (int i = 0; i < fouram::NPAR; ++i) if (p->paramID == fouram::info (i).id) { p->setParameter (fouram::info (i).def, sendNotification); break; }
        }
    }
    void note (int n, bool on)
    {
        static const te::MPESourceID src = te::createUniqueMPESourceID();
        if (auto* t = dynamic_cast<te::AudioTrack*> (plugin != nullptr ? plugin->getOwnerTrack() : nullptr))
            t->injectLiveMidiMessage (on ? MidiMessage::noteOn (1, n, 0.75f) : MidiMessage::noteOff (1, n), src);
    }
    void quiet() { if (sounding >= 0 && ! gone()) note (sounding, false); sounding = -1; beat = 0; nextNote = 0; }
    void timerCallback() override
    {
        if (gone()) { place(); return; }
        if (lesson < 0) return;
        if (! phrase.empty())
        {
            const auto t = Time::getMillisecondCounter();
            if (nextNote == 0) nextNote = t;
            if (t >= nextNote)
            {
                if (sounding >= 0) note (sounding, false);
                sounding = phrase[(size_t) (beat++ % (int) phrase.size())];
                if (sounding >= 0) note (sounding, true);
                nextNote = jmax (t, nextNote + 260);
            }
        }
        if (finished()) return;
        if (moving)
        {
            bool all = true;                            /* the knobs turn to the middle of where they belong, slowly enough to hear it */
            for (auto& go : now().steps[(size_t) step].goals)
                if (auto p = knob (go.knob))
                {
                    const float to = (jmax (0.0f, go.lo) + jmin (1.0f, go.hi)) * 0.5f, at = way (*p), d = to - at;
                    if (there (go) && std::abs (d) < 0.02f) continue;
                    const bool jump = p->isDiscrete() || go.hi - go.lo < 0.15f;
                    put (*p, jump || std::abs (d) < 0.012f ? to : at + (d > 0 ? 0.012f : -0.012f));
                    all = all && there (go) && std::abs (to - way (*p)) < 0.02f;
                }
            if (all) moving = false;
        }
        const bool ok = allThere();
        held = ok ? held + 1 : 0;
        if (! solved && ! moving && held > 10 && ! ModifierKeys::currentModifiers.isAnyMouseButtonDown()) { solved = true; place(); }   /* there, and let go */
        repaint (0, 136, getWidth(), 74);
    }
};

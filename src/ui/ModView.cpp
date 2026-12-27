/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* MOD (Bitwig's modulators): a track gets LFOs, step sequences, random, an envelope follower or the keys as
 * modulators; each moves any number of knobs on the track - the instrument's, the effects', the strip's - each
 * by its own amount (down too). Built on the engine's modifiers, so it is in the song and in the export. */
#include "Views.h"

using namespace theme;

namespace
{
const char* kindName (te::Modifier& m)
{
    if (dynamic_cast<te::LFOModifier*> (&m)) return "LFO";
    if (dynamic_cast<te::StepModifier*> (&m)) return "STEPS";
    if (dynamic_cast<te::RandomModifier*> (&m)) return "RANDOM";
    if (dynamic_cast<te::EnvelopeFollowerModifier*> (&m)) return "FOLLOW";
    if (dynamic_cast<te::MIDITrackerModifier*> (&m)) return "KEYS";
    return "MOD";
}

/* every knob a modulator on this track can move */
Array<te::AutomatableParameter*> targetsOf (te::AudioTrack& t)
{
    Array<te::AutomatableParameter*> out;
    for (auto* p : t.pluginList.getPlugins())
    {
        if (dynamic_cast<ChordModePlugin*> (p) || dynamic_cast<VcaGainPlugin*> (p)) continue;
        for (auto* ap : p->getAutomatableParameters()) out.add (ap);
    }
    return out;
}

Array<te::AutomatableParameter*> assigned (te::AudioTrack& t, te::Modifier& m)
{
    Array<te::AutomatableParameter*> out;
    for (auto* ap : targetsOf (t))
        for (auto a : ap->getAssignments())
            if (a->isForModifierSource (m)) { out.add (ap); break; }
    return out;
}

te::AutomatableParameter::ModifierAssignment* assignmentOf (te::AutomatableParameter& ap, te::Modifier& m)
{
    for (auto a : ap.getAssignments()) if (a->isForModifierSource (m)) return a;
    return nullptr;
}

String targetName (te::AutomatableParameter& ap)
{
    String plugin = ap.getPlugin() != nullptr ? ap.getPlugin()->getName() : String();
    return plugin.toUpperCase() + "  " + ap.getParameterName();
}
}

/* one modulator: its knobs, a live meter, its targets with their amounts */
class ModCard : public Component, private Timer
{
public:
    ModCard (Session& se, te::AudioTrack& tr, te::Modifier& mod) : s (se), t (&tr), m (&mod)
    {
        auto knob = [this] (te::AutomatableParameter::Ptr p, const String& name, bool stepped = false) {
            if (p == nullptr) return;
            auto* k = knobs.add (new ArtKnob (34.0f, (uint32) (700 + knobs.size())));
            addAndMakeVisible (k);
            k->get = [p] { return p->getCurrentNormalisedValue(); };
            k->set = [p, stepped] (float v) { p->setNormalisedParameter (stepped ? v : v, sendNotification); };
            k->text = [p, name] {
                const int v = roundToInt (p->getCurrentValue());
                static const char* waves[] = { "SINE", "TRI", "SAW UP", "SAW DN", "SQUARE", "RANDOM", "NOISE" };
                if (name == "SHAPE") return String (waves[jlimit (0, 6, v)]);
                if (name == "SYNC") return String (v == 0 ? "FREE" : "BEAT");
                return p->getCurrentValueAsString(); };
            k->resetTo = p->getDefaultValue().has_value() ? p->valueRange.convertTo0to1 (*p->getDefaultValue()) : 0.5f;
            names.add (name);
        };
        if (auto* l = dynamic_cast<te::LFOModifier*> (m.get()))
        { knob (l->rateParam, "RATE"); knob (l->depthParam, "DEPTH"); knob (l->waveParam, "SHAPE", true); knob (l->syncTypeParam, "SYNC", true); }
        else if (auto* st = dynamic_cast<te::StepModifier*> (m.get()))
        { knob (st->rateParam, "RATE"); knob (st->depthParam, "DEPTH"); knob (st->numStepsParam, "STEPS", true); }
        else if (auto* r = dynamic_cast<te::RandomModifier*> (m.get()))
        { knob (r->rateParam, "RATE"); knob (r->depthParam, "DEPTH"); knob (r->smoothParam, "SMOOTH"); }
        else if (auto* e = dynamic_cast<te::EnvelopeFollowerModifier*> (m.get()))
        { knob (e->attackParam, "ATTACK"); knob (e->releaseParam, "RELEASE"); knob (e->depthParam, "DEPTH"); }
        addAndMakeVisible (addTarget);
        addTarget.textHeight = 10.5f;
        addTarget.onClick = [this] { targetMenu(); };
        addTarget.setTooltip ("Pick a knob on this track for this modulator to move");
        rebuildTargets();
        startTimerHz (30);
    }

    void rebuildTargets()
    {
        amounts.clear();
        removers.clear();
        targets.clear();
        if (auto* tr = t.get()) for (auto* ap : assigned (*tr, *m)) targets.add (ap);
        for (auto* ap : targets)
        {
            te::AutomatableParameter::Ptr p (ap);
            te::Modifier::Ptr mod (m);
            auto* k = amounts.add (new ArtKnob (24.0f, (uint32) (760 + amounts.size())));
            k->bipolar = true;
            k->resetTo = 0.5f;
            k->get = [p, mod] { auto* a = assignmentOf (*p, *mod); return a != nullptr ? (a->value.get() + 1.0f) * 0.5f : 0.5f; };
            k->set = [p, mod] (float v) { if (auto* a = assignmentOf (*p, *mod)) a->value = v * 2.0f - 1.0f; };
            k->text = [p, mod] { auto* a = assignmentOf (*p, *mod); return a != nullptr ? String (roundToInt (a->value.get() * 100)) + "%" : String(); };
            k->setTooltip ("How far it moves this knob (left of the middle: the other way)");
            addAndMakeVisible (k);
            auto* x = removers.add (new CapButton ("X", (uint32) (790 + removers.size())));
            x->textHeight = 10.0f;
            x->onClick = [this, p, mod] { p->removeModifier (*mod); MessageManager::callAsync ([sp = Component::SafePointer<ModCard> (this)] { if (sp) { sp->rebuildTargets(); sp->resized(); sp->repaint(); } }); };
            addAndMakeVisible (x);
        }
        resized();
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (3);
        g.setColour (theme::dark (0xff121418));
        g.fillRoundedRectangle (r, 8);
        g.setColour (Colour (0x22ffffff));
        g.drawRoundedRectangle (r, 8, 1);
        auto head = r.removeFromTop (28).reduced (10, 0);
        print (g, kindName (*m), head, Justification::centredLeft, 13.0f, TEXT);
        /* the live value: a bar that moves with the modulator */
        auto meter = head.removeFromRight (80).reduced (0, 10);
        g.setColour (theme::dark (0xff050607)); g.fillRoundedRectangle (meter, 3);
        g.setColour (GLOW); g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * jlimit (0.0f, 1.0f, shown)), 3);
        for (int i = 0; i < names.size(); ++i)
            print (g, names[i], knobs[i]->getBounds().toFloat().translated (0, knobs[i]->getHeight() - 4.0f).withHeight (14), Justification::centred, 9.5f, DIM);
        for (int i = 0; i < targets.size(); ++i)
            print (g, targetName (*targets[i]), amounts[i]->getBounds().toFloat().withX (r.getX() + 8).withRight (amounts[i]->getX() - 4.0f),
                   Justification::centredLeft, 10.0f, TEXT);
        /* the steps of a STEPS modulator: drag to draw */
        if (auto* st = dynamic_cast<te::StepModifier*> (m.get()))
        {
            auto area = stepArea();
            const int n = jmax (1, (int) st->numSteps.get());
            for (int i = 0; i < n; ++i)
            {
                auto cell = Rectangle<float> (area.getX() + area.getWidth() * (float) i / (float) n, area.getY(), area.getWidth() / (float) n - 1, area.getHeight());
                g.setColour (theme::dark (0xff050607)); g.fillRect (cell);
                const float v = st->getStep (i);
                g.setColour (GLOW.withAlpha (0.8f)); g.fillRect (cell.withTop (cell.getBottom() - cell.getHeight() * jlimit (0.0f, 1.0f, (v + 1.0f) * 0.5f)));
            }
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 6);
        r.removeFromTop (26);
        auto row = r.removeFromTop (54);
        const int kw = jmax (1, row.getWidth() / jmax (1, knobs.size()));
        for (auto* k : knobs) k->setBounds (row.removeFromLeft (kw).withHeight (44));
        r.removeFromTop (6);
        if (dynamic_cast<te::StepModifier*> (m.get())) r.removeFromTop (40);
        for (int i = 0; i < amounts.size(); ++i)
        {
            auto line = r.removeFromTop (30);
            removers[i]->setBounds (line.removeFromRight (24).reduced (0, 3));
            amounts[i]->setBounds (line.removeFromRight (34));
        }
        addTarget.setBounds (r.removeFromTop (28).reduced (0, 2));
    }

    void mouseDown (const MouseEvent& e) override { drawStep (e); }
    void mouseDrag (const MouseEvent& e) override { drawStep (e); }

    te::Modifier::Ptr modifier() const { return m; }

private:
    Session& s;
    te::SafeSelectable<te::AudioTrack> t;        /* the track can go before the card does */
    te::Modifier::Ptr m;
    OwnedArray<ArtKnob> knobs, amounts;
    OwnedArray<CapButton> removers;
    StringArray names;
    ReferenceCountedArray<te::AutomatableParameter> targets;   /* held: a plugin can be taken away while its knob is a target */
    CapButton addTarget { "+ TARGET", 780 };
    float shown = 0;

    Rectangle<float> stepArea() const { return getLocalBounds().toFloat().reduced (12, 0).withY (90).withHeight (34); }

    void drawStep (const MouseEvent& e)
    {
        auto* st = dynamic_cast<te::StepModifier*> (m.get());
        if (st == nullptr || ! stepArea().contains (e.position)) return;
        auto a = stepArea();
        const int n = jmax (1, (int) st->numSteps.get());
        const int i = jlimit (0, n - 1, (int) ((e.position.x - a.getX()) / a.getWidth() * (float) n));
        st->setStep (i, jlimit (-1.0f, 1.0f, (1.0f - (e.position.y - a.getY()) / a.getHeight()) * 2.0f - 1.0f));
        repaint();
    }

    void timerCallback() override
    {
        for (auto* ap : targets) if (ap->getPlugin() == nullptr) { rebuildTargets(); repaint(); break; }   /* its plugin was deleted */
        if (! isShowing()) return;
        const float v = m->getCurrentValue();
        if (std::abs (v - shown) > 0.002f) { shown = v; repaint(); }
    }

    void targetMenu()
    {
        auto* tr = t.get();
        if (tr == nullptr) return;
        PopupMenu menu;
        std::map<te::Plugin*, PopupMenu> byPlugin;
        Array<te::Plugin*> order;
        auto all = targetsOf (*tr);
        for (auto* ap : all)
        {
            auto* pl = ap->getPlugin();
            if (! byPlugin.count (pl)) order.add (pl);
            auto& sub = byPlugin[pl];
            if (sub.getNumItems() >= 400) continue;
            /* (nothing in the menu holds the song: it may go while the menu is still open - the robot) */
            sub.addItem (ap->getParameterName(), assignmentOf (*ap, *m) == nullptr, false, [safe = SafePointer<ModCard> (this), p = te::makeSafeRef (*ap)] {
                if (safe == nullptr || p.get() == nullptr) return;
                p->addModifier (*safe->m, 0.5f);
                safe->rebuildTargets();
                safe->repaint();
            });
        }
        for (auto* pl : order)
        {
            /* a big plugin: its knobs in groups of 40, so the menu stays usable */
            auto& sub = byPlugin[pl];
            menu.addSubMenu (pl != nullptr ? pl->getName().toUpperCase() : String ("TRACK"), sub);
        }
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (addTarget).withMaximumNumColumns (4));
    }
};

ModView::ModView (Session& se) : s (se)
{
    static const char* kinds[] = { "+ LFO", "+ STEPS", "+ RANDOM", "+ FOLLOW", "+ KEYS" };
    for (int i = 0; i < 5; ++i)
    {
        auto* b = adders.add (new CapButton (kinds[i], (uint32) (720 + i)));
        b->textHeight = 11.0f;
        b->onClick = [this, i] { add (i); };
        addAndMakeVisible (b);
    }
    adders[0]->setTooltip ("LFO: a wave that moves knobs (in time with the song if SYNC is on)");
    adders[1]->setTooltip ("STEPS: draw a step sequence that moves knobs");
    adders[2]->setTooltip ("RANDOM: a new value now and then, smooth or stepped");
    adders[3]->setTooltip ("FOLLOW: the track's loudness moves knobs (the more it plays, the more)");
    adders[4]->setTooltip ("KEYS: the note you play moves knobs (higher note, more)");
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    s.addChangeListener (this);
    s.beforeSongChange.push_back ([this] { cards.clear(); });   /* the cards hold the old song's modifiers */
    rebuild();
}

ModView::~ModView() { s.removeChangeListener (this); }

void ModView::add (int kind)
{
    auto* t = s.selectedTrack();
    if (t == nullptr || t->getModifierList() == nullptr) return;
    static const Identifier* ids[] = { &te::IDs::LFO, &te::IDs::STEP, &te::IDs::RANDOM, &te::IDs::ENVELOPEFOLLOWER, &te::IDs::MIDITRACKER };
    if (auto mod = t->getModifierList()->insertModifier (ValueTree (*ids[kind]), -1, nullptr))
    {
        if (auto* l = dynamic_cast<te::LFOModifier*> (mod.get())) { l->syncTypeParam->setParameter (1.0f, sendNotification); l->depthParam->setParameter (1.0f, sendNotification); }
        if (auto* st = dynamic_cast<te::StepModifier*> (mod.get()))
            for (int i = 0; i < 16; ++i) st->setStep (i, i % 4 == 0 ? 1.0f : (i % 2 == 0 ? 0.0f : -0.6f));
    }
    rebuild();
}

void ModView::changeListenerCallback (ChangeBroadcaster*)
{
    auto* t = s.selectedTrack();
    const int n = t != nullptr && t->getModifierList() != nullptr ? t->getModifierList()->getModifiers().size() : 0;
    if ((t != nullptr ? t->itemID : te::EditItemID()) != shownTrack || n != cards.size()) rebuild();
}

void ModView::rebuild()
{
    cards.clear();
    auto* t = s.selectedTrack();
    shownTrack = t != nullptr ? t->itemID : te::EditItemID();
    if (t != nullptr && t->getModifierList() != nullptr)
        for (auto mod : t->getModifierList()->getModifiers())
            content.addAndMakeVisible (cards.add (new ModCard (s, *t, *mod)));
    resized();
    repaint();
}

void ModView::paint (Graphics& g)
{
    g.fillAll (theme::dark (0xff0b0c0f));
    auto* t = s.selectedTrack();
    print (g, "MOD  -  " + (t != nullptr ? t->getName().toUpperCase() : String ("pick a track")), getLocalBounds().toFloat().reduced (12, 0).withHeight (34),
           Justification::centredLeft, 12.0f, TEXT);
    if (cards.isEmpty())
        print (g, "Add a modulator: it moves any knob of this track - the synth's filter, a send, the EQ - like Bitwig",
               getLocalBounds().toFloat().withTrimmedTop (40), Justification::centred, 12.5f, DIM);
}

void ModView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (34).reduced (8, 4);
    top.removeFromLeft (220);
    for (auto* b : adders) { b->setBounds (top.removeFromLeft (92)); top.removeFromLeft (4); }
    viewport.setBounds (r);
    const int cw = 270;
    content.setSize (jmax (r.getWidth(), cards.size() * (cw + 6)), r.getHeight() - 8);
    int x = 6;
    for (auto* c : cards) { c->setBounds (x, 0, cw, content.getHeight()); x += cw + 6; }
}

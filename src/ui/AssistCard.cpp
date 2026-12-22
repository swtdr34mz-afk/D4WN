/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "AssistCard.h"
#include "../Assist.h"
using namespace theme;

AssistCard::AssistCard (Session& se) : s (se)
{
    for (int k = 0; k < assist::numKinds; ++k)
    {
        auto* b = kinds.add (new CapButton (assist::kindName (k), (uint32) (860 + k)));
        addChildComponent (b);
        b->textHeight = 10.5f;
        b->isOn = [this, k] { return kind == k; };
        b->onClick = [this, k] { kind = k; if (page() == Page::listening) s.assist->setKind (k); repaint(); for (auto* x : kinds) x->repaint(); };
    }
    for (auto* b : { &go, &close, &on, &before, &after, &redo }) { addChildComponent (*b); b->textHeight = 10.5f; }
    go.textHeight = 12.5f;
    go.isOn = [this] { return page() == Page::listening; };
    go.onClick = [this] {
        auto* t = track();
        if (t == nullptr) return;
        if (s.assist->busyWith (*t)) s.assist->cancel(); else { again = true; s.assist->listen (*t, kind); }
        refresh();
    };
    go.setTooltip ("Listens to this channel while the song plays (click again to stop)");
    close.onClick = [this] { if (auto* t = track()) if (s.assist->busyWith (*t)) s.assist->cancel(); if (onClose) onClose(); };
    close.setTooltip ("Close the card (what ASSIST has set stays)");
    auto isOn = [this] { auto* t = track(); return t != nullptr && Assistant::isOn (*t); };
    on.isOn = isOn;
    on.onClick = [this, isOn] { if (auto* t = track()) s.assist->setOn (*t, ! isOn()); refresh(); };
    on.setTooltip ("ASSIST on or off: off is exactly the sound from before");
    before.isOn = [isOn] { return ! isOn(); };
    before.onClick = [this] { if (auto* t = track()) s.assist->setOn (*t, false); refresh(); };
    before.setTooltip ("The channel as it was - just as loud, so you compare the sound and not the level");
    after.isOn = isOn;
    after.onClick = [this] { if (auto* t = track()) s.assist->setOn (*t, true); refresh(); };
    redo.onClick = [this] { again = true; if (auto* t = track()) kind = s.assist->guessKind (*t); refresh(); };
}

te::AudioTrack* AssistCard::track() const { for (auto* t : s.tracks()) if (t->itemID == id) return t; return nullptr; }

void AssistCard::setTrack (te::AudioTrack* t)
{
    if (t == nullptr) { id = {}; stopTimer(); return; }
    if (t->itemID != id) { id = t->itemID; again = false; kind = s.assist->busyWith (*t) ? s.assist->listeningKind() : s.assist->guessKind (*t); }
    startTimerHz (15);
    refresh();
}

AssistCard::Page AssistCard::page() const
{
    auto* t = track();
    if (t == nullptr) return Page::ask;
    if (s.assist->busyWith (*t)) return Page::listening;
    if (again) return Page::ask;
    return Assistant::used (*t) ? Page::result : Assistant::heardGood (*t) ? Page::good : Page::ask;
}

int AssistCard::wantedHeight() const { switch (page()) { case Page::result: return 294; case Page::good: return 126; default: return 252; } }

void AssistCard::refresh()
{
    shown = page();
    const bool ask = shown == Page::ask || shown == Page::listening;
    for (auto* b : kinds) b->setVisible (ask);
    go.setVisible (ask);
    go.text = shown == Page::listening ? (s.assist->state() == Assistant::State::thinking ? "THINKING ..." : "LISTENING ...") : "LISTEN";
    close.setVisible (true);
    on.setVisible (shown == Page::result);
    if (auto* t = track()) on.text = Assistant::isOn (*t) ? "ON" : "OFF";
    before.setVisible (shown == Page::result); after.setVisible (shown == Page::result);
    redo.setVisible (shown == Page::result || shown == Page::good);
    if (auto* p = getParentComponent()) p->resized();
    resized();
    repaint();
}

void AssistCard::timerCallback()
{
    if (! isVisible()) return;
    if (shown == Page::listening && page() != Page::listening) again = s.assist->problem.isNotEmpty();
    if (page() != shown || (shown == Page::listening && go.text.startsWith ("LISTEN") != (s.assist->state() == Assistant::State::listening))) { refresh(); return; }
    if (shown == Page::listening) repaint();
    else if (shown == Page::result)
    {
        auto* t = track();
        const String w = t != nullptr && Assistant::isOn (*t) ? "ON" : "OFF";
        if (w != on.text) refresh();                 /* switched in MIX, or undone */
    }
}

void AssistCard::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto head = r.removeFromTop (20);
    close.setBounds (head.removeFromRight (22));
    head.removeFromRight (4);
    on.setBounds (head.removeFromRight (46));
    if (shown == Page::ask || shown == Page::listening)
    {
        r.removeFromTop (20);
        for (int row = 0; row < 2; ++row)
        {
            auto line = r.removeFromTop (26);
            const int w = (line.getWidth() - 12) / 3;
            for (int i = 0; i < 3; ++i) { kinds[row * 3 + i]->setBounds (line.removeFromLeft (w)); line.removeFromLeft (6); }
            r.removeFromTop (6);
        }
        r.removeFromTop (6);
        go.setBounds (r.removeFromTop (30));
        r.removeFromTop (10);
        slider = r.removeFromTop (6);                /* how far it is */
        r.removeFromTop (18);
        bars = r.removeFromTop (34);
        rows = r;
        return;
    }
    if (shown == Page::good) { redo.setBounds (r.removeFromBottom (26)); rows = r; return; }
    r.removeFromTop (20);
    rows = r.removeFromTop (3 * 26);
    r.removeFromTop (4);
    curve = r.removeFromTop (52);
    r.removeFromTop (24);
    slider = r.removeFromTop (10);
    r.removeFromTop (12);
    auto ab = r.removeFromTop (26);
    before.setBounds (ab.removeFromLeft ((ab.getWidth() - 6) / 2)); ab.removeFromLeft (6);
    after.setBounds (ab);
    r.removeFromTop (6);
    redo.setBounds (r.removeFromTop (26));
}

void AssistCard::paint (Graphics& g)
{
    auto all = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::dark (0xff0a1416));
    g.fillRoundedRectangle (all, 9);
    g.setColour (GLOW.withAlpha (0.4f));
    g.drawRoundedRectangle (all, 9, 1);
    auto r = getLocalBounds().reduced (10, 8).toFloat();
    print (g, "ASSIST", r.withHeight (20), Justification::centredLeft, 10.5f, GLOW);
    auto sub = r.withTrimmedTop (20).withHeight (18);
    auto* t = track();
    if (t == nullptr) return;

    if (shown == Page::ask || shown == Page::listening)
    {
        print (g, "What is it?", sub, Justification::centredLeft, 12.0f);
        auto hint = rows.toFloat();
        const bool thinking = s.assist->state() == Assistant::State::thinking;
        if (shown == Page::listening)
        {
            const float sec = thinking ? 8.0f : jmin (8.0f, s.assist->seconds()), part = sec / 8.0f;
            auto bar = slider.toFloat();
            g.setColour (WELL); g.fillRoundedRectangle (bar, 3);
            g.setColour (GLOW); g.fillRoundedRectangle (bar.withWidth (jmax (6.0f, bar.getWidth() * part)), 3);
            print (g, String ((int) sec) + " of 8 seconds", bar.translated (0, 9).withHeight (12), Justification::centredLeft, 10.0f, DIM);
            const float w = (float) bars.getWidth() / (float) ChannelListen::numBars;
            const Colour c = s.colourOf (*t);
            for (int i = 0; i < ChannelListen::numBars; ++i)
            {
                const bool past = (float) i < part * (float) ChannelListen::numBars;
                const float v = past && ! thinking ? jlimit (0.06f, 1.0f, std::sqrt (s.assist->bar (i))) : 0.06f;
                g.setColour (past ? c : DIM.withAlpha (0.4f));
                g.fillRoundedRectangle (Rectangle<float> (w - 2.0f, v * (float) bars.getHeight()).withCentre ({ (float) bars.getX() + ((float) i + 0.5f) * w, (float) bars.getCentreY() }), 1.0f);
            }
            print (g, thinking ? "One moment ..." : sec < 0.1f ? "Press play. It starts with the first sound." : "Play the loudest part of the track. I am all ears.",
                   hint, Justification::topLeft, 11.0f, DIM, 2);
        }
        else
        {
            auto text = slider.toFloat().withBottom (hint.getBottom());
            print (g, s.assist->problem.isNotEmpty() ? s.assist->problem : String ("Press LISTEN and play the loudest part. After 8 seconds the EQ, compressor and gate are set - carefully, and you can take it all back."),
                   text, Justification::topLeft, 11.0f, s.assist->problem.isNotEmpty() ? WARN : DIM, 5);
        }
        return;
    }
    const auto res = Assistant::resultOf (*t);
    print (g, assist::kindName (res.kind), sub, Justification::centredLeft, 12.0f);
    if (shown == Page::good)
    {
        print (g, "This already sounds good. I left everything as it is.", rows.toFloat().withTrimmedTop (22), Justification::topLeft, 11.5f, TEXT, 2);
        return;
    }
    const bool lit = Assistant::isOn (*t);
    const std::pair<const char*, String> lines[3] = { { "EQ", assist::eqWords (res) },
        { "COMP", s.sidechainOf (*t) != nullptr ? String ("left alone, it ducks") : String (assist::compWords (res)) }, { "GATE", assist::gateWords (res) } };
    for (int i = 0; i < 3; ++i)
    {
        auto b = rows.toFloat().withY ((float) rows.getY() + (float) i * 26.0f).withHeight (23.0f);
        g.setColour (WELL); g.fillRoundedRectangle (b, 4);
        g.setColour (LINE); g.drawRoundedRectangle (b.reduced (0.5f), 4, 1);
        print (g, lines[i].first, b.withTrimmedLeft (8).withWidth (40), Justification::centredLeft, 10.0f, lit ? GLOW : DIM);
        print (g, lines[i].second, b.withTrimmedLeft (50).withTrimmedRight (4), Justification::centredLeft, 11.0f, lit ? TEXT : DIM);
    }
    /* the EQ curve it set (or, while OFF, the one that is heard now) */
    auto c = curve.toFloat();
    g.setColour (WELL); g.fillRoundedRectangle (c, 4);
    g.setColour (LINE); g.drawRoundedRectangle (c.reduced (0.5f), 4, 1);
    g.drawHorizontalLine ((int) c.getCentreY(), c.getX() + 4, c.getRight() - 4);
    if (auto* eq = s.eqOf (t))
    {
        Path p;
        for (float x = 3; x <= c.getWidth() - 3; x += 1.5f)
        {
            const float f = 20.0f * std::pow (1000.0f, (x - 3) / (c.getWidth() - 6));
            const float db = eq->isEnabled() ? eq->getDBGainAtFrequency (f) : 0.0f;
            const float y = c.getCentreY() - jlimit (-1.0f, 1.0f, db / 8.0f) * (c.getHeight() * 0.5f - 4);
            if (x < 4.0f) p.startNewSubPath (c.getX() + x, y); else p.lineTo (c.getX() + x, y);
        }
        g.setColour ((lit ? GLOW : DIM).withAlpha (0.18f)); g.strokePath (p, PathStrokeType (4.5f));
        g.setColour (lit ? GLOW : DIM); g.strokePath (p, PathStrokeType (1.6f));
    }
    const float a = Assistant::amount (*t);
    auto sl = slider.toFloat();
    auto lab = sl.translated (0, -17).withHeight (14);
    print (g, "AMOUNT", lab, Justification::centredLeft, 10.0f, DIM);
    print (g, String (roundToInt (a * 100)) + " %", lab, Justification::centredRight, 11.0f);
    auto rail = sl.reduced (0, 2);
    g.setColour (WELL); g.fillRoundedRectangle (rail, 3);
    g.setColour (LINE); g.drawRoundedRectangle (rail, 3, 1);
    g.setColour (lit ? GLOW : DIM); g.fillRoundedRectangle (rail.withWidth (jmax (4.0f, rail.getWidth() * a)), 3);
    g.setColour (TEXT); g.fillRoundedRectangle (Rectangle<float> (5, 14).withCentre ({ jlimit (sl.getX() + 3, sl.getRight() - 3, sl.getX() + sl.getWidth() * a), sl.getCentreY() }), 1.5f);
}

void AssistCard::mouseDown (const MouseEvent& e)
{
    dragging = shown == Page::result && slider.expanded (6, 9).contains (e.getPosition());
    if (dragging) if (auto* t = track()) { s.assist->setAmount (*t, (float) (e.x - slider.getX()) / (float) slider.getWidth(), true); refresh(); }
}
void AssistCard::mouseDrag (const MouseEvent& e)
{
    if (dragging) if (auto* t = track()) { s.assist->setAmount (*t, (float) (e.x - slider.getX()) / (float) slider.getWidth(), false); repaint(); }
}
void AssistCard::mouseDoubleClick (const MouseEvent& e)
{
    if (shown == Page::result && slider.expanded (6, 9).contains (e.getPosition())) if (auto* t = track()) { s.assist->setAmount (*t, 0.5f, true); repaint(); }
}
void AssistCard::press (const String& label)
{
    for (auto* c : getChildren()) if (auto* b = dynamic_cast<CapButton*> (c)) if (b->isVisible() && b->text == label) { b->onClick(); return; }
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The ASSIST card in the inspector: what is it, listening, what was done. */
#pragma once
#include "../Session.h"
#include "Theme.h"

class AssistCard : public Component, private Timer
{
public:
    explicit AssistCard (Session&);
    std::function<void()> onClose;
    void setTrack (te::AudioTrack*);                 /* null: let go */
    te::AudioTrack* track() const;
    enum class Page { ask, listening, result, good };
    Page page() const;
    int wantedHeight() const;
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void press (const String& label);                /* tests */
private:
    Session& s;
    te::EditItemID id;
    int kind = 0;
    bool again = false, dragging = false;            /* LISTEN AGAIN: the first page although there is a result */
    Page shown = Page::ask;
    OwnedArray<CapButton> kinds;
    CapButton go { "LISTEN", 851 }, close { "X", 852 }, on { "ON", 853 }, before { "BEFORE", 854 }, after { "AFTER", 855 }, redo { "LISTEN AGAIN", 856 };
    Rectangle<int> rows, curve, slider, bars;
    void timerCallback() override;
    void refresh();
};

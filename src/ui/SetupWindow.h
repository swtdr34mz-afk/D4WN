/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SETUP as a window of its own: seven places on the left, one at a time on the right, every setting with a line that
   says what it does, and a search over all of them. It used to be one long menu.
   A real window (not a panel inside D4WN): a plugin's editor is a window too and would cover a panel. */
#pragma once
#include "../Common.h"
#include "Theme.h"
#include "SearchField.h"
class Session;
class Hologram;

namespace setupui
{
    enum PageId { audio, recording, plugins, controllers, songs, look, hologram, numPages };
    struct Row
    {
        String title, hint, words;                      /* words: more to find it by */
        std::function<std::unique_ptr<Component>()> make;
        bool wide = false;                              /* the control has the whole row (a list) */
    };
    struct Card { String title; std::vector<Row> rows; bool half = false; };
    struct Page { String name, sub, intro; std::vector<Card> cards; };
    bool restartPending();                              /* something chosen here starts with the next start */
    void rememberStart();                               /* once, when D4WN starts */
}

class SetupWindow : public Component, private Timer, private ChangeListener
{
public:
    struct Hooks { std::function<void()> plugins, allAudio, tour, closed, mode; std::function<void (int page)> reopen; std::function<bool (const KeyPress&)> key; };
    SetupWindow (Session&, Hooks);
    ~SetupWindow() override;
    void open (Component& over, int page);              /* on the desktop, in the middle of D4WN */
    void show (int page);
    void find (const String& text);                     /* as if typed into the search */
    void close();
    int page() const { return current; }
    int rowsShown() const { return shownRows; }
    int overlaps() const;                               /* tests: controls that touch each other or a text */
    int pressAll();                                     /* tests: every switch twice, so nothing stays changed */
    int scrolled() const { return view.getViewPositionY(); } bool scrolls() const { return view.getMaximumVisibleHeight() < (view.getViewedComponent() != nullptr ? view.getViewedComponent()->getHeight() : 0); }
    int pressOther (const String& title);               /* tests: the next choice of this row; what was chosen before, -1 = not there */
    void pressRow (const String& title, int choice);
    void paintOverChildren (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
private:
    struct Chrome; struct Nav; struct Sheet; struct CloseX;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override { later(); }
    setupui::Page build (int page);
    void rebuild();
    void later();                                       /* rebuild once the click is over (the clicked control goes) */
    void leaveFor (std::function<void()>);              /* close, then open something else */
    bool setDevice (std::function<void (AudioDeviceManager::AudioDeviceSetup&)>);
    AudioDeviceManager& dm() const;
    Session& s;
    Hooks hooks;
    std::unique_ptr<Chrome> chrome;
    std::unique_ptr<Nav> nav;
    std::unique_ptr<Sheet> sheet;
    std::unique_ptr<CloseX> closeX;
    std::unique_ptr<Hologram> holo;
    Viewport view;
    SearchField search;
    ComponentDragger dragger;
    Component::SafePointer<Component> owner;
    String error, status;
    int current = 0, shownRows = 0;
    bool closing = false, pending = false, onTop = false;
};

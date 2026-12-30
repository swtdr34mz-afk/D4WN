/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE PANEL PICTURES: what an instrument looks like, before you load it. The mouse rests on one of our plugins in a menu or on the shelf,
 * and a small picture of its panel stands beside it.
 * The pictures are the homepage's, by the list P0RT4L reads (hub.json: every address carries a fingerprint of its picture). So there is
 * nothing to keep up in here: a new plugin or a new GUI comes along by itself. What was loaded once stays in D4WN's app folder, small.
 * No internet, no picture: nothing shows, nothing waits. */
#pragma once
#include "Theme.h"
#include <map>

class PanelPics : private Thread, private DeletedAtShutdown
{
public:
    static PanelPics& get();
    ~PanelPics() override;

    /* where the list is: a web address, or a file (the self-test). Empty: no pictures (self-tests, the robot) */
    static String& source();
    static File& folder();                       /* the small pictures and the list, as last read */

    /* one name for a plugin, however it is written: PROBLEM-6, Problem 6, FLUEGELSCHLAG and FLÜGELSCHLAG, GARGOYLE VST */
    static String keyOf (const String& name);

    void ahead (const StringArray& names);       /* a menu opens: what it lists is fetched, one after the other */
    void own (const String& name, std::function<Image()> draw);   /* one that lives in D4WN draws itself, as it looks now (null: no more) */
    void redraw (const String& name) { const auto k = keyOf (name); pics.erase (k); order.removeString (k); }   /* it looks different now */
    Image of (const String& name);               /* the picture; null: not here (yet), then onNew says when */
    std::function<void()> onNew;                 /* message thread */

private:
    PanelPics() : Thread ("panel pictures") {}
    struct Entry { String id, url; };
    using List = std::map<String, Entry>;
    static List parse (const String& json, const String& from);
    static File fileFor (const Entry&);
    bool fetch (const String& from, MemoryBlock&, int most);
    bool readList();
    bool load (const String& key, bool show);
    void run() override;

    CriticalSection lock;                        /* wanted, later, stream */
    StringArray wanted, later;                   /* shown now (the last one first); fetched ahead */
    WebInputStream* stream = nullptr;
    List list;                                   /* the thread's own */
    std::map<String, String> shownUrl;           /* the thread's own: the address behind the picture that was handed out */
    bool haveList = false, fresh = false;
    uint32 triedAt = 0;
    static inline std::map<String, std::function<Image()>> owns;   /* (they outlive the thread and its pictures) */
    std::map<String, Image> pics; StringArray order;   /* message thread: the last ones, in memory */
};

/* the small window with the picture, one for all of D4WN. It takes no click and no key */
class PanelCard : public Component, private Timer, private DeletedAtShutdown
{
public:
    static PanelCard& get();
    static bool covers (Rectangle<int> onScreen);
    static void gone (Component& by);        /* leave(), without making one that is not there */
    ~PanelCard() override;
    void over (const String& plugin, Component& by, Rectangle<int> beside, int rowY, int waitMs);   /* beside: on the screen, not to be covered; rowY: the height of what is lit */
    void leave (Component& by);
    void paint (Graphics&) override;
    String showing() const { return isVisible() ? shown : String(); }   /* the plugin on the picture */
    static Rectangle<int> place (Rectangle<int> beside, Rectangle<int> screen, int w, int h, int rowY);
private:
    PanelCard();
    void timerCallback() override;
    void show();
    String name, shown; Component::SafePointer<Component> owner; Rectangle<int> next; int rowY = 0; uint32 due = 0, leftAt = 0;
    Image pic;
};

/* has it a picture: ours, and a plugin (not one of the note effects that live in D4WN) */
bool hasPanelPic (const PluginDescription&);

/* what PanelCard::over wants to know: the name of ours, the photo of somebody else's (PluginPhotos.h), empty: neither */
String pictureOf (const PluginDescription&);

/* a plugin in a menu: drawn as every other item, with its picture beside the menu while it is lit */
void addPluginItem (PopupMenu&, const PluginDescription&, std::function<void()>, const String& text = {});   /* text: if it is not just the name */
void addPictureItem (PopupMenu&, const String& text, const String& pictureOf, std::function<void()>);

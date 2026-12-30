/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE PHOTOS: what somebody else's plugin looks like, for the card beside the menus and the shelf (PanelPics.h has ours). Where from:
 *   1. a photo D4WN took by itself, the first time the plugin's panel was open
 *   2. the picture its maker put into the VST3 (Contents/Resources/Snapshots)
 * One per plugin for all songs, small, in D4WN's app folder (`photos`); they never leave this computer. None: no card, nothing waits.
 * A photo is taken when two looks in a row are the same (loading is over) and it is not empty (PhotoJudge.h). */
#pragma once
#include "Theme.h"
#include "../PhotoJudge.h"
#include <map>

class PluginPhotos : private Timer, private DeletedAtShutdown
{
public:
    static PluginPhotos& get();
    ~PluginPhotos() override;
    static bool& on();                           /* off in tests, pictures and the robot */
    static File& folder();

    static bool isKey (const String& picture) { return picture.startsWith ("photo:"); }
    static String keyOf (const PluginDescription&);      /* empty: ours, or one that lives in D4WN */
    static File shipped (const String& pluginFile);      /* the maker's own picture; none, or not clear which: no file */

    Image of (const String& key);
    void opened (const PluginDescription&, AudioProcessorEditor&);     /* its panel is on the screen now */
    bool again (const PluginDescription&);       /* a new one: now if its panel is open (true), else when it opens next */
    std::function<void()> onNew;

private:
    PluginPhotos() = default;
    struct Open { String key; Component::SafePointer<AudioProcessorEditor> editor; photo::Shot last; int tries = 0, w = 0, h = 0; bool waits = false; uint32 due = 0; double took = 0; };
    static File fileFor (const String& key);
    static bool look (AudioProcessorEditor&, photo::Shot&);      /* false: hidden or covered, not its fault */
    void timerCallback() override;
    void keep (Open&);
    void want (Open&, int ms);
    std::vector<Open> open;
    std::map<String, String> files;              /* key: where the plugin is */
    std::map<String, Image> pics; StringArray order, anew;
    ThreadPool writer { ThreadPoolOptions{}.withThreadName ("plugin photos").withNumberOfThreads (1).withDesiredThreadPriority (Thread::Priority::low) };
};

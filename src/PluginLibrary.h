/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The user's own plugin shelves, like Cubase's plugin collections: FAVOURITES plus folders they name themselves
   (BASS, PADS, DRUM SYNTHS ...), and a list of plugins they never want to see. Kept in Documents/D4WN/plugin-folders.xml,
   shared by every song. Plugins are stored by their identifier string. */
#pragma once
#include "Common.h"

struct PluginLibrary : public ChangeBroadcaster
{
    static PluginLibrary& get() { static PluginLibrary l; return l; }

    struct Folder { String name; StringArray ids; };
    StringArray favourites, hidden;
    Array<Folder> folders;   /* separate lists for instruments and effects are not needed: a folder shows what fits the tab */

    bool isFavourite (const String& id) const { return favourites.contains (id); }
    bool isHidden (const String& id) const { return hidden.contains (id); }
    void toggleFavourite (const String& id) { if (isFavourite (id)) favourites.removeString (id); else favourites.add (id); save(); }
    void setHidden (const String& id, bool h) { if (h) hidden.addIfNotAlreadyThere (id); else hidden.removeString (id); save(); }
    int addFolder (const String& name) { folders.add ({ name.trim().toUpperCase().substring (0, 24), {} }); save(); return folders.size() - 1; }
    void renameFolder (int i, const String& name) { if (isPositiveAndBelow (i, folders.size())) { folders.getReference (i).name = name.trim().toUpperCase().substring (0, 24); save(); } }
    void deleteFolder (int i) { folders.remove (i); save(); }
    void moveFolder (int i, int by) { const int j = i + by; if (isPositiveAndBelow (i, folders.size()) && isPositiveAndBelow (j, folders.size())) { folders.swap (i, j); save(); } }
    void addTo (int folder, const String& id) { if (isPositiveAndBelow (folder, folders.size())) { folders.getReference (folder).ids.addIfNotAlreadyThere (id); save(); } }
    void removeFrom (int folder, const String& id) { if (isPositiveAndBelow (folder, folders.size())) { folders.getReference (folder).ids.removeString (id); save(); } }
    bool inFolder (int folder, const String& id) const { return isPositiveAndBelow (folder, folders.size()) && folders[folder].ids.contains (id); }

    static File file() { return d4wnHome().getChildFile ("plugin-folders.xml"); }

    void save()
    {
        XmlElement x ("D4WNPLUGINS");
        auto list = [&] (const char* tag, const StringArray& ids) { auto* e = x.createNewChildElement (tag); for (auto& id : ids) e->createNewChildElement ("P")->setAttribute ("id", id); return e; };
        list ("FAVOURITES", favourites);
        list ("HIDDEN", hidden);
        for (auto& f : folders) list ("FOLDER", f.ids)->setAttribute ("name", f.name);
        file().getParentDirectory().createDirectory();
        x.writeTo (file());
        sendChangeMessage();
    }

private:
    PluginLibrary()
    {
        if (auto x = XmlDocument::parse (file()))
            for (auto* e : x->getChildIterator())
            {
                StringArray ids;
                for (auto* p : e->getChildIterator()) ids.add (p->getStringAttribute ("id"));
                if (e->hasTagName ("FAVOURITES")) favourites = ids;
                else if (e->hasTagName ("HIDDEN")) hidden = ids;
                else if (e->hasTagName ("FOLDER")) folders.add ({ e->getStringAttribute ("name"), ids });
            }
    }
};

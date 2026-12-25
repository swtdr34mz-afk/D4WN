/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Card.h"
#include "Session.h"

namespace card
{
File fileOf (const String& plugin)
{
    if (! File::isAbsolutePath (plugin)) return {};
    for (File f (plugin);;)
    {
        if (f.hasFileExtension ("vst3;component;lv2;clap") && f.isDirectory()) return f.getChildFile ("Contents/Resources/swtd-card.json");
        const auto up = f.getParentDirectory();
        if (up == f) return {};
        f = up;
    }
}

static bool only (const String& s, const char* allowed, int least, int most) { return s.length() >= least && s.length() <= most && s.containsOnly (allowed); }
static uint32 colour (const String& s) { return only (s.trimCharactersAtStart ("#"), "0123456789abcdefABCDEF", 6, 6) ? 0xff000000u | (uint32) s.trimCharactersAtStart ("#").getHexValue32() : 0u; }

std::optional<Card> parse (const String& json, String& why)
{
    var j;
    if (const auto r = JSON::parse (json, j); r.failed()) { why = r.getErrorMessage(); return {}; }
    if (! j.isObject() || (int) j.getProperty ("swtdCard", 0) < 1) { why = "no swtdCard number"; return {}; }
    Card c;
    c.shelf = j["shelf"].toString().trim().toUpperCase();
    if (! only (c.shelf, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", 2, 8)) { why = "shelf: 2 to 8 letters or digits"; return {}; }
    c.kind = j["kind"].toString().trim().toLowerCase();
    const auto t = j["tile"];
    c.code = t["code"].toString().trim().toUpperCase().substring (0, 4);
    c.tile = t["name"].toString().trim().toUpperCase().substring (0, 24);
    c.body = colour (t["body"].toString().trim()); c.accent = colour (t["accent"].toString().trim()); c.steps = colour (t["steps"].toString().trim());
    const auto p = j["pitch"].toString().trim().toLowerCase();
    if (p == "mpe") c.pitch = microtune::Fits::MPE; else if (p == "mpe-switch") c.pitch = microtune::Fits::SWITCH;
    else if (p == "bend") c.pitch = microtune::Fits::MONO; else if (p == "none") c.pitch = microtune::Fits::NOBEND;
    c.beat = (bool) j.getProperty ("beat", false);
    const auto tip = j["tip"];
    auto words = [] (const var& v) { StringArray a; if (auto* l = v.getArray()) for (auto& x : *l) if (only (x.toString(), "abcdefghijklmnopqrstuvwxyz", 1, 16)) a.add (x.toString()); return a.joinIntoString (" "); };
    c.roles = words (tip["roles"]); c.genres = words (tip["genres"]); c.tip = tip["text"].toString().trim().substring (0, 200);
    return c;
}

Deck& Deck::get() { static Deck d; return d; }

const Card* Deck::of (const String& name) const { const auto i = cards.find (name.trim().toUpperCase()); return i != cards.end() ? &i->second : nullptr; }

bool Deck::refresh (const Array<PluginDescription>& types)
{
    std::map<String, Read> now;
    std::map<String, Card> named;
    std::map<String, int64> age;                 /* the same plugin twice on the disk: the newer card counts */
    for (auto& d : types)
    {
        if (! Session::isSwtd (d)) continue;
        const auto f = fileOf (d.fileOrIdentifier);
        if (! f.existsAsFile()) continue;
        const auto path = f.getFullPathName();
        const int64 stamp = f.getLastModificationTime().toMilliseconds() * 31 + f.getSize();
        auto& r = now[path];
        if (r.stamp == 0)
        {
            if (const auto was = files.find (path); was != files.end() && was->second.stamp == stamp) r = was->second;
            else
            {
                r.stamp = stamp;
                String why;
                r.card = f.getSize() < 65536 ? parse (f.loadFileAsString(), why) : std::optional<Card>();
                if (! r.card) Logger::writeToLog ("Plugin card of " + d.name + " cannot be read (" + why + "): " + path);
            }
        }
        const auto key = d.name.trim().toUpperCase();
        const int64 when = f.getLastModificationTime().toMilliseconds();
        if (r.card && (age.count (key) == 0 || age[key] < when)) { named[key] = *r.card; age[key] = when; }
    }
    files = std::move (now);
    if (named == cards) return false;
    cards = std::move (named);
    return true;
}
}

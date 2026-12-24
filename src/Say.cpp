/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Say.h"

namespace say
{
namespace
{
struct Line
{
    Words w;
    bool has (std::initializer_list<const char*> l) const { for (auto& x : w) if (in (x.w, l)) return true; return false; }
    int at (std::initializer_list<const char*> l) const { for (size_t i = 0; i < w.size(); ++i) if (in (w[i].w, l)) return (int) i; return -1; }
    /* takes these words out; true when one was there */
    bool take (std::initializer_list<const char*> l) { const auto n = w.size(); w.erase (std::remove_if (w.begin(), w.end(), [&] (const Word& x) { return in (x.w, l); }), w.end()); return w.size() != n; }
    /* two words next to each other */
    bool takePair (std::initializer_list<const char*> a, std::initializer_list<const char*> b)
    {
        for (size_t i = 0; i + 1 < w.size(); ++i) if (in (w[i].w, a) && in (w[i + 1].w, b)) { w.erase (w.begin() + (long) i, w.begin() + (long) i + 2); return true; }
        return false;
    }
    Words part (int from, int to) const { from = juce::jlimit (0, (int) w.size(), from); to = juce::jlimit (from, (int) w.size(), to); return Words (w.begin() + from, w.begin() + to); }
    String raw (int from) const { String s; for (size_t i = (size_t) juce::jmax (0, from); i < w.size(); ++i) s << (s.isEmpty() || w[i].w == "," ? "" : " ") << w[i].raw; return s.trim(); }
};

String dbText (double db) { return (db > 0 ? "+" : "") + String (db, std::abs (db - std::round (db)) < 0.05 ? 0 : 1) + " dB"; }
String percent (double v) { return String (juce::roundToInt (v * 100)) + " %"; }
String bpmText (double b) { return String (b, std::abs (b - std::round (b)) < 0.005 ? 0 : 2); }

struct Thinker
{
    const Song& song; const std::vector<std::vector<int>>& picks; Reader rd; size_t asked = 0;
    Thinker (const Song& s, const std::vector<std::vector<int>>& p) : song (s), picks (p), rd (s, p) {}

    static Answer nothing() { return {}; }
    static Answer no (const String& why) { Answer a; a.state = Answer::problem; a.text = why; return a; }
    static Answer yes (const String& what, Action act) { Answer a; a.state = Answer::ready; a.text = what; a.actions.push_back (std::move (act)); return a; }

    String names (const std::vector<int>& t) const
    {
        int real = 0; for (auto& x : song.tracks) real += x.fx ? 0 : 1;
        if ((int) t.size() == real && real > 3) return "all " + String (real) + " tracks";
        juce::StringArray n; for (int k : t) n.add (song.tracks[(size_t) k].name);
        return n.size() > 8 ? String (n.size()) + " tracks (" + n.joinIntoString (", ", 0, 6) + " ...)" : n.joinIntoString (", ");
    }
    /* why the tracks are not clear yet: a question with answers, or a sentence */
    Answer unclear (const Reader::Found& f) const
    {
        if (f.note.isNotEmpty()) return no (f.note);
        if (! f.options.empty())
        {
            Answer a; a.state = Answer::choose; a.text = f.question;
            for (auto& o : f.options)
            {
                Choice c; c.label = o.size() > 1 ? (o.size() == 2 ? "Both: " : "All " + String ((int) o.size()) + ": ") + names (o) : names (o);
                c.picks = picks; c.picks.push_back (o); a.choices.push_back (c);
            }
            return a;
        }
        return no (rd.missing ? "There is no track for \"" + f.unknown + "\" in this song" : "No track is called \"" + f.unknown + "\"");
    }
    std::optional<Reader::Found> selectedOr (Reader::Found f) const
    {
        if (f.nobody && f.tracks.empty()) { if (song.selected < 0) return {}; f.tracks = { song.selected }; }
        return f;
    }

    Answer simple (Verb v, const Line& l, const String& what)      /* a verb and its tracks, or the selected one */
    {
        auto f = rd.find (l.w, true);
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Which track?");
        if (g->tracks.empty()) return no ("No track is left");
        Action a; a.verb = v; a.tracks = g->tracks;
        return yes (what + " " + names (a.tracks), a);
    }

    Answer rename (Line l)
    {
        int from = l.at ({ "rename", "umbenennen", "benenne", "benennen", "nenne", "call", "name" });
        const bool two = l.has ({ "call", "nenne", "name" }) && ! l.has ({ "umbenennen", "rename" });       /* "call track 3 lead" */
        l.w.erase (l.w.begin() + from);
        if (! l.w.empty() && l.w.back().w == "um") l.w.pop_back();
        int to = -1;
        for (int i = (int) l.w.size() - 1; i >= 0; --i) if (in (l.w[(size_t) i].w, { "to", "in", "zu", "as", "als", "into", "auf" })) to = i;
        Words who; String name;
        if (to >= 0) { who = l.part (0, to); name = l.raw (to + 1); }
        else if (two)
        {
            /* the longest beginning that is a track, the rest is the name */
            for (int k = (int) l.w.size() - 1; k >= 1; --k)
            {
                Reader r2 (song, picks); auto f = r2.find (l.part (0, k));
                if (f.ok() && ! f.nobody && f.tracks.size() == 1) { who = l.part (0, k); name = l.raw (k); break; }
            }
            if (name.isEmpty()) { Reader r2 (song, picks); auto f = r2.find (l.part (0, 1)); if (! f.ok() && ! f.options.empty() && l.w.size() > 1) { who = l.part (0, 1); name = l.raw (1); } }
        }
        else who = l.w;
        auto f = rd.find (who, name.isEmpty());
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Which track?");
        if (g->tracks.size() != 1) return no ("One track at a time: " + names (g->tracks));
        if (name.isEmpty()) return no ("Rename " + names (g->tracks) + " to what?");
        Action a; a.verb = Verb::rename; a.tracks = g->tracks; a.text = name.substring (0, 60);
        return yes ("Renames " + names (a.tracks) + " to " + a.text, a);
    }

    Answer group (Line l)
    {
        l.take ({ "group", "groups", "gruppe", "gruppiere", "gruppieren", "zusammen", "fasse", "zusammenfassen", "together", "submix", "bus" });
        String name; int as = l.at ({ "as", "als", "called", "named", "namens" });
        if (as < 0 && l.w.size() > 1 && in (l.w[0].w, { "in", "into" })) as = -1;
        if (as >= 0) { name = l.raw (as + 1); l.w.resize ((size_t) as); }
        auto f = rd.find (l.w, name.isEmpty());
        if (! f.ok()) return unclear (f);
        if (f.nobody) return no ("Group which tracks? For example: group drums");
        if (f.tracks.size() < 2) return no (f.tracks.empty() ? String ("No track is left") : "Only " + names (f.tracks) + " fits, a group needs two");
        for (int t : f.tracks) if (song.tracks[(size_t) t].fx) return no (song.tracks[(size_t) t].name + " belongs to all channels and stays outside of groups");
        const int g0 = song.tracks[(size_t) f.tracks[0]].group; bool same = g0 >= 0;
        for (int t : f.tracks) same = same && song.tracks[(size_t) t].group == g0;
        if (same) { int n = 0; for (auto& t : song.tracks) n += t.group == g0 ? 1 : 0; if (n == (int) f.tracks.size()) return no ("They are already together in " + song.groups[(size_t) g0]); }
        if (name.isEmpty())
        {
            unsigned k = ~0u; for (int t : f.tracks) k &= song.tracks[(size_t) t].kinds;
            struct N { unsigned k; const char* n; };
            for (auto& n : { N { kDrums, "DRUMS" }, { kBass, "BASS" }, { kVocals, "VOCALS" }, { kGuitar, "GUITARS" }, { kLead, "LEADS" }, { kPad, "PADS" }, { kKeys, "KEYS" }, { kStrings, "STRINGS" }, { kBrass, "BRASS" }, { kSynth, "SYNTHS" } })
                if ((k & n.k) != 0) { name = n.n; break; }
            if (name.isEmpty()) { bool all = true; for (int t : f.tracks) all = all && song.tracks[(size_t) t].plays && (song.tracks[(size_t) t].kinds & (kDrums | kBass)) == 0; name = all ? "SYNTHS" : "GROUP"; }
        }
        Action a; a.verb = Verb::group; a.tracks = f.tracks; a.text = name.substring (0, 60);
        return yes ("Groups " + names (a.tracks) + " as " + a.text, a);
    }

    Answer ungroup (Line l)
    {
        l.take ({ "ungroup", "group", "gruppe", "gruppen", "groups", "aufloesen", "loese", "dissolve", "remove", "delete", "loesche", "entgruppieren", "degroup", "entferne" });
        if (song.groups.empty()) return no ("There is no group in this song");
        auto f = rd.find (l.w, true);
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f); std::vector<int> gs;
        if (f.nobody && song.groups.size() == 1) gs = { 0 };
        else if (f.groupNamed >= 0) gs = { f.groupNamed };
        else if (g) for (int t : g->tracks) if (const int k = song.tracks[(size_t) t].group; k >= 0 && ! Reader::has (gs, k)) gs.push_back (k);
        if (gs.empty()) return no (g ? names (g->tracks) + (g->tracks.size() == 1 ? " is in no group" : " are in no group") : String ("Which group?"));
        if (gs.size() > 1) return no ("One group at a time: ungroup " + song.groups[(size_t) gs[0]]);
        Action a; a.verb = Verb::ungroup; a.source = gs[0]; for (int k = 0; k < (int) song.tracks.size(); ++k) if (song.tracks[(size_t) k].group == gs[0]) a.tracks.push_back (k);
        return yes ("Takes the group " + song.groups[(size_t) gs[0]] + " apart: " + names (a.tracks) + " stay", a);
    }

    Answer duck (Line l, bool off)
    {
        /* "sidechain from the kick on the bass": the source is said first */
        Words who, key; bool reversed = false;
        static const auto verbs = { "duck", "ducks", "ducke", "ducken", "ducking", "sidechain", "sidechaine", "pump", "pumpe", "pumpen", "duckt" };
        const int v = l.at (verbs);
        l.take (verbs);
        l.take ({ "every", "jedem", "jeder", "when", "wenn", "hits", "comes", "kommt", "spielt", "plays", "the", "der", "die", "das", "dem", "den" });
        if (off)
        {
            l.take ({ "off", "aus", "no", "kein", "keine", "keinen", "stop", "remove", "ohne", "nicht", "mehr", "not", "entferne", "weg" });
            Answer a = simple (Verb::unduck, l, "Stops the ducking on");
            return a;
        }
        int from = l.at ({ "from", "vom", "von" }), to = -1;
        for (int i = (int) l.w.size() - 1; i > 0 && to < 0; --i) if (in (l.w[(size_t) i].w, { "to", "under", "with", "by", "on", "auf", "zu", "zum", "zur", "unter", "mit", "bei", "beim", "vom", "von", "from", "an", "am", "in", "im" })) to = i;
        juce::ignoreUnused (v);
        if (from == 0 && to > 0) { key = l.part (1, to); who = l.part (to + 1, (int) l.w.size()); reversed = true; }
        else if (to > 0) { who = l.part (0, to); key = l.part (to + 1, (int) l.w.size()); }
        else if (! l.w.empty() && in (l.w[0].w, { "to", "zum", "zur", "auf", "with", "mit" })) key = l.part (1, (int) l.w.size());
        else who = l.w;
        auto f = rd.find (who, key.empty());
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Duck which track?");

        Action a; a.verb = Verb::duck; a.tracks = g->tracks;
        Line kl; kl.w = key;
        int rack = -1; for (int k = 0; k < (int) song.tracks.size(); ++k) if (song.tracks[(size_t) k].rack && rack < 0) rack = k;
        std::vector<int> kicks; for (int k = 0; k < (int) song.tracks.size(); ++k) if ((song.tracks[(size_t) k].kinds & kKick) != 0 && ! song.tracks[(size_t) k].rack) kicks.push_back (k);
        auto done = [&] (const String& to2) -> Answer {
            std::vector<int> left; for (int t : a.tracks) if (t != a.source && ! (a.duckTo != toTrack && a.duckTo != toTempo && t == rack)) left.push_back (t);
            if (left.empty()) return no ("A track can't duck to itself");
            a.tracks = left;
            return yes ("Ducks " + names (a.tracks) + " " + to2, a);
        };
        if (kl.has ({ "tempo", "time", "takt", "clock" })) { a.duckTo = toTempo; return done ("on every beat of the song"); }
        const bool saysKick = key.empty() || kl.has ({ "kick", "kicks", "bd", "bassdrum" }) || (key.size() == 2 && key[0].w == "bass" && key[1].w == "drum");
        if (saysKick && (key.empty() || key.size() <= 2))
        {
            const bool exact = kicks.size() == 1;
            if (rack >= 0 && ! kicks.empty())
            {
                /* two kicks: one in the drum machine, one with a track of its own */
                if (rd.nextPick < picks.size()) { const auto p = picks[rd.nextPick++]; if (p == std::vector<int> { rack }) { a.duckTo = toKick; return done ("on every kick of " + song.tracks[(size_t) rack].name); } a.duckTo = toTrack; a.source = p[0]; return done ("whenever " + song.tracks[(size_t) p[0]].name + " plays"); }
                Answer q; q.state = Answer::choose; q.text = "Which kick?";
                auto opt = kicks; opt.insert (opt.begin(), rack);
                for (int k : opt) { Choice c; c.label = song.tracks[(size_t) k].name; c.picks = picks; c.picks.push_back ({ k }); q.choices.push_back (c); }
                return q;
            }
            if (rack >= 0) { a.duckTo = toKick; return done ("on every kick of " + song.tracks[(size_t) rack].name); }
            if (exact) { a.duckTo = toTrack; a.source = kicks[0]; return done ("whenever " + song.tracks[(size_t) kicks[0]].name + " plays"); }
            if (kicks.empty()) { if (key.empty()) { a.duckTo = toTempo; return done ("on every beat of the song (there is no kick)"); } return no ("There is no kick in this song. Try: duck " + (g->tracks.size() == 1 ? names (g->tracks).toLowerCase() : String ("synths")) + " to the tempo"); }
        }
        if (rack >= 0 && kl.has ({ "beat", "drums", "drum", "schlagzeug", "beats" }) && key.size() <= 2)
        {
            int others = 0; for (auto& t : song.tracks) others += (t.kinds & kDrums) != 0 && ! t.rack ? 1 : 0;
            if (others == 0) { a.duckTo = toBeat; return done ("on every hit of " + song.tracks[(size_t) rack].name); }
        }
        auto src = rd.find (key, true);
        if (! src.ok()) return unclear (src);
        if (src.tracks.size() != 1)
        {
            if (rd.nextPick < picks.size()) src.tracks = picks[rd.nextPick++];
            else { Answer q; q.state = Answer::choose; q.text = "One track gives the signal. Which one?"; for (int k : src.tracks) { Choice c; c.label = song.tracks[(size_t) k].name; c.picks = picks; c.picks.push_back ({ k }); q.choices.push_back (c); } return src.tracks.empty() ? no ("Duck to which track?") : q; }
        }
        a.duckTo = toTrack; a.source = src.tracks[0];
        /* "sidechain kick to bass": many people mean it the other way round */
        const unsigned ka = g->tracks.size() == 1 ? song.tracks[(size_t) g->tracks[0]].kinds : 0;
        if (! reversed && (ka & (kKick | kDrums)) != 0 && (song.tracks[(size_t) a.source].kinds & kDrums) == 0)
        {
            const int x = g->tracks[0], y = a.source;
            if (rd.nextPick < picks.size()) { if (picks[rd.nextPick++] == std::vector<int> { x }) { a.tracks = { y }; a.source = x; if (x == rack) { a.duckTo = toBeat; return done ("on every hit of " + song.tracks[(size_t) x].name); } } }
            else
            {
                Answer q; q.state = Answer::choose; q.text = "Which one gets quieter?";
                for (int k : { x, y }) { Choice c; c.label = song.tracks[(size_t) (k == x ? y : x)].name + " dips when " + song.tracks[(size_t) k].name + " plays"; c.picks = picks; c.picks.push_back ({ k }); q.choices.push_back (c); }
                return q;
            }
        }
        return done ("whenever " + song.tracks[(size_t) a.source].name + " plays");
    }

    Answer tempo (Line l)
    {
        const bool up = l.has ({ "faster", "schneller", "up", "hoch" }), down = l.has ({ "slower", "langsamer", "down", "runter" });
        l.take ({ "tempo", "bpm", "speed", "geschwindigkeit", "faster", "schneller", "slower", "langsamer" });
        Action a; a.verb = Verb::tempo;
        double n = 0; String said; bool found = false;
        for (auto& x : l.w) { if (isNumber (x.w)) { if (found) return no ("One number, please: tempo 128"); n = number (x.w); said = x.w; found = true; } else if (! Reader::filler (x.w) && ! in (x.w, { "song", "ist", "=", "beats", "minute", "per", "hoch", "runter" })) return nothing(); }
        if (l.has ({ "double", "doppelt" })) { a.value = song.bpm * 2; found = true; }
        else if (l.has ({ "half", "halb" })) { a.value = song.bpm / 2; found = true; }
        else if (! found) return no (up || down ? "How much? For example: 4 bpm faster" : "Which tempo? For example: tempo 128 (now " + bpmText (song.bpm) + ")");
        else a.value = up ? song.bpm + std::abs (n) : down ? song.bpm - std::abs (n) : said.startsWithChar ('+') || said.startsWithChar ('-') ? song.bpm + n : n;
        if (a.value < 40 || a.value > 300) return no (bpmText (a.value) + " BPM is out of reach: 40 to 300");
        if (std::abs (a.value - song.bpm) < 0.005) return no ("The song already has " + bpmText (song.bpm) + " BPM");
        return yes ("Sets the tempo from " + bpmText (song.bpm) + " to " + bpmText (a.value) + " BPM", a);
    }

    Answer send (Line l, bool rev)
    {
        const bool off = l.take ({ "no", "kein", "keinen", "keine", "off", "remove", "without", "ohne", "entferne", "entfernen", "weg", "dry", "trocken", "delete", "loesche", "aus", "nicht" });
        const bool more = l.take ({ "more", "mehr" }), less = l.take ({ "less", "weniger" });
        double pc = -1;
        for (size_t i = 0; i < l.w.size(); ++i) if (isNumber (l.w[i].w) && i + 1 < l.w.size() && in (l.w[i + 1].w, { "%", "percent", "prozent" })) { pc = number (l.w[i].w) / 100.0; l.w.erase (l.w.begin() + (long) i, l.w.begin() + (long) i + 2); break; }
        if (const int i = rev ? l.at ({ "reverb", "hall", "verb" }) : l.at ({ "delay", "echo" }); i >= 0) l.w.erase (l.w.begin() + i);      /* the first one only: there is an FX REVERB, too */
        l.take ({ "send" });
        auto f = rd.find (l.w, true);
        const String fx = rev ? "reverb" : "delay";
        if (f.nobody && f.ok()) return off || more || less || pc >= 0 ? (song.selected >= 0 ? sendTo ({ song.selected }, rev, off, more, less, pc) : no ("Which track?")) : nothing();
        if (! f.ok()) return f.unknown.isNotEmpty() && ! rd.missing ? nothing() : unclear (f);
        if (f.tracks.empty()) return no ("No track is left");
        return sendTo (f.tracks, rev, off, more, less, pc);
    }
    Answer sendTo (std::vector<int> t, bool rev, bool off, bool more, bool less, double pc)
    {
        const String fx = rev ? "reverb" : "delay";
        for (int k : t) if (song.tracks[(size_t) k].fx) return no (song.tracks[(size_t) k].name + " is where the " + fx + " lives, it needs no send");
        Action a; a.verb = rev ? Verb::reverb : Verb::delay; a.tracks = t;
        auto now = [&] (int k) { return rev ? song.tracks[(size_t) k].reverb : song.tracks[(size_t) k].delay; };
        if (off) { bool any = false; for (int k : t) any = any || now (k) > 0.001f; if (! any) return no (names (t) + (t.size() == 1 ? " has no " : " have no ") + fx); a.value = 0; return yes ("Takes the " + fx + " off " + names (t), a); }
        if (pc >= 0) { a.value = juce::jlimit (0.0, 1.0, pc); return yes ("Sends " + names (t) + " to the " + fx + ", " + percent (a.value), a); }
        if (more || less)
        {
            if (t.size() == 1 || std::all_of (t.begin(), t.end(), [&] (int k) { return std::abs (now (k) - now (t[0])) < 0.01f; })) { a.value = juce::jlimit (0.0, 1.0, now (t[0]) + (more ? 0.15 : -0.15)); if (less && now (t[0]) < 0.001f) return no (names (t) + " has no " + fx); return yes ((more ? "More " : "Less ") + fx + " on " + names (t) + ": " + percent (now (t[0])) + " to " + percent (a.value), a); }
            return no ("They have different amounts. Say how much: " + fx + " 40% on ...");
        }
        if (t.size() == 1 && now (t[0]) > 0.001f) return no (names (t) + " already has " + fx + " (" + percent (now (t[0])) + "). Try: more " + fx + " on " + names (t).toLowerCase());
        a.value = 0.3;
        return yes ("Sends " + names (t) + " to the " + fx + ", 30 %", a);
    }

    Answer volume (Line l)
    {
        const bool up = l.has ({ "louder", "lauter", "raise", "hoeher", "boost", "anheben" }) || (l.has ({ "up", "hoch", "rauf" }) && ! l.has ({ "warm" }));
        const bool down = l.has ({ "quieter", "softer", "leiser", "lower", "down", "runter", "absenken", "senke" });
        double n = 0; bool found = false, sign = false;
        for (size_t i = 0; i < l.w.size(); ++i)
            if (isNumber (l.w[i].w) && ! (i > 0 && in (l.w[i - 1].w, { "track", "spur", "channel", "kanal" })) && ((i + 1 < l.w.size() && in (l.w[i + 1].w, { "db", "dezibel", "decibel" })) || i + 1 == l.w.size()))
            { n = number (l.w[i].w); sign = l.w[i].w.startsWithChar ('+') || l.w[i].w.startsWithChar ('-'); found = true; l.w.erase (l.w.begin() + (long) i); break; }
        const bool toValue = found && ! up && ! down && (l.has ({ "to", "auf", "volume", "lautstaerke", "level", "fader", "pegel" }));
        l.take ({ "louder", "lauter", "raise", "hoeher", "boost", "anheben", "up", "hoch", "rauf", "quieter", "softer", "leiser", "lower", "down", "runter", "absenken", "senke", "db", "dezibel", "decibel", "volume", "lautstaerke", "level", "fader", "pegel", "much", "viel" });
        if (! up && ! down && ! found) return no ("How loud? For example: bass 2 db louder, or bass to -6 db");
        auto f = rd.find (l.w, true);
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Which track?");
        if (g->tracks.empty()) return no ("No track is left");
        Action a; a.verb = Verb::volume; a.tracks = g->tracks;
        juce::ignoreUnused (sign);
        if (toValue)
        {
            a.value = juce::jlimit (-60.0, 6.0, n); a.text = "to";
            return yes ("Sets " + names (a.tracks) + " to " + dbText (a.value), a);
        }
        a.value = up ? std::abs (found ? n : 2.0) : down ? -std::abs (found ? n : 2.0) : n;
        a.text = "by";
        if (std::abs (a.value) < 0.05) return no ("That changes nothing");
        String s = (a.value > 0 ? "Turns up " : "Turns down ") + names (a.tracks) + " by " + dbText (std::abs (a.value)).trimCharactersAtStart ("+");
        if (a.tracks.size() == 1) { const double was = song.tracks[(size_t) a.tracks[0]].db; s << " (" << dbText (was) << " to " << dbText (juce::jlimit (-60.0, 6.0, was + a.value)) << ")"; }
        return yes (s, a);
    }

    Answer panning (Line l)
    {
        const bool left = l.has ({ "left", "links" }), right = l.has ({ "right", "rechts" }), mid = l.has ({ "center", "centre", "middle", "mitte", "mittig" });
        double n = -1; for (size_t i = 0; i < l.w.size(); ++i) if (isNumber (l.w[i].w) && ! (i > 0 && in (l.w[i - 1].w, { "track", "spur", "channel", "kanal" }))) { n = std::abs (number (l.w[i].w)); l.w.erase (l.w.begin() + (long) i); break; }
        l.take ({ "pan", "panne", "left", "links", "right", "rechts", "center", "centre", "middle", "mitte", "mittig", "%", "nach", "hard", "ganz", "prozent", "percent", "move", "schiebe", "panorama" });
        if (! left && ! right && ! mid) return no ("Where to? For example: pan guitar 30 left");
        if (left && right) return no ("Left or right?");
        auto f = rd.find (l.w, true);
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Which track?");
        if (g->tracks.empty()) return no ("No track is left");
        Action a; a.verb = Verb::pan; a.tracks = g->tracks;
        const double by = juce::jlimit (0.0, 100.0, n < 0 ? 50.0 : n) / 100.0;
        a.value = mid ? 0.0 : left ? -by : by;
        return yes ("Pans " + names (a.tracks) + (mid ? String (" to the centre") : " " + percent (by) + (left ? " to the left" : " to the right")), a);
    }

    Answer remove (Line l)
    {
        l.take ({ "delete", "remove", "loesche", "loeschen", "entferne", "entfernen", "weg", "kill" });
        auto f = rd.find (l.w, true);
        if (f.nobody && f.ok()) return no ("Delete which track?");
        if (! f.ok()) return f.unknown.isNotEmpty() && ! rd.missing ? nothing() : unclear (f);
        int real = 0; for (auto& x : song.tracks) real += x.fx ? 0 : 1;
        if ((int) f.tracks.size() >= real && real > 1) return no ("That would be every track of the song. For an empty one: FILE > NEW SONG");
        Action a; a.verb = Verb::remove; a.tracks = f.tracks;
        return yes ("Deletes " + names (a.tracks), a);
    }

    Answer idea (const Line& l)
    {
        String t; for (auto& x : l.w)
        {
            if (Reader::filler (x.w) && x.w != "a") continue;
            if (in (x.w, { "a", "create", "write", "generate", "erstelle", "schreibe", "schreib", "baue", "bau", "idea", "idee", "new", "neue", "neuen", "neues", "something", "track", "spur", "," })) continue;
            t << (t.isEmpty() ? "" : " ") << (in (x.w, { "schlagzeug", "beat", "beats" }) ? String ("drums") : in (x.w, { "akkorde", "akkord" }) ? String ("chords") : x.w == "melodie" ? String ("melody") : in (x.w, { "flaeche", "flaechen" }) ? String ("pad") : x.w == "basslinie" || x.w == "bassline" ? String ("bass") : x.w);
        }
        if (t.isEmpty()) return nothing();
        Action a; a.verb = Verb::idea; a.text = t;
        String parts; for (auto* p : { "chords", "pad", "bass", "lead", "melody", "hook", "arp", "perc", "drums", "riser", "fill" }) if (juce::StringArray::fromTokens (t, " ", {}).contains (p)) parts << (parts.isEmpty() ? "" : ", ") << String (p).toUpperCase();
        if (parts.isEmpty()) return nothing();
        const String g = song.genreOf ? song.genreOf (t) : String();
        return yes ("IDEA writes " + parts + (g.isNotEmpty() ? " in the style of " + g : String()), a);
    }

    Answer effect (Line l, int e, int from, int len)
    {
        l.w.erase (l.w.begin() + from, l.w.begin() + from + len);
        l.take ({ "effect", "effekt", "plugin", "insert" });
        auto f = rd.find (l.w, true);
        if (f.nobody && f.ok()) return nothing();
        if (! f.ok()) return f.unknown.isNotEmpty() && ! rd.missing ? nothing() : unclear (f);
        if (f.tracks.empty()) return no ("No track is left");
        Action a; a.verb = Verb::effect; a.tracks = f.tracks; a.text = song.effects[e];
        return yes ("Puts " + a.text + " on " + names (a.tracks), a);
    }

    Answer one (Line l)
    {
        const auto off = { "off", "aus", "weg", "no", "kein", "keine", "keinen", "stop", "remove", "nicht", "ohne", "not", "entferne" };
        if (l.w.empty()) return nothing();
        /* a new name may be any word: first of all */
        if (l.has ({ "rename", "umbenennen", "benenne", "benennen" }) || in (l.w[0].w, { "call", "nenne", "name" })) return rename (l);
        if (l.has ({ "ungroup", "entgruppieren", "degroup" }) || (l.has ({ "group", "gruppe", "groups", "gruppen" }) && l.has ({ "aufloesen", "loese", "dissolve", "remove", "delete", "loesche", "entferne" }))) return ungroup (l);
        if (l.has ({ "duck", "ducks", "ducke", "ducken", "ducking", "sidechain", "sidechaine", "pump", "pumpe", "pumpen", "duckt" })) return l.w.size() == 1 && ! l.has ({ "duck", "ducke" }) ? nothing() : duck (l, l.has (off));
        if (l.has ({ "unduck" })) { l.take ({ "unduck" }); return duck (l, true); }
        if (l.take ({ "unmute", "entstumme", "entstummen", "unmuted" })) return simple (Verb::unmute, l, "Unmutes");
        if (l.has ({ "mute", "mutes", "stumm", "stummschalten", "mutet", "mute's" }))
        {
            const bool un = l.has (off);
            l.take (off); l.take ({ "mute", "mutes", "stumm", "stummschalten", "mutet", "mehr", "schalten" });
            return simple (un ? Verb::unmute : Verb::mute, l, un ? "Unmutes" : "Mutes");
        }
        if (l.take ({ "unsolo" })) return unsolo (l);
        if (l.has ({ "solo", "solos" })) { const bool un = l.has (off); l.take (off); l.take ({ "solo", "solos", "alone" }); return un ? unsolo (l) : simple (Verb::solo, l, "Solos"); }
        if (l.has ({ "group", "gruppiere", "gruppieren", "gruppe", "zusammenfassen" }) || (l.has ({ "fasse" }) && l.has ({ "zusammen" }))) return group (l);
        if (l.has ({ "tempo", "bpm" }) || (l.w.size() <= 6 && l.has ({ "faster", "schneller", "slower", "langsamer" }))) return tempo (l);
        /* an effect by its name, the longest name first */
        {
            int best = -1, from = 0, len = 0;
            for (int e = 0; e < song.effects.size(); ++e)
            {
                const auto n = split (song.effects[e]); if (n.empty() || (int) n.size() < len) continue;
                for (size_t i = 0; i + n.size() <= l.w.size(); ++i) { bool same = true; for (size_t k = 0; k < n.size(); ++k) same = same && l.w[i + k].w == n[k].w; if (same && (int) n.size() > len) { best = e; from = (int) i; len = (int) n.size(); } }
            }
            if (best >= 0 && len < (int) l.w.size() && ! in (l.w[(size_t) from].w, { "reverb", "delay" })) if (auto a = effect (l, best, from, len); a.state != Answer::nothing) return a;
        }
        if (l.has ({ "reverb", "hall", "verb" })) return send (l, true);
        if (l.has ({ "delay", "echo" })) return send (l, false);
        if (l.has ({ "pan", "panne", "panorama" }) || (l.has ({ "left", "links", "right", "rechts", "mitte", "center", "centre" }) && l.has ({ "nach", "to", "in" }))) return panning (l);
        const bool lift = l.has ({ "turn", "dreh", "drehe", "bring" }) && l.has ({ "up", "down", "hoch", "runter", "rauf" });
        if (l.has ({ "louder", "lauter", "quieter", "softer", "leiser", "volume", "lautstaerke", "db", "dezibel", "fader", "pegel" }) || lift) { l.take ({ "dreh", "drehe", "bring" }); return volume (l); }
        if (in (l.w[0].w, { "delete", "remove", "loesche", "entferne" }) || l.has ({ "loeschen", "entfernen" })) return remove (l);
        /* new tracks */
        if (l.has ({ "track", "spur", "audiospur", "audiotrack" }) && l.has ({ "new", "neue", "add", "create", "erstelle", "fuege", "neuer" }))
        {
            const int as = l.at ({ "called", "named", "namens", "als", "as" }); String name = as >= 0 ? l.raw (as + 1) : String();
            const bool audio = l.has ({ "audio", "audiospur", "audiotrack", "mic", "mikro", "mikrofon" }), synth = l.has ({ "synth", "instrument", "midi", "synthesizer" });
            if (! audio && ! synth) return nothing();
            Action a; a.verb = audio ? Verb::newAudio : Verb::newSynth; a.text = name.substring (0, 60);
            return yes ((audio ? String ("Adds an audio track") : String ("Adds a synth track (4AM)")) + (name.isNotEmpty() ? " called " + a.text : String()), a);
        }
        if (l.has ({ "make", "create", "write", "generate", "mach", "mache", "erstelle", "schreibe", "schreib", "baue", "bau", "idea", "idee", "give", "gib" }))
        {
            const bool part = l.has ({ "chords", "akkorde", "pad", "flaeche", "flaechen", "bass", "bassline", "basslinie", "lead", "melody", "melodie", "hook", "arp", "perc", "drums", "schlagzeug", "beat", "beats", "riser", "fill" });
            if (l.has ({ "mach", "mache" }) && ! l.w.empty() && l.w.back().w == "aus") { l.w.pop_back(); return simple (Verb::mute, l, "Mutes"); }
            if (part) return idea (l);
        }
        if ((l.has ({ "turn", "switch" }) && l.has ({ "off" })) || (l.has ({ "schalte" }) && l.w.back().w == "aus")) { l.take ({ "turn", "switch", "off", "schalte", "aus" }); return lowConfidence (simple (Verb::mute, l, "Mutes")); }
        if (l.take ({ "select", "waehle", "auswaehlen", "goto" }) || l.takePair ({ "go" }, { "to" }) || l.takePair ({ "gehe", "geh" }, { "zu", "zur", "zum" }))
        {
            auto f = rd.find (l.w, true);
            if (f.nobody && f.ok()) return nothing();
            if (! f.ok()) return lowConfidence (unclear (f));
            if (f.tracks.size() != 1) return no ("One track at a time: " + names (f.tracks));
            Action a; a.verb = Verb::select; a.tracks = f.tracks;
            return yes ("Selects " + names (a.tracks), a);
        }
        return nothing();
    }
    Answer lowConfidence (Answer a) const { return a.state == Answer::problem ? nothing() : a; }
    Answer unsolo (Line l)
    {
        auto f = rd.find (l.w, true);
        if (! f.ok()) return unclear (f);
        Action a; a.verb = Verb::unsolo;
        if (f.nobody) { for (int k = 0; k < (int) song.tracks.size(); ++k) a.tracks.push_back (k); return yes ("Solo off everywhere", a); }
        a.tracks = f.tracks;
        return yes ("Solo off: " + names (a.tracks), a);
    }
};

bool startsCommand (const Word& w)
{
    return in (w.w, { "group", "gruppiere", "ungroup", "duck", "ducke", "sidechain", "pump", "mute", "unmute", "solo", "unsolo", "rename", "benenne", "nenne", "call", "tempo", "delete", "remove", "loesche", "entferne", "pan", "select", "waehle", "set", "setze", "stelle", "schalte", "mach", "make", "turn", "add", "put" });
}
}

Answer understand (const String& text, const Song& song, const std::vector<std::vector<int>>& picks)
{
    if (text.length() > 200) return {};
    Line l; l.w = split (joined (text.trim()));
    /* joined() works on lower case only: names keep their own way, so the two words are put together here */
    for (size_t i = 0; i + 1 < l.w.size(); ++i)
        for (auto [a, b, c] : { std::tuple { "bass", "drum", "bassdrum" }, { "hi", "hat", "hihat" }, { "hi", "hats", "hihats" }, { "side", "chain", "sidechain" } })
            if (l.w[i].w == a && l.w[i + 1].w == b) { l.w[i].raw << " " << l.w[i + 1].raw; l.w[i].w = c; l.w.erase (l.w.begin() + (long) i + 1); break; }
    if (l.w.empty()) return {};

    /* "mute the drums and solo the bass": two commands, one after the other */
    const bool naming = l.has ({ "rename", "benenne", "umbenennen", "nenne", "call" });
    std::vector<Line> parts (1);
    for (size_t i = 0; i < l.w.size(); ++i)
    {
        const bool joint = in (l.w[i].w, { ",", "and", "und", "then", "dann" });
        size_t next = i + 1; while (next < l.w.size() && in (l.w[next].w, { ",", "and", "und", "then", "dann" })) ++next;
        if (joint && ! naming && next < l.w.size() && ! parts.back().w.empty() && startsCommand (l.w[next])) { parts.emplace_back(); i = next - 1; continue; }
        parts.back().w.push_back (l.w[i]);
    }
    Thinker t (song, picks);
    if (parts.size() == 1) { auto a = t.one (l); for (auto& c : a.choices) if (auto b = understand (text, song, c.picks); b.state == Answer::ready) c.actions = b.actions; return a; }
    Answer all; all.state = Answer::ready;
    for (auto& p : parts)
    {
        auto a = t.one (p);
        if (a.state == Answer::nothing) return Thinker::no ("I don't get this part: " + p.raw (0));
        if (a.state != Answer::ready) { for (auto& c : a.choices) if (auto b = understand (text, song, c.picks); b.state == Answer::ready) c.actions = b.actions; return a; }
        all.text << (all.text.isEmpty() ? "" : ", then ") << (all.text.isEmpty() ? a.text : a.text.substring (0, 1).toLowerCase() + a.text.substring (1));
        for (auto& x : a.actions) all.actions.push_back (x);
    }
    return all;
}
}

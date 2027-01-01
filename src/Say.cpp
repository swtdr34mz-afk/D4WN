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
        if (f.nobody && f.tracks.empty()) { f.tracks = current(); if (f.tracks.empty()) return {}; }
        return f;
    }
    std::vector<int> current() const { return ! song.last.empty() ? song.last : song.selected >= 0 ? std::vector<int> { song.selected } : std::vector<int>(); }
    /* the words of a complaint that are tracks, whatever stands between them ("the lead vocal is somehow dull today") */
    Line tracksIn (const Line& l) const
    {
        Line o; for (auto& x : l.w) { if (in (x.w, { "all", "alle", "alles", "everything" }) || Reader::filler (x.w)) continue; Reader r (song, picks); auto f = r.find ({ x }); if (f.ok() || r.insideRack != 0 || (f.unknown.isEmpty() && f.note.isEmpty() && f.question.startsWith ("Which"))) o.w.push_back (x); }
        return o;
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
        rd.strict = true;
        int from = l.at ({ "rename", "umbenennen", "benenne", "benennen", "nenne", "call", "name" });
        const bool two = l.has ({ "call", "nenne", "name" }) && ! l.has ({ "umbenennen", "rename" });       /* "call track 3 lead" */
        l.w.erase (l.w.begin() + from);
        if (! l.w.empty() && l.w.back().w == "um") l.w.pop_back();
        int to = -1;
        for (int i = (int) l.w.size() - 1; i >= 0; --i) if (in (l.w[(size_t) i].w, { "to", "in", "zu", "as", "als", "into", "auf" })) to = i;
        Words who; String name;
        if (to >= 0) { who = l.part (0, to); name = l.raw (to + 1); }
        else if (two && l.w.size() > 1 && Reader::pronoun (l.w[0].w)) { who = l.part (0, 1); name = l.raw (1); }      /* "nenn sie Gitarre rechts" */
        else if (two)
        {
            /* the longest beginning that is a track, the rest is the name */
            for (int k = (int) l.w.size() - 1; k >= 1; --k)
            {
                Reader r2 (song, picks); r2.strict = true; auto f = r2.find (l.part (0, k));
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
        static const auto verbs = { "duck", "ducks", "ducke", "ducken", "ducking", "sidechain", "sidechaine", "pump", "pumpe", "pumpen", "duckt", "wegducken" };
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
        const bool twice = l.take ({ "double", "doubled", "doppelt", "doppelte", "doppelten", "twice", "verdopple", "verdoppeln", "doubletime" }), halve = l.take ({ "half", "halb", "halbe", "halben", "halve", "halved", "halbiere", "halbieren", "halftime" });
        const bool small = l.has ({ "bisschen", "etwas", "bit", "little", "slightly", "leicht", "tick", "touch", "tacken", "hauch" }), much = l.has ({ "viel", "much", "lot", "deutlich" });
        const int to = l.at ({ "to", "auf" }); const bool absolute = to >= 0 && to + 1 < (int) l.w.size() && isNumber (l.w[(size_t) to + 1].w);      /* "bring it down to 90" */
        l.take ({ "tempo", "bpm", "speed", "geschwindigkeit", "faster", "schneller", "slower", "langsamer" });
        Action a; a.verb = Verb::tempo;
        double n = 0; String said; bool found = false;
        for (auto& x : l.w) { if (isNumber (x.w)) { if (found) return no ("One number, please: tempo 128"); n = number (x.w); said = x.w; found = true; } else if (! Reader::filler (x.w) && ! in (x.w, { "song", "ist", "=", "beats", "minute", "per", "hoch", "runter", "track", "whole", "ganzen", "alles", "everything", "feel", "as", "wie", "it", "es", "kleines", "kleinen", "tick", "touch", "tacken", "hauch", "much", "deutlich", ",", "and", "und" })) return nothing(); }
        if (twice) a.value = song.bpm * 2;
        else if (halve) a.value = song.bpm / 2;
        else if (absolute) a.value = n;
        else if (! found && (up || down) && (small || much)) a.value = song.bpm + (up ? 1 : -1) * (much ? 10 : 4);
        else if (! found) return no (up || down ? "How much? For example: 4 bpm faster" : "Which tempo? For example: tempo 128 (now " + bpmText (song.bpm) + ")");
        else a.value = up ? song.bpm + std::abs (n) : down ? song.bpm - std::abs (n) : said.startsWithChar ('+') || said.startsWithChar ('-') ? song.bpm + n : n;
        if (a.value < 40 || a.value > 300) return no (bpmText (a.value) + " BPM is out of reach: 40 to 300");
        if (std::abs (a.value - song.bpm) < 0.005) return no ("The song already has " + bpmText (song.bpm) + " BPM");
        return yes ("Sets the tempo from " + bpmText (song.bpm) + " to " + bpmText (a.value) + " BPM", a);
    }

    Answer send (Line l, bool rev)
    {
        const bool off = l.take ({ "no", "kein", "keinen", "keine", "off", "remove", "without", "ohne", "entferne", "entfernen", "weg", "dry", "trocken", "delete", "loesche", "aus", "nicht", "raus", "trockener", "knochentrocken" });
        const bool tooMuch = l.takePair ({ "too", "zu" }, { "much", "viel" }), much = l.take ({ "much", "viel", "lots", "big", "huge", "large", "grosser", "grossen", "grosses", "riesigen", "riesiger", "fetten", "tons" });
        const bool more = l.take ({ "more", "mehr" }), less = l.take ({ "less", "weniger" }) || tooMuch;
        /* "far away", "in a huge room", "im Hintergrund" */
        bool place = l.takePair ({ "far", "weit", "weiter" }, { "away", "back", "weg", "hinten" }); place = l.take ({ "room", "raum", "church", "kirche", "cathedral", "cave", "hoehle", "halle", "background", "hintergrund", "distance", "distant", "hinten", "entfernt" }) || place;
        double pc = rev && place ? 0.5 : -1;
        for (size_t i = 0; i < l.w.size(); ++i) if (isNumber (l.w[i].w) && i + 1 < l.w.size() && in (l.w[i + 1].w, { "%", "percent", "prozent" })) { pc = number (l.w[i].w) / 100.0; l.w.erase (l.w.begin() + (long) i, l.w.begin() + (long) i + 2); break; }
        if (pc < 0) if (const int i = (rev ? l.at ({ "reverb", "hall", "verb" }) : l.at ({ "delay", "echo" })) + 1; i > 0) for (int k : { i, i + 1 }) if (k < (int) l.w.size() && isNumber (l.w[(size_t) k].w) && (k == i || in (l.w[(size_t) i].w, { "to", "auf" }))) { pc = number (l.w[(size_t) k].w) / 100.0; l.w.erase (l.w.begin() + k); break; }      /* "reverb 15" */
        if (const int i = rev ? l.at ({ "reverb", "hall", "verb" }) : l.at ({ "delay", "echo" }); i >= 0) l.w.erase (l.w.begin() + i);      /* the first one only: there is an FX REVERB, too */
        l.take ({ "send" });
        auto f = rd.find (l.w, true);
        const String fx = rev ? "reverb" : "delay";
        if (f.nobody && f.ok()) return off || more || less || pc >= 0 || ! song.last.empty() ? (current().empty() ? no ("Which track?") : sendTo (current(), rev, off, more, less, pc, much)) : nothing();
        if (! f.ok()) return f.unknown.isNotEmpty() && ! rd.missing ? nothing() : unclear (f);
        if (f.tracks.empty()) return no ("No track is left");
        return sendTo (f.tracks, rev, off, more, less, pc, much);
    }
    Answer sendTo (std::vector<int> t, bool rev, bool off, bool more, bool less, double pc, bool much)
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
        a.value = much ? 0.5 : 0.3;
        return yes ("Sends " + names (t) + " to the " + fx + ", " + percent (a.value), a);
    }

    Answer volume (Line l)
    {
        const auto twiceWords = { "double", "doppelt", "doppelte", "doppelten", "twice" }, halfWords = { "half", "halb", "halbe", "halben" };
        const bool twice = l.take (twiceWords), half = l.take (halfWords), enough = l.take ({ "enough", "genug" }), much = l.has ({ "much", "viel", "deutlich", "lot", "way" });
        /* "the hats are too loud", "nicht laut genug", "nicht so laut", "make it quiet" */
        const bool plainly = ! twice && ! half, too = l.has ({ "too", "zu", "way" }), notSo = ! enough && l.has ({ "not", "nicht" });
        const bool loud = plainly && l.has ({ "loud", "laut" }), soft = plainly && (l.has ({ "quiet", "leise" }) || (too && l.has ({ "low" })));
        l.take ({ "not", "nicht" });
        const bool up = twice || (loud && (enough || ! (too || notSo))) || (soft && too) || l.has ({ "louder", "lauter", "raise", "hoeher", "boost", "anheben", "more", "mehr" }) || (l.has ({ "up", "hoch", "rauf" }) && ! l.has ({ "warm" }));
        const bool down = half || (loud && ! enough && (too || notSo)) || (soft && ! too) || l.has ({ "quieter", "softer", "leiser", "lower", "down", "runter", "absenken", "senke", "zuruecknehmen", "less", "weniger" });
        if (up && down) return nothing();
        l.take ({ "loud", "laut", "quiet", "leise", "low", "as", "deutlich" });
        double n = 0; bool found = false, sign = false, absolute = false;      /* absolute: "down to -6" */
        for (size_t i = 0; i < l.w.size(); ++i)
            if (const bool db = i + 1 < l.w.size() && in (l.w[i + 1].w, { "db", "dezibel", "decibel" }); isNumber (l.w[i].w) && (db || (i + 1 == l.w.size() && ! (i > 0 && in (l.w[i - 1].w, { "track", "spur", "channel", "kanal" })))))
            { absolute = i > 0 && in (l.w[i - 1].w, { "to", "auf" }); n = number (l.w[i].w); sign = l.w[i].w.startsWithChar ('+') || l.w[i].w.startsWithChar ('-'); found = true; l.w.erase (l.w.begin() + (long) i); break; }
        const bool toValue = absolute || (found && ! up && ! down && (l.has ({ "to", "auf", "volume", "lautstaerke", "level", "fader", "pegel" })));
        l.take ({ "louder", "lauter", "raise", "hoeher", "boost", "anheben", "up", "hoch", "rauf", "quieter", "softer", "leiser", "lower", "down", "runter", "absenken", "senke", "zuruecknehmen", "more", "mehr", "less", "weniger", "db", "dezibel", "decibel", "volume", "lautstaerke", "level", "fader", "pegel", "much", "viel" });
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
        const double step = found ? std::abs (n) : twice || half ? 6.0 : much ? 5.0 : 2.0;
        a.value = up ? step : down ? -step : n;
        a.text = "by";
        if (std::abs (a.value) < 0.05) return no ("That changes nothing");
        String s = (a.value > 0 ? "Turns up " : "Turns down ") + names (a.tracks) + " by " + dbText (std::abs (a.value)).trimCharactersAtStart ("+");
        if (a.tracks.size() == 1) { const double was = song.tracks[(size_t) a.tracks[0]].db; s << " (" << dbText (was) << " to " << dbText (juce::jlimit (-60.0, 6.0, was + a.value)) << ")"; }
        return yes (s, a);
    }

    Answer panning (Line l)
    {
        const bool left = l.has ({ "left", "links" }), right = l.has ({ "right", "rechts" }), mid = l.has ({ "center", "centre", "middle", "mitte", "mittig" });
        double n = -1, said = 0; for (size_t i = 0; i < l.w.size(); ++i) if (isNumber (l.w[i].w) && ! (i > 0 && in (l.w[i - 1].w, { "track", "spur", "channel", "kanal" }))) { said = number (l.w[i].w); n = std::abs (said); l.w.erase (l.w.begin() + (long) i); break; }
        const bool all = l.has ({ "ganz", "hard", "all", "voll", "komplett", "completely", "fully", "far", "extreme" });
        l.take ({ "way", "all", "voll", "fully", "far", "extreme", "over", "rueber", "zentriert", "sitzen", "the", "side", "pan", "panne", "left", "links", "right", "rechts", "center", "centre", "middle", "mitte", "mittig", "%", "nach", "hard", "ganz", "prozent", "percent", "move", "schiebe", "panorama" });
        if (! left && ! right && ! mid && said != 0) { Line d = l; d.w.push_back (said < 0 ? Word { "left", "left" } : Word { "right", "right" }); d.w.push_back ({ String (n), String (n) }); return panning (d); }      /* "pan guitar to -60" */
        if (! left && ! right && ! mid) return no ("Where to? For example: pan guitar 30 left");
        if (left && right) return no ("Left or right?");
        auto f = rd.find (l.w, true);
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Which track?");
        if (g->tracks.empty()) return no ("No track is left");
        Action a; a.verb = Verb::pan; a.tracks = g->tracks;
        const double by = juce::jlimit (0.0, 100.0, n >= 0 ? n : all ? 100.0 : 50.0) / 100.0;
        a.value = mid ? 0.0 : left ? -by : by;
        return yes ("Pans " + names (a.tracks) + (mid ? String (" to the centre") : " " + percent (by) + (left ? " to the left" : " to the right")), a);
    }

    Answer remove (Line l)
    {
        const bool meant = l.has ({ "the", "my", "die", "der", "das", "den", "mein", "meine", "meinen" });      /* "delete the cello": a track, not a search */
        l.take ({ "delete", "remove", "loesche", "loeschen", "entferne", "entfernen", "weg", "kill", "brauch", "nicht", "mehr", "don't", "dont", "anymore" });
        auto f = rd.find (l.w, true);
        if (f.nobody && f.ok()) return song.last.empty() ? no ("Delete which track?") : nothing();
        if (! f.ok()) return f.unknown.isNotEmpty() && ! rd.missing && ! meant ? nothing() : unclear (f);
        int real = 0; for (auto& x : song.tracks) real += x.fx ? 0 : 1;
        if ((int) f.tracks.size() >= real && real > 1) return no ("That would be every track of the song. For an empty one: FILE > NEW SONG");
        Action a; a.verb = Verb::remove; a.tracks = f.tracks;
        return yes ("Deletes " + names (a.tracks), a);
    }

    /* "the vocal sounds dull", "matschig": ASSIST listens to that channel and suggests EQ and compressor, nothing changes before one says yes there */
    Answer assist (const Line& l)
    {
        auto f = rd.find (tracksIn (l).w);
        if (f.nobody && l.w.size() < 3) return nothing();      /* (one word: a search) */
        if (f.nobody && l.has ({ "all", "alle", "alles", "everything", "mix", "song" })) return no ("ASSIST listens to one channel at a time. For example: the bass sounds muddy");
        if (! f.ok()) return unclear (f);
        auto g = selectedOr (f);
        if (! g) return no ("Which track?");
        if (g->tracks.size() != 1)
        {
            if (rd.nextPick < picks.size()) g->tracks = picks[rd.nextPick++];
            else { Answer q; q.state = Answer::choose; q.text = "ASSIST listens to one channel at a time. Which one?"; for (int k : g->tracks) { Choice c; c.label = song.tracks[(size_t) k].name; c.picks = picks; c.picks.push_back ({ k }); q.choices.push_back (c); } return q; }
        }
        Action a; a.verb = Verb::assist; a.tracks = g->tracks;
        return yes ("Opens ASSIST for " + names (a.tracks) + ": it listens and suggests EQ and compressor", a);
    }

    /* "bass and kick are fighting": the kick or the voice goes first. "make room for the vocals in the pad", "when the kick plays the pad should dip" */
    Answer giveWay (const Line& l)
    {
        int key = l.at ({ "when", "whenever", "wenn", "sobald" }), end = -1;
        const auto place = { "room", "space", "platz", "way" };
        if (key < 0 && l.has (place)) for (int i = l.at (place); i < (int) l.w.size() && key < 0; ++i) if (in (l.w[(size_t) i].w, { "for", "fuer", "of" })) key = i;
        Line who, to;
        if (key >= 0)
        {
            for (end = key + 1; end < (int) l.w.size() && ! in (l.w[(size_t) end].w, { ",", "soll", "sollen", "sollte", "should", "kommt", "kommen", "comes", "come", "plays", "play", "spielt", "hits", "hit", "sings", "singt", "is", "ist", "in", "im", "on", "vom", "beim" });) ++end;
            to = tracksIn ({ l.part (key + 1, end) }); who = tracksIn ({ l.part (0, key) }); for (auto& x : tracksIn ({ l.part (end, (int) l.w.size()) }).w) who.w.push_back (x);
        }
        else
        {
            /* the two halves of "a and b" */
            int cut = l.at ({ "and", "und", "with", "mit", "," }); if (cut < 0) return nothing();
            who = tracksIn ({ l.part (0, cut) }); to = tracksIn ({ l.part (cut + 1, (int) l.w.size()) });
            auto first = [] (const Line& x) { return x.has ({ "kick", "kicks", "bassdrum", "bd" }) ? 2 : x.has ({ "vocals", "vocal", "vox", "voice", "gesang", "stimme", "singer", "saenger", "lead vox" }) ? 1 : 0; };
            if (first (who) > first (to)) std::swap (who, to);
            if (first (to) == 0) return who.w.empty() || to.w.empty() ? nothing() : no ("Which one goes first? For example: duck pad to lead");
        }
        if (who.w.empty() && ! current().empty() && key >= 0) who = {};
        else if (who.w.empty()) return nothing();
        if (to.w.empty()) return nothing();
        Line d; d.w = who.w; d.w.push_back ({ "to", "to" }); d.w.insert (d.w.end(), to.w.begin(), to.w.end());
        return duck (d, false);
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
        if (l.has ({ "duck", "ducks", "ducke", "ducken", "ducking", "sidechain", "sidechaine", "pump", "pumpe", "pumpen", "duckt", "wegducken" })) return l.w.size() == 1 && ! l.has ({ "duck", "ducke" }) ? nothing() : duck (l, l.has (off) || l.take ({ "hoer", "hoere", "quit" }));
        if (l.has ({ "unduck" })) { l.take ({ "unduck" }); return duck (l, true); }
        if (l.has ({ "fight", "fighting", "fights", "clash", "clashing", "clashes", "kaempfen", "streiten", "beissen", "stoeren" })
            || (l.has ({ "when", "whenever", "wenn", "sobald" }) && l.has ({ "dip", "dips", "wegtauchen", "abtauchen", "ausweichen", "way", "platz", "room", "space", "quieter", "leiser", "down", "runter", "weg" }))
            || (l.has ({ "room", "space", "platz" }) && l.has ({ "make", "mach", "mache", "give", "gib", "schaffe" }) && l.has ({ "for", "fuer" }))) if (auto a = giveWay (l); a.state != Answer::nothing) return a;
        if (l.take ({ "unmute", "entstumme", "entstummen", "unmuted" })) return simple (Verb::unmute, l, "Unmutes");
        if (l.has ({ "mute", "mutes", "stumm", "stummschalten", "mutet", "mute's", "kill" }))
        {
            const bool un = l.has (off);
            l.take (off); l.take ({ "mute", "mutes", "stumm", "stummschalten", "mutet", "kill", "mehr", "schalten" });
            return simple (un ? Verb::unmute : Verb::mute, l, un ? "Unmutes" : "Mutes");
        }
        if (l.has ({ "shut" }) && l.has ({ "up" })) { l.take ({ "shut", "up" }); return simple (Verb::mute, l, "Mutes"); }
        if (l.take ({ "unsolo" })) return unsolo (l);
        if (l.has ({ "solo", "solos" })) { const bool un = l.has (off); l.take (off); l.take ({ "solo", "solos", "alone" }); return un ? unsolo (l) : simple (Verb::solo, l, "Solos"); }
        if (l.has ({ "group", "gruppiere", "gruppieren", "gruppe", "zusammenfassen" }) || (l.has ({ "fasse" }) && l.has ({ "zusammen" }))) return group (l);
        {
            const bool hear = l.has ({ "hear", "hoer", "hoeren", "hoere", "hoert", "listen" }), cant = l.has ({ "can't", "cant", "cannot", "don't", "not", "nicht", "kaum", "barely", "hardly", "nix", "nichts" });
            if (hear && l.has ({ "don't", "dont", "nicht", "not" }) && l.has ({ "want", "wanna", "will", "moechte" })) { l.take ({ "hear", "hoer", "hoeren", "hoere", "listen", "not", "nicht", "don't", "dont", "right", "mehr" }); return simple (Verb::mute, l, "Mutes"); }
            if (hear && ! cant && l.has ({ "only", "just", "nur", "alone", "allein", "alleine" })) { l.take ({ "alone", "allein", "alleine", "hear", "hoer", "hoeren", "hoere", "listen" }); return simple (Verb::solo, l, "Solos"); }
            if ((hear && cant) || l.has ({ "buried", "untergeht", "verschwindet", "versinkt", "drowned", "drowning" }) || (l.has ({ "geht", "gehen" }) && l.has ({ "unter" })))      /* "I can't hear the vocals over the guitar": the vocals */
            {
                const int over = l.at ({ "over", "ueber", "because", "wegen", "through", "durch", "behind", "hinter", "under", "when", "wenn", "in", "im", "unter" });
                auto t = tracksIn ({ l.part (0, over > 0 ? over : (int) l.w.size()) }); if (t.w.empty()) t = tracksIn (l);
                if (! t.w.empty()) { for (auto* x : { "3", "db", "louder" }) t.w.push_back ({ x, x }); return volume (t); }
            }
        }
        if ((l.w.size() > 1 || ! l.has ({ "speed", "halftime", "doubletime" })) && (l.has ({ "tempo", "bpm", "halftime", "doubletime" }) || (l.w.size() <= 10 && l.has ({ "faster", "schneller", "slower", "langsamer", "speed" })))) return tempo (l);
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
        if (l.has ({ "reverb", "hall", "verb" }) || (l.w.size() > 1 && l.has ({ "dry", "trocken", "trockener", "knochentrocken" }))) return send (l, true);
        if (l.has ({ "delay", "echo" })) return send (l, false);
        if (l.has ({ "pan", "panne", "panorama" }) || (l.w.size() > 1 && l.has ({ "mittig", "zentriert" })) || (l.has ({ "left", "links", "right", "rechts", "mitte", "center", "centre" }) && l.has ({ "nach", "to", "in", "hard", "ganz", "all", "schiebe", "move", "push", "put", "setze", "stelle", "rueber", "over", "side", "seite" }))) return panning (l);
        if (l.w.size() > 2 && (l.has ({ "distant", "background", "hintergrund", "hinten", "church", "kirche", "cathedral", "halle", "room", "raum" }) || (l.has ({ "far", "weit", "weiter" }) && l.has ({ "away", "weg", "back" })))) if (auto a = send (l, true); a.state == Answer::ready || a.state == Answer::choose) return a;
        /* "zu viel Bass", "more vocals" */
        if (l.has ({ "loeschen", "entfernen", "nicht", "not" })) {}
        else if (l.takePair ({ "too", "zu" }, { "much", "viel" })) l.w.push_back ({ "leiser", "leiser" });
        else if (l.takePair ({ "too", "zu" }, { "little", "wenig" }) || (l.w.size() > 1 && l.take ({ "more", "mehr" }))) l.w.push_back ({ "lauter", "lauter" });
        else if (l.w.size() > 1 && l.take ({ "less", "weniger" })) l.w.push_back ({ "leiser", "leiser" });
        const bool lift = l.has ({ "turn", "dreh", "drehe", "bring" }) && l.has ({ "up", "down", "hoch", "runter", "rauf" });
        if (l.has ({ "louder", "lauter", "quieter", "softer", "leiser", "volume", "lautstaerke", "db", "dezibel", "fader", "pegel" }) || lift || (l.w.size() > 1 && l.has ({ "loud", "laut", "quiet", "leise" }))) { l.take ({ "dreh", "drehe", "bring" }); return volume (l); }
        if (l.has ({ "assist", "dumpf", "dumpfer", "dull", "muffled", "muddy", "mud", "matschig", "matscht", "harsh", "schrill", "scharf", "boomy", "wummert", "wummrig", "droehnt", "blechern", "tinny", "nasal", "boxy", "topfig", "piercing", "shrill", "stumpf", "zischt", "undeutlich", "verwaschen", "mumpfig" })) return assist (l);
        if ((l.has ({ "schmeiss", "schmeisse", "wirf", "throw", "kick" }) && l.has ({ "raus", "weg", "out", "away" }) && ! in (l.w[0].w, { "the" }) && l.w[0].w != "kick") || (l.has ({ "rid" }) && l.take ({ "get", "rid" }))) { l.take ({ "schmeiss", "schmeisse", "wirf", "throw", "out" }); return remove (l); }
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
            if (l.has ({ "mach", "mache" }) && ! l.w.empty() && in (l.w.back().w, { "aus", "weg" })) { l.w.pop_back(); return simple (Verb::mute, l, "Mutes"); }
            /* "mach den Bass fetter" means the bass that is there, not a new one */
            const bool there = l.has ({ "mach", "mache", "make" }) && l.has ({ "the", "my", "den", "die", "das", "dem", "meinen", "meine", "mein" }) && ! tracksIn (l).w.empty();
            if (part && ! there) return idea (l);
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
    Answer think (const Line& l)
    {
        rd.ignored.clear(); auto a = one (l);
        if (a.state != Answer::ready || rd.ignored.isEmpty()) return a;
        rd.ignored.removeDuplicates (true); const String what = "I don't know \"" + rd.ignored.joinIntoString ("\", \"") + "\"";
        if (rd.ignored.size() > 1 || a.actions[0].verb == Verb::remove) return no (what);      /* (half understood is not understood; nothing is deleted with a word left over) */
        a.text << "   (" << what << ")"; return a;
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
    return in (w.w, { "group", "gruppiere", "ungroup", "duck", "ducke", "sidechain", "pump", "mute", "unmute", "solo", "unsolo", "rename", "benenne", "nenne", "call", "tempo", "delete", "remove", "loesche", "entferne", "pan", "select", "waehle", "set", "setze", "stelle", "schalte", "mach", "mache", "make", "turn", "add", "put", "schiebe", "ziehe", "move", "push", "take", "nimm", "give", "gib", "raise", "lower", "senke", "drehe", "boost" });
}
/* a word that is a command by itself: "bass lauter und pad nach links" are two */
bool commands (const Words& w, size_t from, size_t to)
{
    for (size_t i = from; i < to && i < w.size(); ++i)
        if (startsCommand (w[i]) || in (w[i].w, { "louder", "lauter", "quieter", "softer", "leiser", "db", "%", "bpm", "stumm", "reverb", "hall", "delay", "echo", "left", "links", "right", "rechts", "mittig", "loud", "laut", "quiet", "leise", "dull", "dumpf", "muddy", "matschig", "harsh", "boomy", "faster", "schneller", "slower", "langsamer", "loeschen", "gruppieren", "umbenennen", "hear", "hoeren" })) return true;
    return false;
}
}

Answer understand (const String& text, const Song& song, const std::vector<std::vector<int>>& picks)
{
    if (text.length() > 200) return {};
    Line l; l.w = split (joined (text.trim()));
    for (auto& x : l.w)
    {
        if (x.w == "n" && &x != &l.w.front() && &x != &l.w.back()) x.w = "and";      /* "snare n hats" */
        x.w = joined (x.w).trimCharactersAtStart ("(").trimCharactersAtEnd (")'");
        for (auto* stem : { "loesch", "entfern", "nenn", "benenn", "gruppier", "schieb", "zieh", "schalt", "stell", "setz", "senk", "waehl", "dreh", "verdoppel", "halbier" }) if (x.w == stem) x.w << "e";      /* "lösch", "nenn" */
    }
    /* joined() works on lower case only: names keep their own way, so the two words are put together here */
    for (size_t i = 0; i + 1 < l.w.size(); ++i)
        for (auto [a, b, c] : { std::tuple { "bass", "drum", "bassdrum" }, { "hi", "hat", "hihat" }, { "hi", "hats", "hihats" }, { "side", "chain", "sidechain" }, { "half", "time", "halftime" }, { "double", "time", "doubletime" } })
            if (l.w[i].w == a && l.w[i + 1].w == b) { l.w[i].raw << " " << l.w[i + 1].raw; l.w[i].w = c; l.w.erase (l.w.begin() + (long) i + 1); break; }
    /* a name of several words is one: nothing in "Gitarre links" or "Solo Guitar 2" is a command. ("SYNTH 3 dB louder": the 3 is the loudness) */
    std::vector<String> known; for (auto& x : song.tracks) if (const auto n = joined (plain (x.name)).trim(); n.containsChar (' ')) known.push_back (n);
    std::sort (known.begin(), known.end(), [] (auto& a, auto& b) { return a.length() > b.length(); });
    for (auto& n : known)
    {
        const size_t len = (size_t) juce::StringArray::fromTokens (n, " ", {}).size();
        for (size_t i = 0; i + len <= l.w.size(); ++i)
        {
            String s, raw; for (size_t k = 0; k < len; ++k) { s << (k ? " " : "") << l.w[i + k].w; raw << (k ? " " : "") << l.w[i + k].raw; }
            if (s != n || (i + len < l.w.size() && isNumber (l.w[i + len - 1].w) && in (l.w[i + len].w, { "db", "%", "bpm" }))) continue;
            l.w[i] = { raw, n }; l.w.erase (l.w.begin() + (long) i + 1, l.w.begin() + (long) (i + len));
        }
    }
    /* "the singer" is the lead vocal, where there is one */
    if (std::any_of (song.tracks.begin(), song.tracks.end(), [] (auto& x) { return (x.kinds & kLead) != 0 && (x.kinds & kVocals) != 0; }))
        for (size_t i = 0; i < l.w.size(); ++i) if (in (l.w[i].w, { "singer", "saenger", "saengerin", "hauptgesang", "hauptstimme" })) { l.w[i].w = "lead"; l.w.insert (l.w.begin() + (long) i + 1, { "", "vocal" }); }
    /* "but not the kick" leaves it out, "but not too much" says nothing more */
    for (size_t i = 0; i + 1 < l.w.size(); ++i) if (in (l.w[i].w, { "but", "aber" }) && in (l.w[i + 1].w, { "not", "nicht" }))
    {
        bool empty = true; for (auto& x : l.part ((int) i + 2, (int) l.w.size())) empty = empty && (Reader::filler (x.w) || in (x.w, { "weg", "gone", "much", "stumm", "muted", "mute", "off" }));
        if (empty) l.w.resize (i); else { l.w[i].w = "except"; l.w.erase (l.w.begin() + (long) i + 1); }
        break;
    }
    if (l.w.empty()) return {};

    /* "mute the drums and solo the bass": two commands, one after the other */
    std::vector<Line> parts (1); bool soft = false;
    for (size_t i = 0; i < l.w.size(); ++i)
    {
        const bool joint = in (l.w[i].w, { ",", "and", "und", "then", "dann" });
        size_t next = i + 1; while (next < l.w.size() && in (l.w[next].w, { ",", "and", "und", "then", "dann" })) ++next;
        size_t stop = next; while (stop < l.w.size() && ! in (l.w[stop].w, { ",", "and", "und", "then", "dann" })) ++stop;
        const bool naming = parts.back().has ({ "rename", "benenne", "umbenennen", "nenne", "call" }) && ! (next + 1 < l.w.size() && startsCommand (l.w[next]) && Reader::pronoun (l.w[next + 1].w));      /* a new name may be any word */
        const bool verb = next < l.w.size() && (startsCommand (l.w[next]) || (next > i + 1 && commands (l.w, next, stop)));
        if (joint && ! naming && next < l.w.size() && ! parts.back().w.empty() && (verb || (commands (parts.back().w, 0, 99) && commands (l.w, next, stop)))) { soft = soft || ! verb; parts.emplace_back(); i = next - 1; continue; }
        parts.back().w.push_back (l.w[i]);
    }
    auto whole = [&] { Thinker t (song, picks); auto a = t.think (l); for (auto& c : a.choices) if (auto b = understand (text, song, c.picks); b.state == Answer::ready) c.actions = b.actions; return a; };
    if (parts.size() == 1) return whole();
    Answer all; all.state = Answer::ready;
    Song now = song; Thinker t (now, picks);      /* now: knows what the command before was about ("... and pan it left") */
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& p = parts[i]; auto a = t.think (p);
        if (a.state == Answer::nothing && i + 1 < parts.size()) if (auto b = t.think (parts[i + 1]); b.state == Answer::ready && ! b.actions.back().tracks.empty()) { now.last = b.actions.back().tracks; a = t.think (p); }      /* "reverb and delay on the snare" */
        if (a.state == Answer::nothing) { if (auto w = whole(); w.state != Answer::nothing && w.state != Answer::problem) return w; return Thinker::no ("I don't get this part: " + p.raw (0)); }
        if (a.state != Answer::ready) { if (a.state == Answer::problem && soft) if (auto w = whole(); w.state == Answer::ready) return w; for (auto& c : a.choices) if (auto b = understand (text, song, c.picks); b.state == Answer::ready) c.actions = b.actions; return a; }
        all.text << (all.text.isEmpty() ? "" : ", then ") << (all.text.isEmpty() ? a.text : a.text.substring (0, 1).toLowerCase() + a.text.substring (1));
        for (auto& x : a.actions) { all.actions.push_back (x); if (! x.tracks.empty()) now.last = x.tracks; }
    }
    return all;
}
}

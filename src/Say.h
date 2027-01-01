/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SAY IT: a sentence in Ctrl+K becomes something D4WN does ("duck bass to kick", "drums gruppieren", "tempo 128").
 * This file only understands: words in, a plan and its preview out. No sound, no window, no network - so it can be tested
 * with a long list of sentences (tests/say_test.cpp). SayDo.cpp looks at the song and carries the plan out.
 * The rule: never guess. Two tracks could be meant -> it asks. A word it doesn't know -> it says so. */
#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <vector>

namespace say
{
using juce::String;

enum Kind : unsigned { kDrums = 1, kKick = 2, kSnare = 4, kHats = 8, kPerc = 16, kBass = 32, kLead = 64, kVocals = 128, kGuitar = 256, kSynth = 512, kPad = 1024,
                       kKeys = 2048, kStrings = 4096, kBrass = 8192, kArp = 16384, kChoir = 32768 };

struct Track
{
    String name, instrument;              /* "F1VE": also a way to say which one */
    unsigned kinds = 0;                   /* what it is; kindsOf (name) fills it, the song adds what it knows */
    bool plays = false;                   /* an instrument (not audio) */
    bool rack = false;                    /* a drum machine: kick, snare ... are inside it */
    bool fx = false;                      /* FX REVERB / FX DELAY */
    int group = -1;                       /* index into Song::groups */
    float db = 0, reverb = 0, delay = 0;  /* fader, sends 0..1 */
};
struct Song
{
    std::vector<Track> tracks;            /* in the order they are shown */
    std::vector<String> groups;
    juce::StringArray effects;            /* installed, by name */
    double bpm = 120;
    int selected = -1;
    std::vector<int> last;                /* the tracks of the command before in the same sentence: what "it" means. Empty: the selected one */
    std::function<String (const String&)> genreOf;      /* the music IDEA hears in these words */
};

enum class Verb { group, ungroup, duck, unduck, mute, unmute, solo, unsolo, rename, tempo, reverb, delay, effect, volume, pan, select, remove, newAudio, newSynth, idea, assist };
enum DuckTo { toTempo, toKick, toBeat, toTrack };
struct Action
{
    Verb verb {};
    std::vector<int> tracks;
    int duckTo = toKick, source = -1;
    double value = 0;                     /* BPM, dB (the new fader), pan -1..1, send 0..1 */
    String text;                          /* a new name, an effect, the words for IDEA */
};
struct Choice { String label; std::vector<Action> actions; std::vector<std::vector<int>> picks; };      /* no actions: one more question follows */
struct Answer
{
    enum State { nothing, ready, choose, problem } state = nothing;
    String text;                          /* ready: what will happen. choose: the question. problem: why not */
    std::vector<Action> actions;
    std::vector<Choice> choices;
};

/* ------------------------------------------------------------------------------------------- words --- */
inline String plain (const String& s)     /* lower case, ae oe ue ss */
{
    String o;
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = juce::CharacterFunctions::toLowerCase (p.getAndAdvance());
        if (c == 0xe4) o << "ae"; else if (c == 0xf6) o << "oe"; else if (c == 0xfc) o << "ue"; else if (c == 0xdf) o << "ss";
        else o << String::charToString (c);
    }
    return o;
}
struct Word { String raw, w; };
using Words = std::vector<Word>;

inline bool isNumber (const String& w) { return w.isNotEmpty() && w.containsAnyOf ("0123456789") && w.containsOnly ("0123456789.,+-"); }
inline double number (const String& w) { return w.replaceCharacter (',', '.').trimCharactersAtStart ("+").getDoubleValue(); }

inline Words split (const String& text)
{
    Words out; String cur;
    auto push = [&] {
        while (cur.isNotEmpty() && (cur.endsWithChar ('.') || cur.endsWithChar ('!') || cur.endsWithChar ('?') || cur.endsWithChar (':') || cur.endsWithChar (';'))) cur = cur.dropLastCharacters (1);
        cur = cur.unquoted();
        if (cur.isEmpty()) return;
        /* 128bpm, -3dB, 40% */
        const String p = plain (cur); int n = 0; while (n < p.length() && juce::String ("0123456789.,+-").containsChar (p[n])) ++n;
        const String tail = p.substring (n);
        if (n > 0 && isNumber (p.substring (0, n)) && (tail == "bpm" || tail == "db" || tail == "%")) { out.push_back ({ cur.substring (0, n), p.substring (0, n) }); out.push_back ({ cur.substring (n), tail }); }
        else out.push_back ({ cur, p });
        cur.clear();
    };
    const auto* data = &text;
    for (int i = 0; i < data->length(); ++i)
    {
        const auto c = (*data)[i];
        const bool digitComma = c == ',' && i > 0 && juce::CharacterFunctions::isDigit ((*data)[i - 1]) && juce::CharacterFunctions::isDigit ((*data)[i + 1]);
        if (juce::CharacterFunctions::isWhitespace (c)) push();
        else if ((c == ',' && ! digitComma) || (c == '&' && cur.isEmpty()) || (c == '+' && cur.isEmpty() && ! juce::CharacterFunctions::isDigit ((*data)[i + 1]))) { push(); out.push_back ({ ",", "," }); }
        else cur << String::charToString (c);
    }
    push();
    return out;
}
inline bool in (const String& w, std::initializer_list<const char*> l) { for (auto* x : l) if (w == x) return true; return false; }

struct KindWord { const char* w; unsigned kind; bool many; };     /* many: all of them are meant, no question */
inline const std::vector<KindWord>& kindWords()
{
    static const std::vector<KindWord> k {
        { "drums", kDrums, true }, { "drum", kDrums, true }, { "drumkit", kDrums, true }, { "schlagzeug", kDrums, true }, { "trommeln", kDrums, true }, { "beat", kDrums, true }, { "beats", kDrums, true },
        { "kick", kKick, false }, { "kicks", kKick, true }, { "bassdrum", kKick, false }, { "bd", kKick, false },
        { "snare", kSnare, false }, { "snares", kSnare, true }, { "clap", kSnare, false }, { "claps", kSnare, true },
        { "hat", kHats, false }, { "hats", kHats, true }, { "hihat", kHats, false }, { "hihats", kHats, true }, { "hh", kHats, false }, { "cymbals", kHats, true }, { "becken", kHats, true },
        { "perc", kPerc, true }, { "percs", kPerc, true }, { "percussion", kPerc, true }, { "tom", kPerc, false }, { "toms", kPerc, true }, { "shaker", kPerc, false },
        { "bass", kBass, false }, { "basses", kBass, true }, { "baesse", kBass, true }, { "bassline", kBass, false }, { "basslinie", kBass, false }, { "sub", kBass, false },
        { "lead", kLead, false }, { "leads", kLead, true }, { "melody", kLead, false }, { "melodie", kLead, false }, { "melodien", kLead, true },
        { "vocals", kVocals, true }, { "vocal", kVocals, false }, { "vox", kVocals, true }, { "voice", kVocals, false }, { "voices", kVocals, true }, { "singers", kVocals, true }, { "singer", kVocals, false }, { "saenger", kVocals, false }, { "saengerin", kVocals, false }, { "gesang", kVocals, true }, { "stimme", kVocals, false }, { "stimmen", kVocals, true },
        { "guitar", kGuitar, false }, { "guitars", kGuitar, true }, { "gitarre", kGuitar, false }, { "gitarren", kGuitar, true },
        { "synth", kSynth, false }, { "synths", kSynth, true }, { "synthesizer", kSynth, false }, { "synthies", kSynth, true },
        { "pad", kPad, false }, { "pads", kPad, true }, { "flaeche", kPad, false }, { "flaechen", kPad, true },
        { "keys", kKeys, true }, { "piano", kKeys, false }, { "klavier", kKeys, false }, { "chords", kKeys, true }, { "akkorde", kKeys, true }, { "organ", kKeys, false }, { "orgel", kKeys, false },
        { "strings", kStrings, true }, { "violin", kStrings, false }, { "geige", kStrings, false }, { "trumpet", kBrass, false }, { "trompete", kBrass, false }, { "streicher", kStrings, true }, { "brass", kBrass, true }, { "blaeser", kBrass, true }, { "arp", kArp, false }, { "arps", kArp, true }, { "choir", kChoir, false }, { "chor", kChoir, false } };
    return k;
}

/* one word for what is written as two */
inline String joined (String n) { return n.replace ("bass drum", "bassdrum").replace ("hi hat", "hihat").replace ("hi-hat", "hihat").replace ("side chain", "sidechain").replace ("side-chain", "sidechain"); }

inline unsigned kindsOf (const String& name)
{
    const String n = joined (plain (name)); unsigned k = 0;
    auto has = [&n] (std::initializer_list<const char*> l) { for (auto* x : l) if (n.contains (x)) return true; return false; };
    juce::StringArray w; w.addTokens (n, " _-.()0123456789", {});
    auto word = [&w] (std::initializer_list<const char*> l) { for (auto* x : l) if (w.contains (x)) return true; return false; };
    if (has ({ "kick", "bassdrum" }) || word ({ "bd" })) k |= kKick;
    if (has ({ "snare", "clap", "rimshot" }) || word ({ "sd", "rim" })) k |= kSnare;
    if (has ({ "hihat", "cymbal", "becken" }) || word ({ "hat", "hats", "hh", "ride", "crash" })) k |= kHats;
    if (has ({ "perc", "shaker", "conga", "bongo", "tambour" }) || word ({ "tom", "toms" })) k |= kPerc;
    if (k != 0 || has ({ "drum", "schlagzeug", "trommel" }) || word ({ "beat", "beats", "kit" })) k |= kDrums;
    const bool drums = k != 0;
    if (! drums && (has ({ "bass" }) || word ({ "sub" }))) k |= kBass;
    if (has ({ "vocal", "gesang", "stimme" }) || word ({ "voc", "vocs", "vox", "voice", "voices", "singer", "rap", "adlib", "adlibs" })) k |= kVocals;
    if (word ({ "lead", "leads", "melody", "melodie" })) k |= kLead;
    if (has ({ "guitar", "gitarre" }) || word ({ "git", "gtr" })) k |= kGuitar;
    if (has ({ "synth" })) k |= kSynth;
    if (word ({ "pad", "pads", "flaeche", "flaechen" })) k |= kPad;
    if (has ({ "piano", "klavier", "rhodes", "orgel", "akkord" }) || word ({ "keys", "chord", "chords", "organ" })) k |= kKeys;
    if (word ({ "strings", "streicher", "violin", "cello" })) k |= kStrings;
    if (has ({ "brass", "blaeser", "trumpet", "trompete" })) k |= kBrass;
    if (word ({ "arp", "arps" })) k |= kArp;
    if (word ({ "choir", "chor" })) k |= kChoir;
    return k;
}

/* ------------------------------------------------------------------------------------------- which tracks --- */
class Reader
{
public:
    Reader (const Song& so, const std::vector<std::vector<int>>& p) : song (so), picks (p) {}

    struct Found
    {
        std::vector<int> tracks; String unknown, question; std::vector<std::vector<int>> options; bool nobody = true;     /* nobody: no track was named at all */
        String note; int groupNamed = -1;
        bool ok() const { return unknown.isEmpty() && options.empty() && note.isEmpty(); }
    };

    Found find (Words w, bool lastIsOpen = false)
    {
        Found f;
        for (size_t i = 0; i < w.size(); ++i)      /* everything except ... */
            if (in (w[i].w, { "except", "but", "ausser", "without", "ohne", "bis" }))
            {
                Words rest (w.begin() + (long) i + 1, w.end()); w.resize (i);
                auto minus = find (rest, lastIsOpen);
                if (! minus.ok() || minus.nobody) { if (minus.nobody && minus.ok()) minus.note = "Except which track?"; return minus; }
                f = find (w);
                if (! f.ok()) return f;
                std::vector<int> left; for (int t : f.tracks) if (! has (minus.tracks, t)) left.push_back (t);
                f.tracks = left;
                return f;
            }
        struct Item { std::vector<int> t; bool many; String said; bool own; };
        juce::StringArray passed; std::vector<Item> items; bool glued = false;      /* glued: the word before belongs to this one ("lead vocals") */
        for (size_t i = 0; i < w.size();)
        {
            if (w[i].w == "," || in (w[i].w, { "and", "und", "plus", "sowie" })) { glued = false; ++i; continue; }
            /* a whole name, the longest first */
            bool hit = false;
            for (size_t len = juce::jmin ((size_t) 6, w.size() - i); len >= 1 && ! hit; --len)
            {
                String s; for (size_t k = 0; k < len; ++k) s << (k ? " " : "") << w[i + k].w;
                if (len == 1 && (filler (s) || (! song.last.empty() && pronoun (s)))) break;
                std::vector<int> t; for (int k = 0; k < count(); ++k) if (joined (plain (at (k).name)).trim() == joined (s)) t.push_back (k);
                const bool byName = ! t.empty();
                if (t.empty()) for (int k = 0; k < count(); ++k) if (at (k).instrument.isNotEmpty() && plain (at (k).instrument) == s) t.push_back (k);
                int g = -1; if (t.empty()) for (int k = 0; k < (int) song.groups.size(); ++k) if (plain (song.groups[(size_t) k]) == s) g = k;
                if (g >= 0) { for (int k = 0; k < count(); ++k) if (at (k).group == g) t.push_back (k); f.groupNamed = g; }
                if (t.empty()) continue;
                /* "bass" is the name of one track, and there is another bass as well: that is a question, not an answer */
                if (byName && len == 1) if (auto* kw = kindWord (s, false); kw != nullptr) { auto more = ofKind (*kw); if (kw->many && more.size() > t.size()) t = more; else if (! kw->many) for (int m : more) if (! has (t, m) && plain (at (m).name).startsWith (s)) t.push_back (m); }
                if (byName && len == 1 && glued && ! items.empty() && ! items.back().own && kindWord (s, false) != nullptr)      /* "the synth lead", "vocals (lead)": what is both */
                {
                    std::vector<int> both; for (int k : items.back().t) if (has (t, k)) both.push_back (k);
                    if (! both.empty()) { items.back().t = both; items.back().said << " " << s; ++i; hit = true; break; }
                }
                items.push_back ({ t, g >= 0 || (len == 1 && kindWord (s, false) != nullptr && kindWord (s, false)->many), s, ! (len == 1 && g < 0 && kindWord (s, false) != nullptr) }); i += len; hit = true; glued = ! items.back().own;
                if (g >= 0 && i < w.size() && in (w[i].w, { "group", "gruppe" })) ++i;
            }
            if (hit) continue;
            const String s = w[i].w;
            if (pronoun (s) && i > 0 && in (w[i - 1].w, { "in", "on" })) { ++i; continue; }      /* "everything with a voice in it" */
            if (! song.last.empty() && pronoun (s)) { items.push_back ({ song.last, true, s, true }); ++i; glued = false; continue; }
            if (in (s, { "track", "tracks", "spur", "spuren", "channel", "channels", "kanal", "kanaele", "nr", "number", "nummer" }))
            {
                if (i + 1 < w.size() && isNumber (w[i + 1].w))
                {
                    ++i; bool any = false;
                    for (; i < w.size() && (isNumber (w[i].w) || ((w[i].w == "," || in (w[i].w, { "and", "und" })) && i + 1 < w.size() && isNumber (w[i + 1].w))); ++i)
                        if (isNumber (w[i].w))
                        {
                            const int n = (int) number (w[i].w); int seen = 0, t = -1;
                            for (int k = 0; k < count(); ++k) if (! at (k).fx && ++seen == n) t = k;
                            if (t < 0) { f.note = "There is no track " + String (n) + ", the song has " + String (seen); return f; }
                            items.push_back ({ { t }, true, s, true }); any = true;
                        }
                    if (any) { glued = false; continue; }
                }
                ++i; continue;
            }
            if (in (s, { "both", "beide", "beiden" })) { everyone = true; ++i; continue; }
            if (in (s, { "all", "everything", "alle", "alles", "every" }))
            {
                /* "all synths", "alle spuren", "everything" */
                const bool with = i + 1 < w.size() && (in (w[i + 1].w, { "with", "mit" }) || (in (w[i + 1].w, { "on", "auf" }) && i + 2 < w.size() && ! isNumber (w[i + 2].w)));      /* "everything with a voice", "everything on the bass" */
                const bool more = with || (i + 1 < w.size() && ! filler (w[i + 1].w) && ! in (w[i + 1].w, { ",", "tracks", "spuren", "channels", "track", "kanaele" }) && s != "everything" && s != "alles");
                if (! more) { std::vector<int> t; for (int k = 0; k < count(); ++k) if (! at (k).fx) t.push_back (k); items.push_back ({ t, true, s, true }); glued = false; }
                everyone = more; ++i; continue;
            }
            if (in (s, { "this", "selected", "it", "diese", "diesen", "dieser", "ausgewaehlte", "ausgewaehlten", "gewaehlte", "aktuelle", "current", "es", "ihn", "those", "these" }))
            {
                if (song.selected < 0) { f.note = "No track is selected"; return f; }
                items.push_back ({ { song.selected }, true, s, true }); ++i; glued = false;
                while (i < w.size() && in (w[i].w, { "one", "track", "spur", "channel", "kanal" })) ++i;
                continue;
            }
            if (filler (s)) { ++i; continue; }
            if (auto* kw = kindWord (s, lastIsOpen && i + 1 == w.size()))
            {
                auto t = ofKind (*kw);
                if (! kw->many) for (int k = 0; k < count(); ++k) if (! has (t, k) && ! at (k).fx && nameHas (k, s)) t.push_back (k);
                std::sort (t.begin(), t.end());
                if (t.empty())
                {
                    if (glued && ! items.empty() && (kw->kind & (kDrums | kSynth)) != 0) { ++i; continue; }       /* "kick drum", "bass synth" */
                    if ((kw->kind & (kKick | kSnare | kHats | kPerc)) != 0) for (int k = 0; k < count(); ++k) if (at (k).rack)
                    { f.note = kw->kind == kKick ? "The kick is a pad inside " + at (k).name + ", not a track of its own" : "The " + String (kw->w) + " sound is a pad inside " + at (k).name + ", not a track of its own"; insideRack = kw->kind; return f; }
                    f.unknown = w[i].raw; missing = true; return f;
                }
                if (glued && ! items.empty() && ! items.back().own)      /* "lead vocals": what is both */
                {
                    std::vector<int> both; for (int k : items.back().t) if (has (t, k)) both.push_back (k);
                    if (! both.empty()) { items.back().t = both; items.back().many = kw->many || everyone; items.back().said << " " << s; ++i; continue; }
                }
                items.push_back ({ t, kw->many || everyone, s, false }); everyone = false; glued = true; ++i; continue;
            }
            /* a part of a name */
            std::vector<int> t; for (int k = 0; k < count(); ++k) if (nameHas (k, s)) t.push_back (k);
            if (! t.empty())
            {
                if (glued && ! items.empty()) { std::vector<int> both; for (int k : items.back().t) if (has (t, k)) both.push_back (k); if (! both.empty()) { items.back().t = both; items.back().said << " " << s; ++i; continue; } }
                items.push_back ({ t, everyone, s, false }); everyone = false; glued = true; ++i; continue;
            }
            /* one letter wrong: ask, don't guess */
            for (int k = 0; k < count(); ++k) if (! at (k).fx && s.length() >= 4 && near (plain (at (k).name), s)) t.push_back (k);
            if (t.empty() && s.length() >= 4) for (auto& kw : kindWords()) if (near (kw.w, s)) for (int k : ofKind (kw)) if (! has (t, k)) t.push_back (k);
            if (! t.empty())
            {
                if (nextPick < picks.size()) { items.push_back ({ picks[nextPick++], true, s, true }); ++i; glued = false; continue; }
                f.question = "Did you mean"; for (int k : t) f.options.push_back ({ k }); return f;
            }
            /* "solo grad kick und bass": a word in passing. "mute the cello", "kick and cello": that was meant as a track */
            const bool meant = (i > 0 && in (w[i - 1].w, { ",", "and", "und", "the", "my", "a", "an", "der", "die", "das", "den", "dem", "mein", "meine", "meinen" })) || (i + 1 < w.size() && in (w[i + 1].w, { ",", "and", "und" })) || w.size() == 1;
            if (strict || meant) { f.unknown = w[i].raw; return f; }
            passed.add (w[i].raw); ++i;
        }
        if (items.empty() && ! passed.isEmpty()) { f.unknown = passed[0]; return f; }
        ignored.addArray (passed);
        for (auto& it : items)
        {
            if (it.t.size() > 1 && ! it.many)
            {
                if (nextPick < picks.size()) it.t = picks[nextPick++];
                else { f.question = "Which one is \"" + it.said + "\"?"; for (int k : it.t) f.options.push_back ({ k }); f.options.push_back (it.t); return f; }
            }
            for (int k : it.t) if (! has (f.tracks, k)) f.tracks.push_back (k);
        }
        f.nobody = items.empty();
        std::sort (f.tracks.begin(), f.tracks.end());
        return f;
    }

    static bool filler (const String& s)
    {
        return in (s, { "the", "a", "an", "my", "please", "bitte", "der", "die", "das", "den", "dem", "des", "ein", "eine", "einen", "einer", "einem", "mein", "meine", "meinen", "meiner", "meinem", "mal", "doch", "jetzt", "now", "just",
                        "of", "on", "to", "for", "in", "from", "at", "by", "with", "auf", "von", "vom", "zu", "zum", "zur", "im", "ins", "am", "an", "fuer", "mit", "bei", "beim", "aus", "is", "sound", "s", "so", "bit", "bisschen", "etwas", "little", "some", "them", "me", "mir", "track's", "wieder", "again", "nur", "only", "um", "up", "down", "mach", "mache", "machen", "make", "set", "setze", "stelle", "stell", "turn", "schalte", "schalten", "put", "add", "give", "gib", "let", "lass",
                        /* how people talk around a command */
                        "i", "ich", "you", "du", "we", "wir", "man", "can", "could", "kannst", "koennen", "would", "want", "wanna", "will", "moechte", "need", "brauche", "should", "soll", "sollen", "sollte", "has", "have", "hat", "are", "ist", "sind", "be", "sein", "klingt", "klingen", "sounds",
                        "also", "auch", "too", "noch", "very", "sehr", "really", "richtig", "total", "ganz", "way", "right", "kurz", "quick", "gerade", "komplett", "completely", "slightly", "leicht", "lot", "lots", "viel", "there", "da", "hier", "here", "over", "off",
                        "take", "nimm", "nehme", "move", "push", "pull", "bring", "schiebe", "ziehe", "drauf", "drueber", "dran", "rein", "raus", "away", "ab", "nerven", "nervt", "annoying", "sitzen", "side", "seite", "gar", "moment", "while", "weile",
                        "pls", "plz", "like", "about", "etwa", "ungefaehr", "ca", "grad", "halt", "eben", "einfach", "mal", "mega", "super", "bro", "aufs", "onto", "dont", "don't", "lets", "let's", "mich", "entirely", "totally" });
    }
    static bool pronoun (const String& s) { return in (s, { "it", "them", "those", "these", "they", "both", "es", "sie", "ihn", "ihm", "ihr", "ihnen", "beide", "beiden", "diese" }); }
    static bool has (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); }
    bool allAsked() const { return nextPick >= picks.size(); }
    bool missing = false; unsigned insideRack = 0;
    bool strict = false; juce::StringArray ignored;      /* words that are no track and stand where none would: left out, and the preview says so */
    size_t nextPick = 0;

private:
    const Song& song; const std::vector<std::vector<int>>& picks; bool everyone = false;
    int count() const { return (int) song.tracks.size(); }
    const Track& at (int i) const { return song.tracks[(size_t) i]; }
    bool nameHas (int k, const String& s) const
    {
        if (at (k).fx) return false;
        juce::StringArray w; w.addTokens (joined (plain (at (k).name)), " _-.()", {});
        if (w.contains (s)) return true;
        if (s.length() >= 3 && ! isNumber (s)) for (auto& x : w) if (x.startsWith (s)) return true;
        return false;
    }
    std::vector<int> ofKind (const KindWord& kw) const
    {
        std::vector<int> t;
        for (int k = 0; k < count(); ++k) if (! at (k).fx && (at (k).kinds & kw.kind) != 0) t.push_back (k);
        if (kw.kind == kSynth && (kw.many || t.empty()))      /* "synths": whatever is played and is neither drums nor bass */
            for (int k = 0; k < count(); ++k) if (! at (k).fx && ! has (t, k) && at (k).plays && (at (k).kinds & (kDrums | kBass)) == 0) t.push_back (k);
        std::sort (t.begin(), t.end());
        return t;
    }
    static const KindWord* kindWord (const String& s, bool open)
    {
        for (auto& k : kindWords()) if (s == k.w) return &k;
        if (open && s.length() >= 3) for (auto& k : kindWords()) if (String (k.w).startsWith (s)) return &k;      /* still typing */
        return nullptr;
    }
    static bool near (const String& a, const String& b)
    {
        if (std::abs (a.length() - b.length()) > 1) return false;
        const int n = a.length(), m = b.length(); std::vector<int> p ((size_t) m + 1), q ((size_t) m + 1), pp;
        for (int j = 0; j <= m; ++j) p[(size_t) j] = j;
        for (int i = 1; i <= n; ++i)
        {
            q[0] = i;
            for (int j = 1; j <= m; ++j)
            {
                q[(size_t) j] = juce::jmin (p[(size_t) j] + 1, q[(size_t) j - 1] + 1, p[(size_t) j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1));
                if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) q[(size_t) j] = juce::jmin (q[(size_t) j], pp[(size_t) j - 2] + 1);
            }
            pp = p; p = q;
        }
        return p[(size_t) m] == 1;
    }
};

Answer understand (const String& text, const Song& song, const std::vector<std::vector<int>>& picks = {});
}

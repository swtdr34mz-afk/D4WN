/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* IDEA: pick a genre and what you want - chords, pad, bass, lead, hook, counter-melody, arp, drums, percussion, a fill,
   a riser - plus a section (intro, build-up, drop, break, outro), a mood, the energy, the length, the key and the tempo,
   and get editable parts to start from, offline and free.
   Every genre has its own rules (tempo, where kick and snare sit, hats, the bass line, how the chords are played, the
   melody's rhythm, a K1T kit and a 4AM sound). Bass, chords and melodies follow the song's chord lane; without one they
   take a progression of the mood in the chosen key. Every MAKE IT is a new variation. */
#include "Session.h"

namespace
{
enum Bass { bOffbeat, bRoll16, bEights, bLong, bHipHop, b808, bWobble, bLog, bUkg, bSub, bSparse, bSync };
enum Chords { cPad, cStabsOff, cStabDub, cPluck8, cPianoSync, cGlitch };
enum Mood { mAuto, mDark, mEuphoric, mMelancholic, mDreamy, mAggressive };
enum Section { sIntro, sVerse, sPre, sChorus, sBridge, sMain, sBuild, sDrop, sBreak, sOutro, sCount };

/* drum rows, 16 steps a bar: X accent, x hit, o softer, g ghost, ? now and then (more with more energy), . rest
   lanes of the K1T rack: 0 kick, 1 snare, 2 clap, 3 closed hat, 4 open hat, 5 tom / conga, 6 perc / rim / cowbell */
struct Genre
{
    const char* name; const char* keys; int bpmLo, bpmHi;
    const char* lane[7];
    Bass bass; Chords chords; double leadStep; float leadDensity;
    int kitStyle;        /* Session::applyKitStyle, -1 = the kit as it is */
    Mood mood;           /* what AUTO means for this genre */
    bool sevenths, lazy; /* jazzy chords / a little behind the beat */
    const char* leadSound;
    const char* why;
};

const Genre genres[] = {
    { "Synthwave", "synthwave synth wave retrowave 80s outrun", 85, 118,
      { "x.......x.?.....", "....X.......X...", "................", "x.o.x.o.x.o.x.o.", "................", "..............?.", "................" },
      bEights, cPad, 0.5, 0.6f, -1, mMelancholic, false, false, "SIGNATURE POLY", "big snare on 2 and 4, straight 8th hats, driving 8th bass, wide pads" },
    { "House", "house edm electro bigroom dance", 120, 128,
      { "x...x...x...x...", "................", "....x.......x...", "?.?.?.?.?.?.?.?.", "..o...o...o...o.", "...........?....", ".?....?.......?." },
      bOffbeat, cStabsOff, 0.5, 0.5f, 0, mEuphoric, false, false, "SIGNATURE POLY", "four on the floor, clap on 2 and 4, open hats on the off-beat, bass between the kicks" },
    { "Deep House", "deep deephouse", 118, 124,
      { "x...x...x...x...", "................", "....o.......o...", "g.?.g.?.g.?.g.?.", "..o...o...o...o.", "................", "...?......?....." },
      bOffbeat, cPianoSync, 0.5, 0.4f, 0, mDreamy, true, false, "SIGNATURE POLY", "soft four on the floor, warm 7th chords played off the beat, a round bass" },
    { "Techno", "techno industrial rave", 126, 140,
      { "X...X...X...X...", "................", "....?.......?...", "xoxoxoxoxoxoxoxo", "..o...o...o...o.", "......?.......?.", "..?.....?.....?." },
      bRoll16, cStabDub, 0.25, 0.4f, 1, mDark, false, false, "SIGNATURE POLY", "driving four on the floor, 16th hats, a rolling bass that leaves the kick alone, one dub stab" },
    { "Minimal", "minimal microhouse", 124, 130,
      { "x...x...x...x...", "................", "....?.......o...", "g.?.g.?.g.?.g.?.", "......o.......o.", "...g......?..g..", ".?...?.g...?...." },
      bSparse, cStabDub, 0.25, 0.25f, 1, mDark, false, false, "SIGNATURE POLY", "less is more: a tight kick, clicks and ghost notes, a bass of a few short notes" },
    { "Trance", "trance psy uplifting", 136, 142,
      { "X...X...X...X...", "................", "....x.......x...", "?.?.?.?.?.?.?.?.", "..x...x...x...x.", "................", "..............?." },
      bRoll16, cPluck8, 0.25, 0.7f, 3, mEuphoric, false, false, "SIGNATURE SUPERSAW", "four on the floor, off-beat open hats, a rolling bass, plucked chords in 8ths, a supersaw lead" },
    { "Drum & Bass", "dnb drum&bass d&b jungle neuro liquid", 170, 176,
      { "x......?..x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "..............?.", ".........?......", "..g....g...g...." },
      bLong, cPad, 0.25, 0.45f, 2, mDark, false, false, "SIGNATURE POLY", "two-step: kick on 1 and the and of 3, snare on 2 and 4, long bass notes, the drums carry the speed" },
    { "Dubstep", "dubstep riddim brostep", 138, 150,
      { "x.........?.....", "........X.......", "........x.......", "x.o.x.o.x.o.x.o.", "......?.........", "...........?....", "................" },
      bWobble, cPad, 0.5, 0.4f, 2, mAggressive, false, false, "SIGNATURE SUPERSAW", "half-time: kick on 1, a huge snare on 3, a wobbling bass in triplets" },
    { "Trap", "trap drill", 130, 150,
      { "x..x......x...?.", "........X.......", "........x.......", "xoxox?xoxoxxxx?x", "................", "................", "...............?" },
      b808, cPad, 0.5, 0.45f, 2, mDark, false, false, "SIGNATURE POLY", "half-time snare on 3, rolling hats, a long 808 that falls" },
    { "Hip-Hop", "hiphop hip-hop boom bap rap", 80, 95,
      { "x......x..?x....", "....X.......X...", "................", "x.o.x.o.x.o.x.o.", "..............?.", "................", "...........g...." },
      bHipHop, cPad, 0.5, 0.45f, -1, mMelancholic, true, true, "SIGNATURE POLY", "a lazy kick, snare on 2 and 4, swung hats, a bass with a pickup, 7th chords" },
    { "Lo-Fi", "lofi lo-fi chillhop", 70, 90,
      { "x......?..x.....", "....x.......x...", "................", "o.g.o.g.o.g.o.g.", "................", "................", "..........?....." },
      bHipHop, cPad, 0.5, 0.35f, -1, mDreamy, true, true, "SIGNATURE PAD", "soft drums a little behind the beat, jazzy 7th chords, a calm melody" },
    { "Glitch-Pop", "glitchpop glitch-pop glitch", 110, 130,
      { "x.....x...x.....", "....X.......X...", "....x.......x...", "x.?xx.?.x.?xx.?x", "......?.........", "..?.......?.....", ".?.g...?.g..?..." },
      bSync, cGlitch, 0.25, 0.5f, 2, mEuphoric, false, false, "SIGNATURE GLITCHPOP", "pop drums with stuttering hats, chopped chords, a bouncy bass, a bright glitchy lead" },
    { "Hyperpop", "hyperpop hyper-pop", 140, 170,
      { "x..x..x...x..x..", "....X.......X...", "....x.......x...", "xoxoxoxoxoxoxoxo", "................", "..............??", "................" },
      b808, cPluck8, 0.25, 0.6f, 3, mEuphoric, false, false, "SIGNATURE SUPERSAW", "fast and loud: busy kicks, 16th hats, a distorted 808, a supersaw hook" },
    { "Afro House", "afro afrohouse", 120, 124,
      { "x...x...x...x...", "................", "....?.......x...", "?.x.?.x.?.x.?.x.", "......o.........", "..x..x....x..x..", ".?..?..?.?..?..." },
      bOffbeat, cPianoSync, 0.5, 0.45f, 4, mMelancholic, false, false, "SIGNATURE POLY", "four on the floor with congas and shakers, syncopated keys, a bass between the kicks" },
    { "Amapiano", "amapiano piano", 110, 115,
      { "x...x...x...x...", "................", "......x.......?.", "?.o.?.o.?.o.?.o.", "................", "x..x..x...x..x..", "...x.....x..x..." },
      bLog, cPianoSync, 0.5, 0.4f, 4, mDreamy, true, false, "SIGNATURE POLY", "a soft kick, shakers, the log drum bass jumping around, jazzy piano chords" },
    { "Phonk", "phonk drift memphis", 130, 150,
      { "x.....x...x...?.", "....X.......X...", "....x.......x...", "xoxoxoxoxoxoxoxo", "................", "................", "x..x..x.x..x..x." },
      b808, cPad, 0.25, 0.6f, 2, mDark, false, false, "SIGNATURE PHONK", "hard drums, a cowbell riff, a heavy 808, dark and fast" },
    { "UK Garage", "ukg garage 2step 2-step speedgarage", 130, 135,
      { "x......?..x.....", "....X.......X...", "................", "..x.?.x...x.?.x.", "......o.......o.", "................", ".....?......?..." },
      bUkg, cPianoSync, 0.25, 0.45f, 0, mMelancholic, true, false, "SIGNATURE POLY", "2-step: a skippy kick, shuffled hats, an organ-like bass, chopped chords" },
    { "Ambient", "ambient drone chill", 60, 90,
      { "?...............", "................", "................", "................", "........?.......", "................", "......?........." },
      bSub, cPad, 1.0, 0.4f, -1, mDreamy, true, false, "SIGNATURE PAD", "space: long pads, a deep sub, a few slow notes, almost no drums" },
};
constexpr int numGenres = (int) std::size (genres);

const char* partNames[] = { "Chords", "Pad", "Bass", "Lead", "Hook", "Counter-melody", "Arp", "Drums", "Percussion", "Fill", "Riser" };
const char* sectionNames[] = { "Intro", "Verse", "Pre-Chorus", "Chorus", "Bridge", "Main", "Build-up", "Drop", "Break", "Outro" };
const char* moodNames[] = { "Auto", "Dark", "Euphoric", "Melancholic", "Dreamy", "Aggressive" };
const char* energyNames[] = { "Calm", "Medium", "Full" };
const char* lengthNames[] = { "1 bar", "2 bars", "4 bars", "8 bars" };
const char* keyNames[] = { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

/* a chord of a progression: semitones above the key, minor or major */
struct Step { int off; bool minor; };
/* progressions per mood, four bars each (minor moods count from the minor key, major moods from the major key) */
const Step progDark[3][4]        = { { { 0, true }, { 1, false }, { 0, true }, { 8, false } }, { { 0, true }, { 5, true }, { 1, false }, { 7, true } }, { { 0, true }, { 8, false }, { 10, false }, { 0, true } } };
const Step progEuphoric[3][4]    = { { { 0, false }, { 7, false }, { 9, true }, { 5, false } }, { { 5, false }, { 7, false }, { 9, true }, { 0, false } }, { { 9, true }, { 5, false }, { 0, false }, { 7, false } } };
const Step progMelancholic[3][4] = { { { 0, true }, { 8, false }, { 3, false }, { 10, false } }, { { 0, true }, { 5, true }, { 8, false }, { 7, false } }, { { 0, true }, { 3, false }, { 5, true }, { 8, false } } };
const Step progDreamy[3][4]      = { { { 5, false }, { 0, false }, { 9, true }, { 4, true } }, { { 0, false }, { 9, true }, { 5, false }, { 7, false } }, { { 2, true }, { 7, false }, { 0, false }, { 5, false } } };
const Step progAggressive[3][4]  = { { { 0, true }, { 0, true }, { 3, false }, { 1, false } }, { { 0, true }, { 10, false }, { 8, false }, { 7, false } }, { { 0, true }, { 6, false }, { 5, true }, { 1, false } } };

bool majorMood (Mood m) { return m == mEuphoric || m == mDreamy; }

/* the chord a bar plays */
struct BarChord { int root = 9; Array<int> tones; bool minor = true; };   /* tones: pitch classes, root first */

int findGenre (const String& t)
{
    for (int g = 0; g < numGenres; ++g)
        for (auto& k : StringArray::fromTokens (genres[g].keys, " ", ""))
            if (t.containsIgnoreCase (k)) return g;
    return 0;
}
}

/* ---------------------------------------------------------------------------------------------- names ------ */
const StringArray& Session::ideaNames (int row)
{
    static StringArray rows[7];
    if (rows[0].isEmpty())
    {
        for (auto& g : genres) rows[0].add (g.name);
        for (auto* n : partNames) rows[1].add (n);
        for (auto* n : sectionNames) rows[2].add (n);
        for (auto* n : moodNames) rows[3].add (n);
        for (auto* n : energyNames) rows[4].add (n);
        for (auto* n : lengthNames) rows[5].add (n);
        for (auto* n : keyNames) rows[6].add (n);
    }
    return rows[jlimit (0, 6, row)];
}

String Session::ideaGenreTempo (int g)
{
    const auto& G = genres[jlimit (0, numGenres - 1, g)];
    return String (G.bpmLo) + "-" + String (G.bpmHi) + " BPM";
}

String Session::IdeaChoice::toText() const
{
    return String (genre) + " " + String ((int64) parts) + " " + String (section) + " " + String (mood) + " " + String (energy) + " "
         + String (bars) + " " + String (key) + " " + String (tempo ? 1 : 0) + " " + String (variation);
}

Session::IdeaChoice Session::IdeaChoice::fromText (const String& t)
{
    IdeaChoice c;
    auto v = StringArray::fromTokens (t, " ", "");
    if (v.size() < 9) return c;
    c.genre = jlimit (0, numGenres - 1, v[0].getIntValue());
    c.parts = (uint32) v[1].getLargeIntValue() & ((1u << ipCount) - 1);
    c.section = jlimit (-1, (int) sCount - 1, v[2].getIntValue());
    c.mood = jlimit (0, 5, v[3].getIntValue());
    c.energy = jlimit (0, 2, v[4].getIntValue());
    c.bars = v[5].getIntValue() == 1 || v[5].getIntValue() == 2 || v[5].getIntValue() == 8 ? v[5].getIntValue() : 4;
    c.key = jlimit (-1, 11, v[6].getIntValue());
    c.tempo = v[7].getIntValue() != 0;
    c.variation = jmax (0, v[8].getIntValue());
    return c;
}

/* --------------------------------------------------------------------------------------------- AGAIN ------ */
void Session::undoIdea()
{
    if (edit == nullptr) return;
    const OneUndoStep one (*edit, "IDEA again");
    for (auto id : ideaClips)
        for (auto* tr : tracks())
            for (auto* c : tr->getClips())
                if (c->itemID == id) { auto* ct = c->getTrack(); c->removeFromParent(); silence (ct); break; }
    for (auto id : ideaTracks)
        for (auto* tr : tracks())
            if (tr->itemID == id) { deleteTrack (tr); break; }
    ideaTracks.clear(); ideaClips.clear();
    changed();
}

/* words ("dnb bass", "house chords") -> a choice: for the self-tests and anyone who likes to type */
String Session::ideaGenreOf (const String& text) { return ideaNames (0)[findGenre (text)]; }
String Session::makeIdea (const String& text, int variation)
{
    IdeaChoice c;
    c.genre = findGenre (text);
    c.variation = variation;
    c.parts = 0;
    auto has = [&] (const char* w) { return text.containsIgnoreCase (w); };
    const bool dnb = has ("drum and bass") || has ("drum & bass");
    if (has ("chord") || has ("akkord")) c.parts |= 1u << ipChords;
    if (has ("pad")) c.parts |= 1u << ipPad;
    int basses = 0;
    for (auto& w : StringArray::fromTokens (text, " ", "")) basses += w.equalsIgnoreCase ("bass") ? 1 : 0;
    if (basses > (dnb ? 1 : 0)) c.parts |= 1u << ipBass;
    if (has ("lead") || has ("melod")) c.parts |= 1u << ipLead;
    if (has ("hook")) c.parts |= 1u << ipHook;
    if (has ("counter")) c.parts |= 1u << ipCounter;
    if (has ("arp")) c.parts |= 1u << ipArp;
    if (has ("perc")) c.parts |= 1u << ipPerc;
    if (has ("fill")) c.parts |= 1u << ipFill;
    if (has ("riser")) c.parts |= 1u << ipRiser;
    if (has ("drum") && ! dnb) c.parts |= 1u << ipDrums;
    if (c.parts == 0) c.parts = 1u << ipDrums;
    makeIdea (c);
    for (auto id : ideaTracks) for (auto* t : tracks()) if (t->itemID == id) return t->getName();
    for (auto id : ideaClips) for (auto* t : tracks()) for (auto* cl : t->getClips()) if (cl->itemID == id) return t->getName();
    return {};
}

/* ---------------------------------------------------------------------------------------------- MAKE ------ */
String Session::makeIdea (const IdeaChoice& ch)
{
    if (edit == nullptr) return {};
    const OneUndoStep one (*edit, "IDEA");
    ideaTracks.clear(); ideaClips.clear();
    const int gi = jlimit (0, numGenres - 1, ch.genre);
    const auto& G = genres[gi];
    const Section sec = (Section) ch.section;
    const bool hasSec = ch.section >= 0 && ch.section < (int) sCount;
    const int bars = jlimit (1, 8, ch.bars);
    const double start = bars::floorTo (*edit, beatsNow());
    /* the genres think in bars of four; in another time signature a bar is cut short, or its beginning comes once more */
    const auto sig = bars::at (*edit, start).sig;
    const double BL = sig.beats(), len = bars * BL;
    Random rnd ((int64) (gi * 977 + (int64) ch.parts * 131 + (ch.section + 1) * 53 + ch.mood * 29 + ch.energy * 17 + bars * 7 + (ch.key + 1) * 3 + ch.variation * 7919 + 1));

    /* energy: the choice, pushed by the section */
    int energy = jlimit (0, 2, ch.energy);
    if (hasSec && (sec == sDrop || sec == sChorus)) energy = 2;
    if (hasSec && (sec == sIntro || sec == sOutro || sec == sBreak || sec == sBridge)) energy = jmax (0, energy - 1);
    if (hasSec && sec == sVerse) energy = jmin (1, energy);
    const float chance = energy == 0 ? 0.2f : energy == 1 ? 0.5f : 0.8f;   /* how often a "?" plays */
    const float density = energy == 0 ? 0.65f : energy == 1 ? 1.0f : 1.3f;

    /* parts: nothing picked -> what the section needs */
    uint32 parts = ch.parts & ((1u << ipCount) - 1);
    if (parts == 0)
    {
        if (! hasSec) parts = 1u << ipDrums;
        else if (sec == sBuild) parts = (1u << ipDrums) | (1u << ipRiser);
        else if (sec == sDrop) parts = (1u << ipDrums) | (1u << ipBass) | (1u << ipChords);
        else if (sec == sBreak) parts = (1u << ipPad) | (1u << ipLead);
        else if (sec == sVerse) parts = (1u << ipDrums) | (1u << ipBass) | (1u << ipChords);
        else if (sec == sPre) parts = (1u << ipDrums) | (1u << ipBass) | (1u << ipPad);
        else if (sec == sChorus) parts = (1u << ipDrums) | (1u << ipBass) | (1u << ipChords) | (1u << ipHook);
        else if (sec == sBridge) parts = (1u << ipPad) | (1u << ipBass) | (1u << ipLead);
        else if (sec == sMain) parts = (1u << ipDrums) | (1u << ipBass) | (1u << ipChords) | (1u << ipLead);
        else parts = (1u << ipDrums) | (1u << ipPad);
    }
    auto want = [parts] (int p) { return (parts & (1u << p)) != 0; };

    /* tempo */
    if (ch.tempo)
    {
        const int span = G.bpmHi - G.bpmLo;
        setBpm ((double) (G.bpmLo + span / 2 + (span > 0 ? (rnd.nextInt (span + 1) - span / 2) / 2 : 0)));
    }

    StringArray made;

    /* ---------------------------------------------------------------- harmony: the chord of every bar --- */
    const Mood mood = ch.mood == mAuto ? G.mood : (Mood) ch.mood;
    const bool major = majorMood (mood);
    const int keyRoot = ch.key >= 0 ? ch.key : (major ? 0 : 9);   /* auto: C major / A minor */
    const Step (*progs)[4] = mood == mDark ? progDark : mood == mEuphoric ? progEuphoric : mood == mMelancholic ? progMelancholic
                           : mood == mDreamy ? progDreamy : progAggressive;
    const Step* prog = progs[(ch.variation + gi) % 3];
    const bool followLane = ch.key < 0 && ! chords().isEmpty();
    const bool sevenths = G.sevenths || mood == mDreamy;
    auto barChord = [&] (int bar, double atBeat) {
        BarChord bc;
        if (followLane)
        {
            Chord c; c.root = 9; c.quality = 1;
            for (auto& x : chords()) if (atBeat >= x.start && atBeat < x.start + x.len) { c = x; break; }
            bc.root = c.root;
            bc.tones = chordTones (c);
            bc.minor = c.quality == 1 || c.quality == 4 || c.quality == 7;
            if (sevenths && bc.tones.size() == 3) bc.tones.add ((c.root + (bc.minor ? 10 : 11)) % 12);
            return bc;
        }
        /* 8 bars: the second half answers the first (the last chord changes) */
        const int i = (bar + (hasSec && sec == sBridge ? 2 : 0)) % 4;   /* the bridge starts somewhere else */
        Step st = prog[i];
        if (bar >= 4 && i == 3) st = prog[(i + 2) % 4];
        bc.root = (keyRoot + st.off) % 12;
        bc.minor = st.minor;
        if (mood == mAggressive && rnd.nextFloat() < 0.5f) { bc.tones = { bc.root, (bc.root + 7) % 12 }; return bc; }   /* power chord */
        bc.tones = { bc.root, (bc.root + (st.minor ? 3 : 4)) % 12, (bc.root + 7) % 12 };
        if (sevenths) bc.tones.add ((bc.root + (st.minor ? 10 : 11)) % 12);
        return bc;
    };
    /* the scale melodies walk on */
    const bool phrygian = mood == mDark && ! followLane;
    Array<int> scale;
    {
        const int ref = followLane ? barChord (0, start).root : keyRoot;
        const bool minorScale = followLane ? barChord (0, start).minor : ! major;
        const int* iv; static const int maj[] = { 0, 2, 4, 5, 7, 9, 11 }, mi[] = { 0, 2, 3, 5, 7, 8, 10 }, phr[] = { 0, 1, 3, 5, 7, 8, 10 };
        iv = phrygian ? phr : minorScale ? mi : maj;
        for (int i = 0; i < 7; ++i) scale.add ((ref + iv[i]) % 12);
    }
    auto inScale = [&] (int n) { return scale.contains (((n % 12) + 12) % 12); };
    auto near = [] (int pc, int centre) { int n = centre - 6 + ((pc - (centre - 6)) % 12 + 12) % 12; return n; };   /* pc in the octave around centre */
    auto scaleStep = [&] (int n, int steps) {   /* move n by scale steps */
        int dir = steps > 0 ? 1 : -1;
        for (int k = 0; k != steps; k += dir) { do n += dir; while (! inScale (n)); }
        return n;
    };

    /* ---------------------------------------------------------------------------- the drum rack --- */
    const bool drums = want (ipDrums), perc = want (ipPerc), fill = want (ipFill);
    if (drums || perc || fill)
    {
        auto* rack = newDrumRack();
        auto* sc = stepClip();
        if (rack != nullptr && sc != nullptr)
        {
            ideaTracks.add (rack->itemID);
            if (G.kitStyle >= 0) if (auto* k = kit()) applyKitStyle (*k, G.kitStyle);
            String rname = String (G.name).toUpperCase();
            if (hasSec) rname << " " << String (sectionNames[ch.section]).toUpperCase();
            rname << (drums ? " DRUMS" : perc ? " PERC" : " FILL");
            rack->setName (rname);
            const int steps = 16 * bars;
            sc->state.removeProperty ("d4wnOnce", nullptr);   /* an idea goes round */
            auto p = sc->getPattern (0);
            p.setNumNotes (steps);
            p.clear();
            const int lanes = sc->getChannels().size();
            std::vector<std::vector<int>> vel ((size_t) jmax (lanes, 7), std::vector<int> ((size_t) steps, 0));
            auto put = [&] (int lane, int step, int v) { if (lane < lanes && step >= 0 && step < steps) vel[(size_t) lane][(size_t) step] = jlimit (1, 127, v); };
            auto charVel = [&] (char c) { return c == 'X' ? 122 : c == 'x' ? 100 : c == 'o' ? 78 : c == 'g' ? 52 : c == '?' ? (rnd.nextFloat() < chance ? 72 : 0) : 0; };
            const bool fillOnly = fill && ! drums && ! perc;
            for (int bar = 0; bar < bars && ! fillOnly; ++bar)
                for (int lane = 0; lane < 7; ++lane)
                {
                    const bool mainLane = lane <= 4;
                    if (mainLane && ! drums) continue;
                    if (! mainLane && ! perc && ! (drums && energy == 2)) continue;   /* full energy: the drums bring their percussion along */
                    for (int s = 0; s < 16; ++s)
                    {
                        int v = charVel (G.lane[lane][s]);
                        /* calm: no ghosts and fewer open hats; full: hats get busier */
                        if (energy == 0 && (G.lane[lane][s] == 'g' || (lane == 4 && rnd.nextFloat() < 0.5f))) v = 0;
                        if (energy == 2 && lane == 3 && v == 0 && s % 2 == 1 && rnd.nextFloat() < 0.35f) v = 55;
                        /* every second bar a little different */
                        if (bar % 2 == 1 && v == 0 && lane == 0 && s == 14 && rnd.nextFloat() < 0.3f) v = 85;
                        if (v > 0) put (lane, bar * 16 + s, v + rnd.nextInt (9) - 4);
                    }
                }
            /* percussion asked for but the genre has (almost) none: a shaker on the off-beats and a conga now and then */
            if (perc)
                for (int bar = 0; bar < bars; ++bar)
                {
                    int n = 0;
                    for (int s = 0; s < 16; ++s) n += (vel[5][(size_t) (bar * 16 + s)] > 0) + (vel[6][(size_t) (bar * 16 + s)] > 0);
                    if (n >= 2) continue;
                    for (int s = 2; s < 16; s += 4) put (6, bar * 16 + s, 64 + rnd.nextInt (12));
                    put (5, bar * 16 + (rnd.nextFloat() < 0.5f ? 11 : 7), 82);
                }
            /* sections */
            if (hasSec)
            {
                for (int bar = 0; bar < bars; ++bar)
                {
                    const float pos = bars > 1 ? (float) bar / (float) (bars - 1) : 1.0f;
                    for (int s = 0; s < 16; ++s)
                    {
                        const int at = bar * 16 + s;
                        switch (sec)
                        {
                            case sIntro:   /* kick and hats; the snare only comes in the last bar */
                                if (bar < bars - 1) { vel[1][(size_t) at] = 0; vel[2][(size_t) at] = 0; }
                                break;
                            case sOutro:   /* thins out: the last bar keeps only the kick */
                                if (bar == bars - 1 && bars > 1) for (int l = 1; l < lanes; ++l) vel[(size_t) l][(size_t) at] = 0;
                                if (bar >= bars / 2) vel[4][(size_t) at] = 0;
                                break;
                            case sBreak:   /* no kick, no snare: air */
                                vel[0][(size_t) at] = 0; vel[1][(size_t) at] = 0; vel[2][(size_t) at] = 0;
                                if (s % 4 != 2) vel[3][(size_t) at] = 0;
                                break;
                            case sBuild:
                            {
                                /* the snare rolls faster and louder towards the drop: quarters, 8ths, 16ths; the kick stops in the last bar */
                                if (drums)
                                {
                                    vel[1][(size_t) at] = 0; vel[2][(size_t) at] = 0;
                                    const int every = pos < 0.34f ? 4 : pos < 0.67f ? 2 : 1;
                                    const float barPos = bars > 1 ? pos : (float) s / 15.0f;
                                    const int roll = bars > 1 ? every : (s < 8 ? 2 : 1);
                                    if (s % roll == 0) put (1, at, (int) (60 + 60 * jmin (1.0f, barPos + s / 64.0f)));
                                    if (bar == bars - 1 && bars > 1) vel[0][(size_t) at] = 0;
                                    else if (s % 4 == 0) put (0, at, 110);
                                }
                                break;
                            }
                            case sDrop:   /* the one: a crash-like open hat and a hard kick on the first beat */
                                if (bar == 0 && s == 0) { put (0, at, 127); put (4, at, 110); }
                                break;
                            case sVerse:   /* the groove, held back: no open hats, half the percussion */
                                vel[4][(size_t) at] = 0;
                                if (rnd.nextFloat() < 0.5f) { vel[5][(size_t) at] = 0; vel[6][(size_t) at] = 0; }
                                break;
                            case sPre:     /* lifts towards the chorus: open hats only in the second half, the snare runs at the end */
                                if (pos < 0.5f && bars > 1) vel[4][(size_t) at] = 0;
                                if (drums && bar == bars - 1 && s >= 8 && s % 2 == 0) put (1, at, 70 + (s - 8) * 6);
                                break;
                            case sChorus:  /* everything: a hit on the one, the clap doubles the snare */
                                if (bar % 4 == 0 && s == 0) { put (0, at, 127); put (4, at, 105); }
                                if (vel[1][(size_t) at] > 0) put (2, at, vel[1][(size_t) at] - 10);
                                break;
                            case sBridge:  /* half the groove: kick on 1 and 3, sparse hats */
                                if (s != 0 && s != 8) vel[0][(size_t) at] = 0;
                                if (s % 4 != 0) vel[3][(size_t) at] = 0;
                                break;
                            case sMain: case sCount:
                                break;
                        }
                    }
                }
            }
            /* the fill: the last bar's second half (a whole bar at full energy) rolls on snare and toms */
            if (fill)
            {
                const int b = (bars - 1) * 16;
                const int from = fillOnly || energy == 2 ? 0 : 8;
                const bool toms = gi == 9 || gi == 10 || gi == 13 || gi == 14;   /* hip-hop, lo-fi, afro, amapiano: toms and congas */
                for (int s = from; s < 16; ++s)
                {
                    for (int l = 1; l <= 2 && l < lanes; ++l) vel[(size_t) l][(size_t) (b + s)] = 0;
                    const float t = (float) (s - from) / (float) (16 - from);
                    const int lane = toms && s % 3 != 0 ? 5 : 1;
                    const bool on = t < 0.5f ? s % 2 == 0 : true;
                    if (on) put (lane, b + s, (int) (70 + 50 * t));
                }
                if (! fillOnly) vel[0][(size_t) (b + 15)] = 0;
            }
            if (const int bs = sig.steps(); bs != 16)
            {
                const int most = jmin (bars, 128 / bs);
                auto four = vel;
                for (auto& l : vel) l.assign ((size_t) (bs * most), 0);
                for (size_t l = 0; l < vel.size(); ++l)
                    for (int st = 0; st < bs * most; ++st) vel[l][(size_t) st] = four[l][(size_t) ((st / bs + (most < bars && st / bs == most - 1 ? bars - most : 0)) * 16 + (st % bs) % 16)];
                p.setNumNotes (bs * most);
            }
            for (int lane = 0; lane < lanes && lane < (int) vel.size(); ++lane)
            {
                Array<int> v;
                bool any = false;
                for (int s = 0; s < (int) vel[(size_t) lane].size(); ++s) { v.add (vel[(size_t) lane][(size_t) s] > 0 ? vel[(size_t) lane][(size_t) s] : 100); if (vel[(size_t) lane][(size_t) s] > 0) { p.setNote (lane, s, true); any = true; } }
                if (any) p.setVelocities (lane, v);
            }
            made.add (rname);
        }
    }

    /* ------------------------------------------------------------------- the melodic parts, one track each --- */
    const int melodicCount = (int) want (ipChords) + want (ipPad) + want (ipBass) + want (ipLead) + want (ipHook) + want (ipCounter) + want (ipArp) + want (ipRiser);
    auto* sel = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, selTrack));
    bool ownOk = melodicCount == 1 && sel != nullptr && ! isRack (*sel) && isInstrumentTrack (*sel);
    if (ownOk && ! isHardware (*sel))   /* your own synth only: a built-in 4AM track (another idea) gets a new track */
    {
        ownOk = false;
        for (auto* pl : sel->pluginList) if (pl->isSynth() && dynamic_cast<te::FourOscPlugin*> (pl) == nullptr && dynamic_cast<FourAmPlugin*> (pl) == nullptr) ownOk = true;
    }
    te::MidiClip* lastClip = nullptr; te::AudioTrack* lastTrack = nullptr;

    auto newPart = [&] (const char* partName, const String& sound) -> te::MidiClip* {
        te::AudioTrack* t = nullptr;
        double at = start;
        if (ownOk)
        {
            t = sel;
            for (auto* cl : t->getClips())   /* no clip on top of yours: after the last one that is in the way */
            {
                const double a = edit->tempoSequence.toBeats (cl->getPosition().getStart()).inBeats(), b = edit->tempoSequence.toBeats (cl->getPosition().getEnd()).inBeats();
                if (a < at + len && b > at) at = bars::ceilTo (*edit, b);
            }
        }
        else
        {
            t = addTrack (nullptr);
            if (t == nullptr) return nullptr;
            String n = String (G.name).toUpperCase() + " " + String (partName).toUpperCase();
            if (hasSec) n = String (G.name).toUpperCase() + " " + String (sectionNames[ch.section]).toUpperCase() + " " + String (partName).toUpperCase();
            t->setName (n);
            ideaTracks.add (t->itemID);
            /* the 4AM sound that suits the part */
            for (auto* pl : t->pluginList)
                if (auto* fa = dynamic_cast<FourAmPlugin*> (pl))
                {
                    const auto& f = FourAmPlugin::factory();
                    for (int i = 0; i < (int) f.size(); ++i) if (String (f[(size_t) i].name).startsWith (sound)) { fa->loadFactory (i); break; }
                }
        }
        auto* c = addClip (*t, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (len));
        if (c == nullptr) return nullptr;
        c->setName (String (G.name) + " " + String (partName).toLowerCase());
        if (ownOk) ideaClips.add (c->itemID);
        lastClip = c; lastTrack = t;
        made.add (t->getName());
        return c;
    };
    auto adder = [this, BL] (te::MidiClip* c, bool lazy) {
        auto* um = &edit->getUndoManager();
        return [c, um, lazy, BL] (int note, double b, double l, int v) {
            if (b < 0) return;
            const double late = lazy ? 0.03 : 0.0;   /* lo-fi / hip-hop: a little behind the beat */
            auto put = [&] (double at, double long_) { c->getSequence().addNote (jlimit (0, 127, note), te::BeatPosition::fromBeats (at + late), te::BeatDuration::fromBeats (jmax (0.05, long_)), jlimit (1, 127, v), 0, um); };
            if (std::abs (BL - 4.0) < 1.0e-6) { put (b, l); return; }
            const double bar = std::floor (b / 4.0 + 1.0e-6), x = b - bar * 4.0;
            const bool held = x + l >= 3.9;                                       /* it sounds to the end of its bar */
            if (x < BL - 0.01) put (bar * BL + x, held ? BL - x - 0.02 : jmin (l, BL - x));
            for (double y = x + 4.0; ! held && y < BL - 0.01; y += 4.0) put (bar * BL + y, jmin (l, BL - y));
        };
    };
    auto clipStart = [this] (te::MidiClip* c) { return edit->tempoSequence.toBeats (c->getPosition().getStart()).inBeats(); };
    const bool calmSec = hasSec && (sec == sIntro || sec == sOutro || sec == sBreak || sec == sBridge);

    /* ----- chords ----- */
    if (want (ipChords))
        if (auto* c = newPart ("Chords", G.chords == cPad ? "SIGNATURE PAD" : "SIGNATURE POLY"))
        {
            auto add = adder (c, G.lazy);
            const Chords style = calmSec ? cPad : G.chords;
            for (int bar = 0; bar < bars; ++bar)
            {
                const double b0 = bar * 4.0;
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                Array<int> v;
                for (auto pc : bc.tones) v.add (near (pc, 63));
                auto play = [&] (double b, double l, int vel) { for (auto n : v) add (n, b0 + b, l, vel + rnd.nextInt (7) - 3); };
                switch (style)
                {
                    case cPad:       play (0.0, 3.95, 80); break;
                    case cStabsOff:  for (int q = 0; q < 4; ++q) play (q + 0.5, 0.3, 95); break;
                    case cStabDub:   play (0.75, 0.3, 92); if (energy == 2 || rnd.nextFloat() < 0.4f) play (2.75, 0.25, 70); break;
                    case cPluck8:    for (int e = 0; e < 8; ++e) play (e * 0.5, 0.35, e % 2 ? 88 : 72); break;
                    case cPianoSync: { const double at[] = { 0.0, 0.75, 1.5, 2.5, 3.25 }; for (auto x : at) if (x == 0.0 || rnd.nextFloat() < 0.6f * density + 0.2f) play (x, 0.4, 90); break; }
                    case cGlitch:    for (int s = 0; s < 16; ++s) if (s == 0 || rnd.nextFloat() < 0.38f * density) play (s * 0.25, 0.2, s % 4 == 0 ? 100 : 75); break;
                }
            }
        }

    /* ----- pad: long and wide, always ----- */
    if (want (ipPad))
        if (auto* c = newPart ("Pad", "SIGNATURE PAD"))
        {
            auto add = adder (c, false);
            for (int bar = 0; bar < bars; ++bar)
            {
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                add (near (bc.root, 52), bar * 4.0, 3.98, 70);                        /* low root */
                for (int i = 1; i < bc.tones.size(); ++i) add (near (bc.tones[i], 67), bar * 4.0, 3.98, 66);   /* the rest up high: wide */
            }
        }

    /* ----- bass ----- */
    if (want (ipBass))
        if (auto* c = newPart ("Bass", "SIGNATURE BASS"))
        {
            auto add = adder (c, G.lazy);
            const Bass style = calmSec ? bSub : G.bass;
            for (int bar = 0; bar < bars; ++bar)
            {
                const double b0 = bar * 4.0;
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                const int low = 36 + bc.root;   /* C2 + root */
                const int fifth = low + 7, oct = low + 12, third = low + (bc.minor ? 3 : 4);
                switch (style)
                {
                    case bOffbeat: for (int q = 0; q < 4; ++q) add (low + (rnd.nextFloat() < 0.15f ? 12 : 0), b0 + q + 0.5, 0.4, 100);
                                   if (energy == 2) add (low, b0 + 3.75, 0.2, 80);
                                   break;
                    case bRoll16:  for (int s = 0; s < 16; ++s) if (s % 4 != 0) add (low + (s % 4 == 3 && rnd.nextFloat() < 0.3f ? 12 : 0), b0 + s * 0.25, 0.2, s % 2 ? 90 : 105); break;
                    case bEights:  for (int e = 0; e < 8; ++e) add (low + (e % 2 && rnd.nextFloat() < 0.4f ? 12 : 0), b0 + e * 0.5, 0.42, e % 2 ? 85 : 105); break;
                    case bLong:    add (low, b0, 1.5, 110); add (ch.variation % 2 ? fifth : oct, b0 + 2.5, 1.0, 95); break;
                    case bHipHop:  add (low, b0, 1.2, 105); add (third, b0 + 2.75, 0.5, 85); add (low, b0 + 3.5, 0.4, 90); break;
                    case b808:     add (low, b0, 2.5, 115);
                                   if (rnd.nextFloat() < 0.6f) add (fifth - 12 + (rnd.nextFloat() < 0.5f ? 12 : 0), b0 + 3.0, 0.75, 95);
                                   if (energy == 2) { add (low, b0 + 2.5, 0.2, 90); add (low, b0 + 2.75, 0.2, 80); }
                                   break;
                    case bWobble:  add (low, b0, 0.75, 115);
                                   for (int k = 0; k < 3; ++k) add (k == 1 ? oct : low, b0 + 2.0 + k / 3.0, 0.3, 105);
                                   if (energy >= 1) add (low + (rnd.nextFloat() < 0.5f ? 1 : 12), b0 + 3.5, 0.45, 100);
                                   break;
                    case bLog:     { const double at[] = { 0.0, 0.75, 1.5, 2.25, 3.0, 3.5 }; const int jump[] = { 0, 12, 7, 0, 12, 5 };
                                     for (int k = 0; k < 6; ++k) if (k == 0 || rnd.nextFloat() < 0.55f * density + 0.2f) add (low + jump[(k + ch.variation) % 6], b0 + at[k], 0.3, 100); break; }
                    case bUkg:     add (low, b0, 0.6, 105); add (oct, b0 + 0.75, 0.25, 85); add (low, b0 + 2.5, 0.5, 100); add (fifth, b0 + 3.25, 0.3, 85); break;
                    case bSub:     add (low, b0, 3.95, 95); break;
                    case bSparse:  add (low, b0 + 0.25 * (1 + rnd.nextInt (3)), 0.2, 100); add (low + (rnd.nextFloat() < 0.4f ? 12 : 0), b0 + 2.0 + 0.25 * (1 + rnd.nextInt (5)), 0.2, 90); break;
                    case bSync:    { const double at[] = { 0.0, 0.75, 1.5, 2.0, 2.75, 3.5 }; for (int k = 0; k < 6; ++k) if (k == 0 || rnd.nextFloat() < 0.7f) add (k == 3 ? oct : low, b0 + at[k], 0.3, k % 2 ? 85 : 105); break; }
                }
            }
        }

    /* ----- lead: a one-bar motif, asked and answered (bars 1 and 3 the same idea, 2 and 4 end it) ----- */
    auto motif = [&] (double step, float dens, int lo, int hi, double motifLen) {
        struct N { double at, len; int deg; };
        std::vector<N> m;
        int deg = 0;
        for (double x = 0; x < motifLen - 1.0e-6; x += step)
        {
            if (x > 0 && rnd.nextFloat() > jmin (0.95f, dens * density)) continue;
            m.push_back ({ x, step * (rnd.nextFloat() < 0.25f ? 1.9 : 0.9), deg });
            deg += rnd.nextInt (5) - 2;
            deg = jlimit (-3, 6, deg);
        }
        ignoreUnused (lo, hi);
        return m;
    };
    auto playMotif = [&] (te::MidiClip* c, double step, float dens, int centre, double motifLen, bool answer) {
        auto add = adder (c, G.lazy);
        const auto a = motif (step, dens, centre - 7, centre + 12, motifLen);
        const auto b = motif (step, dens, centre - 7, centre + 12, motifLen);
        for (int bar = 0; bar < bars; ++bar)
        {
            const auto bc = barChord (bar, clipStart (c) + bar * BL);
            const int anchor = near (bc.tones[bc.tones.size() > 1 && bar % 2 ? 1 : 0], centre);   /* start on a chord tone */
            for (double rep = 0; rep < 4.0 - 1.0e-6; rep += motifLen)
            {
                const bool second = answer && (bar % 2 == 1) && rep + motifLen >= 4.0 - 1.0e-6;
                const auto& m = second ? b : a;
                for (size_t k = 0; k < m.size(); ++k)
                {
                    int n = scaleStep (anchor, m[k].deg);
                    if (second && k + 1 == m.size()) n = near (bc.root, centre);   /* the answer comes home */
                    while (n > centre + 14) n -= 12;
                    while (n < centre - 10) n += 12;
                    const double at = bar * 4.0 + rep + m[k].at;
                    add (n, at, jmin (m[k].len, 4.0 - (rep + m[k].at)), (int) (78 + 30 * (std::fmod (m[k].at, 1.0) < 0.01 ? 1.0 : 0.5)) + rnd.nextInt (10));
                }
            }
        }
    };
    if (want (ipLead))
        if (auto* c = newPart ("Lead", G.leadSound))
            playMotif (c, G.leadStep, calmSec ? G.leadDensity * 0.6f : G.leadDensity, 74, 4.0, true);

    /* ----- hook: a short catchy figure, two beats, again and again ----- */
    if (want (ipHook))
        if (auto* c = newPart ("Hook", G.leadSound))
            playMotif (c, jmin (0.5, G.leadStep), jmax (0.5f, G.leadDensity), 79, 2.0, true);

    /* ----- counter-melody: lower, slower, starts after the lead ----- */
    if (want (ipCounter))
        if (auto* c = newPart ("Counter", "SIGNATURE POLY"))
        {
            auto add = adder (c, G.lazy);
            for (int bar = 0; bar < bars; ++bar)
            {
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                const int t3 = near (bc.tones[jmin (1, bc.tones.size() - 1)], 62), t5 = near (bc.tones[jmin (2, bc.tones.size() - 1)], 62);
                const bool up = (bar + ch.variation) % 2 == 0;
                add (up ? t3 : t5, bar * 4.0 + 1.0, 1.4, 78);
                add (scaleStep (up ? t3 : t5, up ? 1 : -1), bar * 4.0 + 2.5, 0.9, 72);
                if (energy >= 1) add (up ? t5 : t3, bar * 4.0 + 3.5, 0.45, 70);
            }
        }

    /* ----- arp: the chord's notes up (and down), 16ths in fast genres, 8ths in slow ones ----- */
    if (want (ipArp))
        if (auto* c = newPart ("Arp", gi == 5 || gi == 12 ? "SIGNATURE SUPERSAW" : "SIGNATURE POLY"))
        {
            auto add = adder (c, false);
            const double step = G.bpmHi < 100 ? 0.5 : 0.25;
            const int shape = ch.variation % 3;   /* up / up-down / jumping */
            for (int bar = 0; bar < bars; ++bar)
            {
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                Array<int> notes;
                for (int o = 0; o < 2; ++o) for (auto pc : bc.tones) notes.add (near (pc, 66) + 12 * o);
                notes.sort();
                if (shape == 1) for (int i = notes.size() - 2; i > 0; --i) notes.add (notes[i]);
                int i = 0;
                for (double x = 0; x < 4.0 - 1.0e-6; x += step, ++i)
                {
                    const int n = shape == 2 ? notes[(i * 3) % notes.size()] : notes[i % notes.size()];
                    add (n, bar * 4.0 + x, step * 0.8, i % 4 == 0 ? 100 : 80);
                }
            }
        }

    /* ----- riser: climbs two octaves on the scale and gets louder, 16ths ----- */
    if (want (ipRiser))
        if (auto* c = newPart ("Riser", "SIGNATURE SUPERSAW"))
        {
            auto add = adder (c, false);
            const int total = bars * 16;
            int n = near (scale[0], 60);
            const int top = n + 24;
            for (int k = 0; k < total; ++k)
            {
                const float t = (float) k / (float) jmax (1, total - 1);
                const int target = n + (int) std::round ((top - n) * t);
                int m = target; while (! inScale (m)) ++m;
                add (m, k * 0.25, 0.22, (int) (45 + 80 * t));
            }
        }

    if (lastTrack != nullptr && lastClip != nullptr) { selectTrack (lastTrack); selectOnly (lastClip); selectClip (lastClip); }

    String what = String (G.name).toUpperCase();
    if (hasSec) what << " " << String (sectionNames[ch.section]).toUpperCase();
    StringArray ps;
    for (int i = 0; i < ipCount; ++i) if (want (i)) ps.add (String (partNames[i]).toLowerCase());
    String msg = "IDEA - " + what + ": " + ps.joinIntoString (", ") + ", " + String (bars) + (bars == 1 ? " bar" : " bars") + " - " + G.why;
    if (followLane) msg << " (follows your chord lane)";
    else msg << " (" << keyNames[keyRoot + 1] << (major ? " major" : " minor") << ")";
    if (ch.tempo) msg << ", " << String ((int) std::round (bpm())) << " BPM";
    msg << ". AGAIN: another one";
    say (msg);
    changed();
    return made.joinIntoString (", ");
}

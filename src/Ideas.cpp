/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* IDEA: pick a genre and what you want - chords, pad, bass, lead, hook, counter-melody, arp, drums, percussion, a fill,
   a riser - plus a section (intro, build-up, drop, break, outro), a mood, the energy, the length, the key and the tempo,
   and get editable parts to start from, offline and free.
   Every genre has its own rules (tempo, where kick and snare sit, hats, the bass line, how the chords are played, the
   melody's rhythm, a K1T kit and a 4AM sound). Bass, chords and melodies follow the song's chord lane; without one they
   take a progression of the mood in the chosen key. Every MAKE IT is a new variation. */
#include "Session.h"
#include "Card.h"
#include "ui/SynthTips.h"

namespace
{
enum Bass { bOffbeat, bRoll16, bEights, bLong, bHipHop, b808, bWobble, bLog, bUkg, bSub, bSparse, bSync, bRock8, bPick8, bGallop, bKick, bRiff };
enum Chords { cPad, cStabsOff, cStabDub, cPluck8, cPianoSync, cGlitch, cRock8, cStabs, cIndie, cPunk8, cGrunge, cGallop, cChug, cDoom };
enum Mood { mAuto, mDark, mEuphoric, mMelancholic, mDreamy, mAggressive };
enum Section { sIntro, sVerse, sPre, sChorus, sBridge, sMain, sBuild, sDrop, sBreak, sOutro, sCount };

/* a chord of a progression: semitones above the key, minor or major */
struct Step { int off; bool minor; };
/* guitar music has progressions of its own (AUTO): the minor ones are power chords, so their third is only in the melody */
const Step progRock[3][4]      = { { { 0, true }, { 10, false }, { 5, false }, { 0, true } }, { { 0, true }, { 3, false }, { 5, false }, { 0, true } }, { { 0, true }, { 8, false }, { 10, false }, { 0, true } } };
const Step progHard[3][4]      = { { { 0, true }, { 0, true }, { 10, false }, { 5, false } }, { { 0, true }, { 5, false }, { 10, false }, { 0, true } }, { { 0, true }, { 0, true }, { 3, false }, { 5, false } } };
const Step progIndie[3][4]     = { { { 0, false }, { 9, true }, { 5, false }, { 7, false } }, { { 0, false }, { 4, true }, { 5, false }, { 7, false } }, { { 5, false }, { 7, false }, { 9, true }, { 0, false } } };
const Step progPunk[3][4]      = { { { 0, false }, { 5, false }, { 7, false }, { 5, false } }, { { 0, false }, { 7, false }, { 9, true }, { 5, false } }, { { 0, false }, { 5, false }, { 0, false }, { 7, false } } };
const Step progGrunge[3][4]    = { { { 0, true }, { 3, false }, { 10, false }, { 5, false } }, { { 0, true }, { 6, false }, { 5, false }, { 3, false } }, { { 0, true }, { 8, false }, { 3, false }, { 10, false } } };
const Step progMetal[3][4]     = { { { 0, true }, { 0, true }, { 1, false }, { 0, true } }, { { 0, true }, { 8, false }, { 10, false }, { 0, true } }, { { 0, true }, { 3, false }, { 1, false }, { 0, true } } };
const Step progCore[3][4]      = { { { 0, true }, { 0, true }, { 8, false }, { 10, false } }, { { 0, true }, { 8, false }, { 3, false }, { 10, false } }, { { 0, true }, { 0, true }, { 1, false }, { 6, false } } };
const Step progStoner[3][4]    = { { { 0, true }, { 0, true }, { 3, false }, { 5, false } }, { { 0, true }, { 10, false }, { 0, true }, { 3, false } }, { { 0, true }, { 0, true }, { 6, false }, { 5, false } } };

/* drum rows, 16 steps a bar: X accent, x hit, o softer, g ghost, ? now and then (more with more energy), . rest
   lanes of the K1T rack: 0 kick, 1 snare, 2 clap, 3 closed hat, 4 open hat, 5 tom / conga, 6 perc / rim / cowbell, 7 crash
   (guitar music has no clap: its lane 2 is the ride) */
struct Genre
{
    const char* name; const char* keys; int bpmLo, bpmHi;
    const char* lane[8];
    Bass bass; Chords chords; double leadStep; float leadDensity;
    int kitStyle;        /* Session::applyKitStyle, -1 = the kit as it is */
    Mood mood;           /* what AUTO means for this genre */
    bool sevenths, lazy; /* jazzy chords / a little behind the beat */
    const char* leadSound;
    const char* why;
    /* guitar music: power chords, a pentatonic lead, a real drum kit; amp (0 clean, 0.5 edge, 1 broken up), gain, drive for LUFTGITARRE */
    bool rock = false;
    const Step (*own)[4] = nullptr;
    bool ownMajor = false;
    float amp = 0, gain = 0, drive = 0;
};

const Genre genres[] = {
    { "Synthwave", "synthwave retrowave 80s outrun", 85, 118,
      { "x.......x.?.....", "....X.......X...", "................", "x.o.x.o.x.o.x.o.", "................", "..............?.", "................" },
      bEights, cPad, 0.5, 0.6f, -1, mMelancholic, false, false, "SIGNATURE POLY", "big snare on 2 and 4, straight 8th hats, driving 8th bass, wide pads" },
    { "House", "house edm electro bigroom dance", 120, 128,
      { "x...x...x...x...", "................", "....x.......x...", "?.?.?.?.?.?.?.?.", "..o...o...o...o.", "...........?....", ".?....?.......?." },
      bOffbeat, cStabsOff, 0.5, 0.5f, 0, mEuphoric, false, false, "SIGNATURE POLY", "four on the floor, clap on 2 and 4, open hats on the off-beat, bass between the kicks" },
    { "Deep House", "deep deephouse", 118, 124,
      { "x...x...x...x...", "................", "....o.......o...", "g.?.g.?.g.?.g.?.", "..o...o...o...o.", "................", "...?......?....." },
      bOffbeat, cPianoSync, 0.5, 0.4f, 0, mDreamy, true, false, "SIGNATURE POLY", "soft four on the floor, warm 7th chords played off the beat, a round bass" },
    { "Techno", "techno industrial rave warehouse", 126, 140,
      { "X...X...X...X...", "................", "....?.......?...", "xoxoxoxoxoxoxoxo", "..o...o...o...o.", "......?.......?.", "..?.....?.....?." },
      bRoll16, cStabDub, 0.25, 0.4f, 1, mDark, false, false, "SIGNATURE POLY", "driving four on the floor, 16th hats, a rolling bass that leaves the kick alone, one dub stab" },
    { "Minimal", "minimal minimaltechno microhouse", 124, 130,
      { "x...x...x...x...", "................", "....?.......o...", "g.?.g.?.g.?.g.?.", "......o.......o.", "...g......?..g..", ".?...?.g...?...." },
      bSparse, cStabDub, 0.25, 0.25f, 1, mDark, false, false, "SIGNATURE POLY", "less is more: a tight kick, clicks and ghost notes, a bass of a few short notes" },
    { "Trance", "trance psy uplifting", 136, 142,
      { "X...X...X...X...", "................", "....x.......x...", "?.?.?.?.?.?.?.?.", "..x...x...x...x.", "................", "..............?." },
      bRoll16, cPluck8, 0.25, 0.7f, 3, mEuphoric, false, false, "SIGNATURE SUPERSAW", "four on the floor, off-beat open hats, a rolling bass, plucked chords in 8ths, a supersaw lead" },
    { "Drum & Bass", "dnb drumandbass drumnbass jungle neuro liquid", 170, 176,
      { "x......?..x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "..............?.", ".........?......", "..g....g...g...." },
      bLong, cPad, 0.25, 0.45f, 2, mDark, false, false, "SIGNATURE POLY", "two-step: kick on 1 and the and of 3, snare on 2 and 4, long bass notes, the drums carry the speed" },
    { "Dubstep", "dubstep riddim brostep", 138, 150,
      { "x.........?.....", "........X.......", "........x.......", "x.o.x.o.x.o.x.o.", "......?.........", "...........?....", "................" },
      bWobble, cPad, 0.5, 0.4f, 2, mAggressive, false, false, "SIGNATURE SUPERSAW", "half-time: kick on 1, a huge snare on 3, a wobbling bass in triplets" },
    { "Trap", "trap drill", 130, 150,
      { "x..x......x...?.", "........X.......", "........x.......", "xoxox?xoxoxxxx?x", "................", "................", "...............?" },
      b808, cPad, 0.5, 0.45f, 2, mDark, false, false, "SIGNATURE POLY", "half-time snare on 3, rolling hats, a long 808 that falls" },
    { "Hip-Hop", "hiphop boombap rap", 80, 95,
      { "x......x..?x....", "....X.......X...", "................", "x.o.x.o.x.o.x.o.", "..............?.", "................", "...........g...." },
      bHipHop, cPad, 0.5, 0.45f, -1, mMelancholic, true, true, "SIGNATURE POLY", "a lazy kick, snare on 2 and 4, swung hats, a bass with a pickup, 7th chords" },
    { "Lo-Fi", "lofi chillhop chillbeat chillbeats", 70, 90,
      { "x......?..x.....", "....x.......x...", "................", "o.g.o.g.o.g.o.g.", "................", "................", "..........?....." },
      bHipHop, cPad, 0.5, 0.35f, -1, mDreamy, true, true, "SIGNATURE PAD", "soft drums a little behind the beat, jazzy 7th chords, a calm melody" },
    { "Glitch-Pop", "glitchpop glitch", 110, 130,
      { "x.....x...x.....", "....X.......X...", "....x.......x...", "x.?xx.?.x.?xx.?x", "......?.........", "..?.......?.....", ".?.g...?.g..?..." },
      bSync, cGlitch, 0.25, 0.5f, 2, mEuphoric, false, false, "SIGNATURE GLITCHPOP", "pop drums with stuttering hats, chopped chords, a bouncy bass, a bright glitchy lead" },
    { "Hyperpop", "hyperpop", 140, 170,
      { "x..x..x...x..x..", "....X.......X...", "....x.......x...", "xoxoxoxoxoxoxoxo", "................", "..............??", "................" },
      b808, cPluck8, 0.25, 0.6f, 3, mEuphoric, false, false, "SIGNATURE SUPERSAW", "fast and loud: busy kicks, 16th hats, a distorted 808, a supersaw hook" },
    { "Afro House", "afro afrohouse african afrikanisch", 120, 124,
      { "x...x...x...x...", "................", "....?.......x...", "?.x.?.x.?.x.?.x.", "......o.........", "..x..x....x..x..", ".?..?..?.?..?..." },
      bOffbeat, cPianoSync, 0.5, 0.45f, 4, mMelancholic, false, false, "SIGNATURE POLY", "four on the floor with congas and shakers, syncopated keys, a bass between the kicks" },
    { "Amapiano", "amapiano logdrum southafrican suedafrikanisch", 110, 115,
      { "x...x...x...x...", "................", "......x.......?.", "?.o.?.o.?.o.?.o.", "................", "x..x..x...x..x..", "...x.....x..x..." },
      bLog, cPianoSync, 0.5, 0.4f, 4, mDreamy, true, false, "SIGNATURE POLY", "a soft kick, shakers, the log drum bass jumping around, jazzy piano chords" },
    { "Phonk", "phonk drift memphis", 130, 150,
      { "x.....x...x...?.", "....X.......X...", "....x.......x...", "xoxoxoxoxoxoxoxo", "................", "................", "x..x..x.x..x..x." },
      b808, cPad, 0.25, 0.6f, 2, mDark, false, false, "SIGNATURE PHONK", "hard drums, a cowbell riff, a heavy 808, dark and fast" },
    { "UK Garage", "ukg ukgarage garage 2step speedgarage", 130, 135,
      { "x......?..x.....", "....X.......X...", "................", "..x.?.x...x.?.x.", "......o.......o.", "................", ".....?......?..." },
      bUkg, cPianoSync, 0.25, 0.45f, 0, mMelancholic, true, false, "SIGNATURE POLY", "2-step: a skippy kick, shuffled hats, an organ-like bass, chopped chords" },
    { "Ambient", "ambient drone", 60, 90,
      { "?...............", "................", "................", "................", "........?.......", "................", "......?........." },
      bSub, cPad, 1.0, 0.4f, -1, mDreamy, true, false, "SIGNATURE PAD", "space: long pads, a deep sub, a few slow notes, almost no drums" },
    { "Rock", "rock classicrock bluesrock poprock softrock", 108, 132,
      { "x.......x.x.....", "....X.......X...", "................", "x.o.x.o.x.o.x.o.", "..............?.", "................", "................", "" },
      bRock8, cRock8, 0.5, 0.5f, 5, mMelancholic, false, false, "SIGNATURE POLY", "snare on 2 and 4, straight 8ths, power chords that breathe between palm mutes, the bass holds the root", true, progRock, false, 0.5f, 0.55f, 0.3f },
    { "Hard Rock", "hardrock arenarock stadiumrock glam", 112, 132,
      { "x.......x.......", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "................", "................", "................", "" },
      bRock8, cStabs, 0.5, 0.55f, 5, mAggressive, false, false, "SIGNATURE POLY", "the simplest beat there is, very loud: big chords with holes between them", true, progHard, false, 1.0f, 0.5f, 0.4f },
    { "Indie Rock", "indie indierock alternative alternativerock altrock garagerock britpop emo shoegaze postpunk", 124, 150,
      { "x..x..x.x..x....", "....X.......X...", "................", "x...x...x...x...", "..x...x...x...x.", "................", "................", "" },
      bPick8, cIndie, 0.5, 0.6f, 5, mEuphoric, false, false, "SIGNATURE POLY", "a beat to dance to with open hats off the beat, strummed 16ths high up, a bass in 8ths", true, progIndie, true, 0.5f, 0.25f, 0.15f },
    { "Punk", "punk punkrock poppunk skatepunk hardcorepunk hardcore", 164, 190,
      { "x.....x.x.x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.", "................", "................", "................", "" },
      bPick8, cPunk8, 0.5, 0.5f, 5, mEuphoric, false, false, "SIGNATURE POLY", "three chords, all downstrokes, as fast as it goes", true, progPunk, true, 1.0f, 0.6f, 0.4f },
    { "Grunge", "grunge seattle", 100, 124,
      { "x..x......xx....", "....X.......X...", "................", "................", "x...x...x...x...", "................", "................", "" },
      bRock8, cGrunge, 0.5, 0.4f, 5, mMelancholic, false, false, "SIGNATURE POLY", "loose open hats, a heavy kick, chords with dead strokes between them", true, progGrunge, false, 1.0f, 0.65f, 0.5f },
    { "Metal", "metal heavymetal thrash thrashmetal speedmetal deathmetal blackmetal powermetal", 132, 170,
      { "x.xxx.xxx.xxx.xx", "....X.......X...", "x...x...x...x...", "................", "................", "................", "................", "" },
      bGallop, cGallop, 0.25, 0.6f, 6, mAggressive, false, false, "SIGNATURE SUPERSAW", "a gallop on the low string, two kick drums under it, the ride on every beat", true, progMetal, false, 1.0f, 0.8f, 0.6f },
    { "Metalcore", "metalcore deathcore djent numetal", 138, 158,
      { "x..x..x...x..x..", "........X.......", "................", "................", "................", "................", "................", "x...x...x...x..." },
      bKick, cChug, 0.25, 0.45f, 6, mDark, false, false, "SIGNATURE SUPERSAW", "a breakdown: half-time, the snare on 3, guitar and bass hit with every kick", true, progCore, false, 1.0f, 0.85f, 0.6f },
    { "Stoner Rock", "stoner stonerrock desertrock doom doommetal sludge", 72, 96,
      { "x.....x.x..?....", "....X.......X...", "x...x...x...x...", "................", "................", "................", "................", "" },
      bRiff, cDoom, 0.5, 0.4f, 5, mDark, false, false, "SIGNATURE POLY", "slow and heavy: one riff low down, everything rings", true, progStoner, false, 1.0f, 0.75f, 0.65f },
};
constexpr int numGenres = (int) std::size (genres);

const char* partNames[] = { "Chords", "Pad", "Bass", "Lead", "Hook", "Counter-melody", "Arp", "Drums", "Percussion", "Fill", "Riser" };
const char* sectionNames[] = { "Intro", "Verse", "Pre-Chorus", "Chorus", "Bridge", "Main", "Build-up", "Drop", "Break", "Outro" };
const char* moodNames[] = { "Auto", "Dark", "Euphoric", "Melancholic", "Dreamy", "Aggressive" };
const char* energyNames[] = { "Calm", "Medium", "Full" };
const char* lengthNames[] = { "1 bar", "2 bars", "4 bars", "8 bars" };
const char* keyNames[] = { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

/* progressions per mood, four bars each (minor moods count from the minor key, major moods from the major key) */
const Step progDark[3][4]        = { { { 0, true }, { 1, false }, { 0, true }, { 8, false } }, { { 0, true }, { 5, true }, { 1, false }, { 7, true } }, { { 0, true }, { 8, false }, { 10, false }, { 0, true } } };
const Step progEuphoric[3][4]    = { { { 0, false }, { 7, false }, { 9, true }, { 5, false } }, { { 5, false }, { 7, false }, { 9, true }, { 0, false } }, { { 9, true }, { 5, false }, { 0, false }, { 7, false } } };
const Step progMelancholic[3][4] = { { { 0, true }, { 8, false }, { 3, false }, { 10, false } }, { { 0, true }, { 5, true }, { 8, false }, { 7, false } }, { { 0, true }, { 3, false }, { 5, true }, { 8, false } } };
const Step progDreamy[3][4]      = { { { 5, false }, { 0, false }, { 9, true }, { 4, true } }, { { 0, false }, { 9, true }, { 5, false }, { 7, false } }, { { 2, true }, { 7, false }, { 0, false }, { 5, false } } };
const Step progAggressive[3][4]  = { { { 0, true }, { 0, true }, { 3, false }, { 1, false } }, { { 0, true }, { 10, false }, { 8, false }, { 7, false } }, { { 0, true }, { 6, false }, { 5, true }, { 1, false } } };

bool majorMood (Mood m) { return m == mEuphoric || m == mDreamy; }

/* the chord a bar plays */
struct BarChord { int root = 9; Array<int> tones; bool minor = true; };   /* tones: pitch classes, root first */

/* what somebody typed, word by word: small, without umlauts and signs ("Drum & Bass" -> drum and bass, "Hip-Hop" -> hiphop) */
StringArray wordsOf (const String& text)
{
    String s = text.toLowerCase();
    for (auto [from, to] : { std::pair (0xe4, "ae"), std::pair (0xf6, "oe"), std::pair (0xfc, "ue"), std::pair (0xdf, "ss") }) s = s.replace (String::charToString ((juce_wchar) from), to);
    s = s.replace ("&", " and ").replace ("-", "").replace ("'", "");
    String out; for (auto c : s) out << (CharacterFunctions::isLetterOrDigit (c) || c == '#' ? String::charToString (c) : String (" "));
    auto w = StringArray::fromTokens (out, " ", ""); w.removeEmptyStrings();
    return w;
}

/* the genre in these words, and which of the words say it; -1: none. The longest name wins: "punk rock" is Punk, "deep house" is Deep House */
/* nobody named a genre, but a place, a time or a scene: what most people mean by it. A name always wins over these */
const std::pair<const char*, const char*> scenes[] = {
    { "Synthwave", "80er 80ies eighties 1980s achtziger miami neon nightdrive arcade" }, { "House", "club chicago ibiza disco" }, { "Deep House", "rooftop lounge beachbar" },
    { "Techno", "berlin berghain detroit lagerhalle basement keller bunker afterhour" }, { "Trance", "goa" }, { "Drum & Bass", "breakbeat breaks amen" }, { "Dubstep", "wobble" }, { "Trap", "atlanta" },
    { "Hip-Hop", "kopfnick headnod newyork brooklyn bronx eastcoast westcoast cypher" }, { "Lo-Fi", "study lernen hausaufgaben homework kassette cassette coffeeshop" },
    { "Amapiano", "southafrica suedafrika johannesburg" }, { "UK Garage", "london" }, { "Ambient", "sleep schlafen meditation yoga weltraum space chillout chill" },
    { "Rock", "distorted verzerrt" }, { "Punk", "skateboard skaten" }, { "Metal", "moshpit headbang wacken" }, { "Stoner Rock", "desert wueste" } };

int findGenre (const StringArray& w, std::vector<bool>* used = nullptr, bool byScene = true)
{
    int best = -1, score = 0, at = 0, n = 0;
    auto look = [&] (int g, const char* keys)
    {
        for (auto& k : StringArray::fromTokens (keys, " ", ""))
            for (int i = 0; i < w.size(); ++i)
                for (int len = 1; len <= 3 && i + len <= w.size(); ++len)
                {
                    const String x = w.joinIntoString ("", i, len);
                    const int s = x == k || (len > 1 && x == k + "s") ? k.length() * 10 + 5 : len == 1 && k.length() >= 4 && x.contains (k) ? k.length() * 10 : 0;
                    if (s > score) { score = s; best = g; at = i; n = len; }
                }
    };
    for (int g = 0; g < numGenres; ++g) look (g, genres[g].keys);
    if (best < 0 && byScene) for (auto& [name, words] : scenes) for (int g = 0; g < numGenres; ++g) if (String (genres[g].name) == name) look (g, words);
    if (best >= 0 && used != nullptr) for (int i = at; i < at + n; ++i) (*used)[(size_t) i] = true;
    return best;
}
int findGenre (const String& t) { return findGenre (wordsOf (t)); }

/* a note's name, English or German: c, c#, db, cis, des, h ...; -1: none */
int noteOf (const String& n)
{
    static const std::pair<const char*, int> names[] = { { "c", 0 }, { "c#", 1 }, { "db", 1 }, { "cis", 1 }, { "des", 1 }, { "d", 2 }, { "d#", 3 }, { "eb", 3 }, { "dis", 3 }, { "es", 3 }, { "e", 4 }, { "f", 5 }, { "f#", 6 }, { "gb", 6 },
        { "fis", 6 }, { "ges", 6 }, { "g", 7 }, { "g#", 8 }, { "ab", 8 }, { "gis", 8 }, { "as", 8 }, { "a", 9 }, { "a#", 10 }, { "bb", 10 }, { "ais", 10 }, { "b", 11 }, { "h", 11 } };
    for (auto& [name, v] : names) if (n == name) return v;
    return -1;
}

/* a word with or without an ending: traurig, traurige, trauriger; shaker, shakers, shakern */
bool isWord (const String& x, const char* k)
{
    if (x == k) return true;
    const String key (k); if (key.length() < 4 || ! x.startsWith (key)) return false;
    const auto e = x.substring (key.length()); for (auto* y : { "e", "er", "es", "en", "em", "n", "r", "s" }) if (e == y) return true;
    return false;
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
         + String (bars) + " " + String (key) + " " + String (tempo ? 1 : 0) + " " + String (variation) + " " + String (bpm);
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
    const int b = v[9].getIntValue(); c.bpm = b >= 40 && b <= 300 ? b : 0;      /* (not there in older ones) */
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
                if (c->itemID == id)
                {
                    int patterns = 0; for (auto* x : tr->getClips()) patterns += dynamic_cast<te::StepClip*> (x) != nullptr ? 1 : 0;
                    if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && patterns == 1) sc->getPattern (0).clear();      /* BEAT keeps its pattern, empty again */
                    else { auto* ct = c->getTrack(); c->removeFromParent(); silence (ct); }
                    break;
                }
    for (auto id : ideaTracks)
        for (auto* tr : tracks())
            if (tr->itemID == id) { deleteTrack (tr); break; }
    ideaTracks.clear(); ideaClips.clear();
    if (auto* home = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, ideaHome))) selectTrack (home);      /* where it was asked for: the next one goes there too */
    changed();
}

/* what is typed at the top of IDEA ("punk drums and bass, 8 bars, 180 bpm in e"): what it says is set, the rest stays as it was. Back come the
   words nobody understood, so that they can be shown: nothing is guessed in silence. English, and the German words for the same */
StringArray Session::ideaWords (const String& text, IdeaChoice& c)
{
    const auto w = wordsOf (text);
    std::vector<bool> used ((size_t) w.size(), false);
    auto in = [] (const String& x, std::initializer_list<const char*> l) { for (auto* k : l) if (isWord (x, k)) return true; return false; };
    auto isNo = [&] (int i) { return in (w[i], { "no", "not", "nicht", "kein", "keinerlei", "without", "ohne", "except", "ausser", "minus" }) && ! (i + 1 < w.size() && in (w[i + 1], { "only", "just", "nur" })); };
    const auto& little = { "a", "an", "the", "any", "too", "so", "zu", "der", "die", "das", "den", "dem", "ein", "eine", "irgendein", "irgendwelche" };

    /* "drum and bass" is a genre, unless another one is named: then it is two parts */
    std::vector<bool> g1 ((size_t) w.size(), false);
    auto wanted = w; for (int i = 0; i < w.size(); ++i) if (isNo (i)) { int k = i + 1; while (k < w.size() && in (w[k], little)) ++k; if (k < w.size()) { used[(size_t) k] = findGenre (StringArray (w[k])) >= 0; wanted.set (k, "-"); } }      /* "house, no trance" */
    int g = findGenre (wanted, &g1);
    const bool scene = g >= 0 && findGenre (wanted, nullptr, false) < 0;      /* (its words may say more: "chill" is calm, too) */
    if (g >= 0 && String (genres[g].name) == "Drum & Bass" && ! w.contains ("dnb"))
    {
        StringArray rest; for (int i = 0; i < w.size(); ++i) if (! g1[(size_t) i]) rest.add (wanted[i]);
        if (const int other = findGenre (rest, nullptr, false); other >= 0) { g = other; std::fill (g1.begin(), g1.end(), false); for (int i = 0; i < w.size(); ++i) { std::vector<bool> one (1, false); StringArray x (w[i]); if (findGenre (x, &one) == other) g1[(size_t) i] = true; } }
    }
    if (g >= 0)
    {
        c.genre = g; c.bpm = 0;
        for (int i = 0; i < w.size(); ++i)      /* "liquid dnb", "a Berlin basement": every word that says the same */
        {
            used[(size_t) i] = used[(size_t) i] || g1[(size_t) i];
            std::vector<bool> two (2, false); StringArray pair (wanted[i], i + 1 < w.size() ? wanted[i + 1] : String());
            if (findGenre (pair, &two, scene) == g) for (int k = 0; k < 2 && i + k < w.size(); ++k) if (two[(size_t) k]) { used[(size_t) (i + k)] = true; if (scene) g1[(size_t) (i + k)] = true; }
        }
    }

    uint32 parts = 0, gone = 0;     /* gone: ruled out ("no drums", "ohne Bass und Drums") */
    int no = 0;                     /* 1: the next thing is not wanted, 2: that was it, "and" goes on with it */
    double by = 1; int said = 0;    /* "double the tempo of 87" */
    for (int i = 0; i < w.size(); ++i)
    {
        if (isNo (i)) { no = 1; used[(size_t) i] = true; continue; }
        if (in (w[i], { "but", "aber", "sondern", "with", "mit", "only", "just", "nur", "dafuer", "dazu" })) no = 0;
        if (no == 2 && in (w[i], { "and", "und", "or", "oder", "nor", "noch" })) no = 1;
        /* "synthbass", "klavierakkorde", "technobeat": the end says what it is */
        auto x = w[i]; bool compound = false;
        if (! in (x, { "drumandbass", "drumnbass", "upbeat", "offbeat", "downbeat", "breakbeat", "gegenmelodie" }))
            for (auto* e : { "bass", "bassline", "basslinie", "beat", "beats", "drums", "schlagzeug", "akkorde", "chords", "melodie", "flaeche", "flaechen", "gitarre", "gitarren" }) if (x.endsWith (e) && (x != e || (g1[(size_t) i] && String (genres[g].name) != "Drum & Bass"))) { x = e; compound = true; break; }
        if (used[(size_t) i] && ! compound && ! (scene && g1[(size_t) i])) continue;
        const auto before = i > 0 ? w[i - 1] : String(), after = i + 1 < w.size() ? w[i + 1] : String();
        bool known = true; uint32 now = 0; const auto keep = c;
        auto part = [&] (int p) { now |= 1u << p; };
        /* 8bar, 174bpm, amoll, f#m */
        const auto digits = x.initialSectionContainingOnly ("0123456789"), tail = x.substring (digits.length());
        static const std::initializer_list<const char*> barWords { "bar", "bars", "takt", "takte", "takten", "taktig", "measures" };
        static const std::initializer_list<const char*> modes { "minor", "major", "moll", "dur", "min", "maj" };
        const bool digitsNext = after.isNotEmpty() && after.containsOnly ("0123456789bpm") && after.containsAnyOf ("0123456789");
        String note = x, mode = after; for (auto* m : { "minor", "major", "moll", "dur" }) if (x.endsWith (m) && noteOf (x.dropLastCharacters (String (m).length())) >= 0) { note = x.dropLastCharacters (String (m).length()); mode = m; }
        if (x.length() > 1 && x.endsWithChar ('m') && in (before, { "in", "key", "of" }) && noteOf (x.dropLastCharacters (1)) >= 0) { note = x.dropLastCharacters (1); mode = "minor"; }
        static const std::pair<const char*, int> counts[] = { { "one", 1 }, { "einen", 1 }, { "two", 2 }, { "zwei", 2 }, { "four", 4 }, { "vier", 4 }, { "eight", 8 }, { "acht", 8 } };
        int count = digits.isNotEmpty() && (tail.isEmpty() || in (tail, barWords)) && (tail.isNotEmpty() || in (after, barWords)) ? digits.getIntValue() : 0;
        if (in (after, barWords)) for (auto& [word, n] : counts) if (x == word) count = n;
        if (in (x, { "chords", "chord", "akkorde", "akkord", "akkordfolge", "guitar", "guitars", "gitarre", "gitarren", "riff", "riffs", "piano", "klavier", "keys", "organ", "orgel", "rhodes", "progression", "harmonies", "harmonien" })) part (ipChords);
        else if (in (x, { "pad", "pads", "flaeche", "flaechen", "strings", "streicher", "choir", "chor", "teppich" })) part (ipPad);
        else if (in (x, { "bass", "basses", "bassline", "basslinie", "bassspur", "sub", "808" })) part (ipBass);
        else if (in (x, { "lead", "leads", "melody", "melodies", "melodie", "melodien", "solo", "flute", "floete", "sax", "saxophon" })) part (ipLead);
        else if (in (x, { "hook", "hooks", "hookline" })) part (ipHook);
        else if (in (x, { "counter", "countermelody", "gegenmelodie", "gegenstimme" })) { part (ipCounter); if (after == "melody") used[(size_t) i + 1] = true; }
        else if (in (x, { "arp", "arps", "arpeggio", "arpeggios" })) part (ipArp);
        else if (x == "drum" && in (after, { "fill", "fills" })) {}
        else if (in (x, { "drums", "drum", "beat", "beats", "schlagzeug", "groove", "trommel", "trommeln", "breaks", "breakbeat", "drumbeat", "kick", "kicks", "snare", "hats", "hihat", "clap" })) part (ipDrums);
        else if (in (x, { "percussion", "perc", "percs", "congas", "conga", "shaker", "perkussion", "bongo", "bongos", "cowbell", "kuhglocke", "tambourine" })) part (ipPerc);
        else if (x == "band" && in (before, { "full", "whole", "ganze", "komplette" })) { part (ipChords); part (ipBass); part (ipLead); part (ipDrums); }
        else if (in (x, { "fill", "fills" })) part (ipFill);
        else if (in (x, { "riser", "risers", "uplifter" })) part (ipRiser);
        else if (x == "intro") c.section = sIntro;
        else if (in (x, { "verse", "strophe" })) c.section = sVerse;
        else if (in (x, { "prechorus" })) c.section = sPre;
        else if (x == "pre" && after == "chorus") { c.section = sPre; used[(size_t) i + 1] = true; }
        else if (in (x, { "chorus", "refrain" })) c.section = sChorus;
        else if (in (x, { "bridge", "bruecke" })) c.section = sBridge;
        else if (in (x, { "main", "hauptteil" })) c.section = sMain;
        else if (in (x, { "buildup", "build", "aufbau" })) { c.section = sBuild; if (after == "up") used[(size_t) i + 1] = true; }
        else if (x == "drop") { c.section = sDrop; for (int k = jmax (0, i - 3); k < i; ++k) if (in (w[k], { "before", "vor", "bevor" })) c.section = sBuild; }      /* "right before the drop" */
        else if (x == "breakdown") { if (g < 0) { c.genre = numGenres - 2; c.bpm = 0; } else if (! genres[g].rock) c.section = sBreak; }      /* (alone: Metalcore; in metal it is the beat itself) */
        else if (x == "break" && before == "amen") part (ipDrums);
        else if (in (x, { "break", "pause" })) c.section = sBreak;
        else if (in (x, { "outro", "ending", "schluss" }) || (x == "ende" && ! in (after, { "der", "des", "of" }))) c.section = sOutro;
        else if (in (x, { "dark", "dunkel", "duester", "evil", "boese", "gloomy", "creepy", "scary", "spooky", "gruselig", "unheimlich", "finster", "sinister" })) c.mood = mDark;
        else if (in (x, { "euphoric", "happy", "euphorisch", "froehlich", "gluecklich", "uplifting", "upbeat", "cheerful", "joyful", "sunny", "sonnig", "summer", "sommer", "sommerlich" })) c.mood = mEuphoric;
        else if (in (x, { "melancholic", "sad", "melancholisch", "traurig", "rainy", "verregnet", "regnerisch", "nostalgic", "nostalgisch", "lonely", "einsam", "heartbroken", "wehmuetig" })) c.mood = mMelancholic;
        else if (in (x, { "dreamy", "vertraeumt", "traeumerisch", "floating", "schwebend", "spacey", "ethereal", "sphaerisch", "atmospheric", "atmosphaerisch" })) c.mood = mDreamy;
        else if (in (x, { "aggressive", "angry", "aggressiv", "wuetend", "brutal", "nasty", "aggro", "wild" })) c.mood = mAggressive;
        else if (in (x, { "calm", "soft", "quiet", "ruhig", "leise", "sanft", "gentle", "relaxed", "entspannt", "chill", "chilled", "chillig", "laidback", "mellow", "sparse", "runterkommen" })) c.energy = 0;
        else if (in (x, { "medium", "normal", "mittel" })) c.energy = 1;
        else if (in (x, { "full", "hard", "loud", "heavy", "energetic", "voll", "hart", "laut", "powerful", "kraftvoll", "energisch", "driving", "treibend", "banger", "massive", "maximum", "max", "maximal", "eskalieren" })) c.energy = 2;
        else if (in (x, { "fast", "schnell" })) { c.tempo = true; c.bpm = genres[jlimit (0, numGenres - 1, c.genre)].bpmHi; }
        else if (in (x, { "slow", "langsam" })) { c.tempo = true; c.bpm = genres[jlimit (0, numGenres - 1, c.genre)].bpmLo; }
        else if (x == "laid" && after == "back") { c.energy = 0; used[(size_t) i + 1] = true; }
        else if (x == "double" && (in (after, { "kick", "kicks", "pedal" }) || (after == "bass" && g >= 0 && genres[g].rock))) { part (ipDrums); used[(size_t) i + 1] = true; }
        else if (in (x, { "double", "doubled", "twice", "doppelt", "half", "halved", "halb" }) && ! in (after, { "bass", "kick", "kicks", "pedal", "stops" })) { by = in (x, { "half", "halved", "halb" }) ? 0.5 : 2; known = w.joinIntoString (" ").containsAnyOf ("0123456789"); }
        else if (const int key = noteOf (note); key >= 0 && (note != x || x.containsChar ('#') || in (after, modes) || (before == "of" && i > 1 && w[i - 2] == "key")
                 || (in (before, { "in", "key" }) && (! in (x, { "a", "as", "es", "des" }) || after.isEmpty() || in (after, { "and", "und", "with", "mit" }) || digitsNext))))      /* ("in a club" is no key) */
        {
            c.key = key;
            const bool minor = in (mode, { "minor", "moll", "min" }), major = in (mode, { "major", "dur", "maj" });
            if ((minor || major) && note == x) used[(size_t) i + 1] = true;
            const auto& G = genres[jlimit (0, numGenres - 1, c.genre)];
            const bool now2 = c.mood == mAuto ? (G.own != nullptr ? G.ownMajor : majorMood (G.mood)) : majorMood ((Mood) c.mood);
            if (minor && now2) c.mood = mMelancholic;
            if (major && ! now2) c.mood = mEuphoric;
        }
        else if (count > 0) { c.bars = count <= 1 ? 1 : count == 2 ? 2 : count <= 4 ? 4 : 8; if (tail.isEmpty() || digits.isEmpty()) used[(size_t) i + 1] = true; known = count == 1 || count == 2 || count == 4 || count == 8; }
        else if (digits.isNotEmpty() && (tail.isEmpty() || tail == "bpm") && digits.getIntValue() >= 30 && digits.getIntValue() <= 300) { c.tempo = true; c.bpm = said = digits.getIntValue(); if (after == "bpm") used[(size_t) i + 1] = true; }
        else known = in (x, { "a", "an", "the", "and", "und", "with", "mit", "in", "im", "of", "for", "fuer", "ein", "eine", "einen", "einem", "einer", "some", "etwas", "please", "bitte", "make", "mach", "mache", "me", "mir", "my", "mein", "meine", "style", "stil", "like", "wie", "track",
                               "song", "part", "line", "synth", "new", "neu", "neue", "neuen", "to", "zu", "dazu", "on", "auf", "key", "idea", "idee", "want", "i", "ich", "will", "moechte", "n", "music", "musik", "band", "typical", "typisch",
                               "was", "so", "just", "only", "nur", "need", "brauche", "sondern", "not", "nicht", "lieber", "rather", "soll", "zum", "lets", "braeuchte", "braucht", "can", "get", "super", "mega", "cool", "mucke", "zeug", "pls", "plz", "diese", "dieser", "diesen", "am", "des", "ende", "loop", "loops", "ne", "nen", "nem", "gib", "give", "ganz", "sehr", "very", "really", "richtig", "bit", "bisschen", "bloss", "but", "aber", "or", "oder", "something", "tempo", "bpm", "speed", "than", "als", "at", "by", "bei", "from", "von", "vom", "aus", "der", "die", "das", "den", "dem", "sound", "vibe", "vibes", "feeling", "right", "before", "vor", "bevor", "up", "it", "is", "this", "that", "there", "da", "noch", "auch", "too", "kurz", "quick" });
        known = known || (scene && g1[(size_t) i]);
        /* said with "no" in front: taken back, and the part is ruled out */
        if (no == 1 && known && (now != 0 || c.toText() != keep.toText())) { gone |= now; c = keep; no = 2; }
        else { parts |= now; if (now != 0) no = 0; }
        if (known) used[(size_t) i] = true;
    }
    if (said > 0) c.bpm = jlimit (40, 300, roundToInt (said * by));
    if (parts != 0) c.parts = parts;
    if (gone != 0 && (c.parts &= ~gone) == 0) c.parts = ((1u << ipChords) | (1u << ipBass) | (1u << ipLead)) & ~gone;     /* "house without drums": the rest of it */
    StringArray out; for (int i = 0; i < w.size(); ++i) if (! used[(size_t) i]) out.add (w[i]);
    return out;
}

String Session::ideaGenreOf (const String& text) { return ideaNames (0)[jmax (0, findGenre (text))]; }
String Session::makeIdea (const String& text, int variation)
{
    IdeaChoice c;
    c.genre = 0; c.parts = 0; c.variation = variation;
    ideaWords (text, c);
    if (c.parts == 0) c.parts = 1u << ipDrums;
    makeIdea (c);
    for (auto id : ideaTracks) for (auto* t : tracks()) if (t->itemID == id) return t->getName();
    for (auto id : ideaClips) for (auto* t : tracks()) for (auto* cl : t->getClips()) if (cl->itemID == id) return t->getName();
    return {};
}

/* ----------------------------------------------------------------------------------- the track you are on ------ */
/* what an instrument is for, by what it says itself (its card), what D4WN knows about ours, and what others are called. -1: no idea */
static int partFor (const String& name)
{
    static const std::pair<const char*, int> parts[] = {
        { "drum", Session::ipDrums }, { "beat", Session::ipDrums }, { "bass", Session::ipBass }, { "pad", Session::ipPad }, { "strings", Session::ipPad }, { "voice", Session::ipPad }, { "drone", Session::ipPad },
        { "lead", Session::ipLead }, { "wind", Session::ipLead }, { "brass", Session::ipLead }, { "arp", Session::ipArp }, { "keys", Session::ipChords }, { "guitar", Session::ipChords } };
    auto word = [&] (const String& w) { for (auto& [k, p] : parts) if (w.startsWithIgnoreCase (k)) return p; return -1; };
    if (auto* c = card::of (name))
    {
        for (auto* k : { "drums", "bass", "guitar", "keys", "wind" }) if (c->kind == k) return word (k);      /* these are what they are */
        for (auto& r : StringArray::fromTokens (c->roles, " ,", "")) if (const int p = word (r); p >= 0) return p;
        if (const int p = word (c->kind); p >= 0) return p;
    }
    const String n = synthtips::squash (name);
    for (auto& tip : synthtips::tips) if (n.startsWith (tip.key)) { for (auto& r : StringArray::fromTokens (tip.roles, " ", "")) if (const int p = word (r); p >= 0) return p; return Session::ipChords; }
    /* our instruments from before the cards, and what others are called */
    struct Known { const char* part; int p; };
    static const Known known[] = {
        { "BADUMTSSS", Session::ipDrums }, { "ADDICTIVEDRUMS", Session::ipDrums }, { "SUPERIORDRUMMER", Session::ipDrums }, { "EZDRUMMER", Session::ipDrums }, { "BATTERY", Session::ipDrums }, { "GETGOODDRUMS", Session::ipDrums }, { "GGD", Session::ipDrums }, { "SSD5", Session::ipDrums }, { "DRUM", Session::ipDrums },
        { "BRUMMB", Session::ipBass }, { "PEQUOD", Session::ipBass }, { "KLAPPERSCHLANGE", Session::ipBass }, { "TRILIAN", Session::ipBass }, { "SUBLAB", Session::ipBass }, { "BASS", Session::ipBass }, { "303", Session::ipBass },
        { "LUFTGITARRE", Session::ipChords }, { "MOLLOCH", Session::ipChords }, { "SANDMAN", Session::ipChords }, { "GUITAR", Session::ipChords }, { "STRUM", Session::ipChords }, { "SHREDDAGE", Session::ipChords },
        { "GELSCHLAG", Session::ipChords }, { "NACHTEULE", Session::ipChords }, { "GRAINPIANO", Session::ipChords }, { "HEILANDZACK", Session::ipChords }, { "PIANO", Session::ipChords }, { "KEYS", Session::ipChords }, { "RHODES", Session::ipChords }, { "ORGAN", Session::ipChords },
        { "ENGELBERT", Session::ipArp }, { "HARP", Session::ipArp }, { "SAITENSPRUNG", Session::ipPad }, { "GAENSEHAUT", Session::ipPad }, { "GNSEHAUT", Session::ipPad }, { "CHOIR", Session::ipPad }, { "STRING", Session::ipPad },
        { "LAPIDAR", Session::ipLead }, { "WINDBEUTEL", Session::ipLead }, { "DOEDEL", Session::ipLead }, { "DDEL", Session::ipLead }, { "DROEHNT", Session::ipLead }, { "DRHNT", Session::ipLead }, { "PETERMAIER", Session::ipLead }, { "HATSCHI", Session::ipLead }, { "TRAUERKLOSS", Session::ipLead },
        { "STENWIND", Session::ipLead }, { "ZUPFKUCHEN", Session::ipLead }, { "HEISSELUFT", Session::ipLead }, { "BLECHLE", Session::ipLead }, { "PUSTEKUCHEN", Session::ipLead }, { "FLUTE", Session::ipLead }, { "SAX", Session::ipLead }, { "TRUMPET", Session::ipLead }, { "VIOLIN", Session::ipLead } };
    for (auto& k : known) if (n.contains (k.part)) return k.p;
    return -1;
}

int Session::ideaPartFor (const String& name) { return partFor (name); }

/* the track that is picked: its instrument, and what IDEA would write for it */
Session::IdeaFit Session::ideaFit()
{
    IdeaFit f;
    auto* t = edit != nullptr ? dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, selTrack)) : nullptr;
    if (t == nullptr || (! isRack (*t) && ! isInstrumentTrack (*t))) return f;
    f.track = t->itemID;
    f.name = instrumentName (*t);
    if (f.name.isEmpty()) f.name = isRack (*t) ? String ("K1T") : t->getName();
    if (isRack (*t) || isDrums (*t)) { f.part = ipDrums; f.drums = true; return f; }
    const int own = partFor (f.name);
    if (own == ipDrums) f.drums = true;
    if (own == ipDrums || own == ipBass) { f.part = own; return f; }
    /* a synth can be anything: the name somebody gave the track says more */
    const auto label = t->getName();
    if (! label.equalsIgnoreCase (f.name))
    {
        const auto r = synthtips::roleOf (label);
        const int p = r == "bass" ? ipBass : r == "pad" || r == "strings" || r == "drone" ? ipPad : r == "lead" ? ipLead : r == "arp" ? ipArp : r == "keys" || r == "brass" ? ipChords : -1;
        if (p >= 0) { f.part = p; return f; }
    }
    f.part = own >= 0 ? own : (int) ipChords;
    return f;
}

/* nothing picked under WHAT: what the section needs */
uint32 Session::ideaParts (const IdeaChoice& ch)
{
    const uint32 parts = ch.parts & ((1u << ipCount) - 1);
    const bool hasSec = ch.section >= 0 && ch.section < (int) sCount;
    if (parts != 0) return parts;
    if (! hasSec) return 1u << ipDrums;
    switch ((Section) ch.section)
    {
        case sBuild:  return (1u << ipDrums) | (1u << ipRiser);
        case sDrop:   return (1u << ipDrums) | (1u << ipBass) | (1u << ipChords);
        case sBreak:  return (1u << ipPad) | (1u << ipLead);
        case sVerse:  return (1u << ipDrums) | (1u << ipBass) | (1u << ipChords);
        case sPre:    return (1u << ipDrums) | (1u << ipBass) | (1u << ipPad);
        case sChorus: return (1u << ipDrums) | (1u << ipBass) | (1u << ipChords) | (1u << ipHook);
        case sBridge: return (1u << ipPad) | (1u << ipBass) | (1u << ipLead);
        case sMain:   return (1u << ipDrums) | (1u << ipBass) | (1u << ipChords) | (1u << ipLead);
        default:      return (1u << ipDrums) | (1u << ipPad);
    }
}

/* the part that goes onto the picked track, with its own instrument; -1: every part gets a new one */
int Session::ideaOnto (const IdeaChoice& ch)
{
    const auto f = ideaFit();
    auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, f.track));
    if (t == nullptr) return -1;
    const uint32 parts = ideaParts (ch), beat = (1u << ipDrums) | (1u << ipPerc) | (1u << ipFill);
    if (f.drums) return (parts & beat) == 0 || (isRack (*t) && linkDetails) ? -1 : (int) ipDrums;      /* (a machine with a song of its own keeps its patterns) */
    const uint32 tones = parts & ~beat;
    if (tones == 0) return -1;
    int part = (tones & (1u << f.part)) != 0 ? f.part : -1;
    if (part < 0 && (tones & (tones - 1)) == 0) for (int p = 0; p < ipCount; ++p) if (tones == (1u << p)) part = p;      /* only one, and you picked it */
    if (part < 0) return -1;
    if (isHardware (*t)) return part;
    for (auto* pl : t->pluginList) if (pl->isSynth() && dynamic_cast<te::FourOscPlugin*> (pl) == nullptr && dynamic_cast<FourAmPlugin*> (pl) == nullptr) return part;
    for (auto* c : t->getClips()) if (dynamic_cast<te::MidiClip*> (c) != nullptr) return -1;      /* a 4AM that has notes already: that was another idea */
    return part;
}

/* one of ours by the beginning of its name, if it is installed: guitar music sounds like it with a guitar */
static std::unique_ptr<PluginDescription> oursNamed (te::Engine& engine, const char* key)
{
    std::unique_ptr<PluginDescription> best;
    for (auto& d : engine.getPluginManager().knownPluginList.getTypes())
        if (Session::isSwtd (d) && synthtips::squash (d.name).startsWith (key) && File (d.fileOrIdentifier).exists() && (best == nullptr || d.lastFileModTime > best->lastFileModTime)) best = std::make_unique<PluginDescription> (d);
    return best;
}

/* its knobs by name, 0..1 (what it does not have is left out) */
static void turnKnobs (te::AudioTrack& t, std::initializer_list<std::pair<const char*, float>> knobs)
{
    for (auto* p : t.pluginList)
        if (auto* x = dynamic_cast<te::ExternalPlugin*> (p); x != nullptr && x->isSynth())
            for (auto& [name, v] : knobs)
                for (auto* a : x->getAutomatableParameters()) if (a != nullptr && a->getParameterName().equalsIgnoreCase (name)) { a->setNormalisedParameter (v, dontSendNotification); break; }
}

/* a drum lane's job, by its name, else by its note: 0-7 as in the table above, 8 the ride; -1: something else */
static int jobOf (const String& name, int note)
{
    const String n = name.toLowerCase().trim();
    auto has = [&] (std::initializer_list<const char*> ws) { for (auto* w : ws) if (n.contains (w)) return true; return false; };
    auto is = [&] (std::initializer_list<const char*> ws) { for (auto* w : ws) if (n == w) return true; return false; };
    if (has ({ "kick", "bass drum", "bassdrum" }) || is ({ "bd", "bd1", "bk" })) return 0;
    if (has ({ "snare" }) || is ({ "sd", "sn", "sd1" })) return 1;
    if (has ({ "clap" }) || is ({ "cp", "clp" })) return 2;
    if (has ({ "open" }) || is ({ "oh", "hho" })) return 4;
    if (has ({ "hat", "hihat" }) || is ({ "ch", "hh", "hhc" })) return 3;
    if (has ({ "ride" }) || is ({ "rd" })) return 8;
    if (has ({ "crash", "cymb", "china" }) || is ({ "cy", "cr" })) return 7;
    if (has ({ "tom", "conga", "bongo" }) || is ({ "lt", "mt", "ht" })) return 5;
    if (has ({ "rim", "stick", "perc", "cow", "shak" }) || is ({ "rs", "cb", "ma" })) return 6;
    switch (note)
    {
        case 35: case 36: return 0; case 38: case 40: return 1; case 39: return 2; case 42: case 44: return 3; case 46: return 4;
        case 41: case 43: case 45: case 47: case 48: case 50: return 5; case 37: case 54: case 56: return 6; case 49: case 52: case 55: case 57: return 7; case 51: case 53: case 59: return 8;
        default: return -1;
    }
}

/* ---------------------------------------------------------------------------------------------- MAKE ------ */
String Session::makeIdea (const IdeaChoice& ch)
{
    if (edit == nullptr) return {};
    const OneUndoStep one (*edit, "IDEA");
    ideaTracks.clear(); ideaClips.clear(); ideaHome = selTrack;
    const int gi = jlimit (0, numGenres - 1, ch.genre);
    const auto& G = genres[gi];
    const Section sec = (Section) ch.section;
    const bool hasSec = ch.section >= 0 && ch.section < (int) sCount;
    const int bars = jlimit (1, 8, ch.bars);
    /* with LOOP on it starts where the loop does, and is heard at once; if your track has something there, behind its last clip. All parts begin together */
    double start = bars::floorTo (*edit, beatsNow());
    if (auto& tr = edit->getTransport(); tr.looping)
    {
        start = bars::floorTo (*edit, edit->tempoSequence.toBeats (tr.getLoopRange().getStart()).inBeats() + 0.01);
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, selTrack)); t != nullptr && ideaOnto (ch) >= 0)
        {
            const double end = start + bars * bars::at (*edit, start).sig.beats(); double last = start; bool taken = false;
            for (auto* c : t->getClips())
            {
                if (isEmptyPattern (*c)) continue;
                const double a = edit->tempoSequence.toBeats (c->getPosition().getStart()).inBeats(), b = edit->tempoSequence.toBeats (c->getPosition().getEnd()).inBeats();
                taken = taken || (a < end - 0.01 && b > start + 0.01); last = jmax (last, b);
            }
            if (taken) start = bars::ceilTo (*edit, last - 0.01);
        }
    }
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

    const uint32 parts = ideaParts (ch);
    const int onto = ideaOnto (ch);                 /* this part goes onto the track you are on */
    auto* mine = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, selTrack));
    const auto myFit = ideaFit();
    auto want = [parts] (int p) { return (parts & (1u << p)) != 0; };

    /* tempo */
    if (ch.tempo)
    {
        const int span = G.bpmHi - G.bpmLo;
        setBpm (ch.bpm > 0 ? (double) ch.bpm : (double) (G.bpmLo + span / 2 + (span > 0 ? (rnd.nextInt (span + 1) - span / 2) / 2 : 0)));
    }

    StringArray made;

    /* ---------------------------------------------------------------- harmony: the chord of every bar --- */
    const Mood mood = ch.mood == mAuto ? G.mood : (Mood) ch.mood;
    const bool ownProg = G.own != nullptr && ch.mood == mAuto;
    const bool major = ownProg ? G.ownMajor : majorMood (mood);
    const int keyRoot = ch.key >= 0 ? ch.key : G.rock ? 4 : (major ? 0 : 9);   /* auto: C major / A minor, on a guitar the low E */
    const Step (*progs)[4] = ownProg ? G.own : mood == mDark ? progDark : mood == mEuphoric ? progEuphoric : mood == mMelancholic ? progMelancholic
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
        if (mood == mAggressive && ! G.rock && rnd.nextFloat() < 0.5f) { bc.tones = { bc.root, (bc.root + 7) % 12 }; return bc; }   /* power chord */
        bc.tones = { bc.root, (bc.root + (st.minor ? 3 : 4)) % 12, (bc.root + 7) % 12 };
        if (sevenths) bc.tones.add ((bc.root + (st.minor ? 10 : 11)) % 12);
        return bc;
    };
    /* the scale melodies walk on */
    const bool phrygian = mood == mDark && ! followLane && ! G.rock;
    Array<int> scale;
    {
        const int ref = followLane ? barChord (0, start).root : keyRoot;
        const bool minorScale = followLane ? barChord (0, start).minor : ! major;
        const int* iv; static const int maj[] = { 0, 2, 4, 5, 7, 9, 11 }, mi[] = { 0, 2, 3, 5, 7, 8, 10 }, phr[] = { 0, 1, 3, 5, 7, 8, 10 };
        iv = phrygian ? phr : minorScale ? mi : maj;
        if (G.rock) for (int k : minorScale ? std::initializer_list<int> { 0, 3, 5, 7, 10 } : std::initializer_list<int> { 0, 2, 4, 7, 9 }) scale.add ((ref + k) % 12);      /* pentatonic */
        else for (int i = 0; i < 7; ++i) scale.add ((ref + iv[i]) % 12);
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
        /* onto your drums: a rack gets a pattern (its empty one, else one behind what is there), an instrument that plays drums a clip with notes */
        const bool own = onto == ipDrums && mine != nullptr, asNotes = own && ! isRack (*mine);
        te::AudioTrack* rack = own ? mine : newDrumRack();
        te::StepClip* sc = nullptr;
        double drumsAt = start;
        if (own && ! asNotes)
        {
            auto beatOf = [this] (te::TimePosition p) { return edit->tempoSequence.toBeats (p).inBeats(); };
            for (auto* c : mine->getClips())
            {
                auto* x = dynamic_cast<te::StepClip*> (c);
                if (sc == nullptr && x != nullptr && isEmptyPattern (*x) && beatOf (x->getPosition().getStart()) <= drumsAt + 0.01 && beatOf (x->getPosition().getEnd()) > drumsAt + 0.01) sc = x;
            }
            if (sc == nullptr)
            {
                for (auto* c : mine->getClips())
                    if (const double a = beatOf (c->getPosition().getStart()), b = beatOf (c->getPosition().getEnd()); a < drumsAt + len && b > drumsAt) drumsAt = bars::ceilTo (*edit, b);
                sc = addPattern (*mine, drumsAt, len);
            }
            if (sc == nullptr) { rack = newDrumRack(); sc = stepClip(); }
        }
        else if (! own) sc = stepClip();
        if (sc != nullptr && std::abs (edit->tempoSequence.toBeats (sc->getPosition().getStart()).inBeats() - drumsAt) > 0.01)      /* an empty one, or a new track's: to where the idea begins */
            sc->setStart (edit->tempoSequence.toTime (te::BeatPosition::fromBeats (drumsAt)), false, true);
        const bool made1 = rack != nullptr && rack != mine;
        if (rack != nullptr && (sc != nullptr || asNotes))
        {
            if (made1)
            {
                ideaTracks.add (rack->itemID);
                auto label = [&] (int ch, const char* name, int note) { if (auto* c = sc->getChannels()[ch]) { c->name = name; if (note > 0) c->noteNumber = note; } };
                std::unique_ptr<PluginDescription> drummer; if (G.rock) drummer = oursNamed (engine, "BADUMTSSS");
                if (drummer != nullptr)
                {
                    setBeatInstrument (drummer.get()); sc = stepClip();
                    if (auto* vol = rack->getVolumePlugin()) vol->setVolumeDb (-4.0f);
                    label (2, "Ride", 51); label (5, "Tom", 45); label (6, "Stick", 37); label (7, "Crash", 49);
                }
                else if (G.rock) { if (auto* k = kit()) applyRockKit (*k, G.kitStyle == 6); label (2, "Ride", 0); label (7, "Crash", 0); }
                else if (G.kitStyle >= 0) if (auto* k = kit()) applyKitStyle (*k, G.kitStyle);
            }
            else if (sc != nullptr) ideaClips.add (sc->itemID);
            String rname = String (G.name).toUpperCase();
            if (hasSec) rname << " " << String (sectionNames[ch.section]).toUpperCase();
            rname << (drums ? " DRUMS" : perc ? " PERC" : " FILL");
            if (made1) rack->setName (rname);
            const int steps = 16 * bars, lanes = 8;
            std::vector<std::vector<int>> vel ((size_t) lanes, std::vector<int> ((size_t) steps, 0));
            auto put = [&] (int lane, int step, int v) { if (lane < lanes && step >= 0 && step < steps) vel[(size_t) lane][(size_t) step] = jlimit (1, 127, v); };
            auto charVel = [&] (char c) { return c == 'X' ? 122 : c == 'x' ? 100 : c == 'o' ? 78 : c == 'g' ? 52 : c == '?' ? (rnd.nextFloat() < chance ? 72 : 0) : 0; };
            const bool fillOnly = fill && ! drums && ! perc;
            for (int bar = 0; bar < bars && ! fillOnly; ++bar)
                for (int lane = 0; lane < 8; ++lane)
                {
                    if (G.lane[lane] == nullptr || G.lane[lane][0] == 0) continue;
                    const bool mainLane = lane <= 4 || lane == 7;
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
            if (G.rock && drums && ! fillOnly)      /* a crash on the one of every four bars; louder: two feet on the kick */
                for (int bar = 0; bar < bars; ++bar)
                {
                    if (bar % 4 == 0 && energy > 0) { put (7, bar * 16, 112); vel[2][(size_t) (bar * 16)] = 0; vel[3][(size_t) (bar * 16)] = 0; }
                    if (energy == 2 && G.bass == bGallop) for (int s = 0; s < 16; ++s) if (vel[0][(size_t) (bar * 16 + s)] == 0) put (0, bar * 16 + s, 84);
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
                                if (bar == 0 && s == 0) { put (0, at, 127); put (G.rock ? 7 : 4, at, 110); }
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
                                if (bar % 4 == 0 && s == 0) { put (0, at, 127); put (G.rock ? 7 : 4, at, 105); }
                                if (! G.rock && vel[1][(size_t) at] > 0) put (2, at, vel[1][(size_t) at] - 10);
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
                const bool toms = G.rock || gi == 9 || gi == 10 || gi == 13 || gi == 14;   /* hip-hop, lo-fi, afro, amapiano, guitar music: toms and congas */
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
            }
            const int total = (int) vel[0].size();
            auto jobFor = [&] (int lane) { return lane == 2 && G.rock ? 8 : lane; };
            if (asNotes)
            {
                double at = start;
                for (auto* c : rack->getClips())
                    if (const double a = edit->tempoSequence.toBeats (c->getPosition().getStart()).inBeats(), b = edit->tempoSequence.toBeats (c->getPosition().getEnd()).inBeats(); a < at + len && b > at) at = bars::ceilTo (*edit, b);
                if (auto* c = addClip (*rack, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (len)))
                {
                    static const int note[] = { 36, 38, 39, 42, 46, 45, 37, 49, 51 }, tom[] = { 48, 47, 45, 41 };
                    c->setName (rname); ideaClips.add (c->itemID);
                    for (int lane = 0; lane < lanes; ++lane)
                        for (int s = 0; s < total; ++s)
                            if (const int v = vel[(size_t) lane][(size_t) s]; v > 0)
                                c->getSequence().addNote (lane == 5 ? tom[(s % 16) / 4] : note[jobFor (lane)], te::BeatPosition::fromBeats (s * 0.25), te::BeatDuration::fromBeats (0.2), v, 0, &edit->getUndoManager());
                    selectOnly (c); selectClip (c);
                }
            }
            else
            {
                sc->state.removeProperty ("d4wnOnce", nullptr);   /* an idea goes round */
                auto p = sc->getPattern (0);
                p.setNumNotes (total);
                p.clear();
                /* every row to the lane that does its job; a kit without that drum gets its neighbour */
                const int have = sc->getChannels().size();
                auto laneFor = [&] (int job) { for (int c = 0; c < have; ++c) if (jobOf (sc->getChannels()[c]->name.get(), sc->getChannels()[c]->noteNumber.get()) == job) return c; return -1; };
                static const int next[] = { 0, 1, 1, 8, 3, 6, 5, 4, 3 };
                std::vector<Array<int>> out ((size_t) have);
                for (int lane = 0; lane < lanes; ++lane)
                {
                    int c = laneFor (jobFor (lane));
                    if (c < 0) c = laneFor (next[jobFor (lane)]);
                    if (c < 0 && have >= 8 && lane < 7) c = lane;
                    if (c < 0) continue;
                    auto& v = out[(size_t) c]; if (v.isEmpty()) v.insertMultiple (0, 0, total);
                    for (int s = 0; s < total; ++s) v.set (s, jmax (v[s], vel[(size_t) lane][(size_t) s]));
                }
                for (int c = 0; c < have; ++c)
                {
                    bool any = false;
                    for (int s = 0; s < out[(size_t) c].size(); ++s) { if (out[(size_t) c][s] > 0) { p.setNote (c, s, true); any = true; } else out[(size_t) c].set (s, 100); }
                    if (any) p.setVelocities (c, out[(size_t) c]);
                }
            }
            if (! made1) rname = rack->getName();
            made.add (rname);
        }
    }

    /* ------------------------------------------------------------------- the melodic parts, one track each --- */
    te::MidiClip* lastClip = nullptr; te::AudioTrack* lastTrack = nullptr;

    /* guitar music on a guitar and a bass of ours, if they are there: with the amp the genre wants */
    enum Hands { someSynth, guitar, realBass };
    Hands hands = someSynth;                        /* what the part is played on: a guitar gets its key switches, a bass its low E */
    auto handsOf = [&] (const String& name) { const auto n = synthtips::squash (name); return n.startsWith ("LUFTGITARRE") || n.startsWith ("MOLLOCH") ? guitar : partFor (name) == ipBass ? realBass : someSynth; };
    auto newPart = [&] (int part, const char* partName, const String& sound) -> te::MidiClip* {
        te::AudioTrack* t = nullptr;
        double at = start;
        const bool ownOk = onto == part && mine != nullptr;
        std::unique_ptr<PluginDescription> real;
        if (! ownOk && G.rock) real = oursNamed (engine, part == ipBass ? "BRUMMB" : part == ipChords || part == ipLead || part == ipHook ? "LUFTGITARRE" : "-");
        hands = ownOk ? handsOf (myFit.name) : real != nullptr ? handsOf (real->name) : someSynth;
        if (ownOk)
        {
            t = mine;
            for (auto* cl : t->getClips())   /* no clip on top of yours: after the last one that is in the way */
            {
                const double a = edit->tempoSequence.toBeats (cl->getPosition().getStart()).inBeats(), b = edit->tempoSequence.toBeats (cl->getPosition().getEnd()).inBeats();
                if (a < at + len && b > at) at = bars::ceilTo (*edit, b);
            }
        }
        else
        {
            t = addTrack (real.get());
            if (t == nullptr) return nullptr;
            String n = String (G.name).toUpperCase() + " " + String (partName).toUpperCase();
            if (hasSec) n = String (G.name).toUpperCase() + " " + String (sectionNames[ch.section]).toUpperCase() + " " + String (partName).toUpperCase();
            t->setName (n);
            ideaTracks.add (t->itemID);
            /* (measured: the real drums are 8 dB louder than the guitar, and this is guitar music) */
            if (real != nullptr) if (auto* vol = t->getVolumePlugin()) vol->setVolumeDb (part == ipChords ? 3.0f : 1.5f);
            if (real != nullptr && part == ipBass) turnKnobs (*t, { { "mode", 0.5f }, { "pickup", 0.667f }, { "squeeze", 0.35f }, { "drive", 0.12f + 0.3f * G.drive } });
            else if (real != nullptr) turnKnobs (*t, { { "amp", G.amp }, { "gain", G.gain }, { "drive", G.drive }, { "squeeze", 0.2f }, { "hall", 0.12f }, { "double", part == ipChords ? 1.0f : 0.0f }, { "solo", part == ipChords ? 0.0f : 1.0f }, { "delay", part == ipChords ? 0.0f : 0.2f } });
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
        if (auto* c = newPart (ipChords, G.rock ? "Guitar" : "Chords", G.chords == cPad ? "SIGNATURE PAD" : "SIGNATURE POLY"))
        {
            auto add = adder (c, G.lazy);
            const Chords style = calmSec ? cPad : G.chords;
            int muted = -1;
            for (int bar = 0; bar < bars; ++bar)
            {
                const double b0 = bar * 4.0;
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                if (G.rock && ! calmSec)
                {
                    /* a guitar: root, fifth and octave from the low E on; a hand on the strings (palm mute) is a key switch on ours, short and soft elsewhere */
                    const int r = near (bc.root, 46);
                    auto hit = [&] (double b, double l, bool mute, int vel, int up = 0) {
                        double x = b0 + b;
                        if (hands == guitar && (int) mute != muted) { add (mute ? 25 : 24, x, 0.02, 100); muted = (int) mute; }
                        if (hands == guitar) x += 0.012;      /* (first the hand, then the pick) */
                        const int v1 = vel + rnd.nextInt (7) - 3;
                        add (r + up, x, mute ? jmin (l, 0.22) : l, v1); add (r + up + 7, x, mute ? jmin (l, 0.22) : l, v1 - 4);
                        if (! mute) add (r + up + 12, x, l, v1 - 6);
                    };
                    const bool turn = bar % 4 == 3;       /* the fourth bar opens up */
                    switch (G.chords)
                    {
                        case cRock8:  for (int e = 0; e < 8; ++e) { const bool open = e == 0 || e == 3 || e == 6 || energy == 2; hit (e * 0.5, open && (e == 3 || e == 6) ? 0.9 : 0.45, ! open, open ? 104 : 82); } break;
                        case cStabs:  hit (0.0, 0.9, false, 112); hit (1.5, 0.4, false, 100); hit (2.0, turn ? 1.9 : 0.9, false, 108); if (! turn) { hit (3.0, 0.2, true, 84); hit (3.5, 0.4, false, 100); } break;
                        case cPunk8:  for (int e = 0; e < 8; ++e) hit (e * 0.5, 0.46, false, e % 2 ? 94 : 108); break;
                        case cGrunge: hit (0.0, 0.7, false, 108); hit (0.75, 0.2, true, 80); hit (1.0, 0.2, true, 80); hit (1.5, 0.45, false, 98); hit (2.0, 0.7, false, 106); if (energy > 0) { hit (2.75, 0.2, true, 80); hit (3.0, 0.2, true, 80); } hit (3.5, 0.45, false, 98); break;
                        case cGallop: for (int q = 0; q < 4; ++q)
                                      {
                                          if (turn && q == 2) { hit (2.0, 1.9, false, 112); break; }
                                          hit (q, 0.4, ! (q == 0 && bar % 2 == 0), q == 0 ? 110 : 96); hit (q + 0.5, 0.2, true, 84); hit (q + 0.75, 0.2, true, 88);
                                      } break;
                        case cChug:   for (int s = 0; s < 16; ++s) if (G.lane[0][s] != '.' && G.lane[0][s] != '?' && ! (turn && s >= 8)) hit (s * 0.25, 0.22, s != 0 || bar % 2, s == 0 ? 112 : 98);
                                      if (turn) hit (2.0, 1.9, false, 114); break;
                        case cDoom:   hit (0.0, 1.45, false, 112); hit (1.5, 0.45, false, 94); hit (2.0, 0.95, false, 108); hit (3.0, 0.45, false, 98, 3); hit (3.5, 0.45, false, 98, turn ? 5 : 2); break;
                        case cIndie:
                        {
                            Array<int> hi; for (auto pc : bc.tones) hi.add (near (pc, 60)); hi.add (near (bc.root, 60) + 12);
                            const double at[] = { 0.0, 0.5, 0.75, 1.25, 1.5, 2.0, 2.5, 2.75, 3.25, 3.5 };
                            for (int k = 0; k < 10; ++k) if (k == 0 || k == 5 || rnd.nextFloat() < 0.75f * density + 0.1f) for (int i = 0; i < hi.size(); ++i) add (hi[i], b0 + at[k] + i * 0.008, 0.3, (k % 5 == 0 ? 102 : 84) + rnd.nextInt (9) - 4);
                            break;
                        }
                        default: break;
                    }
                    continue;
                }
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
                    default: break;
                }
            }
        }

    /* ----- pad: long and wide, always ----- */
    if (want (ipPad))
        if (auto* c = newPart (ipPad, "Pad", "SIGNATURE PAD"))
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
        if (auto* c = newPart (ipBass, "Bass", "SIGNATURE BASS"))
        {
            auto add = adder (c, G.lazy);
            const Bass style = calmSec ? bSub : G.bass;
            for (int bar = 0; bar < bars; ++bar)
            {
                const double b0 = bar * 4.0;
                const auto bc = barChord (bar, clipStart (c) + bar * BL);
                const int low = G.rock ? near (bc.root, 46) - (hands == realBass ? 12 : 0) : hands == realBass ? near (bc.root, 34) : 36 + bc.root;   /* C2 + root; a bass guitar goes down to its E */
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
                    case bRock8:   for (int e = 0; e < 8; ++e) add (e == 7 && bar % 2 ? fifth : low, b0 + e * 0.5, 0.45, e % 2 ? 92 : 108); break;
                    case bPick8:   for (int e = 0; e < 8; ++e) add (e == 6 && bar % 4 == 3 ? oct : e == 7 && bar % 4 == 3 ? fifth : low, b0 + e * 0.5, 0.42, e % 2 ? 98 : 108); break;
                    case bGallop:  for (int q = 0; q < 4; ++q) { if (bar % 4 == 3 && q == 2) { add (low, b0 + 2, 1.9, 110); break; } add (low, b0 + q, 0.42, 108); add (low, b0 + q + 0.5, 0.2, 90); add (low, b0 + q + 0.75, 0.2, 94); } break;
                    case bKick:    for (int s = 0; s < 16; ++s) if (G.lane[0][s] == 'x' && ! (bar % 4 == 3 && s >= 8)) add (low, b0 + s * 0.25, 0.22, s == 0 ? 114 : 102);
                                   if (bar % 4 == 3) add (low, b0 + 2, 1.9, 114); break;
                    case bRiff:    add (low, b0, 1.4, 110); add (low, b0 + 1.5, 0.45, 92); add (low, b0 + 2, 0.9, 106); add (low + 3, b0 + 3, 0.45, 98); add (low + (bar % 4 == 3 ? 5 : 2), b0 + 3.5, 0.45, 98); break;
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
        if (auto* c = newPart (ipLead, "Lead", G.leadSound))
            playMotif (c, G.leadStep, calmSec ? G.leadDensity * 0.6f : G.leadDensity, G.rock ? 69 : 74, 4.0, true);

    /* ----- hook: a short catchy figure, two beats, again and again ----- */
    if (want (ipHook))
        if (auto* c = newPart (ipHook, "Hook", G.leadSound))
            playMotif (c, jmin (0.5, G.leadStep), jmax (0.5f, G.leadDensity), 79, 2.0, true);

    /* ----- counter-melody: lower, slower, starts after the lead ----- */
    if (want (ipCounter))
        if (auto* c = newPart (ipCounter, "Counter", "SIGNATURE POLY"))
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
        if (auto* c = newPart (ipArp, "Arp", gi == 5 || gi == 12 ? "SIGNATURE SUPERSAW" : "SIGNATURE POLY"))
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
        if (auto* c = newPart (ipRiser, "Riser", "SIGNATURE SUPERSAW"))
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
    if (onto >= 0 && mine != nullptr) msg << " - on " + mine->getName();
    if (followLane) msg << " (follows your chord lane)";
    else msg << " (" << keyNames[keyRoot + 1] << (major ? " major" : " minor") << ")";
    if (ch.tempo) msg << ", " << String ((int) std::round (bpm())) << " BPM";
    msg << ". AGAIN: another one";
    say (msg);
    changed();
    return made.joinIntoString (", ");
}

/* a drum kit for guitar music on the K1T: kick with a beater, a snare with wires, two toms' worth of tom, a ride, a crash that rings */
void Session::applyRockKit (KitPlugin& k, bool metal)
{
    struct V { int note, m; float v[6]; };
    const V kit[8] = {
        { 36, kit::M_KICK,  { metal ? 0.44f : 0.40f, metal ? 0.24f : 0.34f, 0.55f, 0.40f, 0.32f, metal ? 0.90f : 0.72f } }, { 38, kit::M_SNARE, { 0.50f, 0.42f, 0.62f, 0.52f, 0.22f, 0.48f } },
        { 39, kit::M_METAL, { 0.92f, 0.46f, 0.34f, 0.36f, 0.14f, 0.40f } }, { 42, kit::M_METAL, { 0.80f, 0.09f, 0.52f, 0.52f, 0.36f, 0.58f } },
        { 46, kit::M_METAL, { 0.78f, 0.46f, 0.56f, 0.55f, 0.36f, 0.36f } }, { 45, kit::M_PERC,  { 0.36f, 0.46f, 0.24f, 0.24f, 0.40f, 0.46f } },
        { 37, kit::M_PERC,  { 0.86f, 0.07f, 0.60f, 0.52f, 0.08f, 0.72f } }, { 56, kit::M_METAL, { 0.70f, 0.86f, 0.68f, 0.70f, 0.46f, 0.26f } } };
    const KitPlugin::Together once (k);
    for (auto& x : kit)
    {
        k.setFlag (x.note, "machine", x.m);
        for (int j = 0; j < 6; ++j) k.setKnob (x.note, kit::MPITCH + j, x.v[j]);
    }
    k.ensurePad (39).setProperty ("name", "Ride", nullptr); k.ensurePad (56).setProperty ("name", "Crash", nullptr);
}

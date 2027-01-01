/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SAY IT: a long list of sentences, English and German, and what must come out of each. */
#include "../src/Say.h"
#include <cstdio>
using namespace say;

static int fails = 0, asked = 0;
static Track tr (const char* name, bool plays = false, unsigned more = 0) { Track t; t.name = String::fromUTF8 (name); t.kinds = kindsOf (t.name) | more; t.plays = plays; return t; }
/* the preview is what the user reads: it is what is checked. "?" = a question with these answers, "!" = refused with these words, "-" = left to the search */
static void check (const Song& s, const char* text, const char* want)
{
    ++asked;
    const auto a = understand (String::fromUTF8 (text), s);
    String got;
    if (a.state == Answer::nothing) got = "-";
    if (a.state == Answer::ready) got = a.text;
    if (a.state == Answer::problem) got = "! " + a.text;
    if (a.state == Answer::choose) { got = "?"; for (auto& c : a.choices) got << " [" << c.label << "]"; }
    const String w = String::fromUTF8 (want);
    const bool ok = w.endsWith ("...") ? got.startsWith (w.dropLastCharacters (3)) : got == w;
    if (! ok) { ++fails; std::printf ("FAILED  %s\n   want  %s\n   got   %s\n", text, want, got.toRawUTF8()); }
    if (a.state == Answer::ready && a.actions.empty()) { ++fails; std::printf ("FAILED  %s: ready, but nothing to do\n", text); }
}

int main()
{
    /* a recorded song: every drum has its track */
    Song s;
    for (auto& t : { tr ("KICK"), tr ("SNARE"), tr ("HATS"), tr ("BASS", true), tr ("LEAD", true), tr ("PAD", true), tr ("LEAD VOX"), tr ("BACKING VOX"), tr ("Gitarre links") }) s.tracks.push_back (t);
    { Track fx = tr ("FX REVERB"); fx.fx = true; fx.kinds = 0; s.tracks.push_back (fx); }
    s.tracks[4].instrument = "F1VE"; s.tracks[3].db = -3; s.tracks[5].reverb = 0.3f;
    s.effects = { "TIMEZONE", "SCHALL&RAUM", "KLEBSTOFF", "Pro-Q 3", "Delay" };
    s.genreOf = [] (const String& t) { return t.contains ("dnb") ? String ("DRUM AND BASS") : t.contains ("techno") ? String ("TECHNO") : String ("HOUSE"); };
    s.selected = 5;
    auto c = [&s] (const char* t, const char* w) { check (s, t, w); };

    /* the six examples */
    c ("group drums", "Groups KICK, SNARE, HATS as DRUMS");
    /* the examples in the manual */
    c ("group kick, snare and hats", "Groups KICK, SNARE, HATS as DRUMS");
    c ("duck the bass to the kick", "Ducks BASS whenever KICK plays");
    c ("mute alles ausser drums", "Mutes BASS, LEAD, PAD, LEAD VOX, BACKING VOX, Gitarre links");
    c ("reverb on the vocals", "Sends LEAD VOX, BACKING VOX to the reverb, 30 %");
    c ("duck bass to kick", "Ducks BASS whenever KICK plays");
    c ("mute vocals", "Mutes LEAD VOX, BACKING VOX");
    c ("rename track 3 to lead", "Renames HATS to lead");
    c ("tempo 128", "Sets the tempo from 120 to 128 BPM");
    c ("reverb on the lead", "? [LEAD] [LEAD VOX] [Both: LEAD, LEAD VOX]");

    /* group */
    c ("group the drums", "Groups KICK, SNARE, HATS as DRUMS");
    c ("Group kick, snare and hats", "Groups KICK, SNARE, HATS as DRUMS");
    c ("group kick snare hats", "Groups KICK, SNARE, HATS as DRUMS");
    c ("group kick & snare as Punch", "Groups KICK, SNARE as Punch");
    c ("group tracks 1, 2 and 4", "Groups KICK, SNARE, BASS as GROUP");
    c ("group the vocals", "Groups LEAD VOX, BACKING VOX as VOCALS");
    c ("put the drums in a group", "Groups KICK, SNARE, HATS as DRUMS");
    c ("drums gruppieren", "Groups KICK, SNARE, HATS as DRUMS");
    c ("gruppiere Schlagzeug", "Groups KICK, SNARE, HATS as DRUMS");
    c ("gruppiere Kick und Snare als Punch", "Groups KICK, SNARE as Punch");
    c ("fasse die Drums zusammen", "Groups KICK, SNARE, HATS as DRUMS");
    c ("group synths", "Groups LEAD, PAD as SYNTHS");
    c ("group bass", "! Only BASS fits, a group needs two");
    c ("group", "! Group which tracks?...");
    c ("group cello", "! No track is called \"cello\"");
    c ("group kick and fx reverb", "! FX REVERB belongs to all channels...");
    c ("ungroup drums", "! There is no group in this song");

    /* duck */
    c ("duck the bass under the kick", "Ducks BASS whenever KICK plays");
    c ("sidechain bass to kick", "Ducks BASS whenever KICK plays");
    c ("side chain the pad to the kick", "Ducks PAD whenever KICK plays");
    c ("sidechain from kick on bass", "Ducks BASS whenever KICK plays");
    c ("sidechain vom Kick auf den Bass", "Ducks BASS whenever KICK plays");
    c ("ducke den Bass zum Kick", "Ducks BASS whenever KICK plays");
    c ("ducke Bass und Pad auf den Kick", "Ducks BASS, PAD whenever KICK plays");
    c ("Bass ducken", "Ducks BASS whenever KICK plays");
    c ("duck bass", "Ducks BASS whenever KICK plays");
    c ("duck bass to the bass drum", "Ducks BASS whenever KICK plays");
    c ("duck pad to the backing vox", "Ducks PAD whenever BACKING VOX plays");
    c ("duck pad to vocals", "? [LEAD VOX] [BACKING VOX]");
    c ("duck synths to the tempo", "Ducks LEAD, PAD on every beat of the song");
    c ("sidechain kick to bass", "? [BASS dips when KICK plays] [KICK dips when BASS plays]");
    c ("duck bass to bass", "! A track can't duck to itself");
    c ("duck everything to kick", "Ducks SNARE, HATS, BASS, LEAD, PAD, LEAD VOX, BACKING VOX, Gitarre links whenever KICK plays");
    c ("stop ducking bass", "Stops the ducking on BASS");
    c ("ducking aus bass", "Stops the ducking on BASS");
    c ("bass nicht mehr ducken", "Stops the ducking on BASS");
    c ("pump", "-");

    /* mute, solo */
    c ("mute the kick", "Mutes KICK");
    c ("mute kick and snare", "Mutes KICK, SNARE");
    c ("mute", "Mutes PAD");
    c ("mute this", "Mutes PAD");
    c ("mute it", "Mutes PAD");
    c ("mute f1ve", "Mutes LEAD");
    c ("mute track 1", "Mutes KICK");
    c ("mute tracks 1 and 2", "Mutes KICK, SNARE");
    c ("mute track 12", "! There is no track 12, the song has 9");
    c ("mute everything", "Mutes all 9 tracks");
    c ("mute everything except the vocals", "Mutes KICK, SNARE, HATS, BASS, LEAD, PAD, Gitarre links");
    c ("alles stumm außer Bass", "Mutes KICK, SNARE, HATS, LEAD, PAD, LEAD VOX, BACKING VOX, Gitarre links");
    c ("mute all synths", "Mutes LEAD, PAD");
    c ("mute lead vocals", "Mutes LEAD VOX");
    c ("mute lead vox", "Mutes LEAD VOX");
    c ("mute the vocal", "? [LEAD VOX] [BACKING VOX] [Both: LEAD VOX, BACKING VOX]");
    c ("mute backing", "Mutes BACKING VOX");
    c ("mute voc", "Mutes LEAD VOX, BACKING VOX");
    c ("mute kick drum", "Mutes KICK");
    c ("mute hihat", "Mutes HATS");
    c ("mute the hi hats", "Mutes HATS");
    c ("mute snaer", "? [SNARE]");
    c ("mute trombone", "! No track is called \"trombone\"");
    c ("mute piano", "! There is no track for \"piano\" in this song");
    c ("Gesang stumm", "Mutes LEAD VOX, BACKING VOX");
    c ("schalte die Drums stumm", "Mutes KICK, SNARE, HATS");
    c ("mach den Bass stumm", "Mutes BASS");
    c ("mach den Bass aus", "Mutes BASS");
    c ("mute die Gitarre", "Mutes Gitarre links");
    c ("mute gitarre links", "Mutes Gitarre links");
    c ("mute the guitar", "Mutes Gitarre links");
    c ("turn off the drums", "Mutes KICK, SNARE, HATS");
    c ("unmute vocals", "Unmutes LEAD VOX, BACKING VOX");
    c ("vocals nicht mehr stumm", "Unmutes LEAD VOX, BACKING VOX");
    c ("mute off for the bass", "Unmutes BASS");
    c ("solo bass", "Solos BASS");
    c ("solo drums and bass", "Solos KICK, SNARE, HATS, BASS");
    c ("Bass solo", "Solos BASS");
    c ("unsolo", "Solo off everywhere");
    c ("solo aus", "Solo off everywhere");
    c ("unsolo bass", "Solo off: BASS");

    /* names */
    c ("rename bass to Sub Bass", "Renames BASS to Sub Bass");
    c ("rename track 9 to Guitar L", "Renames Gitarre links to Guitar L");
    c ("rename this to Strings", "Renames PAD to Strings");
    c ("rename to Strings", "Renames PAD to Strings");
    c ("call track 3 Hi Hat", "Renames HATS to Hi Hat");
    c ("call the bass Growl", "Renames BASS to Growl");
    c ("benenne Spur 3 in Becken um", "Renames HATS to Becken");
    c ("nenne den Bass Brummer", "Renames BASS to Brummer");
    c ("Spur 2 umbenennen in Knall", "Renames SNARE to Knall");
    c ("rename bass to mute and solo", "Renames BASS to mute and solo");
    c ("rename bass", "! Rename BASS to what?");
    c ("rename drums to x", "! One track at a time: KICK, SNARE, HATS");
    c ("rename lead to Hook", "? [LEAD] [LEAD VOX] [Both: LEAD, LEAD VOX]");

    /* tempo */
    c ("128 bpm", "Sets the tempo from 120 to 128 BPM");
    c ("128bpm", "Sets the tempo from 120 to 128 BPM");
    c ("set the tempo to 174", "Sets the tempo from 120 to 174 BPM");
    c ("Tempo auf 127,5", "Sets the tempo from 120 to 127.50 BPM");
    c ("tempo 127.5", "Sets the tempo from 120 to 127.50 BPM");
    c ("4 bpm faster", "Sets the tempo from 120 to 124 BPM");
    c ("5 bpm langsamer", "Sets the tempo from 120 to 115 BPM");
    c ("tempo +3", "Sets the tempo from 120 to 123 BPM");
    c ("tempo", "! Which tempo?...");
    c ("tempo 20", "! 20 BPM is out of reach: 40 to 300");
    c ("tempo 120", "! The song already has 120 BPM");
    c ("faster", "! How much?...");
    c ("tap tempo", "-");

    /* reverb, delay, effects */
    c ("reverb on bass", "Sends BASS to the reverb, 30 %");
    c ("add some reverb to the snare", "Sends SNARE to the reverb, 30 %");
    c ("Hall auf die Snare", "Sends SNARE to the reverb, 30 %");
    c ("mehr Hall auf das Pad", "More reverb on PAD: 30 % to 45 %");
    c ("less reverb on pad", "Less reverb on PAD: 30 % to 15 %");
    c ("40% reverb on vocals", "Sends LEAD VOX, BACKING VOX to the reverb, 40 %");
    c ("reverb on pad", "! PAD already has reverb (30 %)...");
    c ("no reverb on the pad", "Takes the reverb off PAD");
    c ("remove reverb from pad", "Takes the reverb off PAD");
    c ("kein Hall auf dem Pad", "Takes the reverb off PAD");
    c ("no reverb on bass", "! BASS has no reverb");
    c ("delay on the snare", "Sends SNARE to the delay, 30 %");
    c ("Echo auf die Snare", "Sends SNARE to the delay, 30 %");
    c ("reverb on fx reverb", "! FX REVERB is where the reverb lives...");
    c ("timezone on the snare", "Puts TIMEZONE on SNARE");
    c ("schall&raum auf den bass", "Puts SCHALL&RAUM on BASS");
    c ("put pro-q 3 on the bass", "Puts Pro-Q 3 on BASS");
    c ("klebstoff on drums", "Puts KLEBSTOFF on KICK, SNARE, HATS");
    c ("reverb", "-");
    c ("timezone", "-");

    /* level, pan */
    c ("bass louder", "Turns up BASS by 2 dB (-3 dB to -1 dB)");
    c ("Bass lauter", "Turns up BASS by 2 dB (-3 dB to -1 dB)");
    c ("bass 3 db louder", "Turns up BASS by 3 dB (-3 dB to 0 dB)");
    c ("Bass 1,5 dB leiser", "Turns down BASS by 1.5 dB (-3 dB to -4.5 dB)");
    c ("mach die Drums leiser", "Turns down KICK, SNARE, HATS by 2 dB");
    c ("turn down the vocals by 4 db", "Turns down LEAD VOX, BACKING VOX by 4 dB");
    c ("turn up the bass", "Turns up BASS by 2 dB (-3 dB to -1 dB)");
    c ("bass -3db", "Turns down BASS by 3 dB (-3 dB to -6 dB)");
    c ("volume of bass to -6", "Sets BASS to -6 dB");
    c ("bass to -6 db", "Sets BASS to -6 dB");
    c ("Lautstärke Bass auf -10 dB", "Sets BASS to -10 dB");
    c ("pan guitar 30 left", "Pans Gitarre links 30 % to the left");
    c ("pan hats right", "Pans HATS 50 % to the right");
    c ("Hats nach rechts", "Pans HATS 50 % to the right");
    c ("pan hats to the center", "Pans HATS to the centre");
    c ("pan hats", "! Where to?...");

    /* tracks */
    c ("select bass", "Selects BASS");
    c ("delete the pad", "Deletes PAD");
    c ("lösche Spur 6", "Deletes PAD");
    c ("delete everything", "! That would be every track of the song...");
    c ("delete", "! Delete which track?");
    c ("new audio track", "Adds an audio track");
    c ("neue Audiospur namens Bläser", "Adds an audio track called Bläser");
    c ("add a synth track called Growl", "Adds a synth track (4AM) called Growl");

    /* IDEA */
    c ("make a techno bass", "IDEA writes BASS in the style of TECHNO");
    c ("mach mir einen dnb bass", "IDEA writes BASS in the style of DRUM AND BASS");
    c ("write house chords", "IDEA writes CHORDS in the style of HOUSE");
    c ("erstelle Techno Schlagzeug", "IDEA writes DRUMS in the style of TECHNO");

    /* the way people talk (1.1.2027, two blind rounds of sentences nobody had seen while the rules were written) */
    c ("lösch das Cello", "! No track is called \"Cello\"");
    c ("schmeiß die Percussion raus", "! There is no track for \"Percussion\" in this song");
    c ("delete silence", "-");
    c ("get rid of the hats", "Deletes HATS");
    c ("delete the hats foobar", "! I don't know \"foobar\"");
    c ("solo grad kick und bass", "Solos KICK, BASS");
    c ("group kick, snare n hats pls", "Groups KICK, SNARE, HATS as DRUMS");
    c ("group both vocal tracks", "Groups LEAD VOX, BACKING VOX as VOCALS");
    c ("TIMEZONE auf die lead vox legen", "Puts TIMEZONE on LEAD VOX   (I don't know \"legen\")");
    c ("TIMEZONE lecker auf lead vox legen", "! I don't know \"lecker\", \"legen\"");
    c ("mute foobar and kick", "! No track is called \"foobar\"");
    c ("nur drums und bass hören", "Solos KICK, SNARE, HATS, BASS");
    c ("I just want to hear drums and bass for a moment", "Solos KICK, SNARE, HATS, BASS");
    c ("i dont wanna hear the guitar right now", "Mutes Gitarre links");
    c ("I can't hear the singer over the guitar", "Turns up LEAD VOX by 3 dB (0 dB to +3 dB)");
    c ("the guitar gets buried", "Turns up Gitarre links by 3 dB (0 dB to +3 dB)");
    c ("mach den Bass weg", "Mutes BASS");
    c ("mach den Bass fetter", "-");      /* the bass that is there, not a new one */
    c ("hats zu laut", "Turns down HATS by 2 dB (0 dB to -2 dB)");
    c ("snare too quiet", "Turns up SNARE by 2 dB (0 dB to +2 dB)");
    c ("snare nicht laut genug", "Turns up SNARE by 2 dB (0 dB to +2 dB)");
    c ("nicht so laut die Gitarre", "Turns down Gitarre links by 2 dB (0 dB to -2 dB)");
    c ("make the snare half as loud", "Turns down SNARE by 6 dB (0 dB to -6 dB)");
    c ("too much bass", "Turns down BASS by 2 dB (-3 dB to -5 dB)");
    c ("turn the bass down to -12 db", "Sets BASS to -12 dB");
    c ("die Hi-Hats nerven, leiser, aber nicht ganz weg", "Turns down HATS by 2 dB (0 dB to -2 dB)");
    c ("mute everything but not the kick", "Mutes SNARE, HATS, BASS, LEAD, PAD, LEAD VOX, BACKING VOX, Gitarre links");
    c ("unmute everything on the bass", "Unmutes BASS");
    c ("Gitarre links lauter", "Turns up Gitarre links by 2 dB (0 dB to +2 dB)");      /* "links" belongs to the name */
    c ("schieb die Gitarre links ganz nach rechts", "Pans Gitarre links 100 % to the right");
    c ("pan guitar hard left", "Pans Gitarre links 100 % to the left");
    c ("pan Gitarre links to -60", "Pans Gitarre links 60 % to the left");
    c ("snare wieder mittig", "Pans SNARE to the centre");
    c ("half the tempo", "Sets the tempo from 120 to 60 BPM");
    c ("halftime feel, halve the tempo", "Sets the tempo from 120 to 60 BPM");
    c ("bring the tempo down to 90", "Sets the tempo from 120 to 90 BPM");
    c ("mach den Song ein kleines bisschen schneller", "Sets the tempo from 120 to 124 BPM");
    c ("put the backing vox far away in a huge room", "Sends BACKING VOX to the reverb, 50 %");
    c ("zu viel Hall auf dem Pad", "Less reverb on PAD: 30 % to 15 %");
    c ("lead vox reverb 15", "Sends LEAD VOX to the reverb, 15 %");
    c ("PAD knochentrocken", "Takes the reverb off PAD");
    c ("der Bass und die Kick kämpfen gegeneinander", "Ducks BASS whenever KICK plays");
    c ("mach Platz für den Kick im Bass", "Ducks BASS whenever KICK plays");
    c ("jedesmal wenn die kick kommt soll das pad kurz wegtauchen", "Ducks PAD whenever KICK plays");
    c ("lead vox and pad are fighting", "Ducks PAD whenever LEAD VOX plays");
    c ("bass soll nicht mehr wegducken", "Stops the ducking on BASS");
    c ("die Stimme vom Sänger klingt total dumpf", "Opens ASSIST for LEAD VOX...");
    c ("the kick is way too boomy", "Opens ASSIST for KICK...");
    c ("the vocals sound dull", "? [LEAD VOX] [BACKING VOX]");
    c ("everything sounds muddy", "! ASSIST listens to one channel at a time...");
    for (auto* q : { "mud", "room", "space", "hall", "loud", "more", "speed", "far away", "can you hear me", "way out", "low cut" }) c (q, "-");

    /* two at once */
    c ("bass lauter und pad leiser", "Turns up BASS by 2 dB (-3 dB to -1 dB), then turns down PAD by 2 dB (0 dB to -2 dB)");
    c ("mute the bass and pan it left", "Mutes BASS, then pans BASS 50 % to the left");
    c ("schieb die Gitarre ganz nach rechts und nenn sie Gitarre rechts", "Pans Gitarre links 100 % to the right, then renames Gitarre links to Gitarre rechts");
    c ("everything with a voice in it 3 dB down, then put those in a group", "Turns down LEAD VOX, BACKING VOX by 3 dB, then groups LEAD VOX, BACKING VOX as VOCALS");
    c ("Stell den Bass stumm und lass mich die Gitarre allein hören", "Mutes BASS, then solos Gitarre links");
    c ("reverb and delay on the snare", "Sends SNARE to the reverb, 30 %, then sends SNARE to the delay, 30 %");
    c ("rename bass to mute and solo", "Renames BASS to mute and solo");
    c ("mute drums and solo bass", "Mutes KICK, SNARE, HATS, then solos BASS");
    c ("gruppiere Drums und ducke Bass zum Kick", "Groups KICK, SNARE, HATS as DRUMS, then ducks BASS whenever KICK plays");
    c ("tempo 140, mute vocals", "Sets the tempo from 120 to 140 BPM, then mutes LEAD VOX, BACKING VOX");

    /* what the search is for stays with the search */
    for (auto* t : { "", " ", "export", "undo", "save", "herzrasen", "click", "chords", "loop", "find plugins", "new track: herzrasen", "bass", "drums", "mastering", "quantize clips", "chord set", "record", "import audio", "audio track", "bounce the selected track" }) c (t, "-");

    /* a drum machine: its kick is a pad, not a track */
    Song m;
    { Track b = tr ("BEAT", true); b.rack = true; b.kinds |= kDrums; m.tracks.push_back (b); }
    for (auto& t : { tr ("BASS 1", true), tr ("BASS 2", true), tr ("SYNTH 3", true), tr ("AUDIO 4") }) m.tracks.push_back (t);
    m.groups = { "LOW END" }; m.tracks[1].group = m.tracks[2].group = 0;
    auto d = [&m] (const char* t, const char* w) { check (m, t, w); };
    d ("duck bass 1 to kick", "Ducks BASS 1 on every kick of BEAT");
    d ("duck bass to kick", "? [BASS 1] [BASS 2] [Both: BASS 1, BASS 2]");
    d ("duck basses to kick", "Ducks BASS 1, BASS 2 on every kick of BEAT");
    d ("duck synth 3 to the beat", "Ducks SYNTH 3 on every hit of BEAT");
    d ("duck synth 3", "Ducks SYNTH 3 on every kick of BEAT");
    d ("mute drums", "Mutes BEAT");
    d ("mute the kick", "! The kick is a pad inside BEAT, not a track of its own");
    d ("mute bass", "? [BASS 1] [BASS 2] [Both: BASS 1, BASS 2]");
    d ("mute all bass", "Mutes BASS 1, BASS 2");
    d ("mute low end", "Mutes BASS 1, BASS 2");
    d ("ungroup low end", "Takes the group LOW END apart: BASS 1, BASS 2 stay");
    d ("ungroup", "Takes the group LOW END apart: BASS 1, BASS 2 stay");
    d ("Gruppe auflösen", "Takes the group LOW END apart: BASS 1, BASS 2 stay");
    d ("group basses", "! They are already together in LOW END");
    d ("group drums", "! Only BEAT fits, a group needs two");
    d ("mute", "! Which track?");
    d ("mute this", "! No track is selected");
    d ("mute audio 4", "Mutes AUDIO 4");
    d ("kick and bass 1 are fighting", "Ducks BASS 1 on every kick of BEAT");
    d ("synth 3 3 db louder", "Turns up SYNTH 3 by 3 dB (0 dB to +3 dB)");

    /* an answer to a question leads to the right plan */
    {
        auto a = understand ("duck bass to kick", m);
        if (a.choices.size() != 3 || a.choices[1].actions.size() != 1 || a.choices[1].actions[0].tracks != std::vector<int> { 2 } || a.choices[2].actions[0].tracks.size() != 2) { ++fails; std::printf ("FAILED  the answer to a question\n"); }
        m.tracks.push_back (tr ("KICK LAYER"));      /* two questions in a row: which bass, which kick */
        a = understand ("duck bass to kick", m);
        if (a.state != Answer::choose || ! a.choices[0].actions.empty()) { ++fails; std::printf ("FAILED  two questions: the first\n"); }
        else
        {
            auto b = understand ("duck bass to kick", m, a.choices[0].picks);
            if (b.state != Answer::choose || b.choices.size() != 2 || b.choices[1].actions.size() != 1 || b.choices[1].actions[0].source != 5 || b.choices[1].actions[0].tracks != std::vector<int> { 1 } || b.choices[0].actions[0].duckTo != toKick) { ++fails; std::printf ("FAILED  two questions: the second (%s)\n", b.text.toRawUTF8()); }
        }
    }
    /* nonsense must never crash or do something */
    {
        juce::Random r (4); const char* w[] = { "mute", "the", "bass", "to", "group", ",", "and", "3", "track", "duck", "rename", "except", "all", "-", "+", "%", "db", "reverb", "auf", "kick", "\xc3\xa4", "solo", "tempo", "off", "in", "pan", "left", "make", "delete", "call" };
        for (int i = 0; i < 60000; ++i)
        {
            String t; for (int k = r.nextInt (9); k >= 0; --k) t << String::fromUTF8 (w[r.nextInt (juce::numElementsInArray (w))]) << (r.nextInt (7) == 0 ? "" : " ");
            auto a = understand (t, r.nextBool() ? s : m);
            for (auto& x : a.actions) for (int k : x.tracks) if (k < 0 || k >= 10) { ++fails; std::printf ("FAILED  track out of range: %s\n", t.toRawUTF8()); }
            if (a.state == Answer::ready && a.text.isEmpty()) { ++fails; std::printf ("FAILED  ready without a word: %s\n", t.toRawUTF8()); }
        }
        Song empty; understand ("mute everything", empty); understand ("group drums", empty); understand ("duck", empty);
    }
    std::printf ("say: %d sentences, %d failed\n", asked, fails);
    return fails == 0 ? 0 : 1;
}

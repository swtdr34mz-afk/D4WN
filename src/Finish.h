/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* F1N1SH: a whole song from one loop - the plan. Plain C++ (tests/finish_test.cpp); SongFinish.cpp writes it down.
 * The song is a row of blocks. Every block says which tracks play, on drums also which parts of the kit. The loop itself
 * is what the drop / chorus sounds like; everything else is that loop with something held back. */
#pragma once
#include <algorithm>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace finish
{
    enum Role { drums, bass, chords, lead, voice, other, numRoles };
    enum Lane { kick = 1, snare = 2, hat = 4, perc = 8, kit = 15 };
    enum Form { club, song, brief, slow, numForms };
    inline const char* roleName (int r) { static const char* n[] = { "DRUMS", "BASS", "CHORDS", "LEAD", "VOICE", "OTHER" }; return n[std::clamp (r, 0, (int) numRoles - 1)]; }
    inline const char* formName (int f) { static const char* n[] = { "CLUB", "SONG", "SHORT", "SLOW" }; return n[std::clamp (f, 0, (int) numForms - 1)]; }

    struct Track
    {
        std::string name;
        int role = other;
        int lanes = 0;          /* drums: what its pattern has in it; 0 = can't be taken apart (a drum loop as audio) */
    };
    struct Block
    {
        std::string name;
        int bars = 8;
        std::vector<int> on;    /* per track: 0 silent; drums: the lanes that play; others 1 */
        bool cut = false;       /* the drums stop for the last bar, so the next part hits */
    };
    struct Plan
    {
        std::vector<Block> blocks;
        int bars() const { int n = 0; for (auto& b : blocks) n += b.bars; return n; }
    };

    /* what a drum voice is, from its name or its GM note */
    inline int laneOf (std::string n, int note)
    {
        for (auto& c : n) c = (char) std::tolower ((unsigned char) c);
        auto has = [&] (const char* w) { return n.find (w) != std::string::npos; };
        if (has ("kick") || has ("bass drum") || n == "bd" || n == "bd1" || n == "bd2") return kick;
        if (has ("snare") || has ("clap") || has ("rim") || n == "sd" || n == "cp" || n == "rs") return snare;
        if (has ("hat") || has ("cymb") || has ("ride") || has ("crash") || has ("shak") || n == "ch" || n == "oh" || n == "hh") return hat;
        if (! n.empty() && ! (n[0] >= '0' && n[0] <= '9')) return perc;
        if (note == 35 || note == 36) return kick;
        if (note >= 37 && note <= 40) return snare;
        if (note == 42 || note == 44 || note == 46 || note == 49 || note == 51 || note == 53 || note == 57 || note == 59 || note == 70 || note == 82) return hat;
        return perc;
    }
    inline int roleOf (std::string n)
    {
        for (auto& c : n) c = (char) std::tolower ((unsigned char) c);
        auto has = [&] (std::initializer_list<const char*> ws) { for (auto* w : ws) if (n.find (w) != std::string::npos) return true; return false; };
        if (has ({ "voc", "vox", "voice", "sing", "rap", "choir" })) return voice;
        if (has ({ "bassdrum", "bass drum", "drum", "beat", "kick", "snare", "hat", "clap", "perc" })) return drums;
        if (has ({ "bass", "sub", "808", "303" })) return bass;
        if (has ({ "pad", "chord", "key", "piano", "string", "organ", "rhodes", "drone", "brass" })) return chords;
        if (has ({ "lead", "arp", "pluck", "melod", "hook", "solo", "bell", "flute", "sax", "guitar", "gtr" })) return lead;
        return other;
    }

    struct Part { const char* name; int kit, roles, either; };   /* either: one of these roles, which one changes with the version */
    constexpr int R (int r) { return 1 << r; }
    constexpr int everything = (1 << numRoles) - 1;

    inline std::vector<Part> parts (int form)
    {
        const int all = everything;
        switch (form)
        {
            case song: return {
                { "INTRO",  0,                  0,                      R (chords) | R (lead) | R (other) },
                { "VERSE",  kick | snare | hat, R (bass) | R (voice),   0 },
                { "VERSE",  kick | snare | hat, R (bass) | R (voice) | R (chords), 0 },
                { "CHORUS", kit, all, 0 }, { "CHORUS", kit, all, 0 },
                { "VERSE",  kick | hat,         R (bass) | R (voice),   R (lead) | R (other) },
                { "VERSE",  kick | snare | hat, R (bass) | R (voice) | R (chords), 0 },
                { "CHORUS", kit, all, 0 }, { "CHORUS", kit, all, 0 },
                { "BRIDGE", 0,                  R (chords) | R (voice), R (lead) | R (bass) },
                { "CHORUS", kit, all, 0 }, { "CHORUS", kit, all, 0 },
                { "OUTRO",  hat,                R (chords),             R (lead) | R (other) } };
            case brief: return {
                { "HOOK",  kit, all, 0 },
                { "VERSE", kick | snare | hat,  R (bass) | R (voice),   R (chords) | R (other) },
                { "DROP",  kit, all, 0 },
                { "BREAK", 0,                   R (chords) | R (voice), R (lead) | R (other) },
                { "DROP",  kit, all, 0 } };
            case slow: return {
                { "OPEN",   0,            R (chords),              0 },
                { "OPEN",   0,            R (chords) | R (other),  0 },
                { "GROW",   hat,          R (chords) | R (other),  R (lead) | R (voice) },
                { "GROW",   hat | perc,   R (chords) | R (other) | R (bass), R (lead) | R (voice) },
                { "FULL",   kit, all, 0 }, { "FULL", kit, all, 0 },
                { "FALL",   hat | perc,   R (chords) | R (lead) | R (voice), 0 },
                { "FULL",   kit, all, 0 },
                { "CLOSE",  hat,          R (chords) | R (other),  0 },
                { "CLOSE",  0,            R (chords),              0 } };
            default: return {
                { "INTRO", kick | perc,        0,                      0 },
                { "INTRO", kick | hat | perc,  0,                      R (other) | R (bass) },
                { "BUILD", kick | hat | perc,  R (bass),               R (other) | R (chords) },
                { "BUILD", kit,                R (bass) | R (chords) | R (other), 0 },
                { "DROP",  kit, all, 0 }, { "DROP", kit, all, 0 },
                { "BREAK", 0,                  R (voice),              R (chords) | R (lead) | R (other) },
                { "BREAK", hat,                R (chords) | R (lead) | R (voice), 0 },
                { "DROP",  kit, all, 0 }, { "DROP", kit, all, 0 },
                { "OUTRO", kick | hat | perc,  R (bass),               0 },
                { "OUTRO", kick | hat,         0,                      0 } };
        }
    }
    inline bool peak (const std::string& n) { return n == "DROP" || n == "CHORUS" || n == "FULL" || n == "HOOK"; }

    /* a block is the loop, repeated until it is at least 8 bars */
    inline int blockBars (int loopBars) { const int l = std::max (1, loopBars); int n = l; while (n < 8) n += l; return n; }

    inline Plan plan (int form, int loopBars, const std::vector<Track>& tracks, uint32_t version)
    {
        std::mt19937 rng (version * 7919u + 13u);
        const auto ps = parts (form);
        const int bars = blockBars (loopBars);
        int have = 0;
        for (auto& t : tracks) have |= R (t.role);
        /* two leads (basses, pads ...): one of them waits until the second peak, so the song still has something to give */
        std::vector<bool> late (tracks.size(), false);
        for (int r = bass; r < numRoles; ++r)
        {
            std::vector<size_t> same;
            for (size_t i = 0; i < tracks.size(); ++i) if (tracks[i].role == r) same.push_back (i);
            if (same.size() < 2) continue;
            const size_t now = version == 0 ? 0 : rng() % same.size();
            for (size_t k = 0; k < same.size(); ++k) if (k != now && (k % 2 == 1 || same.size() == 2 || now % 2 == 1)) { late[same[k]] = true; if (same.size() == 2) break; }
        }
        Plan out;
        int peaks = 0;
        for (size_t i = 0; i < ps.size(); ++i)
        {
            const auto& p = ps[i];
            const bool nextSame = i + 1 < ps.size() && std::string (ps[i + 1].name) == p.name;
            const int which = (int) (rng() % 3);
            if (peak (p.name) && (i == 0 || std::string (ps[i - 1].name) != p.name)) ++peaks;
            if (bars > 8 && nextSame) continue;          /* a long loop: every part once instead of twice */
            Block b;
            b.name = p.name;
            b.bars = bars;
            int roles = p.roles;
            {
                std::vector<int> options;
                for (int r = 0; r < numRoles; ++r) if ((p.either & R (r) & have) != 0) options.push_back (r);
                if (! options.empty()) roles |= R (options[version == 0 ? 0 : (size_t) which % options.size()]);
            }
            b.on.resize (tracks.size(), 0);
            const auto fill = [&] (bool withLate) {
                bool any = false;
                for (size_t t = 0; t < tracks.size(); ++t)
                {
                    const auto& tr = tracks[t];
                    if (tr.role == drums) b.on[t] = tr.lanes == 0 ? ((p.kit & kick) != 0 ? (int) kit : 0) : (p.kit & tr.lanes);
                    else b.on[t] = (roles & R (tr.role)) != 0 && (withLate || ! late[t]) ? 1 : 0;
                    any = any || b.on[t] != 0;
                }
                return any;
            };
            if (! fill (peaks >= 2 || form == brief))
            {
                /* nothing of that is in this loop: never a hole in the song - the calmest thing there is plays */
                static const int calm[] = { chords, other, voice, lead, bass, drums };
                for (int r : calm)
                    if ((have & R (r)) != 0)
                    {
                        for (size_t t = 0; t < tracks.size(); ++t)
                            if (tracks[t].role == r)
                            {
                                if (r != drums) { b.on[t] = 1; break; }
                                const int l = tracks[t].lanes;
                                b.on[t] = l == 0 ? (int) kit : (l & (hat | perc)) != 0 ? (l & (hat | perc)) : l;
                            }
                        break;
                    }
            }
            out.blocks.push_back (std::move (b));
        }
        for (size_t i = 0; i + 1 < out.blocks.size(); ++i)
        {
            auto& b = out.blocks[i];
            if (! peak (out.blocks[i + 1].name) || peak (b.name)) continue;
            bool rest = false, beat = false;             /* only if something else keeps going */
            for (size_t t = 0; t < tracks.size(); ++t) if (b.on[t] != 0) (tracks[t].role == drums ? beat : rest) = true;
            b.cut = beat && rest;
        }
        return out;
    }
}

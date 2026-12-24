/* F1N1SH: every form with every line-up is a song without holes, the loop is the peak, versions differ */
#include "../src/Finish.h"
#include <cstdio>
#include <set>
using namespace finish;
static int bad = 0;
static void expect (bool ok, const char* what) { if (! ok) { std::printf ("FAILED: %s\n", what); ++bad; } }
int main()
{
    expect (laneOf ("Kick", 60) == kick && laneOf ("", 36) == kick && laneOf ("CLAP", 0) == snare && laneOf ("Closed Hat", 0) == hat && laneOf ("Cowbell", 36) == perc && laneOf ("", 46) == hat, "drum voices");
    expect (roleOf ("BEAT") == drums && roleOf ("Kick 2") == drums && roleOf ("Bass Drum") == drums && roleOf ("Sub Bass") == bass && roleOf ("Warm Pad") == chords && roleOf ("VOICE") == voice && roleOf ("Arp 3") == lead && roleOf ("KONSEQUENT 73") == other, "roles by name");
    expect (blockBars (1) == 8 && blockBars (4) == 8 && blockBars (8) == 8 && blockBars (3) == 9 && blockBars (6) == 12 && blockBars (16) == 16, "blocks are whole loops");
    const std::vector<Track> line = { { "BEAT", drums, kit }, { "BASS", bass, 0 }, { "PAD", chords, 0 }, { "LEAD", lead, 0 }, { "LEAD 2", lead, 0 }, { "VOX", voice, 0 } };
    for (int form = 0; form < numForms; ++form)
        for (int bars : { 1, 2, 3, 4, 8, 12, 16 })
            for (uint32_t v = 0; v < 12; ++v)
                for (int mask = 1; mask < (1 << 6); ++mask)
                {
                    std::vector<Track> ts;
                    for (int i = 0; i < 6; ++i) if (mask >> i & 1) ts.push_back (line[(size_t) i]);
                    const auto p = plan (form, bars, ts, v);
                    expect (p.blocks.size() >= 4, "it has parts");
                    size_t most = 0, last = 0;
                    for (auto& b : p.blocks)
                    {
                        size_t n = 0; for (auto o : b.on) n += o != 0;
                        expect (n > 0, "no holes");
                        expect (b.bars % bars == 0 && b.on.size() == ts.size(), "whole loops, every track");
                        if (peak (b.name)) { most = std::max (most, n); last = n; }
                    }
                    expect (most == ts.size() && last == ts.size(), "the last peak has everything");
                    for (size_t i = 0; i < p.blocks.size(); ++i) if (p.blocks[i].cut) expect (i + 1 < p.blocks.size() && peak (p.blocks[i + 1].name), "a cut leads into a peak");
                }
    const auto c = plan (club, 4, line, 0);
    expect (c.bars() == 96, "club: 96 bars");
    expect (c.blocks[0].on[0] == (kick | perc) && c.blocks[0].on[1] == 0, "club starts with the beat, for the DJ");
    expect (c.blocks[3].cut && ! c.blocks[4].cut, "the drums stop before the drop");
    expect (c.blocks[4].on[4] == 0 && c.blocks[8].on[4] == 1, "the second lead waits for the second drop");
    std::set<std::vector<int>> seen;
    for (uint32_t v = 0; v < 12; ++v) { std::vector<int> all; for (auto& b : plan (song, 4, line, v).blocks) all.insert (all.end(), b.on.begin(), b.on.end()); seen.insert (all); }
    expect (seen.size() >= 4, "other versions are different");
    const auto a = plan (club, 4, { { "loop", drums, 0 }, { "BASS", bass, 0 } }, 0);
    expect (a.blocks[0].on[0] == kit && a.blocks[6].on[0] == 0, "a drum loop as audio is in or out as a whole");
    std::printf (bad ? "%d failed\n" : "finish: ok\n", bad);
    return bad != 0;
}

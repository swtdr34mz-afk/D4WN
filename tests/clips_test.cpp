/* Dawn's real clips: every picture of every clip can be read, jumps give the same picture as playing through, and a
   broken pack gives no clips instead of a crash.   clips_test <res/dawn_clips.bin> */
#include "../src/ui/DawnClips.h"
#include <chrono>
#include <cstdio>
static int bad = 0;
#define CHECK(x) do { if (! (x)) { ++bad; std::printf ("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

int main (int argc, char** argv)
{
    std::vector<uint8_t> d;
    if (auto* f = argc > 1 ? std::fopen (argv[1], "rb") : nullptr)
    {
        std::fseek (f, 0, SEEK_END); d.resize ((size_t) std::ftell (f)); std::fseek (f, 0, SEEK_SET);
        CHECK (std::fread (d.data(), 1, d.size(), f) == d.size()); std::fclose (f);
    }
    holo::ClipPack p;
    CHECK (p.open (d.data(), d.size()));
    CHECK (p.clips.size() == 29);
    CHECK (p.w == 396 && p.h == 578 && p.fps == 15);
    holo::ClipReader through, jump;
    std::vector<uint8_t> a, b;
    double worst = 0, sum = 0; int n = 0;
    for (int c = 0; c < (int) p.clips.size(); ++c)
    {
        const auto& f = p.clips[(size_t) c].frames;
        CHECK (f.size() == 226 && f[0].key);
        for (int i = 0; i < (int) f.size(); ++i)
        {
            const auto t = std::chrono::steady_clock::now();
            CHECK (through.read (p, c, i, a));
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t).count();
            worst = std::max (worst, ms); sum += ms; ++n;
            CHECK (*std::max_element (a.begin(), a.end()) > 60);   /* she is there, not black */
            /* now and then somebody else jumps right to it: from another clip, forwards and backwards */
            if ((i * 7 + c) % 37 == 0) { CHECK (jump.read (p, c, i, b)); CHECK (a == b); }
        }
        CHECK (jump.read (p, c, 20, b)); CHECK (jump.read (p, c, 3, b)); CHECK (through.read (p, c, 3, a)); CHECK (a == b);
    }
    std::printf ("%d pictures, %.1f ms each, %.1f ms at most\n", n, sum / std::max (1, n), worst);
    CHECK (! through.read (p, 0, 226, a)); CHECK (! through.read (p, 99, 0, a)); CHECK (! through.read (p, -1, 0, a));
    holo::ClipPack q;
    CHECK (! q.open (d.data(), d.size() / 2) && q.clips.empty());
    CHECK (! q.open (d.data(), 100) && q.clips.empty());
    CHECK (! q.open (nullptr, 0));
    /* damaged in the middle of a picture: no crash, and the next clip is fine */
    if (p.clips.size() > 1)
    {
        for (size_t i = 0; i < 400; ++i) const_cast<uint8_t*> (p.clips[0].frames[5].data)[i % (size_t) p.clips[0].frames[5].size] ^= 0x5a;
        holo::ClipReader r; for (int i = 0; i < 40; ++i) r.read (p, 0, i, a);
        CHECK (r.read (p, 1, 0, a)); CHECK (through.read (p, 1, 0, b)); CHECK (a == b);
    }
    std::printf (bad ? "%d FAILED\n" : "clips ok\n", bad);
    return bad ? 1 : 0;
}

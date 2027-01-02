/* PERFORM pads without the engine: every effect does something, stays finite and quiet enough, and lets go */
#include "../src/PerformFx.h"
#include "../src/StageGrid.h"
#include <cstdio>
#include <vector>
#include <cmath>
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

/* another sample rate while the effects still sound (the robot: written behind the end of the echo's line), and TAPE STOP pressed
   in the very moment the memory starts over (read one behind its end). This test is built so that it notices */
static void rates()
{
    for (int fx = 0; fx < PerformFx::numFx; ++fx)
    {
        PerformFx p; p.bpm = 90;
        for (double sr : { 96000.0, 44100.0, 192000.0, 64000.0, 48000.0, 8000.0 })
        {
            p.prepare (sr);
            std::vector<float> l (512), r (512); float* ch[2] = { l.data(), r.data() };
            for (int b = 0; b * 512 < (int) (sr * 3.8); ++b)
            {
                p.held[fx] = b % 200 < 150; p.held[PerformFx::echo] = true;
                for (size_t i = 0; i < 512; ++i) l[i] = r[i] = 0.3f * std::sin ((float) (b * 512 + (int) i) * 0.03f);
                p.process (ch, 2, 512);
                for (auto v : l) CHECK (std::isfinite (v), "finite after another rate");
            }
        }
    }
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        PerformFx p; p.bpm = 60; p.prepare (sr); p.setting (PerformFx::tapeStop, 0) = 1.0f;
        std::vector<float> l (4), r (4); float* ch[2] = { l.data(), r.data() };
        for (int i = 0; i < (int) sr; ++i) p.process (ch, 2, 4);      /* four seconds: once round */
        p.held[PerformFx::tapeStop] = true;
        p.process (ch, 2, 4);
        CHECK (std::isfinite (l[0]), "TAPE STOP where the memory starts over");
    }
}

int main()
{
    rates();
    const double sr = 48000;
    for (int fx = 0; fx < PerformFx::numFx; ++fx)
    {
        PerformFx p;
        p.prepare (sr);
        p.bpm = 120;
        std::vector<float> l (512), r (512);
        double ph = 0, diff = 0, peak = 0, dryD2 = 0, edgeD2 = 0;
        long t = 0;
        float y1 = 0, y2 = 0, d1 = 0, d2 = 0;
        int blk = 0, edge = -1;
        auto block = [&] (bool held) {
            p.held[fx] = held;
            for (int i = 0; i < 512; ++i, ++t)
            {
                const double tp = std::fmod ((double) t / sr, 0.25), env = std::min (1.0, tp / 0.003) * std::exp (-tp / 0.08);
                l[(size_t) i] = r[(size_t) i] = 0.3f * (float) std::sin (ph) + (float) (0.4 * env * std::sin (2 * 3.14159265 * (660 + 110 * ((t / (long) (sr / 4)) % 5)) * tp));
                ph += 2 * 3.14159265 * 220 / sr;
            }
            std::vector<float> dry = l;
            float* ch[2] = { l.data(), r.data() };
            p.process (ch, 2, 512);
            for (int i = 0; i < 512; ++i)
            {
                dryD2 = std::max (dryD2, (double) std::abs (dry[(size_t) i] - 2 * d1 + d2)); d2 = d1; d1 = dry[(size_t) i];
                if (edge >= 0 && blk - edge < 3 && fx != PerformFx::crush && fx != PerformFx::riser) edgeD2 = std::max (edgeD2, (double) std::abs (l[(size_t) i] - 2 * y1 + y2));
                y2 = y1; y1 = l[(size_t) i];
                CHECK (std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]), "finite");
                peak = std::max (peak, (double) std::abs (l[(size_t) i]));
                if (held) diff += std::abs (l[(size_t) i] - dry[(size_t) i]);
            }
            ++blk;
        };
        for (int b = 0; b < 200; ++b) block (false);
        edge = blk;
        for (int b = 0; b < 200; ++b) block (true);          /* ~2 s held */
        edge = blk;
        if (diff <= 10.0) std::printf ("fx %d: no change %.2f\n", fx, diff);
        CHECK (diff > 10.0, "it changes the sound while held");
        CHECK (peak < 2.5, "not too loud");
        diff = 0;
        for (int b = 0; b < 3; ++b) block (false);
        edge = -1;
        if (edgeD2 > dryD2 * 3 + 0.002) std::printf ("fx %d: click %.4f (dry %.4f)\n", fx, edgeD2, dryD2);
        CHECK (edgeD2 <= dryD2 * 3 + 0.002, "no click on press or release");
        for (int b = 0; b < 1200; ++b) block (false);        /* ~13 s later: dry again */
        std::vector<float> dry (512);
        for (int i = 0; i < 512; ++i) dry[(size_t) i] = 0.5f * (float) std::sin (ph + 2 * 3.14159265 * 220 / sr * i);
        float* ch[2] = { l.data(), r.data() };
        for (int i = 0; i < 512; ++i) l[(size_t) i] = r[(size_t) i] = dry[(size_t) i];
        p.process (ch, 2, 512);
        double rest = 0;
        for (int i = 0; i < 512; ++i) rest += std::abs (l[(size_t) i] - dry[(size_t) i]);
        if (rest > 1.0) std::printf ("fx %d: %.3f left after release\n", fx, rest);
        CHECK (rest < 1.0, "back to dry after letting go");
    }
    /* every setting at its ends: still finite and not too loud */
    for (int fx = 0; fx < PerformFx::numFx; ++fx)
        for (int combo = 0; combo < 4; ++combo)
        {
            PerformFx::setting (fx, 0) = (float) (combo & 1); PerformFx::setting (fx, 1) = (float) (combo >> 1);
            PerformFx p; p.prepare (sr); p.bpm = 128;
            std::vector<float> l (512), r (512);
            double peak = 0; long t = 0; bool fin = true;
            for (int b = 0; b < 300; ++b)
            {
                p.held[fx] = b >= 50 && b < 250;
                for (int i = 0; i < 512; ++i, ++t)
                {
                    const double tp = std::fmod ((double) t / sr, 0.25), env = std::exp (-tp / 0.05);
                    l[(size_t) i] = r[(size_t) i] = (float) (0.5 * env * std::sin (2 * 3.14159265 * 110 * tp) + 0.2 * std::sin (t * 0.03));
                }
                float* ch[2] = { l.data(), r.data() };
                p.process (ch, 2, 512);
                for (int i = 0; i < 512; ++i) { fin = fin && std::isfinite (l[(size_t) i]); peak = std::max (peak, (double) std::abs (l[(size_t) i])); }
            }
            if (! fin || peak > 3.0) std::printf ("fx %d settings %d: peak %.2f\n", fx, combo, peak);
            CHECK (fin && peak < 3.0, "settings at their ends stay sane");
            PerformFx::setting (fx, 0) = PerformFx::defaultSetting (fx, 0); PerformFx::setting (fx, 1) = PerformFx::defaultSetting (fx, 1);
        }
    /* XY: the hand anywhere on a field, and wild over it: something happens, nothing explodes, no click when it comes down or goes */
    for (int fx = 0; fx < PerformFx::numFx; ++fx)
        for (int way = 0; way < 6; ++way)
        {
            PerformFx p; p.prepare (sr); p.bpm = 120;
            std::vector<float> l (512), r (512), dry;
            double peak = 0, diff = 0, dryD2 = 0, edgeD2 = 0; long t = 0; bool fin = true; float y1 = 0, y2 = 0, d1 = 0, d2 = 0;
            for (int b = 0; b < 700; ++b)
            {
                const bool on = b >= 100 && b < 400;
                p.play[fx] = on; p.held[fx] = on;
                if (way < 4) { p.px[fx] = (float) (way & 1); p.py[fx] = (float) (way >> 1); }
                else if (way == 4) { p.px[fx] = 0.2f; p.py[fx] = 0.6f; }
                else { p.px[fx] = 0.5f + 0.5f * (float) std::sin (b * 0.9); p.py[fx] = 0.5f + 0.5f * (float) std::sin (b * 0.53); }
                for (int i = 0; i < 512; ++i, ++t)
                {
                    const double tp = std::fmod ((double) t / sr, 0.25), env = std::min (1.0, tp / 0.003) * std::exp (-tp / 0.06);
                    l[(size_t) i] = r[(size_t) i] = (float) (0.4 * env * std::sin (2 * 3.14159265 * 330 * tp) + 0.25 * std::sin (t * 0.0288));
                }
                dry = l;
                float* ch[2] = { l.data(), r.data() };
                p.process (ch, 2, 512);
                for (int i = 0; i < 512; ++i)
                {
                    dryD2 = std::max (dryD2, (double) std::abs (dry[(size_t) i] - 2 * d1 + d2)); d2 = d1; d1 = dry[(size_t) i];
                    if (((b >= 100 && b < 102) || (b >= 400 && b < 402)) && fx != PerformFx::crush && fx != PerformFx::riser) edgeD2 = std::max (edgeD2, (double) std::abs (l[(size_t) i] - 2 * y1 + y2));
                    y2 = y1; y1 = l[(size_t) i];
                    fin = fin && std::isfinite (l[(size_t) i]); peak = std::max (peak, (double) std::abs (l[(size_t) i]));
                    if (on) diff += std::abs (l[(size_t) i] - dry[(size_t) i]);
                }
            }
            if (! fin || peak > 2.6 || (way >= 4 && diff < 10) || edgeD2 > dryD2 * 3 + 0.004) std::printf ("xy fx %d way %d: peak %.2f diff %.1f edge %.4f (dry %.4f)\n", fx, way, peak, diff, edgeD2, dryD2);
            CHECK (fin && peak < 2.6, "XY: finite and not too loud"); CHECK (way < 4 || diff > 10, "XY: it does something"); CHECK (edgeD2 <= dryD2 * 3 + 0.004, "XY: no click");
        }
    /* the GRID: painting, cutting, keeping */
    {
        StageGrid g; g.length = 16;
        g.put ({ 1, 4, 4, 0.1f, 0.2f, 0.3f, 0.4f });
        CHECK (g.at (1, 4) == 0 && g.at (1, 7.99) == 0 && g.at (1, 8) == -1 && g.at (2, 5) == -1, "GRID: a block is where it was painted");
        g.put ({ 1, 5, 1 }); CHECK (g.blocks.size() == 3 && g.blocks[(size_t) g.at (1, 4.5)].len == 1 && g.blocks[(size_t) g.at (1, 6.5)].len == 2, "GRID: a block in a block cuts it in two");
        g.put ({ 1, 0, 16 }); CHECK (g.blocks.size() == 1, "GRID: a long one covers the rest");
        g.put ({ 3, 0.25, 0.5, 0.125f, 0, 1, 1 });
        const auto h = StageGrid::read (g.text(), PerformFx::numFx);
        CHECK (h.length == 16 && h.blocks.size() == 2 && h.blocks[1].fx == 3 && h.blocks[1].start == 0.25 && h.blocks[1].len == 0.5 && std::abs (h.blocks[1].x0 - 0.125f) < 0.002f, "GRID: it is kept");
        for (auto* bad : { "", "x", "16;", "16;99,0,1,0,0,0,0", "16;1,-3,1,0,0,0,0", "1e9;1,0,1", ";;;;,,,,", "8;1,0,nan,0,0,0,0" }) CHECK (StageGrid::read (bad, PerformFx::numFx).blocks.empty(), "GRID: nonsense is left out");
    }
    {   /* FILTER, a hand that goes over the middle and back: from low-pass to high-pass without a click (it was almost as loud as the tone) */
        for (float res : { 0.3f, 0.9f })
        {
            PerformFx fx; fx.prepare (48000); const int f = PerformFx::filter; fx.play[f] = true; fx.held[f] = true; fx.px[f] = 0.08f; fx.py[f] = res; std::vector<float> out; double ph = 0;
            for (int b = 0; b < 400; ++b)
            {
                const double t = b / 400.0; fx.px[f] = (float) (0.08 + 0.84 * (t < 0.5 ? 2 * t : 2 - 2 * t)); float fl[128], fr[128]; for (int i = 0; i < 128; ++i) { fl[i] = fr[i] = 0.2f * (float) std::sin (ph); ph += 6.283185307179586 * 220 / 48000; }
                float* c[2] = { fl, fr }; fx.process (c, 2, 128); out.insert (out.end(), fl, fl + 128);
            }
            for (int k = 0; k < 3; ++k) { const double w = std::tan (3.141592653589793 * 1000 / 48000), q = 1.414, n = 1 / (1 + q * w + w * w), a1 = 2 * (w * w - 1) * n, a2 = (1 - q * w + w * w) * n; double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& v : out) { const double x = v, y = n * (x - 2 * x1 + x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; v = (float) y; } }
            float top = 0; for (size_t i = 4800; i < out.size(); ++i) top = std::max (top, std::abs (out[i])); CHECK (top < 0.2f * 0.003f, "FILTER: no click where low-pass becomes high-pass");
        }
    }
    std::printf (fails == 0 ? "perform: all good\n" : "perform: %d failed\n", fails);
    return fails == 0 ? 0 : 1;
}

// D4WN MASTER: louder with drive, never above its ceiling, finite, bass in mono.
#include "../src/MasterDsp.h"
#include "../src/MasterCheck.h"
#define D4WN_CONSOLE_DSP_ONLY
#include "../src/Console.h"
#include <cstdio>
#include <random>
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

struct Result { float peak, loud; bool finite; double sideLow; };

static Result run (float drive, float amp, bool stereoBass)
{
    MasterDsp d; d.prepare (48000);
    MasterParams p; p.drive = drive; MasterMeters m;
    std::mt19937 rng (7); std::normal_distribution<float> nd (0, 1);
    const int n = 480; std::vector<float> l (n), r (n);
    float peak = 0; bool finite = true; double sideLow = 0; float b0 = 0, b1 = 0;
    for (int blk = 0; blk < 800; ++blk)
    {
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (blk * n + i) / 48000.0f;
            const float bass = std::sin (6.2831853f * 55.0f * t);
            const float noise = 0.25f * nd (rng);
            b0 = 0.98f * b0 + 0.02f * noise; b1 = noise - b0;                 /* some colour */
            l[i] = amp * (bass + 0.5f * b1 + (stereoBass ? 0.5f * bass : 0.0f));
            r[i] = amp * (bass + 0.5f * b1 - (stereoBass ? 0.5f * bass : 0.0f));
        }
        float* ch[2] = { l.data(), r.data() };
        d.process (ch, 2, n, p, m);
        for (int i = 0; i < n; ++i)
        {
            finite &= std::isfinite (l[i]) && std::isfinite (r[i]);
            peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
            if (blk > 600) sideLow += std::abs (l[i] - r[i]);
        }
    }
    return { peak, m.loudness.load(), finite, sideLow };
}


/* knob turned fast while music plays: setting a knob between two extremes on every block must not click.
   Clicks show up as a jump in the second difference of the output; a smooth sine mix has tiny ones. */
static float roughness (int which, float a, float b, bool toggle)
{
    MasterDsp d; d.prepare (48000); MasterParams p; MasterMeters m;
    std::vector<float> l (256), r (256);
    float worst = 0, y1[2] = {}, y2[2] = {};
    for (int blk = 0; blk < 400; ++blk)
    {
        const float v = toggle ? ((blk & 1) ? a : b) : a;
        switch (which)
        {
            case 0: p.lowEnd = v; break;   case 1: p.air = v; break;     case 2: p.dynamics = v; break;
            case 3: p.glue = v; break;     case 4: p.exciter = v; break; case 5: p.width = v; break;
            case 6: p.drive = v; break;    case 7: p.ceilingDb = v; break;
            default: p.on[which - 8] = v > 0.5f; break;
        }
        for (int i = 0; i < 256; ++i)
        {
            const float t = (float) (blk * 256 + i) / 48000.0f;
            l[i] = 0.25f * std::sin (6.2831853f * 110.0f * t) + 0.08f * std::sin (6.2831853f * 1760.0f * t);
            r[i] = 0.25f * std::sin (6.2831853f * 165.0f * t) + 0.08f * std::sin (6.2831853f * 2640.0f * t);
        }
        float* ch[2] = { l.data(), r.data() };
        d.process (ch, 2, 256, p, m);
        for (int i = 0; i < 256; ++i)
            for (int c = 0; c < 2; ++c)
            {
                const float y = ch[c][i];
                if (blk > 40) worst = std::max (worst, std::abs (y - 2 * y1[c] + y2[c]));
                y2[c] = y1[c]; y1[c] = y;
            }
    }
    return worst;
}

int main()
{
    const float ceiling = std::pow (10.0f, -3.2f / 20.0f);
    auto soft = run (0.0f, 0.2f, false), hot = run (9.0f, 0.2f, false), crazy = run (12.0f, 8.0f, false);
    std::printf ("drive 0: peak %.3f loud %.1f | drive 9: peak %.3f loud %.1f | overload: peak %.3f\n", soft.peak, soft.loud, hot.peak, hot.loud, crazy.peak);
    CHECK (soft.finite && hot.finite && crazy.finite, "finite");
    CHECK (hot.peak <= ceiling + 1e-4f && crazy.peak <= ceiling + 1e-4f, "ceiling");
    CHECK (hot.loud > soft.loud + 3.0f, "drive makes it louder");
    auto wideBass = run (3.0f, 0.2f, true);
    MasterDsp dummy; (void) dummy;
    std::printf ("side energy with a wide bass after WIDTH: %.2f\n", wideBass.sideLow);
    CHECK (wideBass.sideLow < 0.05 * 480 * 199, "bass below 120 Hz ends up mono");
    /* the assistant: a dull, bass-heavy, quiet mix should get less low end, more air and more drive */
    {
        MasterDsp d; d.prepare (48000);
        MasterParams p; MasterMeters m; MasterListen a; a.active = true;
        std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1);
        std::vector<float> l (480), r (480); float lp = 0;
        for (int blk = 0; blk < 1000; ++blk)
        {
            for (int i = 0; i < 480; ++i)
            {
                const float t = (float) (blk * 480 + i) / 48000.0f;
                lp += 0.02f * (nd (rng) - lp);                                   /* dull: low-passed noise */
                l[i] = r[i] = 0.05f * (1.5f * std::sin (6.2831853f * 60.0f * t) + 2.0f * lp);
            }
            float* ch[2] = { l.data(), r.data() };
            d.process (ch, 2, 480, p, m, &a);
        }
        auto sug = suggestMaster (a, 4, -14.0f);
        std::printf ("assistant: low %.1f air %.1f dyn %.2f glue %.2f exc %.2f width %.2f drive %.1f (in %.1f LUFS, crest %.1f)\n",
                     sug.lowEnd, sug.air, sug.dynamics, sug.glue, sug.exciter, sug.width, sug.drive, sug.measuredLoud, sug.crestDb);
        CHECK (sug.air > 1.0f, "dull mix gets air");
        CHECK (sug.drive > 4.0f, "quiet mix gets drive");
        CHECK (sug.width > 1.15f, "mono mix gets opened up");
    }
    {
        const char* names[] = { "LOW END", "AIR", "DYNAMICS", "GLUE", "EXCITER", "WIDTH", "DRIVE", "CEILING",
                                "EQ on/off", "DYN on/off", "GLUE on/off", "EXC on/off", "WIDTH on/off" };
        const float lo[] = { -6, -6, 0, 0, 0, 0, 0, -12, 0, 0, 0, 0, 0 }, hi[] = { 6, 6, 1, 1, 1, 2, 12, -0.3f, 1, 1, 1, 1, 1 };
        for (int k = 0; k < 13; ++k)
        {
            const float still = std::max (roughness (k, lo[k], 0, false), roughness (k, hi[k], 0, false));
            const float moving = roughness (k, lo[k], hi[k], true);
            std::printf ("turn %-12s still %.5f moving %.5f\n", names[k], still, moving);
            char msg[64]; std::snprintf (msg, sizeof msg, "%s turned fast does not click", names[k]);
            CHECK (moving < std::max (0.004f, still * 2.0f), msg);
        }
    }
    {   /* the console: nearly clean at normal levels, a little colour near 0 dBFS, soft above it, never wild */
        auto thd = [] (float amp, float& peak) {
            ConsoleDsp c; c.prepare (48000);
            const int N = 48000; std::vector<float> x (N);
            for (int i = 0; i < N; ++i) x[(size_t) i] = amp * (float) std::sin (2 * 3.14159265358979 * 1000.0 * i / 48000.0);
            float* ch[1] = { x.data() }; c.process (ch, 1, N);
            double h[6] {};
            for (int k = 1; k <= 5; ++k)
            {
                double re = 0, im = 0;
                for (int i = 24000; i < N; ++i) { const double ph = 2 * 3.14159265358979 * 1000.0 * k * i / 48000.0; re += x[(size_t) i] * std::cos (ph); im += x[(size_t) i] * std::sin (ph); }
                h[k] = std::sqrt (re * re + im * im);
            }
            peak = 0; for (int i = 24000; i < N; ++i) peak = std::max (peak, std::abs (x[(size_t) i]));
            return 100.0 * std::sqrt (h[2] * h[2] + h[3] * h[3] + h[4] * h[4] + h[5] * h[5]) / h[1];
        };
        float pk;
        const double t18 = thd (0.126f, pk), t0 = thd (1.0f, pk);
        thd (4.0f, pk);
        std::printf ("console: THD %.4f %% at -18 dBFS, %.3f %% at 0 dBFS, peak %.2f at +12 dBFS in\n", t18, t0, pk);
        CHECK (t18 < 0.05 && t18 > 0.001, "console nearly clean at -18 dBFS");
        CHECK (t0 < 0.5 && t0 > 0.05, "console a little colour at 0 dBFS");
        CHECK (pk < 2.1f, "console rounds off above +3.5 dBFS");
    }
    {   /* the console's channel compressor: it compresses, and turning AMOUNT fast never clicks */
        ConsoleCompDsp c; c.prepare (48000);
        std::vector<float> l (256), r (256);
        double outPk = 0, worst = 0; float y1 = 0, y2 = 0;
        for (int b = 0; b < 400; ++b)
        {
            for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = 0.5f * (float) std::sin (2 * 3.14159265 * 220 * (b * 256 + i) / 48000.0);
            const bool fast = b >= 200;
            const float thr = fast ? ((b & 1) ? -30.0f : 0.0f) : -20.0f, mk = fast ? ((b & 1) ? 10.0f : 0.0f) : 0.0f;
            c.process (l.data(), r.data(), 256, thr, 0.25f, 30, 120, mk);
            for (int i = 0; i < 256; ++i)
            {
                if (b > 150 && b < 200) outPk = std::max (outPk, (double) std::abs (l[(size_t) i]));
                if (fast) worst = std::max (worst, (double) std::abs (l[(size_t) i] - 2 * y1 + y2));
                y2 = y1; y1 = l[(size_t) i];
            }
        }
        std::printf ("console comp: -6 dBFS sine comes out at %.1f dBFS; fast AMOUNT roughness %.4f\n", 20 * std::log10 (outPk), worst);
        CHECK (outPk < 0.3 && outPk > 0.05, "console comp compresses");
        CHECK (worst < 0.01, "console comp: turning AMOUNT fast does not click");
    }
    {   /* TRUE PEAK: a hot sine at fs/4, 45 degrees off the samples: the samples miss the real peak by 3 dB.
           The output, measured with 16x windowed-sinc oversampling, stays under the ceiling */
        auto truePeakOf = [] (const std::vector<float>& x) {
            double m = 0;
            for (size_t i = 16; i + 16 < x.size(); ++i)
                for (int k = 0; k < 16; ++k)
                {
                    const double t = k / 16.0; double v = 0;
                    for (int j = -15; j <= 16; ++j)
                    {
                        const double d = j - t, w = 0.5 + 0.5 * std::cos (3.14159265 * d / 16.0);
                        v += x[i + (size_t) j] * (std::abs (d) < 1e-9 ? 1.0 : std::sin (3.14159265 * d) / (3.14159265 * d)) * w;
                    }
                    m = std::max (m, std::abs (v));
                }
            return 20 * std::log10 (m);
        };
        for (bool tpOn : { false, true })
        {
            MasterDsp d; d.prepare (48000);
            MasterParams p; p.drive = 9.0f; p.truePeak = tpOn; for (auto& o : p.on) o = false; p.on[5] = true;
            MasterMeters m;
            std::vector<float> out;
            std::vector<float> l (480), r (480);
            for (int b = 0; b < 200; ++b)
            {
                for (int i = 0; i < 480; ++i) l[(size_t) i] = r[(size_t) i] = 0.7f * (float) std::sin (3.14159265 / 2 * (b * 480 + i) + 3.14159265 / 4);
                float* ch[2] = { l.data(), r.data() };
                d.process (ch, 2, 480, p, m);
                if (b > 150) out.insert (out.end(), l.begin(), l.end());
            }
            const double tp = truePeakOf (out);
            std::printf ("true peak %s: %.2f dBTP (ceiling %.1f), meter says %.2f\n", tpOn ? "on " : "off", tp, p.ceilingDb.load(), m.truePeakDb.load());
            if (tpOn) { CHECK (tp < p.ceilingDb.load() + 0.3, "true peak: no inter-sample peak over the ceiling");
                        CHECK (std::abs (m.truePeakDb.load() - tp) < 0.8, "true peak meter close to the real true peak"); }
        }
    }
    {   /* INTEGRATED loudness: a 1 kHz sine at -20 dBFS on both channels is -20 LUFS (EBU test), chain off */
        MasterDsp d; d.prepare (48000);
        MasterParams p; for (auto& o : p.on) o = false; p.dynamics = 0; p.glue = 0; p.exciter = 0; p.width = 1; MasterMeters m;
        std::vector<float> l (480), r (480);
        for (int b = 0; b < 1000; ++b)
        {
            for (int i = 0; i < 480; ++i) l[(size_t) i] = r[(size_t) i] = 0.1f * (float) std::sin (2 * 3.14159265 * 1000 * (b * 480 + i) / 48000.0);
            float* ch[2] = { l.data(), r.data() };
            d.process (ch, 2, 480, p, m);
        }
        std::printf ("integrated: %.2f LUFS (expected -20)\n", m.integrated.load());
        CHECK (std::abs (m.integrated.load() + 20.0f) < 0.7f, "integrated loudness of the EBU test tone");
        m.resetIntegrated = true; std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
        float* ch[2] = { l.data(), r.data() }; d.process (ch, 2, 480, p, m);
        CHECK (m.integrated.load() < -60.0f, "integrated loudness resets");
    }
    {   /* DITHER: only when asked, about one step of a 24-bit file */
        MasterDsp d; d.prepare (48000);
        MasterParams p; MasterMeters m; std::vector<float> l (4800, 0.0f), r (4800, 0.0f);
        float* ch[2] = { l.data(), r.data() };
        d.process (ch, 2, 4800, p, m);
        float mx = 0; for (auto v : l) mx = std::max (mx, std::abs (v));
        CHECK (mx == 0.0f, "no dither unless asked");
        p.ditherBits = 24; d.process (ch, 2, 4800, p, m);
        mx = 0; for (auto v : l) mx = std::max (mx, std::abs (v));
        std::printf ("dither 24 bit: peak %.1f dBFS\n", 20 * std::log10 (std::max (1e-12f, mx)));
        CHECK (mx > 0.0f && mx < 3.0f / 8388608.0f, "24-bit dither is tiny and there");
    }
    {   /* LISTEN ON: every place stays finite and quiet enough; the phone loses the 55 Hz bass, the car keeps it */
        for (int place = 1; place < mastercheck::numPlaces; ++place)
        {
            mastercheck::ListenSim sim; sim.prepare (48000);
            std::vector<float> l (480), r (480);
            double bassIn = 0, bassOut = 0; float pk = 0; bool fin = true;
            for (int b = 0; b < 300; ++b)
            {
                for (int i = 0; i < 480; ++i) l[(size_t) i] = r[(size_t) i] = 0.5f * (float) std::sin (2 * 3.14159265 * 55 * (b * 480 + i) / 48000.0);
                if (b > 100) for (auto v : l) bassIn += v * v;
                sim.process (l.data(), r.data(), 480, place);
                if (b > 100) for (auto v : l) { bassOut += v * v; pk = std::max (pk, std::abs (v)); fin &= std::isfinite (v); }
            }
            const double dB = 10 * std::log10 (bassOut / bassIn);
            std::printf ("listen on %-8s 55 Hz: %+.1f dB\n", mastercheck::placeName (place), dB);
            CHECK (fin && pk < 2.0f, "listen-on stays finite and sane");
            if (place == mastercheck::phone) CHECK (dB < -20, "phone: the deep bass is gone");
            if (place == mastercheck::car) CHECK (dB > 0, "car: the bass booms");
        }
        CHECK (mastercheck::serviceGainDb (mastercheck::spotify, -8.0f) < -5.9f, "Spotify turns a -8 LUFS master down 6 dB");
        CHECK (mastercheck::serviceGainDb (mastercheck::apple, -20.0f) == 0.0f, "a quiet master is not turned up");
    }
    {   /* MASTER OFF: not one sample changes, the meters still read; on again it works; the switch does not click */
        MasterDsp d; d.prepare (48000);
        MasterParams p; MasterMeters m;
        p.lowEnd = 3; p.drive = 9; p.dynamics = 0.8f; p.active = false;
        std::vector<float> l (4800), r (4800);
        auto fill = [&] (int from) { for (int i = 0; i < 4800; ++i) { l[(size_t) i] = 0.6f * (float) std::sin (2 * 3.14159265 * 110 * (from + i) / 48000.0); r[(size_t) i] = 0.5f * (float) std::sin (2 * 3.14159265 * 220 * (from + i) / 48000.0); } };
        float* ch[2] = { l.data(), r.data() };
        bool same = true; float jump = 0, last = 0;
        for (int b = 0; b < 10; ++b) { fill (b * 4800); auto l0 = l, r0 = r; d.process (ch, 2, 4800, p, m); same &= l0 == l && r0 == r; last = l.back(); }
        CHECK (same, "off: the mix goes through untouched");
        CHECK (m.loudness.load() > -30.0f && m.gainReductionDb.load() == 0.0f, "off: still measured, nothing held back");
        p.active = true; bool changed = false;
        for (int b = 10; b < 20; ++b) { fill (b * 4800); auto l0 = l; d.process (ch, 2, 4800, p, m); changed |= l0 != l; for (auto v : l) { jump = std::max (jump, std::abs (v - last)); last = v; } }
        p.active = false;
        for (int b = 20; b < 30; ++b) { fill (b * 4800); auto l0 = l; d.process (ch, 2, 4800, p, m); for (auto v : l) { jump = std::max (jump, std::abs (v - last)); last = v; } same = l0 == l; }
        std::printf ("master switch: biggest step %.4f\n", jump);
        CHECK (changed, "on: it works");
        CHECK (same, "off again: untouched again");
        CHECK (jump < 0.06f, "the switch does not click");
    }
    if (fails == 0) std::printf ("master: all good\n");
    return fails ? 1 : 0;
}

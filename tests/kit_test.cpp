/* KitDsp: a pad plays, reverse plays the end first, choke cuts, gate releases, the slicer finds the hits of a loop */
#include "../src/KitDsp.h"
#include "../src/ErrorKits.h"
#include <cstdlib>
#include <cstdio>

static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

static kit::SampleRef makeLoop (double sr, int hits, double seconds)
{
    auto s = std::make_shared<kit::Sample>();
    s->rate = sr;
    const int n = (int) (sr * seconds);
    s->buf.setSize (1, n);
    s->buf.clear();
    auto* d = s->buf.getWritePointer (0);
    for (int h = 0; h < hits; ++h)
    {
        const int at = n * h / hits;
        for (int i = 0; i < (int) (sr * 0.08) && at + i < n; ++i)
            d[at + i] = 0.8f * std::exp (-i / (float) (sr * 0.015)) * std::sin (i * 0.3f + (h % 3) * 0.7f) * (h % 2 ? 0.6f : 1.0f);
    }
    return s;
}

int main()
{
    const double sr = 48000;
    auto loop = makeLoop (sr, 8, 2.0);
    kit::Engine e;
    e.prepare (sr);
    e.numPads = 2;
    e.pads[0].smp = loop; e.pads[0].note = 36; e.pads[0].k[kit::END] = 0.125f;
    e.pads[1].smp = loop; e.pads[1].note = 37; e.pads[1].k[kit::START] = 0.125f; e.pads[1].k[kit::END] = 0.25f;
    std::vector<float> L (4096), R (4096);
    auto run = [&] { std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f); e.render (L.data(), R.data(), 4096, 120); float p = 0; for (float x : L) p = std::max (p, std::abs (x)); return p; };

    CHECK (e.padForNote (37) == 1, "pad for note");
    e.noteOn (0, 1.0f);
    CHECK (run() > 0.3f, "a pad plays");
    /* reverse: the first sample out is from the region's end (quiet tail), the loud hit comes last */
    e.prepare (sr);
    e.pads[0].reverse = true;
    e.noteOn (0, 1.0f);
    run();
    CHECK (std::abs (L[0]) < 0.05f, "reverse starts at the quiet end");
    e.pads[0].reverse = false;
    /* choke: pad 1 in group 1 cuts pad 0 in group 1 */
    e.prepare (sr);
    e.pads[0].choke = e.pads[1].choke = 1;
    e.pads[0].k[kit::END] = 1.0f;
    e.noteOn (0, 1.0f); run();
    e.noteOn (1, 1.0f); run(); run(); run();
    CHECK (e.activeVoices() <= 1, "choke cuts the other");
    /* gate: note off releases */
    e.prepare (sr);
    e.pads[0].choke = 0; e.pads[0].gate = true; e.pads[0].k[kit::RELEASE] = 0.0f;
    e.noteOn (0, 1.0f); run();
    e.noteOff (0); run(); run();
    CHECK (e.activeVoices() == 0, "gate releases on note off");
    /* filter and drive stay finite and bounded */
    e.prepare (sr);
    e.pads[0].gate = false; e.pads[0].filter = kit::F_LP; e.pads[0].k[kit::RESO] = 1.0f; e.pads[0].k[kit::DRIVE] = 1.0f; e.pads[0].k[kit::CUTOFF] = 0.3f;
    e.noteOn (0, 1.0f);
    float pk = run();
    CHECK (std::isfinite (pk) && pk < 4.0f, "filter + drive bounded");

    /* PITCH and PAN per step: +12 semitones plays twice as fast (the hit ends in half the time), pan right silences the left */
    {
        e.prepare (sr);
        e.pads[0].filter = kit::F_OFF; e.pads[0].k[kit::DRIVE] = 0.0f; e.pads[0].k[kit::RESO] = 0.0f;
        e.pads[0].k[kit::END] = 0.125f; e.pads[0].gate = false;
        auto playLen = [&] (float tune) { e.prepare (sr); e.noteOn (0, 1.0f, tune, 0.0f); int blocks = 0; while (e.activeVoices() > 0 && blocks < 200) { run(); ++blocks; } return blocks; };
        const int normal = playLen (0.0f), up = playLen (12.0f);
        std::printf ("pitch: %d blocks normal, %d an octave up\n", normal, up);
        CHECK (up < normal && up >= normal / 2 - 1, "PITCH per step: an octave up plays in half the time");
        e.prepare (sr);
        e.pads[0].k[kit::PAN] = 0.5f;
        e.noteOn (0, 1.0f, 0.0f, 0.5f);
        run();
        float l = 0, r = 0; for (int i = 0; i < 4096; ++i) { l = std::max (l, std::abs (L[(size_t) i])); r = std::max (r, std::abs (R[(size_t) i])); }
        CHECK (r > 0.1f && l < r * 0.05f, "PAN per step: all the way right");
    }

    /* the slicer: 8 hits in 2 s -> 8 slices; the tempo: 1 bar at 120 */
    auto ons = kit::onsets (loop->buf.getReadPointer (0), loop->buf.getNumSamples(), sr, 0.5f);
    std::printf ("onsets: %d\n", (int) ons.size());
    CHECK (ons.size() == 8, "8 hits found");
    for (size_t i = 0; i < ons.size(); ++i)
        CHECK (std::abs (ons[i] - (int) (i * loop->buf.getNumSamples() / 8)) < 600, "slice at its hit");
    int bars = 0;
    const double bpm = kit::guessBpm (2.0, &bars);
    CHECK (std::abs (bpm - 120) < 0.01 && bars == 1, "tempo of a 2 s loop: 1 bar at 120");
    CHECK (std::abs (kit::guessBpm (8.0) - 120) < 0.01, "tempo of an 8 s loop: 4 bars at 120");
    /* the machines: every one sounds, stays finite and below clipping, and dies away; a longer DECAY rings longer */
    for (int m = 1; m < kit::NMACHINE; ++m)
    {
        kit::Engine me;
        me.prepare (sr);
        me.numPads = 1;
        me.pads[0].note = 36;
        me.pads[0].machine = m;
        float lastPeak = 0;
        auto ring = [&] (float decay)
        {
            me.pads[0].k[kit::MDECAY] = decay;
            me.noteOn (0, 1.0f);
            std::vector<float> L (512), R (512);
            float peak = 0; bool finite = true; int blocks = 0;
            while (me.activeVoices() > 0 && blocks < 4000)
            {
                std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                me.render (L.data(), R.data(), 512, 120.0);
                for (float x : L) { finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
                ++blocks;
            }
            CHECK (finite, "machine: finite");
            CHECK (peak > 0.05f && peak < 2.0f, "machine: audible, not exploding");
            CHECK (blocks < 4000, "machine: dies away");
            lastPeak = peak;
            return blocks;
        };
        const int shortB = ring (0.1f), longB = ring (0.6f);
        std::printf ("machine %s: %d / %d blocks, peak %.2f\n", kit::machineName (m), shortB, longB, lastPeak);
        CHECK (longB > shortB, "machine: DECAY rings longer");
    }
    /* every knob of every machine changes the sound over its whole range, and nothing clips (at 0, 0.5 and 1 of each knob) */
    for (int m = 1; m < kit::NMACHINE; ++m)
        for (int kn = kit::MPITCH; kn <= kit::MCONTOUR; ++kn)
        {
            auto hit = [&] (float v, float& peak)
            {
                kit::Engine me; me.prepare (sr); me.numPads = 1; me.pads[0].note = 36; me.pads[0].machine = m;
                me.pads[0].k[kit::MDECAY] = 0.4f;
                me.pads[0].k[kn] = v;
                me.noteOn (0, 1.0f);
                std::vector<float> out, L (512), R (512);
                for (int b = 0; b < 24; ++b)
                {
                    std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                    me.render (L.data(), R.data(), 512, 120.0);
                    out.insert (out.end(), L.begin(), L.end());
                }
                for (float x : out) peak = std::max (peak, std::abs (x));
                return out;
            };
            float peak = 0;
            const auto a = hit (0.0f, peak), mid = hit (0.5f, peak), b = hit (1.0f, peak);
            double d1 = 0, d2 = 0, e = 0;
            for (size_t i = 0; i < a.size(); ++i) { d1 += std::abs (a[i] - mid[i]); d2 += std::abs (mid[i] - b[i]); e += std::abs (mid[i]); }
            const bool changes = d1 > 0.02 * e && d2 > 0.02 * e;
            if (! changes) std::printf ("  %s knob %d: %.3f %.3f of %.3f\n", kit::machineName (m), kn, d1, d2, e);
            CHECK (changes, "machine knob changes the sound in both halves");
            CHECK (peak < 1.0f, "machine knob sweep: no clipping");
        }
    /* ERROR KIT: every lane of every kit sounds, stays finite and below clipping, and dies away (open hats and cymbals
     * may ring longer); D4WN_ERRORDEMO=<file.raw>: each lane three times, then each kit as a groove, mono float 48k */
    {
        int nk = 0;
        const auto* kits = kit::errorKits (nk);
        CHECK (nk == 5, "ERROR KIT: five kits");
        FILE* demo = std::getenv ("D4WN_ERRORDEMO") != nullptr ? std::fopen (std::getenv ("D4WN_ERRORDEMO"), "wb") : nullptr;
        static const char* laneN[8] = { "Kick", "Snare", "Clap", "CH", "OH", "Tom", "FM", "Phys" };
        for (int ki = 0; ki < nk; ++ki)
        {
            kit::Engine e;
            e.prepare (48000.0);
            e.numPads = 8;
            for (int l = 0; l < 8; ++l)
            {
                auto& p = e.pads[(size_t) l];
                p.note = 36 + l;
                p.machine = kits[ki].lanes[l].machine;
                kit::applyErrorLane (kits[ki].lanes[l], [&p] (int k, float v) { p.k[k] = v; });
            }
            for (int l = 0; l < 8; ++l)
            {
                e.noteOn (l, 0.9f);
                std::vector<float> L (480), R (480);
                float peak = 0, last = 0; bool finite = true; int blocks = 0, loud = 0;
                double sum = 0, zc = 0; float prev = 0;
                while (e.activeVoices() > 0 && blocks < 600)
                {
                    std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                    e.render (L.data(), R.data(), 480, 120.0);
                    float bp = 0;
                    for (float x : L) { finite = finite && std::isfinite (x); bp = std::max (bp, std::abs (x)); if ((x > 0) != (prev > 0)) zc += 1; prev = x; sum += x * x; }
                    peak = std::max (peak, bp); last = bp;
                    if (bp > peak * 0.01f) loud = blocks;
                    if (demo != nullptr) std::fwrite (L.data(), 4, L.size(), demo);
                    ++blocks;
                }
                juce::ignoreUnused (last);
                std::printf ("%-13s %-5s %-9s peak %.2f  -40dB after %4d ms  zero-x %5.0f /s\n", kits[ki].name, laneN[l], kit::machineName (e.pads[(size_t) l].machine),
                             peak, loud * 10, zc / std::max (1, blocks) * 100);
                CHECK (finite, "ERROR KIT lane: finite");
                CHECK (peak > 0.05f && peak < 1.0f, "ERROR KIT lane: audible, not clipping");
                CHECK (blocks < 600, "ERROR KIT lane: dies away");
                if (demo != nullptr) { std::vector<float> z (9600, 0.0f); std::fwrite (z.data(), 4, z.size(), demo); }
            }
            if (demo != nullptr)
            {
                /* two bars of a groove at 124 bpm */
                static const char* pat[8] = { "x...x...x...x...", "....x.......x...", "....x.......x..x", "x.x.x.x.x.x.x.x.",
                                              "..x...x...x...x.", "..........x...x.", ".......x.......x", "...x......x....." };
                const int stepN = (int) (48000 * 60.0 / 124 / 4);
                std::vector<float> L ((size_t) stepN), R ((size_t) stepN);
                for (int st = 0; st < 64; ++st)
                {
                    for (int l = 0; l < 8; ++l) if (pat[l][st % 16] == 'x') e.noteOn (l, st % 4 == 0 ? 1.0f : 0.8f);
                    std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                    e.render (L.data(), R.data(), stepN, 124.0);
                    std::fwrite (L.data(), 4, L.size(), demo);
                }
                std::vector<float> z (24000, 0.0f); std::fwrite (z.data(), 4, z.size(), demo);
            }
        }
        if (demo != nullptr) std::fclose (demo);
    }
    /* ERROR KIT: every deeper knob at 0, 1/2 and 1 on every voice stays finite and near full scale (hard clipped waves
     * overshoot a little when resampled from 44.1 kHz: up to 1.2 is allowed, the master limiter catches it) */
    for (int m = kit::M_EDRUM; m <= kit::M_EHAT; ++m)
        for (int kn = kit::EWAVE; kn < kit::NKNOB; ++kn)
            for (float val : { 0.0f, 0.5f, 1.0f })
            {
                kit::Engine me; me.prepare (sr); me.numPads = 1; me.pads[0].note = 36; me.pads[0].machine = m;
                me.pads[0].k[kn] = val;
                me.noteOn (0, 1.0f);
                std::vector<float> L (512), R (512);
                bool finite = true; float peak = 0;
                for (int b = 0; b < 40; ++b)
                {
                    std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                    me.render (L.data(), R.data(), 512, 120.0);
                    for (float x : L) { finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
                }
                if (! finite || peak > 1.2f) std::printf ("  %s knob %s = %.1f: peak %.2f\n", kit::machineName (m), kit::knobId (kn), val, peak);
                CHECK (finite && peak <= 1.2f, "ERROR KIT knob: finite, near full scale");
            }
    /* turning knobs fast while a voice rings must not crackle (a user heard it on hats, open hat and kick): the knobs are
     * thrown between two settings every 256 samples; a jump shows as a step at the block edge far bigger than the
     * steps around it. Compared: the step at each edge against the average step of the 16 samples before and after it. */
    for (int m : { (int) kit::M_KICK, (int) kit::M_METAL, (int) kit::M_EDRUM, (int) kit::M_EHAT })
    {
      auto edges = [&] (bool turn)
      {
        kit::Engine me; me.prepare (sr); me.numPads = 1; me.pads[0].note = 36; me.pads[0].machine = m;
        me.pads[0].k[kit::MDECAY] = 0.95f;
        for (int kn : { (int) kit::GAIN, (int) kit::PAN, (int) kit::MCOLOR, (int) kit::MSHAPE, (int) kit::MSWEEP }) me.pads[0].k[kn] = 0.6f;
        me.noteOn (0, 1.0f);
        std::vector<float> L (256), R (256), all;
        for (int b = 0; b < 30; ++b)
        {
            if (turn)
                for (int kn : { std::getenv ("KN") ? std::atoi (std::getenv ("KN")) : (int) kit::GAIN })
                    me.pads[0].k[kn] = (b & 1) ? 0.95f : 0.3f;
            std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
            me.render (L.data(), R.data(), 256, 120.0);
            all.insert (all.end(), L.begin(), L.end());
        }
        float worst = 0;
        for (size_t e = 256 * 4; e + 1 < all.size(); e += 256)
        {
            double around = 0;   /* the steps before and after the edge: a fast glide is fine, a jump is not */
            for (size_t i = e - 16; i < e + 17 && i < all.size(); ++i) if (i != e) around += std::abs (all[i] - all[i - 1]);
            around /= 32.0;
            const float edge = std::abs (all[e] - all[e - 1]);
            if (around > 1e-4) worst = std::max (worst, (float) (edge / around));
        }
        return worst;
      };
        const float still = edges (false), turned = edges (true);
        std::printf ("  knob turning %-8s edge step %.1fx the steps around it (knobs still: %.1fx)\n", kit::machineName (m), turned, still);
        CHECK (turned < std::max (4.0f, still * 1.5f), "turning knobs fast does not crackle");
    }
    /* an LXR-02 kit through the lane knobs and back gives the same engine values (the import keeps every setting) */
    {
        juce::Random rnd (42);
        bool same = true;
        for (int m = kit::M_EDRUM; m <= kit::M_EHAT; ++m)
            for (int trial = 0; trial < 50; ++trial)
            {
                int raw[LP_NPARAM], back[LP_NPARAM];
                kit::ErrorMap map[48];
                const int n = kit::errorMap (m, map);
                for (int i = 0; i < LP_NPARAM; ++i) raw[i] = -1;
                for (int i = 0; i < n; ++i) raw[map[i].lp] = map[i].choices > 0 ? rnd.nextInt (map[i].choices) : rnd.nextInt (128);
                float knobs[kit::NKNOB];
                for (int kk = 0; kk < kit::NKNOB; ++kk) knobs[kk] = kit::knobDefault (kk);
                kit::errorKnobsFromKit (m, raw, [&knobs] (int kk, float v) { knobs[kk] = v; });
                kit::errorParams (knobs, m, back);
                for (int i = 0; i < n; ++i)
                    if (back[map[i].lp] != raw[map[i].lp]) { same = false; std::printf ("  %s LP %d: %d -> %d\n", kit::machineName (m), map[i].lp, raw[map[i].lp], back[map[i].lp]); }
            }
        CHECK (same, "LXR kit values survive the lane knobs");
    }
    /* the pitch knob spans +-24 semitones on every machine */
    for (int m = 1; m < kit::NMACHINE; ++m)
        if (m != kit::M_FMDRUM)   /* (FM DRUM keeps DRUMFRUIT's 35 Hz .. 1.5 kHz) */
            CHECK (std::abs (kit::machineHz (m, 1.0f) / kit::machineHz (m, 0.0f) - 16.0f) < 0.01f, "PITCH: four octaves");
    /* D4WN_KITDEMO=<file.wav>: two bars of the new kit's eight machines, to listen to */
    if (const char* demo = std::getenv ("D4WN_KITDEMO"))
    {
        struct V { int m; float p, d, c, s, w, o; };
        const V vs[8] = { { kit::M_KICK, .45f, .45f, .35f, .6f, .45f, .3f }, { kit::M_SNARE, .45f, .35f, .55f, .45f, .2f, .2f },
                          { kit::M_SNARE, .6f, .28f, .95f, .35f, 0, .2f }, { kit::M_METAL, .6f, .12f, .8f, .5f, 0, .2f },
                          { kit::M_METAL, .6f, .4f, .8f, .5f, 0, .2f }, { kit::M_PERC, .35f, .4f, .15f, .1f, .35f, .3f },
                          { kit::M_PERC, .75f, .08f, .5f, .6f, .1f, .2f }, { kit::M_TONE, .65f, .5f, .5f, .2f, 0, .2f } };
        kit::Engine e; e.prepare (sr); e.numPads = 8;
        for (int i = 0; i < 8; ++i)
        {
            auto& p = e.pads[(size_t) i]; p.note = 36 + i; p.machine = vs[i].m;
            p.k[kit::MPITCH] = vs[i].p; p.k[kit::MDECAY] = vs[i].d; p.k[kit::MCOLOR] = vs[i].c; p.k[kit::MSHAPE] = vs[i].s; p.k[kit::MSWEEP] = vs[i].w; p.k[kit::MCONTOUR] = vs[i].o;
        }
        e.pads[3].choke = e.pads[4].choke = 1;
        const int step = (int) (sr * 60.0 / 120.0 / 4.0), steps = 64;
        std::vector<float> outL ((size_t) (step * steps + sr)), outR (outL.size());
        for (int st = 0; st < steps; ++st)
        {
            const int s16 = st % 16;
            if (s16 % 4 == 0) e.noteOn (0, 1.0f);
            if (s16 == 4 || s16 == 12) e.noteOn (1, 0.9f);
            if (st >= 32 && (s16 == 4 || s16 == 12)) e.noteOn (2, 0.7f);
            if (s16 % 2 == 0 && s16 != 14) e.noteOn (3, s16 % 4 == 2 ? 0.8f : 0.5f);
            if (s16 == 14) e.noteOn (4, 0.7f);
            if (st >= 48 && (s16 == 10 || s16 == 13 || s16 == 15)) e.noteOn (5, 0.8f);
            if (s16 == 7 || s16 == 11) e.noteOn (6, 0.6f);
            if (st % 32 == 0) e.noteOn (7, 0.5f);
            e.render (outL.data() + st * step, outR.data() + st * step, step, 120.0);
        }
        e.render (outL.data() + steps * step, outR.data() + steps * step, (int) sr, 120.0);
        /* a plain 16-bit stereo WAV */
        if (FILE* fp = std::fopen (demo, "wb"))
        {
            const uint32_t frames = (uint32_t) outL.size(), rate = (uint32_t) sr, bytes = frames * 4;
            auto u32 = [fp] (uint32_t v) { std::fwrite (&v, 4, 1, fp); };
            auto u16 = [fp] (uint16_t v) { std::fwrite (&v, 2, 1, fp); };
            std::fwrite ("RIFF", 1, 4, fp); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, fp);
            u32 (16); u16 (1); u16 (2); u32 (rate); u32 (rate * 4); u16 (4); u16 (16);
            std::fwrite ("data", 1, 4, fp); u32 (bytes);
            for (uint32_t i = 0; i < frames; ++i)
                for (float x : { outL[i], outR[i] }) u16 ((uint16_t) (int16_t) std::lround (std::clamp (x * 0.5f, -1.0f, 1.0f) * 32767.0f));
            std::fclose (fp);
        }
    }
    /* the analog voices: over every knob position finite, tame, ending, and never shrill */
    for (int m = kit::M_AKICK; m <= kit::M_ANOISE; ++m)
    {
        float worst = 0, quiet = 10; bool fine = true, ends = true;
        for (int i = 0; i < 729; i += 2)
        {
            int q = i; kit::MachineKnobs k; float* f[6] = { &k.pitch, &k.decay, &k.color, &k.shape, &k.sweep, &k.contour };
            for (auto* x : f) { *x = (float) (q % 3) * 0.5f; q /= 3; }
            k.decay *= 0.35f;
            kit::MachineVoice v; v.start (m, k, 48000.0);
            float x = 0, pk = 0; int n = 0; bool alive = true;
            while (alive && n < 48000 * 6) { alive = v.next (k, x); fine = fine && std::isfinite (x); pk = std::max (pk, std::abs (x)); ++n; }
            ends = ends && ! alive; worst = std::max (worst, pk); quiet = std::min (quiet, pk);
        }
        std::printf ("%s: peak %.2f .. %.2f\n", kit::machineName (m), quiet, worst);
        CHECK (fine && ends && worst < 0.85f && quiet > 0.015f, "analog voice: finite, in level, comes to an end");
    }
    /* sound locks: a hit with its own knobs differs, the next one is exactly the lane's sound again */
    for (int m : { (int) kit::M_AKICK, (int) kit::M_KICK, (int) kit::M_EDRUM, (int) kit::M_EHAT })
    {
        auto play = [&] (bool lockSecond)
        {
            kit::Engine e; e.prepare (sr); e.numPads = 1; e.pads[0].note = 36; e.pads[0].machine = m;
            e.pads[0].k[kit::MDECAY] = 0.35f; e.pads[0].k[kit::GAIN] = 0.75f;
            std::vector<float> l (72000, 0.0f), r (72000, 0.0f);
            const kit::StepLock lk[2] = { { 36, 1, kit::MPITCH, 0.8f }, { 36, 1, kit::MDECAY, 0.1f } };
            for (int h = 0; h < 3; ++h)
            {
                e.noteOn (0, 1.0f, 0, 0, lk, lockSecond && h == 1 ? 2 : 0);
                e.render (l.data() + h * 24000, r.data() + h * 24000, 24000, 120.0);
            }
            return l;
        };
        const auto a = play (false), b = play (true);
        auto diff = [&] (int h) { double d = 0, n = 1e-9; for (int i = h * 24000 + 600; i < (h + 1) * 24000; ++i) { d += std::pow (a[(size_t) i] - b[(size_t) i], 2); n += std::pow (a[(size_t) i], 2); } return d / n; };
        std::printf ("locks on %s: %.4f %.4f %.4f\n", kit::machineName (m), diff (0), diff (1), diff (2));
        if (! kit::isError (m))
        {
            CHECK (diff (0) < 1e-6 && diff (1) > 0.2, "a locked hit sounds different");
            CHECK (diff (2) < 0.35, "the hit after it is the lane's own again");
        }
        else   /* (its oscillators run on freely, two hits are never the same samples: compare how much there is) */
        {
            auto level = [&] (const std::vector<float>& x, int h) { double e = 1e-12; for (int i = h * 24000; i < (h + 1) * 24000; ++i) e += x[(size_t) i] * x[(size_t) i]; return 10 * std::log10 (e); };
            std::printf ("  levels %.1f %.1f %.1f, locked %.1f %.1f %.1f\n", level (a, 0), level (a, 1), level (a, 2), level (b, 0), level (b, 1), level (b, 2));
            CHECK (level (b, 1) < level (a, 1) - 2.0, "a locked hit (short) is shorter");
            CHECK (std::abs (level (b, 2) - level (a, 2)) < 2.0, "the hit after it is the lane's own again");
        }
    }
    /* the LFO between hits (reported: RETRIG off behaved like on, a voice that had died away began at 0 again). On VOLUME, a
       rising saw, short hits that are long over before the next: their level IS the LFO */
    for (int m : { (int) kit::M_EDRUM, (int) kit::M_ESNARE, (int) kit::M_ECYMBAL, (int) kit::M_EHAT })
    {
        auto choice = [] (int c, int of) { return ((float) c + 0.5f) / (float) of; };
        auto levels = [&] (bool retrig, int sync, double bpm, int hits)
        {
            kit::Engine e; e.prepare (sr); e.numPads = 1; e.pads[0].note = 36; e.pads[0].machine = m;
            auto* k = e.pads[0].k;
            k[kit::MDECAY] = 0.08f; k[kit::EVOL] = 1.0f; k[kit::ELFOWAVE] = choice (2, 8); k[kit::ELFOSYNC] = choice (sync, 12); k[kit::ELFOFREQ] = 0.136f;      /* about 0.5 Hz */
            k[kit::ELFOAMT] = 1.0f; k[kit::ELFODEST] = choice (LP_VOL + 1, LP_LFOFREQ + 1); k[kit::ELFORETRIG] = retrig ? 1.0f : 0.0f; k[kit::ELFOOFF] = 0.5f;
            std::vector<float> out, l (4800), r (4800);
            for (int h = 0; h < hits; ++h)
            {
                e.noteOn (0, 1.0f);
                float peak = 0;
                for (int b = 0; b < 5; ++b) { std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f); e.render (l.data(), r.data(), 4800, bpm); for (float x : l) peak = std::max (peak, std::abs (x)); }      /* 0.5 s at 48 kHz */
                CHECK (e.activeVoices() == 0, "LFO test: the hit is over before the next one");
                out.push_back (peak);
            }
            return out;
        };
        auto spread = [] (const std::vector<float>& x) { return (*std::max_element (x.begin(), x.end()) - *std::min_element (x.begin(), x.end())) / (*std::max_element (x.begin(), x.end()) + 1e-9f); };
        auto apart = [] (const std::vector<float>& x, size_t by) { float d = 0; for (size_t i = 0; i + by < x.size(); ++i) d = std::max (d, std::abs (x[i] - x[i + by])); return d / (*std::max_element (x.begin(), x.end()) + 1e-9f); };
        auto show = [] (const char* n, const std::vector<float>& x) { std::printf ("  %-22s", n); for (float v : x) std::printf (" %.2f", v); std::printf ("\n"); };
        const auto on = levels (true, 0, 120, 8), off = levels (false, 0, 120, 8), s120 = levels (false, 3, 120, 16), s60 = levels (false, 3, 60, 16);
        std::printf ("LFO on %s\n", kit::machineName (m)); show ("RETRIG on", on); show ("RETRIG off", off); show ("SYNC 1 bar, 120 BPM", s120); show ("SYNC 1 bar, 60 BPM", s60);
        CHECK (spread (on) < 0.2f, "RETRIG on: every hit the same");
        CHECK (spread (off) > 0.5f, "RETRIG off: the LFO runs on, the hits differ");
        CHECK (apart (s120, 4) < 0.2f && apart (s120, 2) > 0.3f, "SYNC at 120 BPM: round after four hits");
        CHECK (apart (s60, 8) < 0.2f && apart (s60, 4) > 0.3f, "SYNC follows the song: at 60 BPM round after eight");
    }
    std::printf (fails == 0 ? "kit: all good\n" : "kit: %d failed\n", fails);
    return fails == 0 ? 0 : 1;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The rack's lane editor (one lane of K1T: SAMPLE, SHAPE, PLAY) and the slicer window.
 * FL Studio's channel settings, cut down to what gets used and laid out in one panel. */
#pragma once
#include "Theme.h"
#include "../Session.h"
#include "../KitPlugin.h"

/* a waveform: the region (start/end handles) or, for the slicer, the slice markers */
class WaveView : public Component
{
public:
    kit::SampleRef smp;
    float a = 0.0f, b = 1.0f, fadeIn = 0.0f, fadeOut = 0.0f;   /* fades as fractions of the region (only drawn) */
    bool reverse = false, markerMode = false;
    std::vector<double> markers;                              /* 0..1 */
    std::function<void (float, float)> onRegion;
    std::function<void()> onMarkers;
    Colour col = theme::GLOW;

    void setSample (kit::SampleRef s) { if (s != smp) { smp = std::move (s); peaks.clear(); } repaint(); }
    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        g.setColour (WELL);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (LINE_HI);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        if (smp == nullptr) { print (g, markerMode ? "No sound" : "No sample - drop one here or LOAD", r, Justification::centred, 11.0f, DIM); return; }
        makePeaks();
        const float mid = r.getCentreY(), h = r.getHeight() * 0.45f;
        const float x0 = a * r.getWidth(), x1 = b * r.getWidth();
        for (int x = 0; x < (int) peaks.size(); ++x)
        {
            const bool in = markerMode || ((float) x >= x0 && (float) x <= x1);
            g.setColour (in ? col.withAlpha (0.85f) : DIM.withAlpha (0.35f));
            const auto [lo, hi] = peaks[(size_t) x];
            g.drawVerticalLine (x, mid - hi * h, mid - lo * h + 1.0f);
        }
        if (! markerMode)
        {
            g.setColour (Colour (0x99000000));
            g.fillRect (r.withRight (x0));
            g.fillRect (r.withLeft (x1));
            for (auto [x, label] : { std::pair { x0, "S" }, std::pair { x1, "E" } })
            {
                g.setColour (TEXT);
                g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
                auto hr = Rectangle<float> (jlimit (r.getX(), r.getRight() - 14.0f, x - 7), r.getY() + 2, 14, 14);
                g.fillRoundedRectangle (hr, 3);
                print (g, label, hr, Justification::centred, 9.0f, theme::dark (0xff050607));
            }
            /* the fades as lines over the region */
            const float w = x1 - x0;
            g.setColour (WARN.withAlpha (0.8f));
            if (fadeIn > 0) g.drawLine (x0, r.getBottom() - 2, x0 + jmin (w, fadeIn * w), r.getY() + 18, 1.2f);
            if (fadeOut > 0) g.drawLine (x1 - jmin (w, fadeOut * w), r.getY() + 18, x1, r.getBottom() - 2, 1.2f);
            if (reverse) print (g, "REVERSE", r.reduced (6, 4), Justification::bottomRight, 9.5f, WARN);
        }
        else
            for (size_t i = 0; i < markers.size(); ++i)
            {
                const float x = (float) markers[i] * r.getWidth();
                g.setColour (WARN);
                g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
                auto lr = Rectangle<float> (x + 2, r.getY() + 2, 22, 13);
                print (g, String ((int) i + 1), lr, Justification::centredLeft, 10.0f, WARN);
            }
    }
    void resized() override { peaks.clear(); }
    void mouseDown (const MouseEvent& e) override
    {
        const float w = (float) getWidth(), fx = e.position.x / w;
        grab = -1;
        if (! markerMode)
        {
            grab = std::abs (fx - a) * w < std::abs (fx - b) * w ? 0 : 1;   /* the nearer handle follows the mouse */
            mouseDrag (e);
            return;
        }
        for (size_t i = 0; i < markers.size(); ++i)
            if (std::abs (markers[i] * w - e.position.x) < 6)
            {
                if (e.mods.isPopupMenu() && i > 0) { markers.erase (markers.begin() + (long) i); if (onMarkers) onMarkers(); repaint(); return; }
                grab = (int) i;
                return;
            }
        if (! e.mods.isPopupMenu())
        {
            markers.push_back (jlimit (0.0, 1.0, (double) fx));
            std::sort (markers.begin(), markers.end());
            if (onMarkers) onMarkers();
            repaint();
        }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        const float fx = jlimit (0.0f, 1.0f, e.position.x / (float) getWidth());
        if (! markerMode && grab >= 0)
        {
            if (grab == 0) a = jmin (fx, b - 0.002f); else b = jmax (fx, a + 0.002f);
            if (onRegion) onRegion (a, b);
            repaint();
        }
        else if (markerMode && grab > 0 && grab < (int) markers.size())
        {
            const double lo = markers[(size_t) grab - 1] + 0.002, hi = grab + 1 < (int) markers.size() ? markers[(size_t) grab + 1] - 0.002 : 1.0;
            markers[(size_t) grab] = jlimit (lo, hi, (double) fx);
            if (onMarkers) onMarkers();
            repaint();
        }
    }
    void mouseMove (const MouseEvent&) override { setMouseCursor (markerMode ? MouseCursor::CrosshairCursor : MouseCursor::LeftRightResizeCursor); }

private:
    std::vector<std::pair<float, float>> peaks;
    int grab = -1;
    void makePeaks()
    {
        const int w = getWidth();
        if ((int) peaks.size() == w || smp == nullptr) return;
        peaks.assign ((size_t) w, { 0.0f, 0.0f });
        const auto& buf = smp->buf;
        const int n = buf.getNumSamples(), nc = buf.getNumChannels();
        const float norm = 1.0f / jmax (0.05f, smp->peak);
        for (int x = 0; x < w; ++x)
        {
            const int s0 = (int) ((int64) x * n / w), s1 = jmax (s0 + 1, (int) ((int64) (x + 1) * n / w));
            float lo = 0, hi = 0;
            for (int c = 0; c < nc; ++c)
            {
                auto mm = FloatVectorOperations::findMinAndMax (buf.getReadPointer (c, s0), jmin (s1, n) - s0);
                lo = jmin (lo, mm.getStart()); hi = jmax (hi, mm.getEnd());
            }
            peaks[(size_t) x] = { lo * norm, hi * norm };
        }
    }
};

/* ------------------------------------------------------------------------------------------ the lane --- */
class LanePanel : public Component, private ChangeListener
{
public:
    LanePanel (Session& se) : s (se)
    {
        addAndMakeVisible (wave);
        wave.onRegion = [this] (float a, float b) { if (auto* k = s.kit()) { k->setKnob (note(), kit::START, a); k->setKnob (note(), kit::END, b); } };
        auto knobFor = [this] (int which, uint32 seed, const char* tip) {
            auto* k = knobs.add (new ArtKnob (44.0f, seed));
            addChildComponent (k);
            k->get = [this, which] { auto* kt = s.kit(); return kt != nullptr ? kt->knob (note(), which) : kit::knobDefault (which); };
            k->set = [this, which] (float v) { if (auto* kt = s.kit()) { kt->setKnob (note(), which, v); wave.repaint(); } };
            k->resetTo = kit::knobDefault (which);
            k->text = [this, which] { auto* kt = s.kit(); return readFor (which, kt != nullptr ? kt->knob (note(), which) : kit::knobDefault (which)); };
            k->setTooltip (tip);
            knobWhich.add (which);
            return k;
        };
        knobFor (kit::TUNE, 701, "Tune in semitones");
        knobFor (kit::FINE, 702, "Fine tune in cents");
        knobFor (kit::GAIN, 703, "Level of this sound");
        knobFor (kit::PAN, 704, "Left / right");
        knobFor (kit::FADEIN, 705, "Fade in: softens a click at the start");
        knobFor (kit::FADEOUT, 706, "Fade out: softens the end of a slice");
        knobFor (kit::ATTACK, 711, "Attack: how fast it comes in");
        knobFor (kit::DECAY, 712, "Decay: how fast it dies away (all the way right: the whole sample)");
        knobFor (kit::RELEASE, 713, "Release: how long it rings after the step ends (in GATE mode)");
        knobFor (kit::CUTOFF, 714, "Filter cutoff");
        knobFor (kit::RESO, 715, "Filter resonance");
        knobFor (kit::DRIVE, 716, "Drive: warm to dirty");
        knobFor (kit::SWING, 721, "Swing for this lane only: the off-beat 16ths come later");
        knobFor (kit::MPITCH, 771, "PITCH: the machine's note");
        knobFor (kit::MDECAY, 772, "DECAY: how long it rings");
        knobFor (kit::MCOLOR, 773, "COLOR: square modulation + drive (KICK), inharmonic (SNARE, PERC), tight (CLAP), tune A (METAL), ratio (TONE), chord (CHORD)");
        knobFor (kit::MSHAPE, 774, "SHAPE: FM amount and feedback (KICK, SNARE, METAL), the hands spread (CLAP), FM amount (PERC, TONE), spread (CHORD)");
        knobFor (kit::MSWEEP, 775, "SWEEP: pitch drop depth and time (KICK, SNARE, PERC), filter drop (CLAP), tune B (METAL), feedback (TONE), wave (CHORD)");
        knobFor (kit::MCONTOUR, 776, "CONTOUR: how much of the FM fades with the hit (CLAP: FM ring, CHORD: filter envelope)");
        /* ERROR KIT: the deeper knobs of the LXR engine (SHAPE page) */
        knobFor (kit::EWAVE, 901, "WAVE: the main oscillator - sine, triangle, saw, rectangle, noise, pulse");
        knobFor (kit::EPWM, 902, "PWM: the pulse width when WAVE is pulse");
        knobFor (kit::EFMWAVE, 903, "FM WAVE: the wave of the (first) modulation oscillator");
        knobFor (kit::EFMMODE, 904, "MODE: FM - the second oscillator modulates the first  |  MIX - both are mixed (808 cowbell)");
        knobFor (kit::EFM2WAVE, 905, "FM2 WAVE: the wave of the second modulation oscillator");
        knobFor (kit::EATTACK, 906, "ATTACK: rise time; with REPEAT on, the time of the repeats (claps)");
        knobFor (kit::ESLOPE, 907, "SLOPE: the decay curve - left exponential (tight), middle linear, right logarithmic (fat)");
        knobFor (kit::EREPEAT, 908, "REPEAT: retriggers the start of the envelope - 3 or 4 for a clap");
        knobFor (kit::EMODSLOPE, 909, "SWEEP SLOPE: the curve of the pitch sweep");
        knobFor (kit::ECLICK, 910, "CLICK: the attack - SNAP (pitch snap), OFFSET (start phase pop) or a short sample");
        knobFor (kit::ECLICKVOL, 911, "CLICK LEVEL: how loud the click is (SNAP: how deep, OFFSET: how hard the pop)");
        knobFor (kit::ECLICKFREQ, 912, "CLICK PITCH: how fast the click plays (SNAP: how short)");
        knobFor (kit::EFILTTYPE, 913, "FILTER: LP, HP, BP, unity BP, notch, peak or LP2 (screaming digital resonance)");
        knobFor (kit::EFILTF, 914, "CUTOFF: the filter frequency");
        knobFor (kit::EFILTR, 915, "RESO: the filter resonance");
        knobFor (kit::EFILTDRV, 916, "DRIVE: how hot the filter is driven");
        knobFor (kit::EDIST, 917, "DIST: soft saturation up to hard clipping");
        knobFor (kit::ECRUSH, 918, "CRUSH: sample rate reduction - from crisp to destroyed");
        knobFor (kit::EVOL, 919, "LEVEL: the voice's own volume (as on the hardware; LEVEL on SOUND is the lane's mixer level)");
        knobFor (kit::EVELO, 920, "VELO: ON - harder hits are louder, OFF - every hit equally loud");
        knobFor (kit::ELFOFREQ, 921, "LFO RATE: how fast the LFO moves");
        knobFor (kit::ELFOWAVE, 922, "LFO WAVE: sine, triangle, saw up, saw down, rectangle, noise, exp up, exp down");
        knobFor (kit::ELFOSYNC, 923, "LFO SYNC: OFF or a note length of the song tempo");
        knobFor (kit::ELFORETRIG, 924, "RETRIG: ON - the LFO starts again at every hit");
        knobFor (kit::ELFOOFF, 925, "LFO PHASE: where the LFO starts at a hit");
        knobFor (kit::ELFOAMT, 926, "LFO AMT: how far the LFO moves its target");
        knobFor (kit::ELFODEST, 927, "LFO TO: which of this voice's knobs the LFO moves");
        knobFor (kit::EVELAMT, 928, "VEL AMT: how far the hit's velocity moves its target (soft hits down, hard hits up)");
        knobFor (kit::EVELDEST, 929, "VEL TO: which of this voice's knobs the velocity moves");
        for (int i = 0; i < (int) kit::NMACHINE; ++i)
        {
            auto& b = machineBtn[i];
            b.text = kit::machineName (i);
            addChildComponent (b);
            b.textHeight = 10.0f;
            b.setTooltip (i == 0 ? "SAMPLE: the lane plays a sample file"
                          : kit::isError (i) ? "ERROR KIT: a drum voice of the LXR engine - more knobs on the SHAPE page"
                          : i == kit::M_FMDRUM ? "FM DRUM: two sines, one bending the other - zaps, toms, metallic bass hits"
                          : i == kit::M_PHYS ? "PHYS: a struck resonator - strings, wood, metal bars and bells, from a soft mallet to a stick"
                                             : "FM KIT: a synthesized FM drum, six knobs, no sample needed");
            b.isOn = [this, i] { return (int) flag ("machine", 0) == i; };
            b.onClick = [this, i] { setFlag ("machine", i); };
        }
        auto btn = [this] (CapButton& b, const char* tip) { addChildComponent (b); b.textHeight = 11.0f; b.setTooltip (tip); };
        btn (loadBtn, "Load a sample onto this lane (or drop a file on the lane)");
        btn (revBtn, "Play it backwards");
        btn (normBtn, "Bring the loudest point to 0 dB");
        btn (sliceBtn, "Cut a loop into lanes: every hit gets its own lane and step");
        btn (fitBtn, "Fit a loop to the song's tempo (it plays faster or slower)");
        btn (gateBtn, "ONE SHOT: always plays to the end  |  GATE: stops with the step's length");
        btn (dupBtn, "A copy of this lane with its sound and steps");
        btn (ownBtn, "Move this lane to a track of its own, with its own fader and effects in MIX");
        for (int i = 0; i < 4; ++i)
        {
            btn (filterBtn[i], "Filter type");
            filterBtn[i].isOn = [this, i] { return (int) flag ("filter", 0) == i; };
            filterBtn[i].onClick = [this, i] { setFlag ("filter", i); };
        }
        for (int i = 0; i < 5; ++i)
        {
            btn (chokeBtn[i], "Choke group: a sound in the same group stops the others (closed hat cuts the open hat)");
            chokeBtn[i].isOn = [this, i] { return (int) flag ("choke", 0) == i; };
            chokeBtn[i].onClick = [this, i] { setFlag ("choke", i); };
        }
        revBtn.isOn = [this] { return (bool) flag ("reverse", false); };
        revBtn.onClick = [this] { setFlag ("reverse", ! (bool) flag ("reverse", false)); };
        gateBtn.isOn = [this] { return (bool) flag ("gate", false); };
        gateBtn.onClick = [this] { setFlag ("gate", ! (bool) flag ("gate", false)); };
        fitBtn.isOn = [this] { return (double) flag ("fitBpm", 0.0) > 1; };
        fitBtn.onClick = [this] {
            auto* k = s.kit();
            if (k == nullptr) return;
            if ((double) flag ("fitBpm", 0.0) > 1) { setFlag ("fitBpm", 0.0); return; }
            auto smp = k->sampleOf (note());
            if (smp == nullptr) return;
            const double secs = (k->knob (note(), kit::END) - k->knob (note(), kit::START)) * smp->buf.getNumSamples() / smp->rate;
            setFlag ("fitBpm", kit::guessBpm (std::abs (secs)));
        };
        normBtn.onClick = [this] { if (auto* k = s.kit()) { k->normalise (note()); repaint(); } };
        loadBtn.onClick = [this] { if (onLoad) onLoad(); };
        sliceBtn.onClick = [this] { if (auto* k = s.kit()) { auto f = k->padFile (note()); if (onSlice && f.existsAsFile()) onSlice (f); } };
        dupBtn.onClick = [this] { s.duplicateLane (lane()); };
        ownBtn.onClick = [this] { s.laneToOwnTrack (lane()); };
        s.addChangeListener (this);
    }
    ~LanePanel() override { s.removeChangeListener (this); }

    int page = 1;                                      /* 1 SAMPLE, 2 SHAPE, 3 PLAY */
    bool showTitle = true;                             /* off in the inspector, which has its own */
    std::function<int()> lane;                         /* the rack's selected lane */
    std::function<void()> onLoad;
    std::function<void (const File&)> onSlice;

    void update()
    {
        auto* k = s.kit();
        const bool ok = k != nullptr;
        if (ok)
        {
            wave.setSample (k->sampleOf (note()));
            wave.a = jmin (k->knob (note(), kit::START), k->knob (note(), kit::END));
            wave.b = jmax (k->knob (note(), kit::START), k->knob (note(), kit::END));
            const double len = jmax (1.0e-6, (double) (wave.b - wave.a) * (wave.smp != nullptr ? wave.smp->buf.getNumSamples() / wave.smp->rate : 1.0));
            wave.fadeIn = (float) (kit::fadeInMs (k->knob (note(), kit::FADEIN)) / 1000.0 / len);
            wave.fadeOut = (float) (kit::fadeOutMs (k->knob (note(), kit::FADEOUT)) / 1000.0 / len);
            wave.reverse = (bool) flag ("reverse", false);
        }
        const bool synth = machine() != kit::M_SAMPLE, err = kit::isError (machine());
        wave.setVisible (ok && page == 1 && ! synth);
        for (int i = 0; i < knobs.size(); ++i)
        {
            const int w = knobWhich[i];
            const int pg = (w == kit::SWING || w >= kit::ELFOFREQ) ? 3 : (w >= kit::ATTACK && w <= kit::DRIVE) || w >= kit::EWAVE ? 2 : 1;
            bool show = ok && pg == page;
            if (w >= kit::ELFOFREQ) show = show && err;                                    /* ERROR KIT: LFO and velocity on PLAY */
            else if (w >= kit::EWAVE) show = show && errorKnobs().contains (w);           /* ERROR KIT: its SHAPE page */
            else if (pg == 2) show = show && ! err;                                        /* it has its own envelope and filter */
            else if (pg == 1 && w >= kit::MPITCH) show = show && synth;                    /* the machine's six knobs */
            else if (pg == 1 && w != kit::GAIN && w != kit::PAN) show = show && ! synth;   /* the sample's knobs */
            knobs[i]->setVisible (show);
        }
        for (auto& b : machineBtn) b.setVisible (ok && page == 1);
        for (auto* b : { &loadBtn, &revBtn, &normBtn, &sliceBtn, &fitBtn }) b->setVisible (ok && page == 1 && ! synth);
        for (auto& b : filterBtn) b.setVisible (ok && page == 2 && ! err);
        for (auto& b : chokeBtn) b.setVisible (ok && page == 3);
        for (auto* b : { &gateBtn, &dupBtn, &ownBtn }) b->setVisible (ok && page == 3);
        fitBtn.text = (double) flag ("fitBpm", 0.0) > 1 ? "FIT " + String ((double) flag ("fitBpm", 0.0), 1) : String ("FIT TO TEMPO");
        gateBtn.text = (bool) flag ("gate", false) ? "GATE" : "ONE SHOT";
        resized();
        repaint();
        for (auto* c : getChildren()) c->repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().withTrimmedTop (showTitle ? 44 : 18);
        const int w = r.getWidth();
        auto row = [&r] (int h) { auto x = r.removeFromTop (h); r.removeFromTop (10); return x; };
        /* in a wide zone, buttons and knobs keep their size and sit side by side - they don't stretch over the screen */
        const bool wide = w >= 640;
        auto split = [wide] (Rectangle<int> x, Array<Component*> cs, int gap = 4, int maxW = 128) {
            int cw = (x.getWidth() - gap * (cs.size() - 1)) / jmax (1, cs.size());
            if (wide) cw = jmin (cw, maxW);
            for (auto* c : cs) { c->setBounds (x.removeFromLeft (cw)); x.removeFromLeft (gap); }
        };
        auto knobRow = [&] (Array<int> which) {
            auto x = row (70);
            Array<Component*> cs;
            for (int k : which) cs.add (knobs[knobWhich.indexOf (k)]);
            split (x.withTrimmedTop (16), cs, 10, 76);
        };
        if (page == 1)
        {
            /* MACHINE: SAMPLE or one of the six synthesized drums */
            r.removeFromTop (6);
            /* row 1: SAMPLE and the ERROR KIT's four voices, row 2: the FM KIT's seven machines */
            if (wide)
            {
                split (row (26), { &machineBtn[0], &machineBtn[kit::M_EDRUM], &machineBtn[kit::M_ESNARE], &machineBtn[kit::M_ECYMBAL], &machineBtn[kit::M_EHAT],
                                   &machineBtn[kit::M_FMDRUM], &machineBtn[kit::M_PHYS] }, 4, 84);
                split (row (26).withTrimmedLeft (88), { &machineBtn[1], &machineBtn[2], &machineBtn[7], &machineBtn[3], &machineBtn[4], &machineBtn[5], &machineBtn[6] }, 4, 84);
            }
            else
            {
                split (row (24), { &machineBtn[0], &machineBtn[kit::M_EDRUM], &machineBtn[kit::M_ESNARE], &machineBtn[kit::M_ECYMBAL] }, 3);
                split (row (24), { &machineBtn[kit::M_EHAT], &machineBtn[kit::M_FMDRUM], &machineBtn[kit::M_PHYS] }, 3);
                split (row (24), { &machineBtn[1], &machineBtn[2], &machineBtn[7], &machineBtn[3] }, 3);
                split (row (24), { &machineBtn[4], &machineBtn[5], &machineBtn[6] }, 3);
            }
        }
        if (page == 1 && machine() != kit::M_SAMPLE)
        {
            r.removeFromTop (6);
            if (wide) knobRow ({ kit::MPITCH, kit::MDECAY, kit::MCOLOR, kit::MSHAPE, kit::MSWEEP, kit::MCONTOUR, kit::GAIN, kit::PAN });
            else
            {
                knobRow ({ kit::MPITCH, kit::MDECAY, kit::MCOLOR });
                knobRow ({ kit::MSHAPE, kit::MSWEEP, kit::MCONTOUR });
                knobRow ({ kit::GAIN, kit::PAN });
            }
        }
        else if (page == 1 && wide)
        {
            /* the waveform takes all the height that is left: a taller zone = a bigger wave */
            wave.setBounds (r.removeFromTop (jmax (104, r.getHeight() - 28 - 10 - 4 - 70 - 10)));
            r.removeFromTop (10);
            split (row (28), { &loadBtn, &revBtn, &normBtn, &sliceBtn, &fitBtn }, 6, 120);
            r.removeFromTop (4);
            knobRow ({ kit::TUNE, kit::FINE, kit::GAIN, kit::PAN, kit::FADEIN, kit::FADEOUT });
        }
        else if (page == 1)
        {
            wave.setBounds (row (104));
            split (row (28), { &loadBtn, &revBtn, &normBtn });
            split (row (28), { &sliceBtn, &fitBtn });
            r.removeFromTop (4);
            knobRow ({ kit::TUNE, kit::FINE, kit::GAIN, kit::PAN });
            knobRow ({ kit::FADEIN, kit::FADEOUT });
        }
        else if (page == 2 && kit::isError (machine()))
        {
            /* the LXR engine's own sound: oscillators and envelope, then click, filter and dirt */
            r.removeFromTop (4);
            auto ek = errorKnobs();
            const int per = wide ? 8 : 4;
            for (int i = 0; i < ek.size(); i += per)
            {
                Array<int> rowK;
                for (int j = i; j < jmin (ek.size(), i + per); ++j) rowK.add (ek[j]);
                knobRow (rowK);
            }
        }
        else if (page == 2)
        {
            r.removeFromTop (4);
            knobRow ({ kit::ATTACK, kit::DECAY, kit::RELEASE });
            r.removeFromTop (26);
            split (row (28).withTrimmedLeft (0), { &filterBtn[0], &filterBtn[1], &filterBtn[2], &filterBtn[3] }, 4, 90);
            knobRow ({ kit::CUTOFF, kit::RESO, kit::DRIVE });
        }
        else
        {
            r.removeFromTop (20);
            split (row (28), { &chokeBtn[0], &chokeBtn[1], &chokeBtn[2], &chokeBtn[3], &chokeBtn[4] }, 4, 64);
            r.removeFromTop (16);
            split (row (28), { &gateBtn }, 4, 160);
            r.removeFromTop (4);
            knobRow ({ kit::SWING });
            r.removeFromTop (6);
            split (row (30), { &dupBtn, &ownBtn }, 4, 200);
            if (kit::isError (machine()))
            {
                r.removeFromTop (8);
                if (wide) knobRow ({ kit::ELFOFREQ, kit::ELFOWAVE, kit::ELFOSYNC, kit::ELFORETRIG, kit::ELFOOFF, kit::ELFOAMT, kit::ELFODEST });
                else { knobRow ({ kit::ELFOFREQ, kit::ELFOWAVE, kit::ELFOSYNC, kit::ELFORETRIG }); knobRow ({ kit::ELFOOFF, kit::ELFOAMT, kit::ELFODEST }); }
                knobRow ({ kit::EVELAMT, kit::EVELDEST });
            }
        }
        ignoreUnused (w);
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        auto* c = s.stepClip();
        auto* ch = c != nullptr ? c->getChannels()[lane()] : nullptr;
        if (showTitle) print (g, ch != nullptr ? ch->name.get().toUpperCase() : String(), r.withHeight (26), Justification::centredLeft, 18.0f);
        if (showTitle) print (g, "note " + String (note()) + (s.kit() != nullptr && s.kit()->padFile (note()).existsAsFile() ? "  |  " + s.kit()->padFile (note()).getFileName() : String()),
               r.withTop (24).withHeight (14), Justification::centredLeft, 10.0f, DIM);
        if (s.kit() == nullptr)
        {
            print (g, "SAMPLE, SHAPE and PLAY edit the sounds of the built-in K1T. The KIT now is a plugin with its own panel: switch KIT to \"K1T\" to edit samples here.",
                   r.withTop (showTitle ? 60.0f : 20.0f).withHeight (100), Justification::topLeft, 12.0f, TEXT.withAlpha (0.6f), 5);
            return;
        }
        for (int i = 0; i < knobs.size(); ++i)
            if (knobs[i]->isVisible())
            {
                static const char* names[kit::NKNOB] = { "START", "END", "FADE IN", "FADE OUT", "TUNE", "FINE", "LEVEL", "PAN", "ATTACK", "DECAY", "RELEASE", "CUTOFF", "RESO", "DRIVE", "SWING", "PITCH", "DECAY", "COLOR", "SHAPE", "SWEEP", "CONTOUR",
                                                         "WAVE", "PWM", "ATTACK", "SLOPE", "REPEAT", "SWP SLOPE", "FM WAVE", "MODE", "FM2 WAVE",
                                                         "CLICK", "CLICK LVL", "CLICK PIT", "CUTOFF", "RESO", "FILTER", "DRIVE", "DIST", "CRUSH",
                                                         "LEVEL", "VELO", "LFO RATE", "LFO WAVE", "LFO SYNC", "RETRIG", "LFO PHASE", "LFO AMT", "LFO TO", "VEL AMT", "VEL TO" };
                auto kb = knobs[i]->getBounds().toFloat();
                const char* nm = errorName (knobWhich[i]);
                print (g, nm != nullptr ? nm : names[knobWhich[i]], kb.withY (kb.getY() - 15).withHeight (13), Justification::centred, 9.5f, DIM);
            }
        if (page == 1 && machineBtn[0].isVisible())
        {
            print (g, "MACHINE  |  ERROR KIT", machineBtn[0].getBounds().toFloat().withY ((float) machineBtn[0].getY() - 15).withHeight (13).withWidth (200), Justification::centredLeft, 9.5f, DIM);
            const auto fm = machineBtn[1].getBounds().toFloat();
            if (fm.getY() > machineBtn[0].getBottom() && fm.getX() > 80)
                print (g, "FM KIT", fm.withX (fm.getX() - 86).withWidth (80), Justification::centredRight, 9.5f, DIM);
        }
        if (page == 2 && filterBtn[0].isVisible())
            print (g, "FILTER", filterBtn[0].getBounds().toFloat().withY ((float) filterBtn[0].getY() - 16).withHeight (13).withWidth (80), Justification::centredLeft, 9.5f, DIM);
        if (page == 3 && chokeBtn[0].isVisible())
        {
            print (g, "CHOKE GROUP", chokeBtn[0].getBounds().toFloat().withY ((float) chokeBtn[0].getY() - 16).withHeight (13).withWidth (120), Justification::centredLeft, 9.5f, DIM);
            print (g, "PLAYS", gateBtn.getBounds().toFloat().withY ((float) gateBtn.getY() - 16).withHeight (13).withWidth (120), Justification::centredLeft, 9.5f, DIM);
        }
    }

private:
    friend class KitView;                              /* the big KIT panel in the lower zone uses this one's logic */
    Session& s;
    WaveView wave;
    OwnedArray<ArtKnob> knobs;
    Array<int> knobWhich;
    CapButton loadBtn { "LOAD", 731 }, revBtn { "REVERSE", 732 }, normBtn { "NORMALIZE", 733 }, sliceBtn { "SLICE...", 734 }, fitBtn { "FIT TO TEMPO", 735 };
    CapButton filterBtn[4] { { "OFF", 741 }, { "LP", 742 }, { "HP", 743 }, { "BP", 744 } };
    CapButton chokeBtn[5] { { "OFF", 751 }, { "1", 752 }, { "2", 753 }, { "3", 754 }, { "4", 755 } };
    CapButton gateBtn { "ONE SHOT", 761 }, dupBtn { "DUPLICATE", 762 }, ownBtn { "OWN TRACK", 763 };
    CapButton machineBtn[kit::NMACHINE] { { "", 781 }, { "", 782 }, { "", 783 }, { "", 784 }, { "", 785 }, { "", 786 }, { "", 787 }, { "", 788 },
                                          { "", 789 }, { "", 790 }, { "", 791 }, { "", 792 }, { "", 793 }, { "", 794 }, { "", 795 }, { "", 796 }, { "", 797 }, { "", 798 } };
    int machine() const { return (int) flag ("machine", 0); }
    /* ERROR KIT: which deeper knobs this voice has, in the order of its SHAPE page */
    Array<int> errorKnobs() const
    {
        using namespace kit;
        switch (machine())
        {
            case M_EDRUM:   return { EWAVE, EPWM, EFMWAVE, EFMMODE, EATTACK, ESLOPE, EMODSLOPE, ECLICK, ECLICKVOL, ECLICKFREQ, EFILTTYPE, EFILTF, EFILTR, EFILTDRV, EDIST, ECRUSH, EVOL, EVELO };
            case M_ESNARE:  return { EWAVE, EPWM, EATTACK, ESLOPE, EREPEAT, EMODSLOPE, ECLICK, ECLICKVOL, ECLICKFREQ, EFILTTYPE, EFILTF, EFILTR, EFILTDRV, EDIST, ECRUSH, EVOL, EVELO };
            case M_ECYMBAL: return { EWAVE, EPWM, EFMWAVE, EFM2WAVE, EATTACK, ESLOPE, EREPEAT, ECLICK, ECLICKVOL, ECLICKFREQ, EFILTTYPE, EFILTF, EFILTR, EFILTDRV, EDIST, ECRUSH, EVOL, EVELO };
            case M_EHAT:    return { EWAVE, EPWM, EFMWAVE, EFM2WAVE, EATTACK, ESLOPE, ECLICK, ECLICKVOL, ECLICKFREQ, EFILTTYPE, EFILTF, EFILTR, EFILTDRV, EDIST, ECRUSH, EVOL, EVELO };
            default:        return {};
        }
    }
    /* ERROR KIT: what the six main knobs do on this voice (nullptr: the usual name) */
    const char* errorName (int which) const
    {
        const int m = machine();
        if (which < kit::MCOLOR || which > kit::MCONTOUR) return nullptr;
        static const char* fmd[4] = { "MOD PITCH", "FM AMT", "PITCH DROP", "FM TIME" };
        static const char* phy[4] = { "BRIGHT", "MATERIAL", "MALLET", "BODY" };
        static const char* ana[4][4] = { { "TONE", "DRIVE", "SNAP", "HOLD" }, { "TONE", "DRIVE", "SNAP", "SKIN" }, { "TONE", "DRIVE", "SNAP", "NOISE" }, { "TONE", "DRIVE", "SWEEP", "SNAP" } };
        if (kit::isAnalog (m)) return ana[m - kit::M_AKICK][which - kit::MCOLOR];
        if (m == kit::M_FMDRUM) return fmd[which - kit::MCOLOR];
        if (m == kit::M_PHYS) return phy[which - kit::MCOLOR];
        if (! kit::isError (m)) return nullptr;
        static const char* drum[4]  = { "FM AMT", "FM PITCH", "SWEEP", "SWP TIME" };
        static const char* snare[4] = { "NOISE", "NOISE MIX", "SWEEP", "SWP TIME" };
        static const char* metal[4] = { "MOD1 PIT", "MOD1 AMT", "MOD2 PIT", "MOD2 AMT" };
        const int i = which - kit::MCOLOR;
        return m == kit::M_EDRUM ? drum[i] : m == kit::M_ESNARE ? snare[i] : metal[i];
    }
    String readFor (int which, float v) const
    {
        if (kit::isAnalog (machine()))
        {
            const int a = machine() - kit::M_AKICK;
            if (which == kit::MPITCH) { const float f = kit::AnalogVoice::hz (a, v); return f < 1000 ? String (roundToInt (f)) + " Hz" : String (f / 1000, 1) + " kHz"; }
            if (which == kit::MDECAY) { const float t = kit::AnalogVoice::seconds (a, v); return t < 1 ? String (roundToInt (t * 1000)) + " ms" : String (t, 1) + " s"; }
            if (which >= kit::MCOLOR && which <= kit::MCONTOUR) return String (roundToInt (v * 100));
        }
        if (! kit::isError (machine())) return read (which, v);
        const int q = roundToInt (jlimit (0.0f, 1.0f, v) * 127.0f);
        static const char* waves[6] = { "SINE", "TRI", "SAW", "RECT", "NOISE", "PULSE" };
        static const char* filt[8] = { "LP", "HP", "BP", "UNITY BP", "NOTCH", "PEAK", "LP2", "OFF" };
        switch (which)
        {
            case kit::MPITCH:    return MidiMessage::getMidiNoteName (q, true, true, 3);
            case kit::MSHAPE:    if (machine() == kit::M_EDRUM) return MidiMessage::getMidiNoteName (q, true, true, 3); break;
            case kit::MCOLOR:    if (machine() == kit::M_ECYMBAL || machine() == kit::M_EHAT) return MidiMessage::getMidiNoteName (q, true, true, 3); break;
            case kit::MSWEEP:    if (machine() == kit::M_ECYMBAL || machine() == kit::M_EHAT) return MidiMessage::getMidiNoteName (q, true, true, 3); break;
            case kit::EWAVE: case kit::EFMWAVE: case kit::EFM2WAVE: return waves[jmin (5, q * 6 / 128)];
            case kit::EFMMODE:   return q >= 64 ? "MIX" : "FM";
            case kit::EFILTTYPE: return filt[jmin (7, q * 8 / 128)];
            case kit::ECLICK:    return lxr_transientName (q * 14 / 128);
            case kit::EREPEAT:   { const int n = q * 16 / 128; return n == 0 ? String ("OFF") : "x" + String (n); }
            case kit::EVELO: case kit::ELFORETRIG: return q >= 64 ? "ON" : "OFF";
            case kit::ELFOWAVE:  { static const char* w[8] = { "SINE", "TRI", "SAW UP", "SAW DN", "RECT", "NOISE", "EXP UP", "EXP DN" }; return w[jmin (7, q * 8 / 128)]; }
            case kit::ELFOSYNC:  { static const char* y[12] = { "FREE", "4/1", "2/1", "1/1", "1/2", "1/3", "1/4", "1/6", "1/8", "1/12", "1/16", "1/32" }; return y[jmin (11, q * 12 / 128)]; }
            case kit::ELFODEST: case kit::EVELDEST:
            {
                static const char* lp[LP_LFOFREQ] = { "PITCH", "FINE", "WAVE", "PWM", "ATTACK", "DECAY", "SLOPE", "REPEAT", "SWP TIME", "SWP SLOPE", "SWEEP",
                                                      "FM/MOD1 AMT", "FM/MOD1 PIT", "FM WAVE", "MODE", "MOD2 AMT", "MOD2 PIT", "MOD2 WAVE", "NOISE", "MIX",
                                                      "CLICK", "CLICK LVL", "CLICK PIT", "CUTOFF", "RESO", "FILTER", "DRIVE", "DIST", "CRUSH", "LEVEL", "VELO" };
                const int d = jmin ((int) LP_LFOFREQ, q * ((int) LP_LFOFREQ + 1) / 128);
                return d == 0 ? String ("OFF") : String (lp[d - 1]);
            }
            case kit::GAIN: case kit::PAN: case kit::FINE: case kit::TUNE: return read (which, v);
            default: break;
        }
        return String (q);
    }

    int note() const
    {
        auto* c = s.stepClip();
        auto* ch = c != nullptr && lane ? c->getChannels()[lane()] : nullptr;
        return ch != nullptr ? s.laneNote (lane()) : 36;   /* muted lanes too: their own note */
    }
    var flag (const char* id, var def) const { auto* k = s.kit(); return k != nullptr ? k->flag (note(), id, def) : def; }
    void setFlag (const char* id, var v) { if (auto* k = s.kit()) { k->setFlag (note(), id, v); update(); } }
    static String read (int which, float v)
    {
        switch (which)
        {
            case kit::TUNE:    { const int st = kit::semis (v); return (st > 0 ? "+" : "") + String (st); }
            case kit::FINE:    return String (roundToInt (kit::cents (v))) + " c";
            case kit::GAIN:    return String (kit::gainDb (v), 1) + " dB";
            case kit::PAN:     return std::abs (v - 0.5f) < 0.01f ? String ("C") : (v < 0.5f ? "L" : "R") + String (roundToInt (std::abs (v - 0.5f) * 200));
            case kit::FADEIN:  return String (roundToInt (kit::fadeInMs (v))) + " ms";
            case kit::FADEOUT: return String (roundToInt (kit::fadeOutMs (v))) + " ms";
            case kit::ATTACK:  return String (roundToInt (kit::attackMs (v))) + " ms";
            case kit::DECAY:   return kit::decayOff (v) ? String ("FULL") : String (kit::decayS (v), 2) + " s";
            case kit::RELEASE: return String (roundToInt (kit::releaseMs (v))) + " ms";
            case kit::CUTOFF:  { const float hz = kit::cutoffHz (v); return hz >= 1000 ? String (hz / 1000.0f, 1) + "k" : String (roundToInt (hz)); }
            default:           return String (roundToInt (v * 100)) + " %";
        }
    }
    void changeListenerCallback (ChangeBroadcaster*) override { if (isVisible()) update(); }
};

/* ------------------------------------------------------------------------------------------ the slicer --- */
class SliceDialog : public Component
{
public:
    SliceDialog (Session& se, const File& f) : s (se), file (f)
    {
        smp = KitPlugin::load (f);
        addAndMakeVisible (wave);
        wave.markerMode = true;
        wave.setSample (smp);
        wave.onMarkers = [this] { mode = -1; for (auto& b : modeBtn) b.repaint(); repaint(); };
        if (smp != nullptr)
        {
            /* the hits are found in a mono mix */
            const int n = smp->buf.getNumSamples();
            mono.resize ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                float x = 0;
                for (int c = 0; c < smp->buf.getNumChannels(); ++c) x += smp->buf.getSample (c, i);
                mono[(size_t) i] = x / (float) smp->buf.getNumChannels();
            }
            seconds = n / smp->rate;
            bpm = kit::guessBpm (seconds, &bars);
        }
        const char* names[] = { "HITS", "1/4", "1/8", "1/16" };
        for (int i = 0; i < 4; ++i)
        {
            modeBtn[i].text = names[i];
            addAndMakeVisible (modeBtn[i]);
            modeBtn[i].textHeight = 11.0f;
            modeBtn[i].isOn = [this, i] { return mode == i; };
            modeBtn[i].onClick = [this, i] { mode = i; slice(); };
        }
        modeBtn[0].setTooltip ("Cut at every hit the slicer hears (SENS: how many)");
        addAndMakeVisible (sens);
        sens.get = [this] { return sensitivity; };
        sens.set = [this] (float v) { sensitivity = v; mode = 0; slice(); };
        sens.resetTo = 0.5f;
        sens.text = [this] { return String (roundToInt (sensitivity * 100)) + " %"; };
        sens.setTooltip ("How many hits: more to the right");
        addAndMakeVisible (bpmField);
        bpmField.setFont (theme::mono (15.0f));
        bpmField.setJustification (Justification::centred);
        bpmField.setColour (TextEditor::backgroundColourId, theme::WELL);
        bpmField.setColour (TextEditor::outlineColourId, theme::LINE_HI);
        bpmField.setText (String (bpm, 2), false);
        bpmField.onTextChange = [this] { const double v = bpmField.getText().getDoubleValue(); if (v >= 40 && v <= 300) { bpm = v; if (mode > 0) slice(); repaint(); } };
        bpmField.setTooltip ("The loop's tempo (found from its length): the steps are placed with it");
        for (auto* b : { &replaceBtn, &addBtn, &cancelBtn }) { addAndMakeVisible (b); b->textHeight = 12.0f; }
        replaceBtn.setTooltip ("The slices replace the rack's lanes");
        addBtn.setTooltip ("The slices are added under the lanes there are");
        replaceBtn.onClick = [this] { go (true); };
        addBtn.onClick = [this] { go (false); };
        cancelBtn.onClick = [this] { close(); };
        slice();
        setSize (820, 380);
    }

    static void open (Session& s, const File& f)
    {
        DialogWindow::LaunchOptions o;
        o.content.setOwned (new SliceDialog (s, f));
        o.dialogTitle = "SLICE " + f.getFileName().toUpperCase();
        o.dialogBackgroundColour = theme::dark (0xff0d0f12);
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        o.launchAsync();
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (theme::dark (0xff0d0f12));
        auto r = getLocalBounds().reduced (18).toFloat();
        print (g, "SLICER", r.withHeight (24), Justification::centredLeft, 18.0f);
        print (g, String ((int) wave.markers.size()) + " SLICES  |  " + String (seconds, 2) + " s  |  " + String (bars) + (bars == 1 ? " BAR" : " BARS"),
               r.withHeight (24), Justification::centredRight, 12.0f, wave.markers.size() > 16 ? REC : DIM);
        print (g, "click: add a cut  |  drag a cut: move it  |  right-click a cut: remove it", wave.getBounds().toFloat().translated (0, (float) wave.getHeight() + 4).withHeight (14),
               Justification::centredLeft, 10.0f, DIM);
        auto lbl = [&] (Component& c, const char* t) { print (g, t, c.getBounds().toFloat().withY ((float) c.getY() - 16).withHeight (13).withWidth (120), Justification::centredLeft, 9.5f, DIM); };
        lbl (modeBtn[0], "CUT AT");
        lbl (sens, "SENS");
        lbl (bpmField, "LOOP BPM");
        if (wave.markers.size() > 16)
            print (g, "The rack holds 16 lanes: fewer cuts (SENS down or a coarser grid)", Rectangle<float> (r.getX(), r.getBottom() - 54, r.getWidth(), 14), Justification::centredLeft, 11.0f, REC);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (18);
        r.removeFromTop (34);
        wave.setBounds (r.removeFromTop (170));
        r.removeFromTop (40);
        auto row = r.removeFromTop (60);
        for (auto& b : modeBtn) { b.setBounds (row.removeFromLeft (64).withTrimmedTop (16).withHeight (30)); row.removeFromLeft (4); }
        row.removeFromLeft (20);
        sens.setBounds (row.removeFromLeft (70).withTrimmedTop (14));
        row.removeFromLeft (20);
        bpmField.setBounds (row.removeFromLeft (100).withTrimmedTop (16).withHeight (30));
        auto bottom = getLocalBounds().reduced (18).removeFromBottom (34);
        cancelBtn.setBounds (bottom.removeFromRight (100));
        bottom.removeFromRight (8);
        addBtn.setBounds (bottom.removeFromRight (130));
        bottom.removeFromRight (8);
        replaceBtn.setBounds (bottom.removeFromRight (160));
    }

private:
    Session& s;
    File file;
    kit::SampleRef smp;
    std::vector<float> mono;
    double seconds = 0, bpm = 120;
    int bars = 1, mode = 0;
    float sensitivity = 0.5f;
    WaveView wave;
    CapButton modeBtn[4] { { "", 771 }, { "", 772 }, { "", 773 }, { "", 774 } };
    ArtKnob sens { 40.0f, 775 };
    TextEditor bpmField;
    CapButton replaceBtn { "REPLACE LANES", 776 }, addBtn { "ADD LANES", 777 }, cancelBtn { "CANCEL", 778 };

    void slice()
    {
        wave.markers.clear();
        if (smp == nullptr || mono.empty()) return;
        if (mode == 0)
            for (int at : kit::onsets (mono.data(), (int) mono.size(), smp->rate, sensitivity)) wave.markers.push_back ((double) at / (double) mono.size());
        else
        {
            const double step = 60.0 / bpm * (mode == 1 ? 1.0 : mode == 2 ? 0.5 : 0.25);
            for (double t = 0; t < seconds - 0.01; t += step) wave.markers.push_back (t / seconds);
        }
        for (auto& b : modeBtn) b.repaint();
        sens.repaint();
        wave.repaint();
        repaint();
    }
    void go (bool replace)
    {
        if (wave.markers.empty() || wave.markers.size() > 16) return;
        std::vector<double> starts;
        for (double m : wave.markers) starts.push_back (m * seconds);
        if (s.sliceLoop (file, starts, seconds, bpm, replace)) close();
    }
    void close() { if (auto* dw = findParentComponentOfClass<DialogWindow>()) dw->exitModalState (0); }
};

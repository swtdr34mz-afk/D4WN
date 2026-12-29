/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* MONITOR (in the big MIX): the last stop before the speakers (after the reference, before the ear protection). It measures the mix
 * (loudness after EBU R128 / ITU BS.1770: momentary, short-term, integrated; true peak; stereo correlation; a spectrum)
 * and changes only what you hear: MONO, DIM, L/R swapped, one side's polarity flipped, a trim per speaker set.
 * Never in an export: a bounce is always the plain mix. */
#pragma once
#include "Common.h"
#include "Loudness.h"

class MonitorPlugin : public te::Plugin
{
public:
    explicit MonitorPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~MonitorPlugin() override { notifyListenersOfDeletion(); }
    static const char* getPluginName() { return "D4WN Control Room"; }
    static inline const char* xmlTypeName = "d4wnMonitor";
    String getName() const override { return "MONITOR"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "CR"; }
    String getSelectableDescription() override { return "D4WN control room"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { loud.prepare (info.sampleRate); fs = info.sampleRate; }
    void deinitialise() override {}
    void reset() override {}

    /* what you hear */
    std::atomic<bool> mono { false }, dim { false }, swap { false }, flip { false };
    std::atomic<float> trimDb { 0.0f };
    /* what it measures */
    LoudnessMeter loud;
    std::atomic<float> truePeakDb { -70.0f }, correlation { 1.0f };
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    float ringL[fftSize] {}, ringR[fftSize] {};
    std::atomic<int> ringPos { 0 };
    void resetMeters() { loud.resetPending = true; truePeakDb = -70.0f; }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.isRendering || fc.destBuffer->getNumChannels() < 2) return;
        const int n = fc.bufferNumSamples;
        float* l = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
        float* r = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);
        /* measure the mix itself */
        loud.process (l, r, n);
        float tp = truePeakDb.load() > -70.0f ? Decibels::decibelsToGain (truePeakDb.load()) : 0.0f;
        const float a = std::exp (-1.0f / (float) (0.3 * fs));
        int w = ringPos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                const float x = c == 0 ? l[i] : r[i];
                auto& h = hist[c];
                h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = x;
                tp = jmax (tp, std::abs (x));
                /* between the samples (4x, cubic): the peaks a D/A converter really makes */
                for (float t : { 0.25f, 0.5f, 0.75f })
                {
                    const float y0 = h[0], y1 = h[1], y2 = h[2], y3 = h[3];
                    const float v = y1 + 0.5f * t * (y2 - y0 + t * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + t * (3.0f * (y1 - y2) + y3 - y0)));
                    tp = jmax (tp, std::abs (v));
                }
            }
            sLR = sLR * a + l[i] * r[i] * (1 - a);
            sLL = sLL * a + l[i] * l[i] * (1 - a);
            sRR = sRR * a + r[i] * r[i] * (1 - a);
            ringL[w] = l[i]; ringR[w] = r[i];
            w = (w + 1) & (fftSize - 1);
        }
        ringPos.store (w, std::memory_order_release);
        truePeakDb = tp > 1.0e-6f ? Decibels::gainToDecibels (tp) : -70.0f;
        const double den = std::sqrt (sLL * sRR);
        correlation = den > 1.0e-9 ? (float) jlimit (-1.0, 1.0, sLR / den) : 1.0f;

        /* then change what you hear */
        const float g = Decibels::decibelsToGain (trimDb.load() + (dim.load() ? -20.0f : 0.0f));
        const bool m = mono.load(), sw = swap.load(), fl = flip.load();
        for (int i = 0; i < n; ++i)
        {
            float x = l[i], y = r[i];
            if (sw) std::swap (x, y);
            if (fl) y = -y;
            if (m) x = y = 0.5f * (x + y);
            l[i] = x * g; r[i] = y * g;
        }
    }

    /* message thread: the spectrum, 0..1 per band (log spaced, 20 Hz - 20 kHz) */
    void spectrum (float* out, int bands)
    {
        float buf[fftSize * 2] {};
        const int w = ringPos.load (std::memory_order_acquire);
        for (int i = 0; i < fftSize; ++i)
        {
            const float win = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * i / (fftSize - 1));
            const int k = (w + i) & (fftSize - 1);
            buf[i] = 0.5f * (ringL[k] + ringR[k]) * win;
        }
        fft.performFrequencyOnlyForwardTransform (buf);
        for (int b = 0; b < bands; ++b)
        {
            const double f0 = 20.0 * std::pow (1000.0, (double) b / bands), f1 = 20.0 * std::pow (1000.0, (double) (b + 1) / bands);
            const int k0 = jlimit (1, fftSize / 2 - 1, (int) (f0 * fftSize / fs)), k1 = jlimit (k0, fftSize / 2 - 1, (int) (f1 * fftSize / fs));
            float m = 0;
            for (int k = k0; k <= k1; ++k) m = jmax (m, buf[k]);
            const float db = Decibels::gainToDecibels (m / (fftSize * 0.25f), -96.0f) + 3.0f * std::log2 ((float) ((f0 + f1) * 0.5 / 1000.0));   /* tilted like a pink-noise view */
            out[b] = jlimit (0.0f, 1.0f, (db + 78.0f) / 72.0f);
        }
    }

    /* message thread: the last n stereo samples, oldest first (for the scope) */
    void lastSamples (float* l, float* r, int n) const
    {
        const int w = ringPos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) { const int k = (w - n + i) & (fftSize - 1); l[i] = ringL[k]; r[i] = ringR[k]; }
    }

private:
    double fs = 48000;
    float hist[2][4] {};
    double sLR = 0, sLL = 0, sRR = 0;
    dsp::FFT fft { fftOrder };
};

/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* For the self-tests: a sound card that is not there, with a synth plugged into it. It runs in real time on a thread of its own
 * (also on the build machines, which have no sound). The synth hears what D4WN sends to the stand-in MIDI port, answers `answer`
 * milliseconds later, and its sound comes in on the card's inputs with the delay the card admits to. What D4WN plays is kept. */
#pragma once
#include "Common.h"

class TestCard : public AudioIODeviceType
{
public:
    /* (D4WN_CARD="44100 441": the same tests with another card, its rate and its buffer) */
    static inline const double rate = [] { const double r = StringArray::fromTokens (SystemStats::getEnvironmentVariable ("D4WN_CARD", {}), " ", {})[0].getDoubleValue(); return r > 8000.0 ? r : 48000.0; }();
    static inline const int block = [] { const int b = StringArray::fromTokens (SystemStats::getEnvironmentVariable ("D4WN_CARD", {}), " ", {})[1].getIntValue(); return b >= 16 ? b : 256; }(), inDelay = block + 44, outDelay = block + 164;      /* samples; inDelay counts the block itself */

    struct Synth
    {
        struct Voice { int note, channel; double from, to; };
        CriticalSection lock;
        std::vector<Voice> voices;
        std::vector<std::pair<double, MidiMessage>> got;                  /* when (ms), what */
        std::atomic<double> answer { 6.0 }, level { 0.4 };
        void midi (const MidiMessage& m)
        {
            const double now = Time::getMillisecondCounterHiRes();
            const ScopedLock l (lock);
            got.push_back ({ now, m });
            if (m.isNoteOn()) voices.push_back ({ m.getNoteNumber(), m.getChannel(), now + answer, 1.0e18 });
            else if (m.isNoteOff() || m.isAllNotesOff()) for (auto& v : voices) if ((m.isAllNotesOff() || v.note == m.getNoteNumber()) && v.channel == m.getChannel() && v.to > 1.0e17) v.to = now + answer;
        }
        float at (double ms)
        {
            double x = 0;
            for (auto& v : voices)
                if (ms >= v.from && ms < v.to + 4.0)
                {
                    const double t = (ms - v.from) * 0.001, end = ms > v.to ? 1.0 - (ms - v.to) / 4.0 : 1.0;
                    x += std::sin (t * MathConstants<double>::twoPi * 440.0 * std::pow (2.0, (v.note - 69) / 12.0) + 1.2) * std::exp (-t * 3.0) * end;
                }
            return (float) (x * level);
        }
        void clear() { const ScopedLock l (lock); got.clear(); voices.clear(); }
    };
    static Synth& synth() { static Synth s; return s; }
    static std::vector<float>& heard() { static std::vector<float> v; return v; }      /* D4WN's output, left and right summed (only while `keep`) */
    static std::atomic<float>& peak (int side) { static std::atomic<float> p[2]; return p[side]; }      /* the loudest since you set it to 0 */
    static std::atomic<float>& mic() { static std::atomic<float> v { 0.0f }; return v; }                /* a steady tone on Line 1 only: somebody at the microphone */
    static int& inputs() { static int n = 2; return n; }      /* how many it has (set before plugIn): a big interface has 18 and more. Odd ones sound like Line 1, even ones like Line 2 */
    static String cardName() { return inputs() == 2 ? "TEST CARD" : "TEST CARD " + String (inputs()); }      /* (another number of inputs is another card) */
    static std::atomic<float>& cable() { static std::atomic<float> v { 0.0f }; return v; }      /* from its output straight back into both inputs, as long as the real way takes: what is recorded must lie exactly on what was played */
    static std::atomic<bool>& keep() { static std::atomic<bool> b { false }; return b; }

    TestCard() : AudioIODeviceType ("TEST CARD") {}
    void scanForDevices() override {}
    StringArray getDeviceNames (bool) const override { return { cardName() }; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    AudioIODevice* createDevice (const String&, const String&) override { return new Device(); }

    /* D4WN on this card from now on */
    static bool plugIn (te::Engine& e)
    {
        auto& dm = e.getDeviceManager().deviceManager;
        dm.addAudioDeviceType (std::make_unique<TestCard>());
        dm.setCurrentAudioDeviceType ("TEST CARD", true);
        AudioDeviceManager::AudioDeviceSetup s;
        s.inputDeviceName = s.outputDeviceName = cardName(); s.sampleRate = rate; s.bufferSize = block;
        s.useDefaultInputChannels = s.useDefaultOutputChannels = false;
        s.inputChannels.setRange (0, inputs(), true); s.outputChannels.setRange (0, 2, true);
        const auto wrong = dm.setAudioDeviceSetup (s, true);
        e.getDeviceManager().rescanWaveDeviceList();
        return wrong.isEmpty() && dm.getCurrentAudioDevice() != nullptr;
    }

private:
    struct Device : AudioIODevice, private Thread
    {
        Device() : AudioIODevice (cardName(), "TEST CARD"), Thread ("test card") {}
        ~Device() override { close(); }
        StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
        StringArray getInputChannelNames() override { StringArray n; for (int i = 1; i <= inputs(); ++i) n.add ("Line " + String (i)); return n; }
        Array<double> getAvailableSampleRates() override { return { rate }; }
        Array<int> getAvailableBufferSizes() override { return { block }; }
        int getDefaultBufferSize() override { return block; }
        String open (const BigInteger& i, const BigInteger& o, double, int) override { ins = i; outs = o; ins.setRange (inputs(), 256, false); outs.setRange (2, 32, false); opened = true; return {}; }
        void close() override { stop(); opened = false; }
        bool isOpen() override { return opened; }
        void start (AudioIODeviceCallback* c) override { stop(); if (c == nullptr) return; c->audioDeviceAboutToStart (this); { const ScopedLock l (lock); cb = c; } startThread (Priority::highest); }
        void stop() override { stopThread (2000); AudioIODeviceCallback* c = nullptr; { const ScopedLock l (lock); std::swap (c, cb); } if (c != nullptr) c->audioDeviceStopped(); }
        bool isPlaying() override { return isThreadRunning(); }
        String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return block; }
        double getCurrentSampleRate() override { return rate; }
        int getCurrentBitDepth() override { return 32; }
        BigInteger getActiveOutputChannels() const override { return outs; }
        BigInteger getActiveInputChannels() const override { return ins; }
        int getOutputLatencyInSamples() override { return outDelay; }
        int getInputLatencyInSamples() override { return inDelay; }

        void run() override
        {
            AudioBuffer<float> in (2, block), out (2, block);
            const double start = Time::getMillisecondCounterHiRes(), ms = 1000.0 / rate;
            const int way = inDelay + outDelay; std::vector<float> past ((size_t) (way + block), 0.0f);      /* (what went out, the last of it) */
            for (int64 n = 0; ! threadShouldExit(); ++n)
            {
                const double due = start + (double) (n * block) * ms;
                while (Time::getMillisecondCounterHiRes() < due) { if (due - Time::getMillisecondCounterHiRes() > 1.5) Thread::sleep (1); else Thread::yield(); }
                {
                    /* what the cable carried while the last block played */
                    auto& s = synth();
                    const ScopedLock l (s.lock);
                    for (int i = 0; i < block; ++i) { const float v = s.at (due + (double) (i - inDelay) * ms); in.setSample (0, i, v + mic() * (float) std::sin ((double) (n * block + i) * MathConstants<double>::twoPi * 440.0 / rate)); in.setSample (1, i, v); }
                    s.voices.erase (std::remove_if (s.voices.begin(), s.voices.end(), [due] (const Synth::Voice& v) { return v.to < due - 500.0; }), s.voices.end());
                }
                if (const float k = cable(); k > 0) for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) in.addSample (c, i, past[(size_t) (block + i)] * k);
                out.clear();
                {
                    const ScopedLock l (lock);
                    const float* i[256]; float* o[2]; int ni = 0, no = 0;
                    for (int c = 0; c < jmin (256, inputs()); ++c) if (ins[c]) i[ni++] = in.getReadPointer (c & 1);
                    for (int c = 0; c < 2; ++c) if (outs[c]) o[no++] = out.getWritePointer (c);
                    if (cb != nullptr) cb->audioDeviceIOCallbackWithContext (i, ni, o, no, block, {});
                }
                std::memmove (past.data(), past.data() + block, (size_t) way * sizeof (float)); for (int i = 0; i < block; ++i) past[(size_t) (way + i)] = 0.5f * (out.getSample (0, i) + out.getSample (1, i));
                for (int c = 0; c < 2; ++c) peak (c) = jmax (peak (c).load(), out.getMagnitude (c, 0, block));
                if (keep()) for (int k = 0; k < block; ++k) heard().push_back (0.5f * (out.getSample (0, k) + out.getSample (1, k)));
            }
        }
        BigInteger ins, outs; bool opened = false;
        CriticalSection lock; AudioIODeviceCallback* cb = nullptr;
    };
};

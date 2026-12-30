/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* VOICE DUCK: you talk over your song (a video, a stream), and the music steps back while you do. D4WN hears the microphone where the
 * sound card brings it in, so it is as quick as the card itself, and turns the tracks down at their faders (engine patch "voice duck").
 * The track your voice runs through, with its EQ and compressor, is left alone (`tend`). No such track: hear yourself straight from the
 * interface. Whatever records D4WN's output (OBS) gets what you hear. Never in an export. */
#pragma once
#include "Common.h"
#include "VoiceDuckDsp.h"
#include "AudioInputs.h"

class VoiceDuck : private AudioIODeviceCallback
{
public:
    /* read on the audio thread */
    static inline std::atomic<float> target { 0.0f };       /* dB down right now, 0 = nobody talks */
    static inline std::atomic<bool> down { false };         /* for the button */

    explicit VoiceDuck (te::Engine& e) : engine (e)
    {
        te::VolumeAndPanPlugin::d4wnDuck = [] (te::VolumeAndPanPlugin::D4wnGlide& s, float* const* ch, int nCh, int n, double rate, bool spared)
                                           { duckGain (s, ch, nCh, n, spared ? 0.0f : target.load(), rate); };
    }
    ~VoiceDuck() override { stop(); }

    /* what you set belongs to this computer, not to the song */
    static PropertiesFile& settings()
    {
        static PropertiesFile f (d4wnHome().getChildFile ("voiceduck.settings"), {});
        return f;
    }
    bool isOn() const { return running; }
    /* its button stays in the top bar once you have used it, on or off: one click before you talk. (Used before there was this setting: too) */
    static bool isKept()        { return settings().getBoolValue ("kept", settings().containsKey ("on")); }
    static void keep (bool k)   { settings().setValue ("kept", k); settings().saveIfNeeded(); }
    static String wantedMic()  { return settings().getValue ("mic"); }
    static int depth()         { return jlimit (3, 40, settings().getIntValue ("depth", 16)); }
    static int extra()         { return jlimit (0, 24, settings().getIntValue ("extra", 0)); }

    /* on, as it was left: at the start only if the card's inputs are open anyway, so that nobody is asked for the microphone by surprise */
    void resume() { if (settings().getBoolValue ("on", false) && d4wn::inputs::areOpen (engine)) start(); }

    /* false: no input there */
    bool setOn (bool on)
    {
        if (on && mics().isEmpty()) return false;
        settings().setValue ("on", on); if (on) settings().setValue ("kept", true); settings().saveIfNeeded();
        if (on) start(); else stop();
        return true;
    }
    void setMic (const String& name)  { settings().setValue ("mic", name); settings().saveIfNeeded(); find(); }
    void setDepth (int db)            { settings().setValue ("depth", db); settings().saveIfNeeded(); depthDb = (float) db; }
    void setExtra (int db)            { settings().setValue ("extra", db); settings().saveIfNeeded(); extraDb = (float) db; }

    /* the open inputs of the card, one by one */
    StringArray mics() const
    {
        StringArray out;
        if (auto* d = device())
        {
            const auto names = d->getInputChannelNames(); const auto on = d->getActiveInputChannels();
            for (int i = 0; i <= on.getHighestBit(); ++i) if (on[i]) out.add (names[i].isNotEmpty() ? names[i] : "Input " + String (i + 1));
        }
        return out;
    }
    String mic() const { const auto m = mics(); const auto w = wantedMic(); return m.contains (w) ? w : m[0]; }

    /* the place of the microphone among the card's inputs, -1 = none (the engine counts its inputs the same way) */
    int place() const { auto* d = device(); return d != nullptr ? d->getInputChannelNames().indexOf (mic()) : -1; }

private:
    AudioIODevice* device() const { return engine.getDeviceManager().deviceManager.getCurrentAudioDevice(); }
    void find() { const auto m = mics(); channel = m.isEmpty() ? -1 : jmax (0, m.indexOf (wantedMic())); }
    void start()
    {
        depthDb = (float) depth(); extraDb = (float) extra(); find();
        if (running) return;
        running = true;
        engine.getDeviceManager().deviceManager.addAudioCallback (this);
    }
    void stop()
    {
        if (running) engine.getDeviceManager().deviceManager.removeAudioCallback (this);
        running = false; target = 0.0f; down = false;
    }

    void audioDeviceAboutToStart (AudioIODevice* d) override
    {
        ear.prepare (d->getCurrentSampleRate());
        /* another card, or other inputs of the same one: the microphone may sit in another place */
        const auto names = d->getInputChannelNames(); const auto on = d->getActiveInputChannels(); const auto w = wantedMic();
        int k = 0, at = -1;
        for (int i = 0; i <= on.getHighestBit(); ++i) if (on[i]) { if (names[i] == w) at = k; ++k; }
        channel = k == 0 ? -1 : jmax (0, at);
    }
    void audioDeviceStopped() override { target = 0.0f; down = false; }
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n, const AudioIODeviceCallbackContext&) override
    {
        for (int c = 0; c < numOut; ++c) if (out[c] != nullptr) FloatVectorOperations::clear (out[c], n);      /* nothing of its own to play */
        const int c = channel.load();
        if (c < 0 || c >= numIn || in[c] == nullptr) { target = 0.0f; down = false; return; }
        ear.extraDb = extraDb.load();
        ear.listen (in[c], n);
        target = ear.talking ? depthDb.load() : 0.0f;
        down = ear.talking;
    }

    te::Engine& engine;
    VoiceEar ear;
    std::atomic<int> channel { -1 };
    std::atomic<float> depthDb { 16.0f }, extraDb { 0.0f };
    bool running = false;
};

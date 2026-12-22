/* D4WN - free software under the GNU GPL v3. */
#pragma once
/* D4WN --switchtest [plugin.vst3]: switches an insert off and on again and again while a tone runs through it, as an
 * export does it, and listens for the click (tools/engine_patch.cmake makes it a crossfade). */
#include "Common.h"

namespace switchtest
{
/* turns the wave over and makes it louder: without a crossfade every switch is a large step */
struct Flip : te::Plugin
{
    using te::Plugin::Plugin;
    static inline const char* xmlTypeName = "d4wnFlipTest";
    ~Flip() override { notifyListenersOfDeletion(); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    String getName() const override { return "Flip"; }
    String getPluginType() override { return xmlTypeName; }
    String getSelectableDescription() override { return "Flip"; }
    void initialise (const te::PluginInitialisationInfo&) override {}
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext& c) override { if (c.destBuffer != nullptr) c.destBuffer->applyGain (c.bufferStartSample, c.bufferNumSamples, -1.6f); }
};
/* the hand on the switch: sits in front, plays a tone, and switches its neighbour now and then */
struct Hand : te::Plugin
{
    using te::Plugin::Plugin;
    static inline const char* xmlTypeName = "d4wnHandTest";
    static inline te::Plugin* target = nullptr;
    static inline int switches = 0;
    int blocks = 0;
    ~Hand() override { notifyListenersOfDeletion(); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    String getName() const override { return "Hand"; }
    String getPluginType() override { return xmlTypeName; }
    String getSelectableDescription() override { return "Hand"; }
    void initialise (const te::PluginInitialisationInfo&) override {}
    void deinitialise() override {}
    double phase = 0;
    bool producesAudioWhenNoAudioInput() override { return true; }
    void applyToBuffer (const te::PluginRenderContext& c) override
    {
        if (c.destBuffer == nullptr) return;
        for (int i = 0; i < c.bufferNumSamples; ++i) { const auto v = (float) (0.25 * std::sin (phase)); phase += 6.283185307 * 110.0 / 44100.0; for (int k = 0; k < jmin (2, c.destBuffer->getNumChannels()); ++k) c.destBuffer->setSample (k, c.bufferStartSample + i, v); }
        if (target != nullptr && ++blocks % 37 == 0) { target->setEnabled (! target->isEnabled()); ++switches; }
    }
};

/* what a 110 Hz tone never has: anything above 6 kHz */
inline bool listen (const char* how, const AudioBuffer<float>& b, double rate, te::Plugin& fx)
{
    IIRFilter h[4]; for (auto& q : h) q.setCoefficients (IIRCoefficients::makeHighPass (rate, 6000.0, 0.7));
    float edge = 0, peak = 0; const float* x = b.getReadPointer (0);
    for (int i = 0; i < b.getNumSamples(); ++i) { float v = x[i]; peak = jmax (peak, std::abs (v)); for (auto& q : h) v = q.processSingleSampleRaw (v); if (i > 9000) edge = jmax (edge, std::abs (v)); }
    const float dB = Decibels::gainToDecibels (edge / jmax (1.0e-6f, peak), -200.0f); const bool good = Hand::switches > 20 && peak > 0.05f && dB < -60.0f;
    std::printf ("switch test, %s: %d switches, latency %.0f samples, peak %.3f, the hardest edge %.0f dB - %s\n", how, Hand::switches, fx.getLatencySeconds() * rate, peak, dB, good ? "ok" : "CLICKS");
    return good;
}
/* a track with the hand and the insert on it */
inline te::Plugin::Ptr load (te::Edit& edit, const String& vst3)
{
    auto& engine = edit.engine; edit.ensureNumberOfAudioTracks (1); auto* t = te::getAudioTracks (edit)[0];
    te::Plugin::Ptr fx;
    if (vst3.isEmpty()) fx = edit.getPluginCache().createNewPlugin (Flip::xmlTypeName, {});
    else
    {
        OwnedArray<PluginDescription> d; VST3PluginFormat f; f.findAllTypesForFile (d, vst3);
        if (d.isEmpty()) return {};
        engine.getPluginManager().knownPluginList.addType (*d[0]);
        fx = edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, *d[0]);
    }
    auto hand = edit.getPluginCache().createNewPlugin (Hand::xmlTypeName, {});
    if (auto* x = dynamic_cast<te::ExternalPlugin*> (fx.get()))
    {
        for (int k = 0; k < 100 && x->getAudioPluginInstance() == nullptr; ++k) MessageManager::getInstance()->runDispatchLoopUntil (50);
        if (x->getAudioPluginInstance() == nullptr) return {};
    }
    if (fx != nullptr && hand != nullptr) { t->pluginList.insertPlugin (hand, 0, nullptr); t->pluginList.insertPlugin (fx, 1, nullptr); }
    return fx;
}

/* an engine of its own that is asked for audio block by block, as a sound card does it: the song standing still, then playing */
inline bool live (const String& vst3)
{
    te::Engine engine ("D4WN switch test"); engine.getPluginManager().createBuiltInType<Flip>(); engine.getPluginManager().createBuiltInType<Hand>();
    const double rate = 44100; const int block = 256;
    auto& io = engine.getDeviceManager().getHostedAudioDeviceInterface(); te::HostedAudioDeviceInterface::Parameters p; p.sampleRate = rate; p.blockSize = block; p.inputChannels = 0;
    io.initialise (p); io.prepareToPlay (rate, block);
    auto edit = te::createEmptyEdit (engine, File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-switchtest.tracktionedit"));
    auto fx = load (*edit, vst3); if (fx == nullptr) { std::printf ("switch test: the plugin does not load\n"); return false; }
    auto& tr = edit->getTransport(); tr.ensureContextAllocated(); MessageManager::getInstance()->runDispatchLoopUntil (100);
    AudioBuffer<float> all (2, block * 1600), b (2, block); all.clear(); MidiBuffer m; Hand::target = nullptr; Hand::switches = 0; bool good = true;
    for (int pass = 0; pass < 2; ++pass)
    {
        if (pass == 1) tr.play (false);
        for (int k = -40; k < 1600; ++k)
        {
            if (k % 16 == 0) MessageManager::getInstance()->runDispatchLoopUntil (1);
            Hand::target = k >= 0 ? fx.get() : nullptr; b.clear(); io.processBlock (b, m);
            if (k >= 0) for (int c = 0; c < 2; ++c) all.copyFrom (c, k * block, b, c, 0, block);
        }
        Hand::target = nullptr; good = listen (pass == 0 ? "standing still" : "playing", all, rate, *fx) && good; Hand::switches = 0;
    }
    tr.stop (false, true); return good;
}

/* the same through an export */
inline bool offline (te::Engine& engine, const String& vst3)
{
    const double rate = 44100; const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-switchtest");
    dir.deleteRecursively(); dir.createDirectory();
    const auto out = dir.getChildFile ("out.wav");
    engine.getPluginManager().createBuiltInType<Flip>(); engine.getPluginManager().createBuiltInType<Hand>();
    auto edit = te::createEmptyEdit (engine, dir.getChildFile ("t.tracktionedit"));
    auto fx = load (*edit, vst3); if (fx == nullptr) { std::printf ("switch test: the plugin does not load\n"); return false; }
    Hand::target = fx.get(); Hand::switches = 0;
    te::Renderer::Parameters r (*edit);
    r.destFile = out; r.audioFormat = engine.getAudioFileFormatManager().getWavFormat(); r.bitDepth = 24; r.sampleRateForAudio = rate; r.blockSizeForAudio = 256;
    r.time = { {}, te::TimePosition::fromSeconds (10.0) }; r.tracksToDo = te::toBitSet (te::getAllTracks (*edit)); r.usePlugins = r.useMasterPlugins = true;
    bool ok = false; String why ("empty");
    {
        const te::Edit::ScopedRenderStatus srs (*edit, true);
        if (auto task = te::render_utils::createRenderTask (r, "x", nullptr, nullptr)) { while (task->runJob() == ThreadPoolJob::jobNeedsRunningAgain) {} why = task->errorMessage; ok = out.existsAsFile(); }
    }
    Hand::target = nullptr;
    AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (out));
    if (! ok || rd == nullptr) { std::printf ("switch test: no render (%s)\n", why.toRawUTF8()); return false; }
    AudioBuffer<float> b (2, (int) jmax ((int64) 1, rd->lengthInSamples - 9000)); rd->read (&b, 0, b.getNumSamples(), 0, true, true);
    dir.deleteRecursively(); return listen ("export", b, rd->sampleRate, *fx);
}
inline int run (te::Engine& engine, const String& vst3) { const bool a = offline (engine, vst3), b = live (vst3); return a && b ? 0 : 1; }
} // namespace switchtest

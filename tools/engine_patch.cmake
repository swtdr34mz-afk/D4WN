# D4WN's own changes to Tracktion Engine, written into its sources once (CMakeLists.txt includes this; DAW_TE_DIR is set).
#
# Soft switching: the engine switches a plugin on and off from one block to the next, in the middle of a wave - an insert
# clicked every time. With this it is crossfaded with its input (delayed by the plugin's latency) over 15 ms.
set(D4WN_MARK "/* D4WN: soft switching, 1 */")

function(d4wn_patch FILE)          # d4wn_patch(file  old new  [old new ...])
    set(P "${DAW_TE_DIR}/modules/tracktion_engine/${FILE}")
    file(READ "${P}" S)
    string(FIND "${S}" "${D4WN_MARK}" AT)
    if(NOT AT EQUAL -1)
        return()
    endif()
    string(REPLACE "\r\n" "\n" S "${S}")
    math(EXPR LAST "${ARGC} - 1")
    foreach(I RANGE 1 ${LAST} 2)
        math(EXPR J "${I} + 1")
        string(FIND "${S}" "${ARGV${I}}" AT)
        if(AT EQUAL -1)
            message(FATAL_ERROR "tools/engine_patch.cmake does not fit this Tracktion Engine any more: ${FILE}, change ${I}")
        endif()
        string(REPLACE "${ARGV${I}}" "${ARGV${J}}" S "${S}")
    endforeach()
    file(WRITE "${P}" "${D4WN_MARK}\n${S}")
    message(STATUS "Tracktion Engine: ${FILE} patched (soft switching)")
endfunction()

d4wn_patch(plugins/tracktion_Plugin.h
[=[    bool isEnabled() const noexcept                         { return enabled.get(); }]=]
[=[    bool isEnabled() const noexcept                         { return enabled.get(); }

    /* D4WN: where the soft switch stands, 0 = off .. 1 = on (-1: not played yet); only the audio thread uses it */
    float softSwitch = -1.0f;
    int softWait = 0;                                       /* switched on: first the plugin's latency has to pass, until then it is silent */
    bool playsOn = false;                                   /* this block is played, whatever happens to the switch meanwhile */]=])

d4wn_patch(plugins/external/tracktion_ExternalPlugin.cpp
[=[    if (wasEnabled != isEnabled())
    {
        reset();
]=]
[=[    if (wasEnabled != isEnabled())
    {
        if (isEnabled())   /* D4WN: not while it is being faded out (a reset in the middle of the sound clicks) */
            reset();

]=]
[=[    bool pluginEnabled = isEnabled();

    if (! (pluginEnabled || fc.allowBypassedProcessing))]=]
[=[    bool pluginEnabled = isEnabled() || playsOn;   /* D4WN: it plays on until it is faded out */

    if (! (pluginEnabled || fc.allowBypassedProcessing))]=])

d4wn_patch(playback/graph/tracktion_PluginNode.cpp
[=[    bool shouldProcessPlugin = canProcessBypassed || plugin->isEnabled();
]=]
[=[    const float switchTarget = plugin->isEnabled() ? 1.0f : 0.0f;

    if (plugin->softSwitch < 0.0f || blockNumSamples == 0)
        plugin->softSwitch = switchTarget;

    bool isSwitching = plugin->softSwitch != switchTarget;

    if (! isSwitching || switchTarget < 0.5f)
        plugin->softWait = latencyNumSamples;

    plugin->playsOn = isSwitching || switchTarget > 0.5f;
    bool shouldProcessPlugin = canProcessBypassed || plugin->playsOn;
]=]
[=[    // Fast path for disabled plugins: skip sub-block loop and pass MIDI straight through
    if (! shouldProcessPlugin)
    {
]=]
[=[    // D4WN: while it switches, the input is kept beside the plugin
    if (isSwitching && ! shouldProcessPlugin)
    {
        isSwitching = false;
        plugin->softSwitch = switchTarget;
    }

    std::optional<AudioScratchBuffer> switchDry;

    if (isSwitching)
    {
        switchDry.emplace (std::max (1, (int) numInputChannelsToCopy), (int) blockNumSamples);

        if (! latencyProcessor && numInputChannelsToCopy > 0)
            choc::buffer::copy (toBufferView (switchDry->buffer).getFirstChannels (numInputChannelsToCopy).getStart (blockNumSamples),
                                inputAudioBlock.getFirstChannels (numInputChannelsToCopy));
    }

    // Fast path for disabled plugins: skip sub-block loop and pass MIDI straight through
    if (! shouldProcessPlugin)
    {
]=]
[=[        if (plugin->isEnabled())
        {
            auto numSamples = (int) blockNumSamples;
            latencyProcessor->clearAudio (numSamples);
]=]
[=[        if (switchTarget > 0.5f)
        {
            auto numSamples = (int) blockNumSamples;

            if (switchDry && numInputChannelsToCopy > 0)
                latencyProcessor->readAudioOverwriting (toBufferView (switchDry->buffer).getFirstChannels (numInputChannelsToCopy).getStart (blockNumSamples));
            else
                latencyProcessor->clearAudio (numSamples);

]=]
[=[                latencyProcessor->readAudioOverwriting (outputAudioView);

]=]
[=[                latencyProcessor->readAudioOverwriting (switchDry ? toBufferView (switchDry->buffer).getFirstChannels (numInputChannelsToCopy).getStart (blockNumSamples)
                                                                  : outputAudioView);

]=]
[=[   #if TRACKTION_SANITISE_PLUGIN_OUTPUT
    // Some plugins]=]
[=[    if (switchDry)
    {
        const float step = (float) (1.0 / (0.015 * sampleRate)) * (switchTarget > 0.5f ? 1.0f : -1.0f);
        const float start = plugin->softSwitch;
        float end = start;

        for (choc::buffer::ChannelCount c = 0; c < outputAudioView.getNumChannels(); ++c)
        {
            auto out = outputAudioView.getIterator (c);
            const float* dry = c < numInputChannelsToCopy ? switchDry->buffer.getReadPointer ((int) c) : nullptr;
            float t = start;
            int wait = plugin->softWait;

            for (choc::buffer::FrameCount i = 0; i < blockNumSamples; ++i)
            {
                if (wait > 0 && step > 0.0f && start <= 0.0f)
                    --wait;
                else
                    t = std::clamp (t + step, 0.0f, 1.0f);

                const float w = t * t * (3.0f - 2.0f * t), d = dry != nullptr ? dry[i] : 0.0f;
                *out = d + w * (*out - d);
                ++out;
            }

            end = t;
        }

        plugin->softSwitch = outputAudioView.getNumChannels() > 0 ? end : switchTarget;

        if (step > 0.0f)
            plugin->softWait = std::max (0, plugin->softWait - (int) blockNumSamples);

    }

    plugin->playsOn = false;

   #if TRACKTION_SANITISE_PLUGIN_OUTPUT
    // Some plugins]=])

# A song made with the VST3 on a Mac that only has the AU, and the other way round: D4WN translates the plugin's sound
# (src/StateBridge.h) before the plugin gets it.
set(D4WN_MARK "/* D4WN: state bridge, 1 */")
d4wn_patch(plugins/external/tracktion_ExternalPlugin.cpp
[=[        chunk.fromBase64Encoding (s);

        if (chunk.getSize() > 0)
            callBlockingCatching]=]
[=[        chunk.fromBase64Encoding (s);

        if (d4wnStateBridge && chunk.getSize() > 0)
            d4wnStateBridge (pi->getPluginDescription(), chunk);

        if (chunk.getSize() > 0)
            callBlockingCatching]=]
[=[class ExternalPlugin::ProcessorChangedManager ]=]
[=[std::function<void (const juce::PluginDescription&, juce::MemoryBlock&)> d4wnStateBridge;
std::function<void (juce::AudioProcessor&)> d4wnUnloads;      /* D4WN: a plugin is about to be unloaded, whoever holds its panel lets go of it */

class ExternalPlugin::ProcessorChangedManager ]=]
[=[void ExternalPlugin::deletePluginInstance()
{
    TRACKTION_ASSERT_MESSAGE_THREAD
]=]
[=[void ExternalPlugin::deletePluginInstance()
{
    TRACKTION_ASSERT_MESSAGE_THREAD

    if (auto* goes = getAudioPluginInstance(); goes != nullptr && d4wnUnloads)
        d4wnUnloads (*goes);

]=])

# A knob that a plugin moves by itself (its sequencer, a pattern or kit change) is not a hand on the knob: it must not write
# automation, not switch the knob's automation off, and the automation that is there wins. D4WN says which one it was.
set(D4WN_MARK "/* D4WN: by hand, 1 */")
d4wn_patch(plugins/external/tracktion_ExternalAutomatableParameter.h
[=[    void valueChangedByPlugin()
    {
        if (auto p = getParam())
            setParameter (p->getValue(), juce::sendNotification);
    }]=]
[=[    void valueChangedByPlugin()
    {
        if (auto p = getParam())
        {
            if (d4wnHand && ! d4wnHand (*this, 0))
            {
                if (hasAutomationPoints() && ! getCurve().bypass.get())
                {
                    if (p->getValue() != getCurrentValue())
                        p->setValue (getCurrentValue());

                    return;
                }

                const juce::ScopedValueSetter<bool> itself (d4wnByItself, true);
                setParameter (p->getValue(), juce::sendNotification);
                return;
            }

            setParameter (p->getValue(), juce::sendNotification);
        }
    }]=]
[=[            if (gestureIsStarting)
            {]=]
[=[            if (d4wnHand)
                d4wnHand (*this, gestureIsStarting ? 1 : 2);

            if (gestureIsStarting)
            {]=])
d4wn_patch(model/automation/tracktion_AutomatableParameter.cpp
[=[void AutomatableParameter::setParameterValue (float value, bool isFollowingCurve)]=]
[=[std::function<bool (AutomatableParameter&, int)> d4wnHand;
bool d4wnByItself = false;

void AutomatableParameter::setParameterValue (float value, bool isFollowingCurve)]=]
[=[                    if (epc->isPlaying() && arm.isWritingAutomation())
                    {
                        auto time = epc->getPosition();

                        if (! isRecording)
                        {
                            isRecording = true;
                            arm.postFirstAutomationChange (*this, oldValue, AutomationTrigger::value);]=]
[=[                    if (d4wnByItself)
                    {
                    }
                    else if (epc->isPlaying() && arm.isWritingAutomation())
                    {
                        auto time = epc->getPosition();

                        if (! isRecording)
                        {
                            isRecording = true;
                            arm.postFirstAutomationChange (*this, oldValue, AutomationTrigger::value);]=])
d4wn_patch(model/automation/tracktion_AutomatableParameter.h
[=[class AutomatableParameter   : public]=]
[=[/* D4WN: 1 = a gesture begins, 2 = it ends, 0 = the plugin moved the knob: was it a hand? */
class AutomatableParameter;
extern std::function<bool (AutomatableParameter&, int)> d4wnHand;
extern bool d4wnByItself;

class AutomatableParameter   : public]=])

# A knob can be held for longer than its plugin lives (a controller, LEARN, a menu, an undo step): it knows then that the
# plugin is gone, getPlugin() is null, and turning it does nothing. Before, it reached into freed memory (the robot, src/Robot.h).
set(D4WN_MARK "/* D4WN: orphans, 1 */")
d4wn_patch(model/automation/tracktion_AutomatableParameter.h
[=[    Plugin* getPlugin() const                              { return plugin; }
]=]
[=[    Plugin* getPlugin() const                              { return plugin; }

    bool d4wnOrphan = false;                               /* D4WN: its plugin was deleted */
    void d4wnPluginGone() noexcept                         { plugin = nullptr; d4wnOrphan = true; }
]=])
d4wn_patch(model/automation/tracktion_AutomatableParameter.cpp
[=[void AutomatableParameter::setParameter (float value, juce::NotificationType nt)
{
]=]
[=[void AutomatableParameter::setParameter (float value, juce::NotificationType nt)
{
    if (d4wnOrphan)
        return;

]=]
[=[void AutomatableParameter::parameterChangeGestureBegin()
{
]=]
[=[void AutomatableParameter::parameterChangeGestureBegin()
{
    if (d4wnOrphan)
        return;

]=]
[=[void AutomatableParameter::parameterChangeGestureEnd()
{
]=]
[=[void AutomatableParameter::parameterChangeGestureEnd()
{
    if (d4wnOrphan)
        return;

]=]
[=[AutomatableParameter::ScopedActiveParameter::~ScopedActiveParameter()
{
]=]
[=[AutomatableParameter::ScopedActiveParameter::~ScopedActiveParameter()
{
    if (parameter.d4wnOrphan)
        return;

]=]
[=[    void updateIterator()
    {
        auto editLoading = parameter.getEdit().isLoading();
]=]
[=[    void updateIterator()
    {
        if (parameter.d4wnOrphan)
            return;

        auto editLoading = parameter.getEdit().isLoading();
]=]
[=[    void updateIterator()
    {
        jassert (! curveModifier.edit.isLoading());
]=]
[=[    void updateIterator()
    {
        if (parameter.d4wnOrphan)
            return;

        jassert (! curveModifier.edit.isLoading());
]=])
d4wn_patch(plugins/external/tracktion_ExternalAutomatableParameter.h
[=[        jassert (plugin != nullptr);
        return static_cast<ExternalPlugin&> (*plugin).getAudioPluginInstance();]=]
[=[        if (plugin == nullptr)
            return nullptr;

        return static_cast<ExternalPlugin&> (*plugin).getAudioPluginInstance();]=])
d4wn_patch(plugins/tracktion_Plugin.cpp
[=[    quickControlParameter = nullptr;
    deleteAutomatableParameters();
}]=]
[=[    quickControlParameter = nullptr;

    for (int i = getNumAutomatableParameters(); --i >= 0;)
        if (auto p = getAutomatableParameter (i))
            p->d4wnPluginGone();

    deleteAutomatableParameters();
}]=])

# Audio clips follow the tempo with a stretched copy, made in the background. Changed again before that copy was even begun, the
# job was thrown away but stayed on the engine's list: the next look at the list crashed (the robot: tempo moved, audio in the song).
set(D4WN_MARK "/* D4WN: stretched copies, 1 */")
d4wn_patch(audio_files/tracktion_AudioFile.cpp
[=[        proxyFile.engine->getBackgroundJobs().removeJob (j, true, 10000);

]=]
[=[    {
        proxyFile.engine->getBackgroundJobs().removeJob (j, true, 10000);
        removeFinishedJob (j);      // a job that never ran does not take itself off the list
    }

]=])

# What a MIDI input is used for (SETUP > CONTROLLERS, src/ClockIn.h): D4WN is asked before a message goes on to the tracks.
d4wn_patch(playback/devices/tracktion_PhysicalMidiInputDevice.h
[=[    juce::String openDevice() override;]=]
[=[    static inline bool (*d4wnFilter) (PhysicalMidiInputDevice&, juce::MidiMessage&) = nullptr;   /* D4WN: true = not for the tracks; it may put it on another channel */
    std::atomic<int> d4wnUse { 3 };

    juce::String openDevice() override;]=])
d4wn_patch(playback/devices/tracktion_PhysicalMidiInputDevice.cpp
[=[void PhysicalMidiInputDevice::handleIncomingMidiMessage (const juce::MidiMessage& m, MPESourceID sourceID)
{]=]
[=[void PhysicalMidiInputDevice::handleIncomingMidiMessage (const juce::MidiMessage& asSent, MPESourceID sourceID)
{
    juce::MidiMessage m (asSent);
    if (d4wnFilter != nullptr && d4wnFilter (*this, m))   /* D4WN */
        return;
]=])

# A plugin that hands the host a broken buffer in a message (BazzISM 2 on Windows, as its window opened): JUCE copied it and
# D4WN closed. On Windows the copy is guarded: a buffer that can't be read is refused, the plugin carries on (d4wnCopyGuarded is
# in src/WinGpu.cpp). JUCE 9 keeps this code in a file of its own: from 11.3 to 11.6 this looked in the old one, found nothing
# and only warned. If it does not fit any more, the build stops.
set(D4WN_V3 "${DAW_TE_DIR}/modules/juce/modules/juce_audio_processors_headless/format_types/juce_VST3PluginFormatImpl.h")
file(READ "${D4WN_V3}" S)
string(FIND "${S}" "/* D4WN: guarded setBinary */" AT)
if(AT EQUAL -1)
    string(REPLACE "\r\n" "\n" S "${S}")
    set(OLD [=[            const auto* ptr = static_cast<const char*> (data);
            return set (attr, std::vector<char> (ptr, ptr + size));]=])
    set(NEW [=[            /* D4WN: guarded setBinary */
            if (size > 0 && data == nullptr) return kInvalidArgument;
            if (size > (256u << 20)) return kOutOfMemory;
            std::vector<char> v (size);
            if (size > 0 && ! d4wnCopyGuarded (v.data(), data, size)) return kInvalidArgument;
            return set (attr, std::move (v));]=])
    string(FIND "${S}" "${OLD}" AT)
    string(FIND "${S}" "\nnamespace juce\n{" AT2)
    if(AT EQUAL -1 OR AT2 EQUAL -1)
        message(FATAL_ERROR "tools/engine_patch.cmake: JUCE's setBinary has changed, the guard does not fit any more")
    endif()
    string(REPLACE "${OLD}" "${NEW}" S "${S}")
    string(SUBSTRING "${S}" 0 ${AT2} HEAD)
    string(SUBSTRING "${S}" ${AT2} -1 TAIL)
    file(WRITE "${D4WN_V3}" "${HEAD}\nbool d4wnCopyGuarded (char* to, const void* from, unsigned int n);   /* D4WN */\n${TAIL}")
    message(STATUS "JUCE: VST3 setBinary guarded")
endif()

# External synths (Session::addExternal): the insert plugin is their instrument. Its notes go out without a sound input too, on
# the channel of the track; an export never reads a live input; what goes out and comes in can be seen and recorded.
set(D4WN_MARK "/* D4WN: external synth, 1 */")
d4wn_patch(plugins/internal/tracktion_InsertPlugin.h
[=[    bool takesMidiInput() override;
]=]
[=[    bool takesMidiInput() override;
    bool isSynth() override                     { return true; }   /* D4WN: it stands where the synth of a track stands */

    std::atomic<int> d4wnChannel { 0 };         /* every note on this channel, 0: as it is played (MPE) */
    std::atomic<double> d4wnLater { 0 };        /* seconds: without a sound input the notes wait for what D4WN plays itself */
    std::atomic<int> d4wnNotes { 0 };           /* how many went out */
    std::atomic<juce::uint64> d4wnHeld[2] {};   /* the keys that are down on it, one bit each */
    juce::uint16 d4wnOn[128] = {}, d4wnPedal = 0;                  /* on which channels: only the audio thread, they outlive a new graph */
    std::atomic<float> d4wnPeak { 0 };          /* what came back since somebody looked */

    struct D4wnTap                              /* the audio thread tells it what goes out and what comes back, by the graph's own clock */
    {
        virtual ~D4wnTap() = default;
        virtual void noteOut (juce::int64 sample) = 0;
        virtual void soundIn (const float* const* channels, int numChannels, int numSamples, juce::int64 sample) = 0;
    };
    std::atomic<D4wnTap*> d4wnTap { nullptr };
    juce::SpinLock d4wnTapLock;
    void d4wnSetTap (D4wnTap* t)                { const juce::SpinLock::ScopedLockType l (d4wnTapLock); d4wnTap = t; }
]=])
d4wn_patch(playback/graph/tracktion_InsertSendNode.cpp
[=[    auto buffers = returnNode->getProcessedOutput();
    setAudioOutput (returnNode.get(), buffers.audio.getStart (pc.buffers.audio.getNumFrames()));
    pc.buffers.midi.copyFrom (buffers.midi);
]=]
[=[    auto buffers = returnNode->getProcessedOutput();
    setAudioOutput (returnNode.get(), buffers.audio.getStart (pc.buffers.audio.getNumFrames()));
    pc.buffers.midi.copyFrom (buffers.midi);

    {   /* D4WN */
        const float* chans[8] = {};
        const int n = std::min (8, (int) buffers.audio.getNumChannels()), len = (int) pc.buffers.audio.getNumFrames();
        float top = 0;

        for (int c = 0; c < n; ++c)
        {
            chans[c] = buffers.audio.data.channels[c] + buffers.audio.data.offset;

            for (int i = 0; i < len; ++i)
                top = std::max (top, std::abs (chans[c][i]));
        }

        if (top > owner.d4wnPeak.load (std::memory_order_relaxed))
            owner.d4wnPeak = top;

        if (owner.d4wnTap.load (std::memory_order_relaxed) != nullptr)
        {
            const juce::SpinLock::ScopedLockType l (owner.d4wnTapLock);

            if (auto* t = owner.d4wnTap.load())
                t->soundIn (chans, n, len, pc.referenceSampleRange.getStart());
        }
    }
]=]
[=[    auto buffers = input->getProcessedOutput();
    setAudioOutput (input, buffers.audio.getStart (pc.buffers.audio.getNumFrames()));
    pc.buffers.midi.copyFrom (buffers.midi);
]=]
[=[    auto buffers = input->getProcessedOutput();
    setAudioOutput (input, buffers.audio.getStart (pc.buffers.audio.getNumFrames()));
    pc.buffers.midi.copyFrom (buffers.midi);

    d4wnSend (pc);
}

/* D4WN: what goes out to the synth. Every note gets its end, on the channel it began on: at STOP, at a jump, when the track is
   muted, when the channel is changed while a key is down. A plugin is silenced by the engine there, a port was forgotten */
void InsertSendNode::d4wnSend (ProcessContext& pc)
{
    auto& midi = pc.buffers.midi;
    const int channel = owner.d4wnChannel.load (std::memory_order_relaxed);
    const bool silent = d4wnMute != nullptr && ! d4wnMute->shouldTrackContentsBeProcessed();
    const bool cut = silent || midi.isAllNotesOff || (d4wnPlay != nullptr && d4wnPlay->didPlayheadJump());
    midi.isAllNotesOff = false;

    if (silent)
        midi.clear();

    d4wnOut.clear();

    auto letGo = [this] (int note, double time)
    {
        for (int c = 0; c < 16; ++c)
            if ((owner.d4wnOn[note] >> c) & 1)
                d4wnOut.addMidiMessage (juce::MidiMessage::noteOff (c + 1, note), time, {});

        owner.d4wnOn[note] = 0;
        owner.d4wnHeld[note >> 6].fetch_and (~(juce::uint64 (1) << (note & 63)));
    };

    if (cut)
    {
        if (owner.d4wnHeld[0].load() != 0 || owner.d4wnHeld[1].load() != 0)
            for (int n = 0; n < 128; ++n)
                letGo (n, 0.0);

        for (int c = 0; c < 16; ++c)
            if ((owner.d4wnPedal >> c) & 1)
                d4wnOut.addMidiMessage (juce::MidiMessage::controllerEvent (c + 1, 64, 0), 0.0, {});

        owner.d4wnPedal = 0;
    }

    for (auto& m : midi)
    {
        if (m.isNoteOff())
        {
            const int n = m.getNoteNumber();

            if (channel > 0)
            {
                letGo (n, m.getTimeStamp());
                continue;
            }

            const auto bit = (juce::uint16) (1 << (m.getChannel() - 1));
            owner.d4wnOn[n] = (juce::uint16) (owner.d4wnOn[n] & ~bit);

            if (owner.d4wnOn[n] == 0)
                owner.d4wnHeld[n >> 6].fetch_and (~(juce::uint64 (1) << (n & 63)));
        }

        if (channel > 0 && m.getChannel() > 0)
            m.setChannel (channel);

        if (m.isController() && m.getControllerNumber() == 64)
        {
            const auto bit = (juce::uint16) (1 << (m.getChannel() - 1));
            owner.d4wnPedal = (juce::uint16) (m.getControllerValue() >= 64 ? owner.d4wnPedal | bit : owner.d4wnPedal & ~bit);
        }

        if (m.isAllNotesOff() || m.isAllSoundOff())
            for (int n = 0; n < 128; ++n)
                if (owner.d4wnOn[n] != 0)
                    letGo (n, m.getTimeStamp());

        if (m.isNoteOn())
        {
            const int n = m.getNoteNumber();
            owner.d4wnOn[n] = (juce::uint16) (owner.d4wnOn[n] | (1 << (m.getChannel() - 1)));
            owner.d4wnHeld[n >> 6].fetch_or (juce::uint64 (1) << (n & 63));
            ++owner.d4wnNotes;

            if (owner.d4wnTap.load (std::memory_order_relaxed) != nullptr)
            {
                const juce::SpinLock::ScopedLockType l (owner.d4wnTapLock);

                if (auto* t = owner.d4wnTap.load())
                    t->noteOut (pc.referenceSampleRange.getStart() + (juce::int64) std::lround (m.getTimeStamp() * d4wnRate));
            }
        }

        d4wnOut.add (m);
    }

    midi.swapWith (d4wnOut);

    if (const double later = owner.d4wnLater.load (std::memory_order_relaxed); later > 0 && ! midi.isEmpty())
        midi.addToTimestamps (later);
]=]
[=[                input = &in->getInputNode();
]=]
[=[                input = &in->getInputNode();
                d4wnPlay = in->d4wnPlay;
                d4wnMute = in->d4wnMute;
]=]
[=[void InsertSendNode::prepareToPlay (const tracktion::graph::PlaybackInitialisationInfo&)
{
]=]
[=[void InsertSendNode::prepareToPlay (const tracktion::graph::PlaybackInitialisationInfo& d4wnInfo)
{
    d4wnRate = d4wnInfo.sampleRate;
    d4wnOut.reserve (256);
]=])
d4wn_patch(playback/graph/tracktion_InsertSendNode.h
[=[    Node* input = nullptr;
};
]=]
[=[    Node* input = nullptr;

    /* D4WN */
    void d4wnSend (ProcessContext&);
    double d4wnRate = 44100.0;
    MidiMessageArray d4wnOut;
    tracktion::graph::PlayHeadState* d4wnPlay = nullptr;
    const TrackMuteState* d4wnMute = nullptr;
};
]=]
[=[    bool isInitialised = false;
};
]=]
[=[    bool isInitialised = false;

public:
    /* D4WN: whether the song jumped, whether the track is muted. The send node takes them over with the input */
    tracktion::graph::PlayHeadState* d4wnPlay = nullptr;
    const TrackMuteState* d4wnMute = nullptr;
};
]=]
[=[class InsertSendNode;
]=]
[=[class InsertSendNode;
class TrackMuteState;
]=])
d4wn_patch(playback/tracktion_MidiNoteDispatcher.cpp
[=[            if (buffer.isAllNotesOff)
                midiOut.sendNoteOffMessages();
]=]
[=[            if (buffer.isAllNotesOff)
            {
                midiOut.sendNoteOffMessages();
                buffer.isAllNotesOff = false;   /* D4WN: once. A millisecond later it would cut off the first note of the next round */
            }
]=]
[=[        const std::scoped_lock sl (state.bufferMutex);
        state.buffer.mergeFromAndClear (pendingBuffer);
]=]
[=[        /* D4WN: what waits here waits by the clock on the wall, not by the place in the song: a jump (STOP, the loop) would
           throw away what is still on its way, and a note without its end hangs */
        double wall = 0;

        {
            const std::scoped_lock s (timeLock);
            wall = hiResClockOfMasterTime * 0.001 - masterTime.inSeconds();
        }

        pendingBuffer.addToTimestamps (wall);
        const std::scoped_lock sl (state.bufferMutex);
        state.buffer.mergeFromAndClear (pendingBuffer);
]=]
[=[                auto currentTime = getCurrentTime();

                if (noteTime > currentTime + TimeDuration::fromSeconds (0.25))
]=]
[=[                auto currentTime = TimePosition::fromSeconds (juce::Time::getMillisecondCounterHiRes() * 0.001);

                if (noteTime > currentTime + TimeDuration::fromSeconds (1.0))
]=])
set(D4WN_MARK "/* D4WN: notes only, 1 */")
d4wn_patch(playback/graph/tracktion_EditNodeBuilder.cpp
[=[            if (auto insertReturnNode = createInsertReturnNode (*insertPlugin, playHeadState, params))
                node = makeNode<InsertNode> (std::move (node), *insertPlugin, std::move (insertReturnNode),
                                             SampleRateAndBlockSize { params.sampleRate, params.blockSize });
]=]
[=[            if (auto insertReturnNode = createInsertReturnNode (*insertPlugin, playHeadState, params))
            {
                auto insertNode = std::make_unique<InsertNode> (std::move (node), *insertPlugin, std::move (insertReturnNode),
                                                                SampleRateAndBlockSize { params.sampleRate, params.blockSize });
                insertNode->d4wnPlay = &playHeadState;   /* D4WN */
                insertNode->d4wnMute = trackMuteState;
                node = std::move (insertNode);
            }
]=]
[=[    if (insert.getReturnDeviceType() != InsertPlugin::noDevice)
        for (auto i : insert.edit.getAllInputDevices())
            if (i->owner.getName() == insert.inputDevice)
                return createLiveInputNodeForDevice (*i, playHeadState, params, EditItemID());

    return {};
]=]
[=[    if (insert.getReturnDeviceType() != InsertPlugin::noDevice && ! params.forRendering)
        for (auto i : insert.edit.getAllInputDevices())
            if (i->owner.getName() == insert.inputDevice)
                return createLiveInputNodeForDevice (*i, playHeadState, params, EditItemID());

    return makeNode<SilentNode> (2);   /* D4WN: no sound input: the notes still go out */
]=])
# The self-tests have no MIDI port: names in d4wnStandIns are ports that only d4wnEars hears.
set(D4WN_MARK "/* D4WN: stand-in ports, 1 */")
d4wn_patch(playback/devices/tracktion_MidiOutputDevice.h
[=[    juce::String openDevice() override;
    void closeDevice() override;
]=]
[=[    static inline juce::StringArray d4wnStandIns;   /* D4WN: self-tests */
    static inline std::function<void (MidiOutputDevice&, const juce::MidiMessage&)> d4wnEars;
    bool d4wnStandIn() const                    { return deviceInfo.identifier.startsWith ("d4wn:"); }

    juce::String openDevice() override;
    void closeDevice() override;
]=])
d4wn_patch(playback/devices/tracktion_MidiOutputDevice.cpp
[=[    if (getMidiOutput().outputDevice == nullptr)
]=]
[=[    if (getMidiOutput().outputDevice == nullptr && ! getMidiOutput().d4wnStandIn())
]=]
[=[    if (getMidiOutput().outputDevice != nullptr)
]=]
[=[    if (getMidiOutput().outputDevice != nullptr || getMidiOutput().d4wnStandIn())
]=]
[=[    if (isConnectedToExternalController())
        return;

    if (outputDevice != nullptr)
    {
]=]
[=[    if (isConnectedToExternalController())
        return;

    if (outputDevice != nullptr || d4wnStandIn())
    {
]=]
[=[    if (outputDevice != nullptr)
        outputDevice->sendMessageNow (message);
]=]
[=[    if (outputDevice != nullptr)
        outputDevice->sendMessageNow (message);
    else if (d4wnEars && d4wnStandIn())
        d4wnEars (*this, message);
]=]
[=[            else if (deviceInfo.identifier.isNotEmpty())
            {]=]
[=[            else if (d4wnStandIn())
            {
            }
            else if (deviceInfo.identifier.isNotEmpty())
            {]=])
d4wn_patch(playback/tracktion_DeviceManager.cpp
[=[    restartMidiCheckTimer();

    if (lastMIDIDeviceList == nullptr)
]=]
[=[    restartMidiCheckTimer();

    /* D4WN: a new list of MIDI devices takes every playing graph apart, and what was being recorded was thrown away with it
       (a keyboard plugged in, a device that wakes up, REC pressed just after an input was switched on). It waits for the end of the take */
    for (auto* c : activeContexts)
        if (c->edit.getTransport().isRecording())
        {
            startTimer (500);
            return;
        }

    if (lastMIDIDeviceList == nullptr)
]=]
[=[            midiOuts = juce::MidiOutput::getAvailableDevices();
]=]
[=[            midiOuts = juce::MidiOutput::getAvailableDevices();

            for (auto& n : MidiOutputDevice::d4wnStandIns)
                midiOuts.add ({ n, "d4wn:" + n });

]=])

# R3W1ND while the track plays its LIVE clips: the new clip goes from the track into a slot, and was freed on the way (the robot).
set(D4WN_MARK "/* D4WN: into a slot, 1 */")
d4wn_patch(playback/devices/tracktion_MidiInputDevice.cpp
[=[                            prepareClipForLauncher (*mc);

                            mc->removeFromParent();
                            slot->setClip (mc);
]=]
[=[                            const Clip::Ptr keep (mc);   /* D4WN */
                            prepareClipForLauncher (*mc);

                            mc->removeFromParent();
                            slot->setClip (mc);
]=])

# RECORD A SYNTH: C0PYC4T plays the synth past D4WN, on a MIDI port of its own - and on Windows a port is open in one place only. A
# lent port is closed here, as if it were switched off, but nothing of that is saved: D4WN closed or crashed, and it is as before.
set(D4WN_MARK "/* D4WN: lent ports, 1 */")
d4wn_patch(playback/devices/tracktion_IODevice.h
[=[    bool isEnabled() const;
]=]
[=[    bool isEnabled() const;

    static void d4wnLend (const juce::StringArray& midiPorts);   /* D4WN (message thread; the device list has to be read again) */
    static juce::StringArray d4wnLent();
]=])
d4wn_patch(playback/devices/tracktion_IODevice.cpp
[=[bool IODevice::isEnabled() const
{
    return enabled;
}
]=]
[=[static juce::SpinLock d4wnLentLock;
static juce::StringArray d4wnLentPorts;
static std::atomic<bool> d4wnAnyLent { false };

void IODevice::d4wnLend (const juce::StringArray& midiPorts)
{
    const juce::SpinLock::ScopedLockType sl (d4wnLentLock);
    d4wnLentPorts = midiPorts;
    d4wnAnyLent = ! midiPorts.isEmpty();
}

juce::StringArray IODevice::d4wnLent()
{
    const juce::SpinLock::ScopedLockType sl (d4wnLentLock);
    return d4wnLentPorts;
}

bool IODevice::isEnabled() const
{
    if (d4wnAnyLent && enabled && isMidi())
    {
        const juce::SpinLock::ScopedLockType sl (d4wnLentLock);

        if (d4wnLentPorts.contains (name))
            return false;
    }

    return enabled;
}
]=])

# UNDO brings back an automation curve whose plugin is already gone while something still holds the parameter (a knob of the inspector,
# the controller): it counted itself in at the plugin, in freed memory (the robot).
set(D4WN_MARK "/* D4WN: after the plugin, 2 */")
d4wn_patch(model/automation/tracktion_AutomatableParameter.cpp
[=[    void triggerAsyncIteratorUpdate()
    {
        if (int numPoints = curve.getNumPoints();
]=]
[=[    void triggerAsyncIteratorUpdate()
    {
        if (parameter.d4wnOrphan)      /* D4WN */
            return;

        if (int numPoints = curve.getNumPoints();
]=])

# A track plays the notes of another track as well (Session::setNotesFrom): the giver's notes are tapped before its instrument and
# join the taker's before its own, in the graph itself - on the sample, muted or not, and in an export too. When only the taker is
# rendered (stems, bounce), it reads the giver's clips itself.
set(D4WN_MARK "/* D4WN: notes from a track, 1 */")
d4wn_patch(playback/graph/tracktion_EditNodeBuilder.cpp
[=[std::unique_ptr<tracktion::graph::Node> createNodeForAudioTrack (AudioTrack& at, const CreateNodeParams& params)
{
    CRASH_TRACER
    jassert (at.isProcessing (false));
]=]
[=[AudioTrack* d4wnNotesFrom (AudioTrack& t)
{
    const auto id = t.state["d4wnNotesFrom"].toString();
    if (id.isEmpty()) return {};
    auto* from = dynamic_cast<AudioTrack*> (findTrackForID (t.edit, EditItemID::fromString (id)));
    return from != &t ? from : nullptr;
}

bool d4wnGivesNotes (AudioTrack& t)
{
    for (auto* o : getAudioTracks (t.edit))
        if (d4wnNotesFrom (*o) == &t)
            return true;

    return false;
}

int d4wnNotesBus (EditItemID id)
{
    constexpr size_t magic = 0x6434776e6e7473;
    return static_cast<int> (hash (magic, id.getRawID()));
}

std::unique_ptr<Node> d4wnNotesOf (AudioTrack& giver, const CreateNodeParams& params, int depth)
{
    auto state = std::make_unique<TrackMuteState> (giver, true, true);
    state->setKeepProcessingWhileMuted();
    auto node = createClipsNode (giver, *state, params);
    if (node)
        node = makeNode<TrackMutingNode> (std::move (state), std::move (node), true);

    if (auto* next = depth < 8 ? d4wnNotesFrom (giver) : nullptr)
        if (auto more = d4wnNotesOf (*next, params, depth + 1))
        {
            if (! node) return more;
            node = makeSummingNode ({ node.release(), more.release() });
        }

    return node;
}

std::unique_ptr<tracktion::graph::Node> createNodeForAudioTrack (AudioTrack& at, const CreateNodeParams& params)
{
    CRASH_TRACER
    jassert (at.isProcessing (false));
]=]
[=[    node = createPluginNodeForTrack (at, *trackMuteState, std::move (node), playHeadState, params);

    if (isSidechainSource (at))
        node = makeNode<SendNode> (std::move (node), getSidechainBusID (at.itemID));

    node = makeNode<TrackMutingNode> (std::move (trackMuteState), std::move (node), false);

    if (! params.forRendering)
]=]
[=[    if (auto* giver = d4wnNotesFrom (at))   /* D4WN */
    {
        if (params.allowedTracks != nullptr && ! params.allowedTracks->contains (giver))
        {
            if (auto notes = d4wnNotesOf (*giver, params, 0))
                node = node ? makeSummingNode ({ node.release(), notes.release() }) : std::move (notes);
        }
        else if (node)
            node = makeNode<ReturnNode> (std::move (node), d4wnNotesBus (giver->itemID));
    }

    if (node && d4wnGivesNotes (at))
        node = makeNode<SendNode> (std::move (node), d4wnNotesBus (at.itemID));

    node = createPluginNodeForTrack (at, *trackMuteState, std::move (node), playHeadState, params);

    if (isSidechainSource (at))
        node = makeNode<SendNode> (std::move (node), getSidechainBusID (at.itemID));

    node = makeNode<TrackMutingNode> (std::move (trackMuteState), std::move (node), false);

    if (! params.forRendering)
]=]
[=[    if (params.tracksToProcessWhileMuted.contains (at.itemID))
    {
        clipsMuteState->setKeepProcessingWhileMuted();]=]
[=[    if (d4wnGivesNotes (at))      /* D4WN: a muted giver still gives */
        clipsMuteState->setKeepProcessingWhileMuted();

    if (params.tracksToProcessWhileMuted.contains (at.itemID))
    {
        clipsMuteState->setKeepProcessingWhileMuted();]=])

# MONITOR (the speaker on an audio track): the engine knows it only per input. 1 = always heard, 2 = never, nothing = while the track is armed.
set(D4WN_MARK "/* D4WN: monitor, 1 */")
d4wn_patch(playback/devices/tracktion_InputDevice.cpp
[=[        switch (owner.getMonitorMode())
        {
            case InputDevice::MonitorMode::on:          return true;]=]
[=[        if (owner.getDeviceType() == InputDevice::waveDevice && ! owner.isTrackDevice())   /* D4WN */
            if (const int m = t.state["d4wnMonitor"]; m != 0)
                return m == 1;

        switch (owner.getMonitorMode())
        {
            case InputDevice::MonitorMode::on:          return true;]=])

# Linux: a file dropped into the window. JUCE takes the size of everything (SETUP > LOOK) off the mouse position twice, so at 125 %
# a sample landed a track too high and beats too far left (reported with a video).
set(D4WN_MARK "/* D4WN: dropped where the mouse is, 1 */")
d4wn_patch(../juce/modules/juce_gui_basics/native/juce_DragAndDrop_linux.cpp
[=[        const auto dropPos = detail::ScalingHelpers::screenPosToLocalPos (peer->getComponent(), logicalPos).roundToInt();]=]
[=[        const auto dropPos = detail::ScalingHelpers::screenPosToLocalPos (peer->getComponent(), detail::ScalingHelpers::scaledScreenPosToUnscaled (peer->getComponent(), logicalPos)).roundToInt();]=])

# MATCH (src/EffectMatch.h): the loudness of an effect is measured in front of and behind it, and evened out right there.
set(D4WN_MARK "/* D4WN: match, 1 */")
d4wn_patch(plugins/tracktion_Plugin.h
[=[    void applyToBufferWithAutomation (const PluginRenderContext&);]=]
[=[    void applyToBufferWithAutomation (const PluginRenderContext&);

    /* D4WN: something that hears the sound in front of the plugin and works on it behind. Made on the message thread, stays as long as the plugin */
    struct D4wnAround
    {
        virtual ~D4wnAround() = default;
        virtual void before (const PluginRenderContext&) = 0;
        virtual void after (const PluginRenderContext&) = 0;
    };
    std::unique_ptr<D4wnAround> d4wnAroundOwner;
    std::atomic<D4wnAround*> d4wnAround { nullptr };
    static inline std::function<void (Plugin&, double)> d4wnPrepare;         /* called before the plugin is made ready, also in the copy an export plays */]=])
d4wn_patch(plugins/tracktion_Plugin.cpp
[=[void Plugin::baseClassInitialise (const PluginInitialisationInfo& info)
{
    TRACKTION_ASSERT_MESSAGE_THREAD
]=]
[=[void Plugin::baseClassInitialise (const PluginInitialisationInfo& info)
{
    TRACKTION_ASSERT_MESSAGE_THREAD
    if (d4wnPrepare)
        d4wnPrepare (*this, info.sampleRate);

]=]
[=[    updateLastPlaybackTime();

    if (isAutomationNeeded()]=]
[=[    updateLastPlaybackTime();

    struct D4wnScope
    {
        D4wnAround* a; const PluginRenderContext& c;
        D4wnScope (D4wnAround* around, const PluginRenderContext& ctx) : a (around), c (ctx) { if (a != nullptr) a->before (c); }
        ~D4wnScope() { if (a != nullptr) a->after (c); }
    } d4wnScope (d4wnAround.load (std::memory_order_acquire), pc);

    if (isAutomationNeeded()]=])

# A track picked while the song plays: its keyboard comes, the other's goes, and the engine builds the graph anew. A node takes over what it
# still holds (the few ms that line up the tracks, latency) from the old node with the same id. A plugin's id was made of everything before
# it, so one thing more at the head of a track gave the whole track new ids, its delay started empty: a gap, a loud click. Now a plugin's id
# is its own. Self-test `crackle`.
set(D4WN_MARK "/* D4WN: ids that stay, 1 */")
d4wn_patch(playback/graph/tracktion_PluginNode.cpp
[=[    if (props.nodeID != 0)
        hash_combine (props.nodeID, (size_t) plugin->itemID.getRawID());
    else
        props.nodeID = (size_t) plugin->itemID.getRawID();
]=]
[=[    constexpr size_t d4wnPluginHash = 0x6434776e706c67;
    props.nodeID = hash (d4wnPluginHash, plugin->itemID.getRawID());
]=])

# An effect put in or taken out while the song plays, a first send to the REVERB, a track deleted: the engine plays the old graph up to one block
# and the new one from the next, and where the two do not meet (another sound, other delays that line up the tracks) that was a crack. Now the
# old one is faded out over 4 ms, the graphs are changed in the quiet, the new one fades in. Only when D4WN says that they will not meet
# (EditPlaybackContext::d4wnSoftSwap, Session.cpp): picking a track changes the graph too, and there nothing may dip. Self-test `crackle`.
set(D4WN_MARK "/* D4WN: soft swap, 1 */")
d4wn_patch(../tracktion_graph/tracktion_graph/tracktion_LockFreeMultiThreadedNodePlayer.h
[=[    //==============================================================================
    /** Creates an empty LockFreeMultiThreadedNodePlayer. */
    LockFreeMultiThreadedNodePlayer();
]=]
[=[    //==============================================================================
    std::function<void()> d4wnBeforeSwap, d4wnAfterSwap;     /* on the thread that posts a graph, right before and after it becomes the next one */

    /** Creates an empty LockFreeMultiThreadedNodePlayer. */
    LockFreeMultiThreadedNodePlayer();
]=])
d4wn_patch(../tracktion_graph/tracktion_graph/tracktion_LockFreeMultiThreadedNodePlayer.cpp
[=[    if (auto retiredPreparedNode = preparedNodeObject.pushNonRealTime (std::move (newPreparedNode)))
    {]=]
[=[    if (d4wnBeforeSwap) d4wnBeforeSwap();
    auto retiredPreparedNode = preparedNodeObject.pushNonRealTime (std::move (newPreparedNode));
    if (d4wnAfterSwap) d4wnAfterSwap();

    if (retiredPreparedNode)
    {]=])
d4wn_patch(playback/graph/tracktion_TracktionNodePlayer.h
[=[    tracktion::graph::Node* getNode()
    {]=]
[=[    tracktion::graph::LockFreeMultiThreadedNodePlayer& d4wnPlayer() { return nodePlayer; }

    tracktion::graph::Node* getNode()
    {]=])
d4wn_patch(playback/tracktion_EditPlaybackContext.h
[=[    EditPlaybackContext (TransportControl&);
    ~EditPlaybackContext();
]=]
[=[    EditPlaybackContext (TransportControl&);
    ~EditPlaybackContext();

    static inline std::function<bool (Edit&)> d4wnSoftSwap;     /* the graph is about to be changed: does the sound before and after it not meet? */
]=])
d4wn_patch(playback/tracktion_EditPlaybackContext.cpp
[=[        setNumThreads (numThreads);
        player.enablePooledMemoryAllocations (EditPlaybackContextInternal::getPooledMemoryFlag());
        player.enableNodeMemorySharing (EditPlaybackContextInternal::getNodeMemorySharingFlag());
    }
]=]
[=[        setNumThreads (numThreads);
        player.enablePooledMemoryAllocations (EditPlaybackContextInternal::getPooledMemoryFlag());
        player.enableNodeMemorySharing (EditPlaybackContextInternal::getNodeMemorySharingFlag());

        player.d4wnPlayer().d4wnBeforeSwap = [this]
        {
            /* (no sound card asking: nobody hears it, and nobody would open the gate) */
            if (! d4wnSoft || juce::Time::getMillisecondCounter() - d4wnAsked.load() > 150) return;
            d4wnGate = d4wnClosing;
            for (const auto t0 = juce::Time::getMillisecondCounter(); d4wnGate.load() != d4wnShut && juce::Time::getMillisecondCounter() - t0 < 150;)
                juce::Thread::sleep (1);
        };
        player.d4wnPlayer().d4wnAfterSwap = [this]
        {
            if (d4wnGate.load() == d4wnOpen) return;
            /* the delays that line up the tracks begin empty: it opens when they are full (a fifth of a second at most) */
            const auto* root = player.getNode();
            d4wnHold = root == nullptr ? 0 : juce::jlimit (0, juce::roundToInt (getSampleRate() * 0.2), const_cast<Node*> (root)->getNodeProperties().latencyNumSamples);
            d4wnGate = d4wnOpening;
        };
    }

    enum { d4wnOpen, d4wnClosing, d4wnShut, d4wnOpening };
    std::atomic<int> d4wnGate { d4wnOpen };
    std::atomic<juce::uint32> d4wnAsked { 0 };
    bool d4wnSoft = false;
    std::atomic<int> d4wnHold { 0 };      /* samples it stays shut for after the change */
    float d4wnLevel = 1.0f;          /* the audio thread's own */

    void d4wnFade (int gate, float* const* channels, int numChannels, int num)
    {
        if (gate == d4wnOpen) { d4wnLevel = 1.0f; return; }
        const float step = 1.0f / (float) juce::jmax (32.0, 0.004 * getSampleRate()) * (gate == d4wnOpening ? 0.5f : -1.0f);
        int hold = gate == d4wnOpening ? d4wnHold.load() : 0;
        for (int i = 0; i < num; ++i)
        {
            if (gate == d4wnOpening && hold > 0) { --hold; d4wnLevel = 0.0f; }
            else d4wnLevel = gate == d4wnShut ? 0.0f : juce::jlimit (0.0f, 1.0f, d4wnLevel + step);
            const float g = d4wnLevel * d4wnLevel * (3.0f - 2.0f * d4wnLevel);
            for (int c = 0; c < numChannels; ++c) if (channels[c] != nullptr) channels[c][i] *= g;
        }
        if (gate == d4wnOpening) d4wnHold = hold;
        int was = gate;
        if (gate == d4wnClosing && d4wnLevel <= 0.0f) d4wnGate.compare_exchange_strong (was, d4wnShut);
        if (gate == d4wnOpening && d4wnLevel >= 1.0f) d4wnGate.compare_exchange_strong (was, d4wnOpen);
    }
]=]
[=[    auto editNode = createNodeForEdit (*this, audiblePlaybackTime, cnp);

    nodePlaybackContext->setNode (std::move (editNode), cnp.sampleRate, cnp.blockSize);
]=]
[=[    /* (asked before the nodes are made: making them starts the new plugins) */
    const bool d4wnSoft = d4wnSoftSwap && d4wnSoftSwap (edit);
    Plugin::d4wnSoftStart = tracktion::graph::GainNode::d4wnSoftStart = d4wnSoft;
    auto editNode = createNodeForEdit (*this, audiblePlaybackTime, cnp);

    nodePlaybackContext->d4wnSoft = d4wnSoft;
    nodePlaybackContext->setNode (std::move (editNode), cnp.sampleRate, cnp.blockSize);
    nodePlaybackContext->d4wnSoft = false;
    Plugin::d4wnSoftStart = tracktion::graph::GainNode::d4wnSoftStart = false;
]=]
[=[        const auto referenceSampleRange = getReferenceSampleRange();         // Distpatch pending positions
]=]
[=[        const auto referenceSampleRange = getReferenceSampleRange();         // Distpatch pending positions
        const int d4wnNow = d4wnGate.load();      /* (before the graph is looked up: opening means that the new one is there) */
        d4wnAsked = juce::Time::getMillisecondCounter();
]=]
[=[        tempoState = { tempoSequence.getInternalSequence().hash(),
                       processState.editBeatRange.getEnd() };]=]
[=[        d4wnFade (d4wnNow, allChannels, numChannels, destNumSamples);

        tempoState = { tempoSequence.getInternalSequence().hash(),
                       processState.editBeatRange.getEnd() };]=])

# ... and an effect that is new in the graph hears its first 5 ms rising, not a wave that begins in the middle: a reverb or a delay gave that
# edge back later, as a tick, when the fade was long over.
set(D4WN_MARK "/* D4WN: soft swap, 2 */")
d4wn_patch(plugins/tracktion_Plugin.h
[=[    std::atomic<D4wnAround*> d4wnAround { nullptr };]=]
[=[    std::atomic<D4wnAround*> d4wnAround { nullptr };
    static inline std::atomic<bool> d4wnSoftStart { false };      /* a graph is being made that fades in */
    std::atomic<int> d4wnFresh { 0 };                             /* samples left of a new plugin's rising input */]=])
d4wn_patch(plugins/tracktion_Plugin.cpp
[=[        isInitialisingFlag = true;
        initialise (info);
        isInitialisingFlag = false;
]=]
[=[        isInitialisingFlag = true;
        initialise (info);
        isInitialisingFlag = false;
        d4wnFresh = d4wnSoftStart.load() ? juce::roundToInt (0.005 * sampleRate) : 0;
]=]
[=[    struct D4wnScope
    {]=]
[=[    if (int left = d4wnFresh.load (std::memory_order_relaxed); left > 0 && pc.destBuffer != nullptr)
    {
        const float all = (float) juce::jmax (1.0, 0.005 * sampleRate);
        for (int i = 0; i < pc.bufferNumSamples && left > 0; ++i, --left)
        {
            const float p = 1.0f - (float) left / all, g = p * p * (3.0f - 2.0f * p);
            for (int c = 0; c < pc.destBuffer->getNumChannels(); ++c) pc.destBuffer->getWritePointer (c, pc.bufferStartSample)[i] *= g;
        }
        d4wnFresh.store (left, std::memory_order_relaxed);
    }

    struct D4wnScope
    {]=])

# The level of a send: over 512 samples however short the blocks are, and a send that is new begins at nothing (its edge came back from the DELAY).
set(D4WN_MARK "/* D4WN: soft sends, 1 */")
d4wn_patch(../tracktion_graph/tracktion_graph/tracktion_TestNodes.h
[=[    void process (ProcessContext& pc) override
    {
        jassert (pc.buffers.audio.getNumChannels() == input->getProcessedOutput().audio.getNumChannels());

        // Just pass out input on to our output
        copy (pc.buffers.audio, input->getProcessedOutput().audio);
        pc.buffers.midi.mergeFrom (input->getProcessedOutput().midi);

        float gain = gainFunction();
]=]
[=[    void prepareToPlay (const PlaybackInitialisationInfo& info) override
    {
        if (info.nodeGraphToReplace == nullptr) return;

        const auto* old = findNodeWithID<GainNode> (*info.nodeGraphToReplace, getNodeProperties().nodeID);
        if (old != nullptr) lastGain = old->lastGain;
        else if (d4wnSoftStart) lastGain = 0.0f;
    }

    static inline std::atomic<bool> d4wnSoftStart { false };      /* a graph is being made that fades in */

    void process (ProcessContext& pc) override
    {
        jassert (pc.buffers.audio.getNumChannels() == input->getProcessedOutput().audio.getNumChannels());

        // Just pass out input on to our output
        copy (pc.buffers.audio, input->getProcessedOutput().audio);
        pc.buffers.midi.mergeFrom (input->getProcessedOutput().midi);

        float gain = gainFunction();

        if (gain != d4wnTarget) { d4wnTarget = gain; d4wnLeft = 0; }
        if (gain != lastGain && d4wnLeft == 0) d4wnLeft = 512;
        if (d4wnLeft > 0)
        {
            const auto num = (int) pc.buffers.audio.getNumFrames();
            const float from = lastGain, step = (gain - lastGain) / (float) d4wnLeft; int i = 0;
            applyGainPerFrame (pc.buffers.audio, [&] { ++i; return i >= d4wnLeft ? gain : from + step * (float) i; });
            lastGain = num >= d4wnLeft ? gain : from + step * (float) num;
            d4wnLeft = std::max (0, d4wnLeft - num);
            return;
        }
]=]
[=[    float lastGain = 0.0f;
    size_t nodeHash = 0;
};]=]
[=[    float lastGain = 0.0f, d4wnTarget = -1.0e9f;
    int d4wnLeft = 0;
    size_t nodeHash = 0;
};]=])

# Time signatures: a beat is a quarter note everywhere in D4WN (EngineBehaviour, Main.cpp), so a clip stays where it is
# whatever the bars around it do. A bar is then numerator * 4 / denominator beats long, 3.5 in 7/8: the engine counted
# whole beats only, and "numerator" of them.
set(D4WN_MARK "/* D4WN: bars in quarters, 1 */")
d4wn_patch(../tracktion_core/utilities/tracktion_Tempo.h
[=[        int numerator = 0;          /**< The number of beats in the current bar. */]=]
[=[        double numerator = 0;       /**< The number of beats in the current bar (D4WN: 3.5 in 7/8, a beat is a quarter). */]=]
[=[    int barNumberOfFirstBar, numerator, prevNumerator, denominator;]=]
[=[    int barNumberOfFirstBar, numerator, denominator;
    double barBeats, prevBarBeats, ppqPerBeat;     /* D4WN: how long a bar is in beats */]=]
[=[                  && barsBeats.beats.inBeats() >= it.prevNumerator - it.beatsUntilFirstBar.inBeats())
                return it.timeOfFirstBar - it.secondsPerBeat * (BeatDuration::fromBeats (it.prevNumerator) - barsBeats.beats);]=]
[=[                  && barsBeats.beats.inBeats() >= it.prevBarBeats - it.beatsUntilFirstBar.inBeats())
                return it.timeOfFirstBar - it.secondsPerBeat * (BeatDuration::fromBeats (it.prevBarBeats) - barsBeats.beats);]=]
[=[(barsBeats.bars - it.barNumberOfFirstBar) * it.numerator)]=]
[=[(barsBeats.bars - it.barNumberOfFirstBar) * it.barBeats)]=]
[=[std::floor (beatsSinceFirstBar / it.numerator)]=]
[=[std::floor (beatsSinceFirstBar / it.barBeats)]=]
[=[std::fmod (std::fmod (beatsSinceFirstBar, it.numerator) + it.numerator, it.numerator)]=]
[=[std::fmod (std::fmod (beatsSinceFirstBar, it.barBeats) + it.barBeats, it.barBeats)]=]
[=[std::fmod (beatsSinceFirstBar, it.numerator)]=]
[=[std::fmod (beatsSinceFirstBar, it.barBeats)]=]
[=[                             it.numerator };]=]
[=[                             it.barBeats };]=]
[=[                         it.numerator };]=]
[=[                         it.barBeats };]=]
[=[            it.prevNumerator    = it.numerator;
            it.denominator      = currTimeSig.denominator;]=]
[=[            it.denominator      = currTimeSig.denominator;
            it.barBeats         = useDenominator ? (double) it.numerator : it.numerator * 4.0 / it.denominator;
            it.prevBarBeats     = it.barBeats;
            it.ppqPerBeat       = useDenominator ? 4.0 / it.denominator : 1.0;]=]
[=[            ppq += 4 * numBeats.inBeats() / it.denominator;]=]
[=[            ppq += numBeats.inBeats() * it.ppqPerBeat;]=]
[=[(beatsSincePreviousBarUntilStart.inBeats() / prevSection.numerator - 1.0e-5)]=]
[=[(beatsSincePreviousBarUntilStart.inBeats() / prevSection.barBeats - 1.0e-5)]=]
[=[BeatPosition::fromBeats ((int) std::lround ((prevSection.startBeat + prevSection.beatsUntilFirstBar).inBeats())
                                                                             + (barsSincePrevBar * prevSection.numerator));]=]
[=[BeatPosition::fromBeats (std::round ((prevSection.startBeat + prevSection.beatsUntilFirstBar).inBeats() * 16.0) / 16.0
                                                                             + (barsSincePrevBar * prevSection.barBeats));]=]
[=[                        it.prevNumerator = tempo.numerator;]=]
[=[                        it.prevBarBeats = tempo.barBeats;]=]
[=[                 it.numerator };

    return {]=]
[=[                 it.barBeats };

    return {]=]
[=[             it.numerator };
}]=]
[=[             it.barBeats };
}]=]
[=[            add (BeatDuration::fromBeats (sequence.sections[index].numerator));]=]
[=[            add (BeatDuration::fromBeats (sequence.sections[index].barBeats));]=]
[=[            add (BeatDuration::fromBeats (-sequence.sections[index].numerator));]=]
[=[            add (BeatDuration::fromBeats (-sequence.sections[index].barBeats));]=]
[=[BeatPosition::fromBeats (((ppq - it.ppqAtStart) * it.denominator) / 4.0);]=]
[=[BeatPosition::fromBeats ((ppq - it.ppqAtStart) / it.ppqPerBeat);]=]
[=[    return it.ppqAtStart + 4.0 * beatsSinceStart.inBeats() / it.denominator;]=]
[=[    return it.ppqAtStart + beatsSinceStart.inBeats() * it.ppqPerBeat;]=]
[=[it.numerator * std::floor (beatsSinceFirstBar / it.barBeats);]=]
[=[it.barBeats * std::floor (beatsSinceFirstBar / it.barBeats);]=]
[=[4.0 * (it.beatsUntilFirstBar.inBeats() + beatNumberOfLastBarSinceFirstBar) / it.denominator;]=]
[=[(it.beatsUntilFirstBar.inBeats() + beatNumberOfLastBarSinceFirstBar) * it.ppqPerBeat;]=])

d4wn_patch(model/edit/tracktion_TempoSetting.cpp
[=[    return TimeDuration::fromSeconds (240.0 / (bpm * getMatchingTimeSig().denominator));]=]
[=[    return TimeDuration::fromSeconds (60.0 / bpm);      /* a beat is a quarter */]=])

d4wn_patch(model/export/tracktion_Renderer.cpp
[=[            const double microsecondsPerQuarterNote = beatLengthMicrosecs * matchingTimeSig.denominator / 4.0;]=]
[=[            const double microsecondsPerQuarterNote = beatLengthMicrosecs;      /* a beat is a quarter */]=])

# the metronome counts what the lower number says: seven clicks in 7/8, the first one of a bar louder
d4wn_patch(playback/graph/tracktion_ClickNode.cpp
[=[        bool isFirstBeatOfBar = false;
    };]=]
[=[        bool isFirstBeatOfBar = false;
        BeatDuration next;
    };]=]
[=[        const auto beats = tempoPosition.getBeats().inBeats();
        int beat = static_cast<int> (std::floor (beats));
        const auto beatTime = sequence.toTime (BeatPosition::fromBeats (beat));
        const bool isFirstBeatOfBar = tempoPosition.getBarsBeats().getWholeBeats() == 0;

        return { beatTime, isFirstBeatOfBar };]=]
[=[        const double unit = 4.0 / std::max (1, tempoPosition.getTimeSignature().denominator);
        const auto inBar = tempoPosition.getBarsBeats();
        const double k = std::floor (inBar.beats.inBeats() / unit + 1.0e-6);
        const double barAt = std::round ((tempoPosition.getBeats().inBeats() - inBar.beats.inBeats()) * 16.0) / 16.0;
        const bool nextBar = k * unit > inBar.numerator - 1.0e-6;

        return { sequence.toTime (BeatPosition::fromBeats (barAt + k * unit)), k < 0.5 || nextBar, BeatDuration::fromBeats (unit) };]=]
[=[            tempoPosition.add (1_bd);]=]
[=[            tempoPosition.add (beatInfo.next);]=])

# LIVE: a clip that starts "on the beat" starts on a quarter, not on a quarter of a bar of 7/8
d4wn_patch(model/edit/tracktion_LaunchQuantisation.cpp
[=[        const auto beatFraction = barsBeats.numerator * qFraction;
        barsBeats.beats = BeatDuration::fromBeats (beatFraction * std::floor ((barsBeats.beats.inBeats() / beatFraction) + adjustment));]=]
[=[        const auto beatFraction = 4.0 * qFraction;
        barsBeats.beats = BeatDuration::fromBeats (std::min ((double) barsBeats.numerator, beatFraction * std::floor ((barsBeats.beats.inBeats() / beatFraction) + adjustment)));]=])

# the modulators' "1 bar" is the bar of the song, in every signature
foreach(D4WN_MOD LFO Random Step)
d4wn_patch(model/automation/modifiers/tracktion_${D4WN_MOD}Modifier.cpp
[=[(editTimeInBeats / currentTimeSig.numerator) * rateThisBlock]=]
[=[(editTimeInBeats * currentTimeSig.denominator / (4.0 * currentTimeSig.numerator)) * rateThisBlock]=]
[=[(secondsPerBeat * currentTimeSig.numerator)]=]
[=[(secondsPerBeat * currentTimeSig.numerator * 4.0 / currentTimeSig.denominator)]=])
endforeach()

# "voice duck": VOICE DUCK (src/VoiceDuck.h) takes the tracks down at their faders while somebody talks, every fader with a glide of its
# own. The track with the voice on it is spared, and so is everything D4WN does not name (groups, returns, the master). Never in an export.
d4wn_patch(plugins/internal/tracktion_VolumeAndPan.h
[=[    double smoothingRampTimeSeconds = 0.015;
]=]
[=[    double smoothingRampTimeSeconds = 0.015;

    struct D4wnGlide { float db = 0, g = 1, inc = 0; int left = 0; };
    std::atomic<bool> d4wnSpared { true };
    static inline void (*d4wnDuck) (D4wnGlide&, float* const* channels, int numChannels, int numSamples, double rate, bool spared) = nullptr;
]=]
[=[    float lastVolumeBeforeMute = 0.0f;
]=]
[=[    float lastVolumeBeforeMute = 0.0f;
    D4wnGlide d4wnGlide;
]=])
d4wn_patch(plugins/internal/tracktion_VolumeAndPan.cpp
[=[                        smoothedGain.applyGain (buffer->getWritePointer (i, fc.bufferStartSample), fc.bufferNumSamples);
                    }
                }
            }
]=]
[=[                        smoothedGain.applyGain (buffer->getWritePointer (i, fc.bufferStartSample), fc.bufferNumSamples);
                    }
                }
            }

            if (d4wnDuck != nullptr && ! fc.isRendering)
            {
                float* chans[2] = { buffer->getWritePointer (0, fc.bufferStartSample), numChansIn > 1 ? buffer->getWritePointer (1, fc.bufferStartSample) : nullptr };
                d4wnDuck (d4wnGlide, chans, std::min (2, numChansIn), fc.bufferNumSamples, sampleRate, d4wnSpared.load());
            }
]=])

# A take that begins before the song does (REC with a count-in at bar 1 punches in a 16th early): its clip can only start at 0, but its notes were
# counted from where it began, so all of them landed a 16th late. And a short hit a little ahead of the take (or of the loop) was over before it began and
# got lost, the kick on the 1 first of all: up to a 16th early it belongs to the 1.
d4wn_patch(playback/devices/tracktion_MidiInputDevice.cpp
[=[        const bool createTakes = mi.recordingEnabled && ! (mi.mergeRecordings || mi.replaceExistingClips);
]=]
[=[        const bool createTakes = mi.recordingEnabled && ! (mi.mergeRecordings || mi.replaceExistingClips);

        {   /* D4WN: a hit just before the 1 is the 1 */
            const auto one = isLooping && recordingEnd > loopRange.getEnd() ? std::max (loopRange.getStart(), recordingStart) : std::max (recordingStart, TimePosition());
            const double edge = one.inSeconds(), sixteenth = 15.0 / std::max (20.0, edit.tempoSequence.getBpmAt (one));
            for (int i = 0; i < recorded.getNumEvents(); ++i)
            {
                auto* e = recorded.getEventPointer (i);
                const double early = edge - e->message.getTimeStamp();
                if (! e->message.isNoteOn() || early <= 0 || early > sixteenth) continue;
                e->message.setTimeStamp (edge);
                if (e->noteOffObject != nullptr) e->noteOffObject->message.addToTimeStamp (early);
            }
            recorded.sort();
            recorded.updateMatchedPairs();
        }
]=]
[=[            auto startPos  = recordingStart;]=]
[=[            auto startPos  = std::max (recordingStart, TimePosition());      /* D4WN: no clip starts before the song */
            if (recordingEnd <= startPos) return createdClips;]=])

# The same for audio: recorded from before the song on, it was a 16th late. What lies before 0 stays in the file, hidden at the clip's left edge.
d4wn_patch(playback/devices/tracktion_WaveInputDevice.cpp
[=[        bool firstRecCallback = false, recordingWithPunch = false;
]=]
[=[        bool firstRecCallback = false, recordingWithPunch = false;
        TimeDuration d4wnLead;          /* D4WN: so much was recorded before the loop began; less than 0: the recording began inside of the loop */
]=]
[=[        if (rc->punchTimes.getStart() >= context.getUnloopedPosition())
]=]
[=[        if (rc->firstRecCallback)       /* D4WN: (asked for the playhead, which STOP had put back to where the recording began: now and then a take was thrown away) */
]=]
[=[        const bool wasLoopRecording = isClipSlot ? false : isLooping;
]=]
[=[        const bool wasLoopRecording = isClipSlot ? false : isLooping;

        /* D4WN: the rounds of a loop begin where the loop begins, wherever the recording did */
        if (wasLoopRecording && ! wasPunchRecording && getProjectForEdit (edit) == nullptr)
        {
            rc->d4wnLead = loopRange.getStart() - rc->punchTimes.getStart();
            rc->punchTimes = TimeRange (loopRange.getStart(), std::max (loopRange.getEnd(), rc->punchTimes.getEnd()));
        }
]=]
[=[        auto newClipLen = std::min (recordedFileLength,
                                    recordedRange.getLength());
]=]
[=[        auto newClipLen = std::min (recordedFileLength - rc.d4wnLead,
                                    recordedRange.getLength());
]=]
[=[        if (isLooping)
            if (! splitRecordingIntoMultipleTakes (context, recordedFile, projectItem, recordedFileLength, extraTakes, filesCreated))
]=]
[=[        if (isLooping && projectItem == nullptr)
        {
            if (! d4wnRounds (engine, recordedFile, rc.d4wnLead, context.transport.getLoopRange().getLength(), filesCreated))
                return tl::unexpected (TRANS("Couldn't create audio files for multiple takes"));
        }
        else if (isLooping)
            if (! splitRecordingIntoMultipleTakes (context, recordedFile, projectItem, recordedFileLength, extraTakes, filesCreated))
]=]
[=[    static bool splitRecordingIntoMultipleTakes (EditPlaybackContext& epc,
]=]
[=[    /* D4WN: one file for every round of the loop, in their order, each of them from the loop's start on. (The engine cut them from the file's start on: a recording
       that began in the middle of the loop, or a little before it, was wrong in every round. And its first round stood at the end of the list once more.) */
    static bool d4wnRounds (Engine& engine, const AudioFile& recordedFile, TimeDuration lead, TimeDuration loop, juce::Array<juce::File>& files)
    {
        auto& afm = engine.getAudioFileManager();
        const auto file = recordedFile.getFile();
        std::unique_ptr<juce::AudioFormatReader> reader (AudioFileUtils::createReaderFor (engine, file));
        auto format = engine.getAudioFileFormatManager().getFormatFromFileName (file);

        if (reader == nullptr || format == nullptr || reader->sampleRate <= 0 || loop < 0.05s)
            return false;

        const auto samples = [&reader] (TimeDuration t) { return (SampleCount) std::llround (t.inSeconds() * reader->sampleRate); };
        const auto one = samples (loop), all = (SampleCount) reader->lengthInSamples, crumb = (SampleCount) (reader->sampleRate * 0.1);
        juce::Array<juce::File> rounds;

        for (auto a = samples (lead); a < all - crumb; a += one)
        {
            const auto b = std::min (a + one, all);

            if (b - std::max ((SampleCount) 0, a) < crumb)
                continue;

            const auto dest = file.getSiblingFile (file.getFileNameWithoutExtension() + "_round_" + juce::String (rounds.size() + 1))
                                  .withFileExtension (file.getFileExtension()).getNonexistentSibling (false);
            {
                AudioFileWriter writer (AudioFile (engine, dest), format, (int) reader->numChannels, reader->sampleRate, (int) reader->bitsPerSample, {}, 0);

                if (! writer.isOpen())
                    return false;

                juce::AudioBuffer<float> buffer ((int) reader->numChannels, 32768);

                for (auto at = a; at < b;)
                {
                    const int num = (int) std::min ((SampleCount) buffer.getNumSamples(), b - at);
                    reader->read (&buffer, 0, num, at, true, true);      /* (before the file's start: silence) */

                    if (! writer.appendBuffer (buffer, num))
                        return false;

                    at += num;
                }
            }

            rounds.add (dest);
        }

        reader = nullptr;

        if (rounds.isEmpty())
            return false;

        afm.releaseFile (recordedFile);

        if (rounds.getReference (0).moveFileTo (file))
            rounds.set (0, file);

        for (auto& f : rounds)
            afm.forceFileUpdate (AudioFile (engine, f));

        files = rounds;
        return true;
    }

    static bool splitRecordingIntoMultipleTakes (EditPlaybackContext& epc,
]=]
[=[            const auto blockStart = context.globalStreamTimeToEditTimeUnlooped (streamTime);
]=]
[=[            /* D4WN: what plays while this comes in. The playhead counts a block ahead of the stream's time, so everything that was recorded into a song
               that was playing lay a block early; only when the song starts with this very block, its place is still on the way */
            const auto d4wnStream = streamTime + numSamples / context.getSampleRate();
            const auto d4wnPending = context.getPendingPositionChange();
            const auto blockStart = d4wnPending ? *d4wnPending : context.globalStreamTimeToEditTimeUnlooped (d4wnStream);
]=]
[=[                        recordingContext->addBlockToRecord (silence.buffer, 0, silence.buffer.getNumSamples());
                        recordingContext->adjustSamples = 0;
]=]
[=[                        recordingContext->addBlockToRecord (silence.buffer, 0, silence.buffer.getNumSamples());
                        recordingContext->adjustSamples = 0;
                        recordingContext->addBlockToRecord (inputBuffer, 0, numSamples);      /* D4WN: and this block, it was left out */
]=]
[=[                        auto timeDiff = blockRange.getStart() - recordingContext->recordingBlockRange.getStart();
]=]
[=[                        auto timeDiff = blockRange.getStart() - recordingContext->recordingBlockRange.getStart();

                        /* D4WN: the song has gone round already: the block's time counts on and on, the place the recording began at does not. All the
                           rounds before were put in front of the take as silence */
                        if (auto* head = context.getNodePlayHead(); head != nullptr && head->isLooping() && ! d4wnPending)
                        {
                            const auto round = TimeDuration::fromSamples (head->getLoopRange().getLength(), recordingContext->sampleRate);
                            timeDiff = context.globalStreamTimeToEditTime (d4wnStream) - recordingContext->recordingBlockRange.getStart();

                            if (timeDiff < round * -0.5)
                                timeDiff = timeDiff + round;
                        }
]=]
[=[        if (auto wc = dynamic_cast<WaveAudioClip*> (newClip.get()))
        {
            if (extraTakes.size() > 0)]=]
[=[        if (! isPunching && rc.punchTimes.getStart() < TimePosition() && endPos > TimePosition())      /* D4WN: no clip starts before the song */
            newClip->setPosition ({ { TimePosition(), endPos }, TimePosition() - rc.punchTimes.getStart() });

        if (isLooping && projectItem == nullptr && filesCreated.size() == 1 && rc.d4wnLead < 0s)      /* D4WN: begun inside of the loop and ended in the same round: it starts there and covers nothing before it */
            newClip->setStart (newClip->getPosition().getStart() - rc.d4wnLead, true, false);

        if (auto wc = dynamic_cast<WaveAudioClip*> (newClip.get()))
        {
            if (extraTakes.size() > 0)]=])

# Stretched and warped clips: SoundTouch puts a hit up to 40 ms beside its place and now and then drops one. D4WN's own (src/StretchDsp.h) knows the hits.
d4wn_patch(model/clips/tracktion_AudioClipBase.h
[=[        bool render (Engine&, const AudioFile&, AudioFileWriter&, juce::ThreadPoolJob* const&, std::atomic<float>& progress) const;
]=]
[=[        bool render (Engine&, const AudioFile&, AudioFileWriter&, juce::ThreadPoolJob* const&, std::atomic<float>& progress) const;

        /** D4WN: its own stretcher; no answer: the engine's does it */
        static inline std::function<std::optional<bool> (const ProxyRenderingInfo&, Engine&, const AudioFile&, AudioFileWriter&, juce::ThreadPoolJob*, std::atomic<float>&)> d4wnStretch;
]=])
d4wn_patch(model/clips/tracktion_AudioClipBase.cpp
[=[    juce::OwnedArray<StretchSegment> segments;

    auto sampleRate = sourceFile.getSampleRate();
]=]
[=[    if (d4wnStretch != nullptr)
        if (const auto done = d4wnStretch (*this, engine, sourceFile, writer, job, progress))
            return *done;

    juce::OwnedArray<StretchSegment> segments;

    auto sampleRate = sourceFile.getSampleRate();
]=])

# A warped clip's new file was made from the numbers of the file that is not there yet (no sample rate): every part of it began at 0 and was empty.
d4wn_patch(model/clips/tracktion_WarpTimeRenderJob.h
[=[        proxyInfo->audioSegmentList  = AudioSegmentList::create (clip);]=]
[=[        proxyInfo->audioSegmentList  = AudioSegmentList::create (clip, clip.getWarpTimeManager(), source);]=])

# The MIDI clock went silent whenever the graph was built anew, and picking a track does that: the generator began again, sent nothing until the
# next beat and then "continue from here". A drum machine or a synth on that clock lost up to 23 ticks each time and stayed behind for the
# rest of the song (reported on Discord). A device that is there goes on counting now, only its copy of the tempo is made new. Self-test `inputs`.
set(D4WN_MARK "/* D4WN: the clock goes on, 1 */")
d4wn_patch(playback/devices/tracktion_MidiOutputDevice.cpp
[=[    void addMessages (bool playHeadIsPlaying, TransportControl* tc, MidiMessageArray& buffer,
                      TimePosition blockStartTime, TimeDuration blockLength)
    {]=]
[=[    void d4wnGoOn (Edit& edit)
    {
        auto now = std::make_unique<tempo::Sequence::Position> (createPosition (edit.tempoSequence));
        const juce::ScopedLock sl (positionLock);

        if (position != nullptr)
        {
            std::swap (position, now);
            return;
        }

        reset (&edit);
    }

    void addMessages (bool playHeadIsPlaying, TransportControl* tc, MidiMessageArray& buffer,
                      TimePosition blockStartTime, TimeDuration blockLength)
    {]=]
[=[    shouldSendMidiTimecode = shouldSendMidiTC;
    timecodeGenerator->update (&edit);
    midiClockGenerator->reset (&edit);]=]
[=[    shouldSendMidiTimecode = shouldSendMidiTC;
    timecodeGenerator->update (&edit);
    midiClockGenerator->d4wnGoOn (edit);]=])
# ... and the time the notes and ticks wait for was set to a wrong one for a moment (a place in the song, read as the time of the sound card):
# while the song plays every block sets the right one
d4wn_patch(playback/tracktion_EditPlaybackContext.cpp
[=[    midiDispatcher.prepareToPlay (start);]=]
[=[    if (! isPlaying())
        midiDispatcher.prepareToPlay (start);]=])

# A loop shorter than two seconds (a bar at 130 BPM) could not be recorded: a warning came up instead.
d4wn_patch(playback/tracktion_TransportControl.cpp
[=[                    if (loopRange.getLength() < 2s)]=]
[=[                    if (loopRange.getLength() < 0.5s)]=]
[=[the length of loop must be greater than 2 seconds.]=]
[=[the loop must be longer than half a second.]=])

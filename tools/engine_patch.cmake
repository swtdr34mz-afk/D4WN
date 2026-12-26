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

class ExternalPlugin::ProcessorChangedManager ]=])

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
[=[    static inline bool (*d4wnFilter) (PhysicalMidiInputDevice&, const juce::MidiMessage&) = nullptr;   /* D4WN: true = not for the tracks */
    std::atomic<int> d4wnUse { 3 };

    juce::String openDevice() override;]=])
d4wn_patch(playback/devices/tracktion_PhysicalMidiInputDevice.cpp
[=[void PhysicalMidiInputDevice::handleIncomingMidiMessage (const juce::MidiMessage& m, MPESourceID sourceID)
{]=]
[=[void PhysicalMidiInputDevice::handleIncomingMidiMessage (const juce::MidiMessage& m, MPESourceID sourceID)
{
    if (d4wnFilter != nullptr && d4wnFilter (*this, m))   /* D4WN */
        return;
]=])

# A plugin that hands the host a broken buffer in a message (BazzISM 2 on Windows, as its window opened): JUCE copied it and
# D4WN closed. On Windows the copy is guarded now: a buffer that can't be read is refused, the plugin carries on.
set(D4WN_V3 "${DAW_TE_DIR}/modules/juce/modules/juce_audio_processors/format_types/juce_VST3PluginFormat.cpp")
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
           #if JUCE_WINDOWS && JUCE_MSVC
            if (size > 0 && ! d4wnCopyGuarded (v.data(), data, size)) return kInvalidArgument;
           #else
            if (size > 0) std::memcpy (v.data(), data, size);
           #endif
            return set (attr, std::move (v));]=])
    string(FIND "${S}" "${OLD}" AT)
    if(AT EQUAL -1)
        message(WARNING "tools/engine_patch.cmake: JUCE's setBinary has changed, not guarded")
    else()
        string(REPLACE "${OLD}" "${NEW}" S "${S}")
        set(HELPER [=[namespace juce
{
#if JUCE_WINDOWS && JUCE_MSVC
static bool d4wnCopyGuarded (char* to, const void* from, Steinberg::uint32 n)   /* D4WN: a plugin's broken buffer is refused */
{
    __try { std::memcpy (to, from, n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
#endif
]=])
        string(FIND "${S}" "namespace juce\n{" AT)
        if(AT EQUAL -1)
            message(WARNING "tools/engine_patch.cmake: no namespace juce in the VST3 host, not guarded")
        else()
            string(SUBSTRING "${S}" 0 ${AT} HEAD)
            math(EXPR AT2 "${AT} + 16")
            string(SUBSTRING "${S}" ${AT2} -1 TAIL)
            file(WRITE "${D4WN_V3}" "${HEAD}${HELPER}${TAIL}")
            message(STATUS "JUCE: VST3 setBinary guarded")
        endif()
    endif()
endif()

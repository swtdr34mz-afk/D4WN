/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include "Common.h"

/* The interface inputs (mic, guitar, line in) open only once a song needs them.
   macOS asks for microphone access the moment an input opens - someone who only plays synths
   should never see that question. Once a song uses an input, D4WN keeps opening them at start. */
namespace d4wn::inputs
{
    inline PropertiesFile& settings()
    {
        static PropertiesFile f (d4wnHome().getChildFile ("audioinputs.txt"), {});
        return f;
    }
    inline bool wanted()            { return settings().getBoolValue ("open", false); }
    inline void remember (bool on)  { settings().setValue ("open", on); settings().saveIfNeeded(); }

    inline bool pretendOpen = false;      /* (tests without an interface) */
    inline bool areOpen (te::Engine& e)
    {
        if (pretendOpen) return true;
        auto* d = e.getDeviceManager().deviceManager.getCurrentAudioDevice();
        return d != nullptr && d->getActiveInputChannels().countNumberOfSetBits() > 0;
    }

    /* instead of the engine's own start: the stored interface setup, without its inputs unless they are wanted */
    inline void start (te::Engine& e)
    {
        auto& storage = e.getPropertyStorage();
        const bool on = wanted();
        if (! on)
            if (auto xml = storage.getXmlProperty (te::SettingID::audio_device_setup))
            {
                if (xml->getStringAttribute ("audioDeviceName").isNotEmpty())
                    xml->setAttribute ("audioDeviceInChans", "0");      /* one device for both ways (ASIO): no input channels */
                else
                {
                    xml->setAttribute ("audioInputDeviceName", String());
                    xml->removeAttribute ("audioDeviceInChans");
                }
                storage.setXmlProperty (te::SettingID::audio_device_setup, *xml);
            }
        e.getDeviceManager().initialise (on ? te::DeviceManager::defaultNumChannelsToOpen : 0,
                                         te::DeviceManager::defaultNumChannelsToOpen);
    }

    /* opens the inputs if they are closed; true when it just did */
    inline bool ensure (te::Engine& e)
    {
        if (areOpen (e)) return false;
        remember (true);
        auto& dm = e.getDeviceManager().deviceManager;
        auto setup = dm.getAudioDeviceSetup();
        if (auto* type = dm.getCurrentDeviceTypeObject())
        {
            if (! type->hasSeparateInputsAndOutputs())
                setup.inputDeviceName = setup.outputDeviceName;
            else if (setup.inputDeviceName.isEmpty())
            {
                type->scanForDevices();
                const auto names = type->getDeviceNames (true);
                setup.inputDeviceName = names[jmax (0, type->getDefaultDeviceIndex (true))];
            }
        }
        if (setup.inputDeviceName.isEmpty()) return false;                    /* no input on this computer */
        setup.useDefaultInputChannels = false;
        setup.inputChannels.clear();
        setup.inputChannels.setRange (0, 256, true);
        if (dm.setAudioDeviceSetup (setup, true).isNotEmpty()) return false;
        e.getDeviceManager().rescanWaveDeviceList();
        e.getDeviceManager().saveSettings();
        return true;
    }
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PHONE, at the bottom right: the code to scan (PhoneLink.h). Closing the card leaves the line open, OFF closes it. */
#pragma once
#include "Theme.h"
#include "../PhoneLink.h"
#include "../../third_party/qrcodegen/qrcodegen.hpp"

class PhoneCard : public Component
{
public:
    std::function<void()> onClose;      /* deletes this */
    explicit PhoneCard (PhoneLink& p) : phone (p)
    {
        for (auto* b : { &done, &net, &fresh, &off }) { addAndMakeVisible (*b); b->textHeight = 12.5f; }
        done.onClick = [this] { gone(); };
        net.onClick = [this] { phone.nextAddress(); look(); };
        fresh.onClick = [this] { phone.newKey(); look(); };
        off.onClick = [this] { phone.setOn (! phone.isOn()); look(); };
        off.light = theme::REC;
        net.setTooltip ("This computer is in several networks: the next one. Your phone has to be in the same");
        fresh.setTooltip ("A new code: phones that had the old one are out");
        setWantsKeyboardFocus (true);
        look();
    }
    void look()
    {
        const auto u = phone.url();
        if (u != shown)
        {
            shown = u; code.clear();
            if (u.isNotEmpty())
            {
                const auto q = qrcodegen::QrCode::encodeText (u.toRawUTF8(), qrcodegen::QrCode::Ecc::MEDIUM);
                code.assign ((size_t) q.getSize(), std::vector<bool> ((size_t) q.getSize()));
                for (int y = 0; y < q.getSize(); ++y) for (int x = 0; x < q.getSize(); ++x) code[(size_t) y][(size_t) x] = q.getModule (x, y);
            }
        }
        net.setVisible (phone.isOn() && phone.addresses().size() > 1);
        fresh.setVisible (phone.isOn());
        off.text = phone.isOn() ? "OFF" : "ON"; off.light = phone.isOn() ? theme::REC : theme::GLOW; off.repaint();
        repaint();
    }
    String codeText() const { return shown; }
    Rectangle<int> codeArea() const { return inner().withTrimmedTop (34).removeFromLeft (250).withHeight (250); }

    void resized() override
    {
        auto row = inner().removeFromBottom (36);
        done.setBounds (row.removeFromLeft (110)); row.removeFromLeft (10);
        off.setBounds (row.removeFromRight (72)); row.removeFromRight (8);
        fresh.setBounds (row.removeFromRight (100)); row.removeFromRight (8);
        net.setBounds (row.removeFromRight (150));
    }
    void mouseDown (const MouseEvent& e) override { if (! card().contains (e.getPosition())) gone(); }
    bool keyPressed (const KeyPress& k) override { if (k == KeyPress::escapeKey || k == KeyPress::returnKey) { gone(); return true; } return false; }
    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (Colours::black.withAlpha (0.6f));
        const auto c = card().toFloat();
        g.setColour (theme::dark (0xff090c10)); g.fillPath (chamfer (c, 14));
        g.setColour (GLOW.withAlpha (0.7f)); g.strokePath (chamfer (c.reduced (0.5f), 14), PathStrokeType (1.2f));
        print (g, "PHONE LINK", inner().toFloat().removeFromTop (20), Justification::centredLeft, 14.0f, GLOW);
        const auto q = codeArea().toFloat();
        if (code.empty())
        {
            g.setColour (theme::dark (0xff0b0c0f)); g.fillPath (chamfer (q, 10)); g.setColour (LINE_HI); g.strokePath (chamfer (q.reduced (0.5f), 10), PathStrokeType (1.1f));
            print (g, phone.isOn() ? "NO NETWORK" : "OFF", q, Justification::centred, 16.0f, DIM);
        }
        else
        {
            g.setColour (Colour (0xffeef3f4)); g.fillPath (chamfer (q, 10));
            const int n = (int) code.size(); const float m = std::floor (q.getWidth() / ((float) n + 6.0f)), x0 = std::round (q.getCentreX() - m * (float) n * 0.5f), y0 = std::round (q.getCentreY() - m * (float) n * 0.5f);
            g.setColour (Colour (0xff05080c));
            for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) if (code[(size_t) y][(size_t) x]) g.fillRect (x0 + m * (float) x, y0 + m * (float) y, m, m);
        }
        auto r = inner().withTrimmedTop (34).withTrimmedLeft (274).withHeight (250).toFloat();
        const int there = phone.phones();
        print (g, there > 0 ? (there == 1 ? String ("1 PHONE IS CONNECTED") : String (there) + " PHONES ARE CONNECTED") : String ("Scan it with your phone's camera"), r.removeFromTop (22), Justification::centredLeft, 15.5f, there > 0 ? GLOW : TEXT);
        print (g, "No app needed. Both have to be in the same Wi-Fi.", r.removeFromTop (22), Justification::centredLeft, 12.5f, DIM);
        r.removeFromTop (12);
        static const char* what[][2] = { { "MIX", "faders, mute, solo" }, { "LIVE", "clips, scenes, effects under your finger" }, { "SOUND", "knobs, pads and a piano for the picked track" },
                                         { "REC", "the big button beside your microphone" }, { "SHOW", "your song as a picture, on its stand" } };
        for (auto& w : what)
        {
            auto line = r.removeFromTop (25);
            print (g, w[0], line.removeFromLeft (62), Justification::centredLeft, 13.0f, GLOW.withAlpha (0.9f));
            print (g, w[1], line, Justification::centredLeft, 12.5f, TEXT.withAlpha (0.8f));
        }
        r.removeFromTop (8);
       #if JUCE_WINDOWS
        print (g, "Does Windows ask? Allow it for private networks.", r.removeFromTop (20), Justification::centredLeft, 12.0f, WARN.withAlpha (0.9f));
       #elif JUCE_MAC
        print (g, "Does your Mac ask? Allow incoming connections.", r.removeFromTop (20), Justification::centredLeft, 12.0f, WARN.withAlpha (0.9f));
       #endif
        if (shown.isNotEmpty()) print (g, shown.fromFirstOccurrenceOf ("//", false, false).upToFirstOccurrenceOf ("/", false, false), r.removeFromTop (20), Justification::centredLeft, 11.5f, DIM);
    }

private:
    Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (jmin (660, getWidth() - 20), 378); }
    Rectangle<int> inner() const { return card().reduced (24, 20); }
    void gone() { MessageManager::callAsync ([f = onClose] { if (f) f(); }); }
    PhoneLink& phone; String shown; std::vector<std::vector<bool>> code;
    CapButton done { "DONE", 991 }, net { "OTHER NETWORK", 992 }, fresh { "NEW CODE", 993 }, off { "OFF", 994 };
};

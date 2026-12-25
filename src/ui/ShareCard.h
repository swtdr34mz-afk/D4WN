/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SHARE on 4AM and K1T: the sound goes to the Discord presets channel - a picture of the panel and the preset file,
 * with its name, an optional Discord name and a line about it. It goes through the same relay as the bug button
 * (tools/bug-relay, route /share): the webhook never sits in the code. Without the relay (or offline) the picture
 * and the file land in Documents/D4WN/Shared, the folder opens and so does Discord - drop them in by hand. */
#pragma once
#include "../RobotOn.h"
#include "BugReport.h"

namespace share
{
inline File folder() { return d4wnHome().getChildFile ("Shared"); }

/* kind: "4AM" or "K1T"; ext: the file's extension (".4am", ".k1t"); text: the preset file itself */
inline void open (const String& kind, const String& presetName, const String& ext, const String& text, const Image& panel, const String& extraNote = {})
{
    auto* w = new AlertWindow ("SHARE ON DISCORD", "Your " + kind + " sound goes to the presets channel: a picture of the panel and the preset file, so others can load it.",
                               MessageBoxIconType::NoIcon);
    w->addTextEditor ("n", presetName, "Preset name");
    w->addTextEditor ("who", BugReportCard::nameFile().loadFileAsString().trim(), "Your Discord name (optional)");
    w->addTextEditor ("line", {}, "A line about it (optional)");
    w->addButton ("SHARE", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([=] (int r) {
        if (r != 1) return;
        const String name = w->getTextEditorContents ("n").trim().isNotEmpty() ? w->getTextEditorContents ("n").trim() : presetName;
        const String who = w->getTextEditorContents ("who").trim(), line = w->getTextEditorContents ("line").trim();
        if (who.isNotEmpty()) BugReportCard::nameFile().replaceWithText (who);
        MemoryOutputStream png;
        PNGImageFormat().writeImageToStream (panel, png);
        const auto fileName = File::createLegalFileName (name) + ext;
        /* the fallback: both files into Documents/D4WN/Shared, the folder and Discord open */
        auto fallback = [=, data = png.getMemoryBlock()] {
            folder().createDirectory();
            folder().getChildFile (fileName).replaceWithText (text);
            folder().getChildFile (File::createLegalFileName (name) + ".png").replaceWithData (data.getData(), data.getSize());
            folder().getChildFile (fileName).revealToUser();
            URL ("https://discord.gg/38wPnGZb7").launchInDefaultBrowser();
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::NoIcon, "SHARE",
                "Couldn't send it from here. The picture and the preset file are in Documents/D4WN/Shared (just opened) - drop them into the presets channel on Discord.");
        };
        DynamicObject::Ptr o = new DynamicObject();
        o->setProperty ("kind", kind);
        o->setProperty ("name", name);
        o->setProperty ("who", who);
        o->setProperty ("line", line);
        o->setProperty ("note", extraNote);
        o->setProperty ("version", String (DAW_VERSION));
        o->setProperty ("fileName", fileName);
        o->setProperty ("file", Base64::toBase64 (text));
        o->setProperty ("image", Base64::toBase64 (png.getData(), png.getDataSize()));
        const auto json = JSON::toString (var (o.get()), true);
        if (robotOn()) return;
        if (String (DAW_BUG_RELAY).isEmpty()) { fallback(); return; }
        Thread::launch ([json, fallback, name] {
            int code = 0;
            auto stream = URL (String (DAW_BUG_RELAY) + "/share").withPOSTData (json)
                            .createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inPostData)
                                                    .withExtraHeaders ("Content-Type: application/json")
                                                    .withConnectionTimeoutMs (15000)
                                                    .withStatusCode (&code));
            const bool ok = stream != nullptr && code == 200;
            MessageManager::callAsync ([ok, fallback, name] {
                if (ok) AlertWindow::showMessageBoxAsync (MessageBoxIconType::NoIcon, "SHARED", "\"" + name + "\" is on Discord now, in the presets channel.");
                else fallback();
            });
        });
    }), true);
}
}

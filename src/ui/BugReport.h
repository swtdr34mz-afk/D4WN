/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The bug button's window: a title, what happened, an optional Discord name. D4WN adds its version, the system and
 * the last lines of its log, and sends it to the relay, which opens a thread in the Discord bug-reports forum.
 * Without a relay (or offline) the report goes to the clipboard and Discord opens instead. Nobody has to log in. */
#pragma once
#include "../CrashText.h"
#include "../RobotOn.h"
#include "Theme.h"

#ifndef DAW_BUG_RELAY
 #define DAW_BUG_RELAY ""
#endif

File logFile();

class BugReportCard : public Component, private Thread
{
public:
    BugReportCard() : Thread ("bug report")
    {
        for (auto* e : { &title, &body, &name })
        {
            addAndMakeVisible (e);
            e->setFont (theme::font (15.0f, false));
            e->setColour (TextEditor::backgroundColourId, theme::WELL);
            e->setColour (TextEditor::outlineColourId, theme::LINE_HI);
            e->setColour (TextEditor::focusedOutlineColourId, theme::GLOW);
            e->setColour (TextEditor::textColourId, theme::TEXT);
            e->setIndents (8, 6);
        }
        title.setTextToShowWhenEmpty ("Short title, e.g. Mixer fader jumps", theme::DIM);
        body.setMultiLine (true, true);
        body.setReturnKeyStartsNewLine (true);
        body.setTextToShowWhenEmpty ("What happened? What did you expect? Steps to make it happen again.", theme::DIM);
        name.setTextToShowWhenEmpty ("Your Discord name - you get a ping on Discord when I answer", theme::DIM);
        name.setText (nameFile().loadFileAsString().trim(), false);   /* remembered from the last report */
        title.setInputRestrictions (80);
        body.setInputRestrictions (1500);
        name.setInputRestrictions (40);
        for (auto* b : { &send, &cancel, &open }) { addAndMakeVisible (b); b->textHeight = 14.0f; }
        open.setVisible (false);
        open.isOn = [] { return true; };
        open.onClick = [this] { URL (link).launchInDefaultBrowser(); close(); };
        send.isOn = [] { return true; };
        send.onClick = [this] { submit(); };
        cancel.onClick = [this] { close(); };
    }
    ~BugReportCard() override { stopThread (8000); }

    std::function<void()> onClose;
    static File nameFile() { return logFile().getSiblingFile ("discord-name.txt"); }
    /* after a crash: the card opens by itself with the crash already in it */
    void prefill (const String& t, const String& b) { title.setText (t, false); body.setText (b, false); }
    /* shot mode: the card as it looks right after a report went through */
    void showSent() { name.setText ("synthfan", false); link = "https://discord.com/channels/0/0"; status = "Sent. Thanks! You'll get a ping on Discord when I answer.";
                      statusColour = theme::GLOW; send.setVisible (false); cancel.text = "CLOSE"; open.setVisible (true); repaint(); }

    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (Colour (0xd8000000));
        auto c = card().toFloat();
        g.setColour (COAT);
        g.fillPath (chamfer (c, 14));
        dawnLine (g, c.withHeight (2).withTrimmedRight (14));
        g.setColour (LINE_HI);
        g.strokePath (chamfer (c.reduced (0.5f), 14), PathStrokeType (1.0f));
        auto head = c.reduced (24, 18).removeFromTop (34);
        g.setColour (REC);
        g.setFont (mono (22.0f));
        g.drawText ("BUG REPORT", head, Justification::centredLeft);
        print (g, "goes straight to the D4WN thread list in the SWTD Discord", head, Justification::centredRight, 12.0f, DIM);
        print (g, status, Rectangle<float> (c.getX() + 24, send.getY() - 2.0f, c.getWidth() * 0.45f, 40), Justification::centredLeft, 12.5f, statusColour, 2);
    }

    void resized() override
    {
        auto c = card().reduced (24, 18);
        c.removeFromTop (44);
        title.setBounds (c.removeFromTop (36));
        c.removeFromTop (8);
        auto bottom = c.removeFromBottom (40);
        cancel.setBounds (bottom.removeFromRight (100));
        bottom.removeFromRight (8);
        send.setBounds (bottom.removeFromRight (120));
        open.setBounds (send.getBounds().withLeft (send.getX() - 90));
        c.removeFromBottom (10);
        name.setBounds (c.removeFromBottom (34));
        c.removeFromBottom (8);
        body.setBounds (c);
    }

    void mouseDown (const MouseEvent& e) override { if (! card().contains (e.getPosition())) close(); }

private:
    TextEditor title, body, name;
    CapButton send { "SEND", 601 }, cancel { "CANCEL", 602 }, open { "OPEN MY REPORT", 603 };
    String link;   /* the Discord thread of the report, sent back by the relay */
    String status = "Version, system and the last log lines are added automatically.", json;
    Colour statusColour = theme::DIM;

    Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (jmin (680, getWidth() - 40), jmin (470, getHeight() - 40)); }

    void close() { if (onClose) MessageManager::callAsync ([cb = onClose] { cb(); }); }

    static String logTail()
    {
        /* a crash in the last three days comes first: after a crash the report is sent from the next start, whose
           log only shows that start (the crash's stack is what tells where it happened) */
        String out;
        const auto crash = logFile().getSiblingFile ("crash.txt");
        if (crash.existsAsFile() && Time::getCurrentTime() - crash.getLastModificationTime() < RelativeTime::days (3))
        {
            StringArray c;
            c.addLines (String (crashtext::shorter (crash.loadFileAsString().toStdString())));   /* (short: the report holds about 1200 letters) */
            c.removeRange (40, c.size());
            out << "LAST CRASH (" << crash.getLastModificationTime().toString (true, true) << ")\n" << c.joinIntoString ("\n") << "\n\n";
        }
        StringArray lines;
        lines.addLines (logFile().loadFileAsString());
        lines.removeRange (0, jmax (0, lines.size() - (out.isEmpty() ? 25 : 12)));
        return out + lines.joinIntoString ("\n");
    }

    void submit()
    {
        if (isThreadRunning()) return;
        if (title.isEmpty() || body.isEmpty()) { status = "Please give it a title and a few words."; statusColour = theme::WARN; repaint(); return; }
        DynamicObject::Ptr o = new DynamicObject();
        o->setProperty ("title", title.getText().trim());
        o->setProperty ("body", body.getText().trim());
        o->setProperty ("name", name.getText().trim());
        if (name.getText().trim().isNotEmpty()) nameFile().replaceWithText (name.getText().trim());
        o->setProperty ("version", String (DAW_VERSION));
        o->setProperty ("os", SystemStats::getOperatingSystemName() + ", " + SystemStats::getCpuModel());
        o->setProperty ("log", logTail());
        json = JSON::toString (var (o.get()));
        if (robotOn()) { close(); return; }
        if (String (DAW_BUG_RELAY).isEmpty() || ! webThere()) { fallback(); return; }
        status = "Sending ...";
        statusColour = theme::GLOW;
        repaint();
        startThread();
    }

    void run() override
    {
        int code = 0;
        auto stream = URL (DAW_BUG_RELAY).withPOSTData (json)
                        .createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inPostData)
                                                .withExtraHeaders ("Content-Type: application/json")
                                                .withConnectionTimeoutMs (10000)
                                                .withStatusCode (&code));
        const bool ok = stream != nullptr && code == 200;
        const String answer = ok ? stream->readEntireStreamAsString().trim() : String();
        MessageManager::callAsync ([safe = Component::SafePointer<BugReportCard> (this), ok, answer] {
            if (safe == nullptr) return;
            if (! ok) { safe->fallback(); return; }
            const bool pinged = safe->name.getText().trim().isNotEmpty();
            safe->statusColour = theme::GLOW;
            if (answer.startsWith ("https://discord.com/"))
            {
                /* the way back: the report's own thread on Discord, where the answers come */
                safe->link = answer;
                safe->status = pinged ? "Sent. Thanks! You'll get a ping on Discord when I answer."
                                      : "Sent. Thanks! Answers come in your report's thread on Discord.";
                safe->send.setVisible (false); safe->cancel.text = "CLOSE";
                safe->open.setVisible (true);
                safe->repaint();
                return;
            }
            safe->status = "Sent. Thanks! You'll find it in Discord under bug reports.";
            safe->repaint();
            Timer::callAfterDelay (1800, [safe] { if (safe != nullptr) safe->close(); });
        });
    }

    void fallback()
    {
        SystemClipboard::copyTextToClipboard ("D4WN · " + title.getText() + "\n\n" + body.getText() + "\n\n(D4WN " + DAW_VERSION + ", " + SystemStats::getOperatingSystemName() + ")");
        URL ("https://discord.gg/QEp8KqBcdG").launchInDefaultBrowser();
        status = "Couldn't send it from here. It's copied: paste it into bug reports on Discord (just opened).";
        statusColour = theme::WARN;
        repaint();
    }
};

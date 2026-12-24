/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND LINK's end of the link: a small WebSocket server on this computer only (127.0.0.1), on the first free port of
 * 47861-47868 (one per instance - the app finds them all). The H4ND app in the browser connects and sends the hands,
 * 60 times a second; every message goes to onText (on the connection's thread). Back it gets a hello and, twice a
 * second, the plugin's status (which track, what it plays), so its LINK list can show them.
 *
 * Only H4ND's own page and pages on this computer may connect (LinkProtocol.h's originAllowed): no other website can
 * play your synths. Off with the plugin: the threads end and the port is free again. */
#pragma once
#include "LinkProtocol.h"
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace h4nd
{
class LinkServer : private juce::Thread
{
public:
    LinkServer();
    ~LinkServer() override;

    void start();               /* (message thread) */
    void stop();
    int port() const { return port_.load(); }     /* 0: none free (yet) */
    int slot() const { const int p = port_.load(); return p ? p - link::kFirstPort + 1 : 0; }
    int clients() const { return clients_.load(); }

    std::function<void(const char *data, size_t n)> onText;   /* (a connection's thread) */
    std::function<std::string(bool hello)> status;            /* the JSON to send (any thread: keep it thread safe) */

private:
    struct Client;
    void run() override;
    void reap();
    juce::StreamingSocket listener;
    std::atomic<int> port_{0}, clients_{0};
    juce::CriticalSection lock;
    std::vector<std::unique_ptr<Client>> conns;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LinkServer)
};
} // namespace h4nd

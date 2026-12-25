/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "LinkServer.h"

namespace h4nd
{
/* one browser tab: its own thread - the handshake, then its frames in, the status out */
struct LinkServer::Client : juce::Thread
{
    LinkServer &owner;
    std::unique_ptr<juce::StreamingSocket> sock;
    std::atomic<bool> done{false};

    Client(LinkServer &o, juce::StreamingSocket *s) : juce::Thread("H4ND LINK client"), owner(o), sock(s) {}
    ~Client() override
    {
        stopThread(3000);   /* (its own thread closes the socket, never this one: see LinkServer::stop) */
    }

    bool sendAll(const std::string &s)
    {
        size_t at = 0;
        while (at < s.size() && !threadShouldExit()) {
            if (sock->waitUntilReady(false, 200) != 1)
                return false;
            const int n = sock->write(s.data() + at, (int)juce::jmin<size_t>(s.size() - at, 65536));
            if (n <= 0)
                return false;
            at += (size_t)n;
        }
        return at == s.size();
    }

    void run() override
    {
        run2();
        sock->close();
        done = true;
    }

    void run2()
    {
        /* the HTTP upgrade request: up to 8 KB, within 3 seconds */
        std::string head;
        const auto until = juce::Time::getMillisecondCounter() + 3000;
        char buf[4096];
        while (head.find("\r\n\r\n") == std::string::npos) {
            if (threadShouldExit() || juce::Time::getMillisecondCounter() > until || head.size() > 8192)
                return;
            const int r = sock->waitUntilReady(true, 100);
            if (r < 0)
                return;
            if (r == 0)
                continue;
            const int n = sock->read(buf, (int)sizeof buf, false);
            if (n <= 0)
                return;
            head.append(buf, (size_t)n);
        }
        const size_t end = head.find("\r\n\r\n") + 4;
        const std::string rest = head.substr(end);
        auto hs = link::parseHandshake(head.substr(0, end));
        if (!hs.ok || !link::originAllowed(hs.origin)) {
            sendAll(link::forbiddenResponse());
            return;
        }
        if (!sendAll(link::handshakeResponse(hs.key)))
            return;
        owner.clients_++;
        struct Count {
            std::atomic<int> &c;
            ~Count() { c--; }
        } count{owner.clients_};

        if (owner.status && !sendAll(link::encodeText(owner.status(true))))
            return;
        link::FrameReader rd;
        if (!rest.empty())
            rd.feed(rest.data(), rest.size());
        auto nextStatus = juce::Time::getMillisecondCounter() + 500;
        link::WsMessage m;
        for (;;) {
            while (rd.next(m)) {
                if (m.opcode == 1) {
                    if (owner.onText)
                        owner.onText(m.payload.data(), m.payload.size());
                } else if (m.opcode == 8) {
                    sendAll(link::encodeFrame(8, ""));
                    return;
                } else if (m.opcode == 9)
                    sendAll(link::encodeFrame(10, m.payload));
            }
            if (rd.tooBig || threadShouldExit())
                return;
            const auto now = juce::Time::getMillisecondCounter();
            if (now >= nextStatus) {
                nextStatus = now + 500;
                if (owner.status && !sendAll(link::encodeText(owner.status(false))))
                    return;
            }
            const int r = sock->waitUntilReady(true, 50);
            if (r < 0)
                return;
            if (r == 0)
                continue;
            const int n = sock->read(buf, (int)sizeof buf, false);
            if (n <= 0)
                return;
            rd.feed(buf, (size_t)n);
        }
    }
};

LinkServer::LinkServer() : juce::Thread("H4ND LINK server") {}

LinkServer::~LinkServer() { stop(); }

void LinkServer::start()
{
    if (!isThreadRunning())
        startThread();
}

void LinkServer::stop()
{
    /* the thread closes the listener itself (it wakes up at least every 100 ms): closing it from here while the thread was
       in the middle of it reached into freed memory - a crash when the plugin or the song was closed */
    stopThread(4000);
    listener.close();
    const juce::ScopedLock sl(lock);
    conns.clear();
    port_ = 0;
}

void LinkServer::reap()
{
    const juce::ScopedLock sl(lock);
    conns.erase(std::remove_if(conns.begin(), conns.end(), [](const std::unique_ptr<Client> &c) { return c->done.load(); }), conns.end());
}

void LinkServer::run()
{
    while (!threadShouldExit()) {
        /* a port: the first free one of the eight (another instance, or another program, may hold the others) */
        if (port_.load() == 0) {
            for (int p = link::kFirstPort; p < link::kFirstPort + link::kPorts && port_.load() == 0; ++p)
                if (listener.createListener(p, "127.0.0.1"))
                    port_ = p;
            if (port_.load() == 0) {
                wait(2000);
                continue;
            }
        }
        if (listener.waitUntilReady(true, 100) != 1) {
            reap();
            continue;
        }
        std::unique_ptr<juce::StreamingSocket> s(listener.waitForNextConnection());
        if (threadShouldExit())
            break;
        if (!s)
            continue;
        reap();
        const juce::ScopedLock sl(lock);
        if (conns.size() >= 4)   /* (more than four tabs: the oldest goes) */
            conns.erase(conns.begin());
        conns.push_back(std::make_unique<Client>(*this, s.release()));
        conns.back()->startThread();
    }
    listener.close();
}
} // namespace h4nd

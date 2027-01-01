/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PHONE LINK, the line: one port on the local network. A browser gets the page from it, and the page then holds one WebSocket: what
 * the hand does comes in, what the song does goes out. Nothing in here knows D4WN (tests/phone_test.cpp uses it alone).
 *
 * Off until it is switched on. The page itself holds no secret; the WebSocket opens only with the key that is in the QR code, and only
 * for the page that came from here (no other website in the phone's browser). Every connection has its own thread: a browser opens spare
 * ones that say nothing for a while, and none may hold up another. */
#pragma once
#include <juce_core/juce_core.h>
#include "../third_party/h4nd/src/LinkProtocol.h"
#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>
#if ! defined (_WIN32)
 #include <csignal>
#endif

namespace phone
{
namespace link = h4nd::link;

class Server : private juce::Thread
{
public:
    struct Page { std::string type, body; };
    std::function<bool (const std::string& path, Page&)> page;        /* (a connection's thread) */
    std::function<void (int who, const char* text, size_t)> onText;   /* (a connection's thread) */
    std::function<void (int who)> onGone;                             /* (a connection's thread): the phone is away, whatever it held must go */

    Server() : juce::Thread ("D4WN phone link") {}
    ~Server() override { stop(); }

    static constexpr int mostPhones = 8, mostConnections = 40, silence = 7000;      /* ms without a word: the phone is gone */

    bool start (int firstPort, int count, const juce::String& secret, const juce::String& host = {})
    {
        stop();
        key = secret.toStdString();
       #if ! defined (_WIN32)
        std::signal (SIGPIPE, SIG_IGN);      /* a phone that goes while it is written to: an error, not the end of D4WN (Linux) */
       #endif
        for (int p = firstPort; p < firstPort + count; ++p)
            if (listener.createListener (p, host)) { bound = p; startThread(); return true; }
        return false;
    }
    void stop()
    {
        stopThread (4000);          /* (it looks up every 100 ms; the listener is closed by its own thread) */
        listener.close();
        std::vector<std::unique_ptr<Client>> all;
        { const juce::ScopedLock l (lock); all.swap (conns); bad.clear(); }
        for (auto& c : all) c->signalThreadShouldExit();
        all.clear();
        bound = 0;
    }
    int port() const { return bound.load(); }
    bool isRunning() const { return bound.load() != 0; }
    int phones() const { return phones_.load(); }

    /* the song as it is (sent when it changed), and the moment (the newest one only) */
    void setSong (const std::string& j) { const juce::ScopedLock l (textLock); song = std::make_shared<const std::string> (link::encodeText (j)); ++songNo; }
    void setNow (const std::string& j)  { const juce::ScopedLock l (textLock); now  = std::make_shared<const std::string> (link::encodeText (j)); ++nowNo; }
    void tell (const std::string& j)    { const juce::ScopedLock l (textLock); word = std::make_shared<const std::string> (link::encodeText (j)); ++wordNo; }      /* an answer, to every phone */

    static juce::String makeKey()
    {
        std::random_device rd;       /* from the system, not from a clock that can be guessed */
        static const char set[] = "abcdefghjkmnpqrstuvwxyz23456789";
        std::uniform_int_distribution<int> d (0, (int) sizeof set - 2);
        juce::String k; for (int i = 0; i < 10; ++i) k << juce::String::charToString ((juce::juce_wchar) set[d (rd)]);
        return k;
    }

private:
    static juce::uint32 ms() { return juce::Time::getMillisecondCounter(); }
    static bool same (const std::string& a, const std::string& b)
    {
        unsigned char x = (unsigned char) (a.size() != b.size());
        for (size_t i = 0; i < a.size(); ++i) x = (unsigned char) (x | (a[i] ^ b[b.empty() ? 0 : i % b.size()]));
        return x == 0 && ! b.empty();
    }

    struct Client : juce::Thread
    {
        Server& o; std::unique_ptr<juce::StreamingSocket> sock; std::atomic<bool> done { false }; const int who;
        Client (Server& s, juce::StreamingSocket* c, int n) : juce::Thread ("D4WN phone"), o (s), sock (c), who (n) {}
        ~Client() override { stopThread (4000); }
        void run() override { talk(); sock->close(); done = true; }

        bool send (const std::string& s)
        {
            size_t at = 0; const auto until = ms() + 4000;
            while (at < s.size())
            {
                if (threadShouldExit() || ms() > until) return false;
                const int r = sock->waitUntilReady (false, 100);
                if (r < 0) return false;
                if (r == 0) continue;
                const int n = sock->write (s.data() + at, (int) std::min<size_t> (s.size() - at, 16384));
                if (n <= 0) return false;
                at += (size_t) n;
            }
            return true;
        }
        void answer (int code, const std::string& type, const std::string& body)
        {
            std::string h = "HTTP/1.1 " + std::to_string (code) + (code == 200 ? " OK" : code == 403 ? " Forbidden" : code == 429 ? " Too Many Requests" : " Not Found")
                + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string (body.size()) + "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n";
            send (h + body);
        }
        static std::string header (const std::string& head, const std::string& name)
        {
            const auto low = link::lower (head); const auto at = low.find ("\r\n" + name + ":");
            if (at == std::string::npos) return {};
            const auto from = at + name.size() + 3, to = head.find ("\r\n", from);
            return link::trim (head.substr (from, to == std::string::npos ? std::string::npos : to - from));
        }

        void talk()
        {
            std::string head; char buf[4096]; const auto until = ms() + 5000;
            while (head.find ("\r\n\r\n") == std::string::npos)
            {
                if (threadShouldExit() || ms() > until || head.size() > 8192) return;
                const int r = sock->waitUntilReady (true, 100);
                if (r < 0) return;
                if (r == 0) continue;
                const int n = sock->read (buf, (int) sizeof buf, false);
                if (n <= 0) return;
                head.append (buf, (size_t) n);
            }
            const auto end = head.find ("\r\n\r\n") + 4;
            const std::string rest = head.substr (end); head.resize (end);
            if (head.rfind ("GET ", 0) != 0) { answer (404, "text/plain", "Not found"); return; }
            const auto hs = link::parseHandshake (head);
            const auto q = hs.path.find ('?');
            const std::string path = hs.path.substr (0, q), args = q == std::string::npos ? std::string() : hs.path.substr (q + 1);
            if (path == "/key")      /* the page asks whether its code is an old one (counted like any other try) */
            {
                const auto from = sock->getHostName().toStdString(); const bool good = o.mayTry (from) && args.rfind ("k=", 0) == 0 && same (args.substr (2), o.key);
                if (! good) o.wrong (from);
                answer (good ? 200 : 403, "text/plain", good ? "yes" : "no"); return;
            }
            if (path != "/ws")
            {
                Page p;
                if (o.page && o.page (path, p)) answer (200, p.type, p.body); else answer (404, "text/plain", "Not found");
                return;
            }
            const auto from = sock->getHostName().toStdString();
            if (! o.mayTry (from)) { answer (429, "text/plain", "Slow down"); return; }
            const bool ours = ! hs.origin.empty() && hs.origin == "http://" + header (head, "host");
            if (! hs.ok || ! ours || args.rfind ("k=", 0) != 0 || ! same (args.substr (2), o.key)) { o.wrong (from); answer (403, "text/plain", "Wrong key"); return; }
            if (o.phones_.load() >= mostPhones) { answer (429, "text/plain", "Too many phones"); return; }
            if (! send (link::handshakeResponse (hs.key))) return;
            struct Count { Client& c; explicit Count (Client& x) : c (x) { c.o.phones_++; } ~Count() { c.o.phones_--; if (c.o.onGone) c.o.onGone (c.who); } } count (*this);

            link::FrameReader rd; if (! rest.empty()) rd.feed (rest.data(), rest.size());
            link::WsMessage m; auto heard = ms(); int songSeen = 0, nowSeen = 0, wordSeen = o.wordNo.load();
            for (;;)
            {
                while (rd.next (m))
                {
                    heard = ms();
                    if (m.opcode == 1) { if (o.onText) o.onText (who, m.payload.data(), m.payload.size()); }
                    else if (m.opcode == 8) { send (link::encodeFrame (8, "")); return; }
                    else if (m.opcode == 9) send (link::encodeFrame (10, m.payload));
                }
                if (rd.tooBig || threadShouldExit() || ms() - heard > (juce::uint32) silence) return;
                std::shared_ptr<const std::string> a, b, w;
                {
                    const juce::ScopedLock l (o.textLock);
                    if (songSeen != o.songNo.load()) { a = o.song; songSeen = o.songNo.load(); }
                    if (wordSeen != o.wordNo.load()) { w = o.word; wordSeen = o.wordNo.load(); }
                    if (nowSeen != o.nowNo.load()) { b = o.now; nowSeen = o.nowNo.load(); }
                }
                if (a && ! send (*a)) return;
                if (w && ! send (*w)) return;
                if (b && sock->waitUntilReady (false, 0) == 1 && ! send (*b)) return;      /* a slow line: this moment is left out, the next one comes */
                const int r = sock->waitUntilReady (true, 6);
                if (r < 0) return;
                if (r == 0) continue;
                const int n = sock->read (buf, (int) sizeof buf, false);
                if (n <= 0) return;
                rd.feed (buf, (size_t) n);
            }
        }
    };

    /* wrong keys: twenty a minute from one address, then it has to wait */
    struct Bad { juce::uint32 since = 0; int tries = 0; };
    bool mayTry (const std::string& from) { const juce::ScopedLock l (lock); auto& b = bad[from]; if (ms() - b.since > 60000) b = { ms(), 0 }; return b.tries < 20; }
    void wrong (const std::string& from) { const juce::ScopedLock l (lock); if (bad.size() > 200) bad.clear(); auto& b = bad[from]; if (b.since == 0) b.since = ms(); ++b.tries; }
    void reap()
    {
        std::vector<std::unique_ptr<Client>> over;
        const juce::ScopedLock l (lock);
        for (auto& c : conns) if (c->done.load()) over.push_back (std::move (c));
        conns.erase (std::remove (conns.begin(), conns.end(), nullptr), conns.end());
    }
    void run() override
    {
        int n = 0;
        while (! threadShouldExit())
        {
            if (listener.waitUntilReady (true, 100) != 1) { reap(); continue; }
            std::unique_ptr<juce::StreamingSocket> s (listener.waitForNextConnection());
            if (threadShouldExit()) break;
            if (s == nullptr) { wait (20); continue; }
            reap();
            const juce::ScopedLock l (lock);
            if ((int) conns.size() >= mostConnections) { s->close(); continue; }
            conns.push_back (std::make_unique<Client> (*this, s.release(), ++n));
            conns.back()->startThread();
        }
        listener.close();
    }

    juce::StreamingSocket listener; std::atomic<int> bound { 0 }, phones_ { 0 }; std::string key;
    juce::CriticalSection lock, textLock; std::vector<std::unique_ptr<Client>> conns; std::map<std::string, Bad> bad;
    std::shared_ptr<const std::string> song, now, word; std::atomic<int> songNo { 0 }, nowNo { 0 }, wordNo { 0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Server)
};
} // namespace phone

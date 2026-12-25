/* The line to H4ND, 3Y3 and T1LT (third_party/h4nd) opened and closed 60 times, with and without a page on it: closing it once reached into memory its own
   thread was still using (found by D4WN's robot). Build it with -fsanitize=address or thread to be sure. */
#include "LinkServer.h"
#include <cstdio>
int main()
{
    juce::Random r(7);
    int linked = 0;
    for (int i = 0; i < 60; ++i) {
        h4nd::LinkServer s;
        s.status = [](bool) { return std::string("{}"); };
        s.start();
        juce::StreamingSocket page;
        if (i % 2 == 0) {
            for (int k = 0; k < 100 && s.port() == 0; ++k) juce::Thread::sleep(1);
            if (s.port() != 0 && page.connect("127.0.0.1", s.port(), 500)) {
                ++linked;
                const char *hs = "GET / HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\nOrigin: http://localhost:8000\r\n\r\n";
                page.write(hs, (int)strlen(hs));
            }
        }
        juce::Thread::sleep(r.nextInt(6));
        const auto t = juce::Time::getMillisecondCounter();
        s.stop();
        if (juce::Time::getMillisecondCounter() - t > 1500) { std::printf("link_stop: closing took too long\n"); return 1; }
    }
    std::printf("link_stop: ok, 60 times closed, %d with a page\n", linked);
    return linked > 24 ? 0 : 1;
}

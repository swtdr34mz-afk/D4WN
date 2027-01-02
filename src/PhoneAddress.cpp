/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PHONE LINK: which of this computer's addresses leads out. Virtual networks (VirtualBox, VPN, Hyper-V) look like the real one, a
 * phone never reaches them. Asking the system which one it would take costs nothing: no byte is sent. */
#if defined (_WIN32)
 #include <winsock2.h>
 #include <ws2tcpip.h>
 using sock_t = SOCKET; static const sock_t none = INVALID_SOCKET; static void shut (sock_t s) { closesocket (s); }
#else
 #include <arpa/inet.h>
 #include <netinet/in.h>
 #include <sys/socket.h>
 #include <unistd.h>
 using sock_t = int; static const sock_t none = -1; static void shut (sock_t s) { close (s); }
#endif
#include <cstring>
#include <string>

namespace phone
{
std::string routedAddress()
{
   #if defined (_WIN32)
    WSADATA w; if (WSAStartup (MAKEWORD (2, 2), &w) != 0) return {};
    struct Done { ~Done() { WSACleanup(); } } done;
   #endif
    const sock_t s = socket (AF_INET, SOCK_DGRAM, 0);
    if (s == none) return {};
    sockaddr_in to; std::memset (&to, 0, sizeof to);
    to.sin_family = AF_INET; to.sin_port = htons (53); inet_pton (AF_INET, "8.8.8.8", &to.sin_addr);
    std::string out;
    sockaddr_in me; std::memset (&me, 0, sizeof me); socklen_t n = sizeof me;
    char text[64] = {};
    if (connect (s, (const sockaddr*) &to, sizeof to) == 0 && getsockname (s, (sockaddr*) &me, &n) == 0 && inet_ntop (AF_INET, &me.sin_addr, text, sizeof text) != nullptr) out = text;
    shut (s);
    return out;
}
}

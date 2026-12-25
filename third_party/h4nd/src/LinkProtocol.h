/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* The bits of the link between the H4ND app (the browser) and H4ND LINK (the plugin) that need no JUCE, so the tests
 * can check them alone: SHA-1 and base64 for the WebSocket handshake (RFC 6455), reading the browser's frames (masked,
 * in pieces as they come), writing ours, which pages may connect, and the hands' JSON.
 *
 * Who may connect: the socket listens on this computer only (127.0.0.1). Of web pages only H4ND's own
 * (swtdr34mz-afk.github.io) and pages on this computer (localhost, a file) - so no other site open in the browser can
 * play your synths. */
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../core/Mapper.h"

namespace h4nd::link
{
constexpr int kFirstPort = 47861, kPorts = 8;

/* ---------------------------------------------------------------- SHA-1 + base64 */
inline std::string sha1Base64(const std::string &in)
{
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    std::string m = in;
    const uint64_t bits = (uint64_t)in.size() * 8;
    m += (char)0x80;
    while (m.size() % 64 != 56)
        m += (char)0;
    for (int i = 7; i >= 0; --i)
        m += (char)((bits >> (i * 8)) & 0xff);
    auto rol = [](uint32_t v, int s) { return (v << s) | (v >> (32 - s)); };
    for (size_t c = 0; c < m.size(); c += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t)(uint8_t)m[c + (size_t)i * 4] << 24 | (uint32_t)(uint8_t)m[c + (size_t)i * 4 + 1] << 16 |
                   (uint32_t)(uint8_t)m[c + (size_t)i * 4 + 2] << 8 | (uint32_t)(uint8_t)m[c + (size_t)i * 4 + 3];
        for (int i = 16; i < 80; ++i)
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], cc = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20)
                f = (b & cc) | (~b & d), k = 0x5A827999;
            else if (i < 40)
                f = b ^ cc ^ d, k = 0x6ED9EBA1;
            else if (i < 60)
                f = (b & cc) | (b & d) | (cc & d), k = 0x8F1BBCDC;
            else
                f = b ^ cc ^ d, k = 0xCA62C1D6;
            const uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d, d = cc, cc = rol(b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += cc, h[3] += d, h[4] += e;
    }
    unsigned char dig[20];
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 4; ++j)
            dig[i * 4 + j] = (unsigned char)(h[i] >> (24 - j * 8));
    static const char *B = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (int i = 0; i < 20; i += 3) {
        const uint32_t v = (uint32_t)dig[i] << 16 | (i + 1 < 20 ? (uint32_t)dig[i + 1] << 8 : 0) | (i + 2 < 20 ? dig[i + 2] : 0);
        out += B[(v >> 18) & 63];
        out += B[(v >> 12) & 63];
        out += i + 1 < 20 ? B[(v >> 6) & 63] : '=';
        out += i + 2 < 20 ? B[v & 63] : '=';
    }
    return out;
}

/* ---------------------------------------------------------------- the handshake */
struct Handshake {
    bool ok = false;
    std::string key, origin, path;
};

inline std::string lower(std::string s)
{
    for (auto &c : s)
        c = (char)std::tolower((unsigned char)c);
    return s;
}
inline std::string trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

inline Handshake parseHandshake(const std::string &head)
{
    Handshake h;
    size_t eol = head.find("\r\n");
    if (eol == std::string::npos)
        return h;
    const std::string first = head.substr(0, eol);
    if (first.rfind("GET ", 0) != 0)
        return h;
    const size_t sp = first.find(' ', 4);
    h.path = first.substr(4, sp == std::string::npos ? std::string::npos : sp - 4);
    bool upgrade = false;
    size_t pos = eol + 2;
    while (pos < head.size()) {
        size_t e = head.find("\r\n", pos);
        if (e == std::string::npos || e == pos)
            break;
        const std::string line = head.substr(pos, e - pos);
        pos = e + 2;
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string name = lower(trim(line.substr(0, colon))), value = trim(line.substr(colon + 1));
        if (name == "sec-websocket-key")
            h.key = value;
        else if (name == "origin")
            h.origin = value;
        else if (name == "upgrade" && lower(value).find("websocket") != std::string::npos)
            upgrade = true;
    }
    h.ok = upgrade && !h.key.empty();
    return h;
}

inline bool originAllowed(const std::string &o)
{
    if (o.empty() || o == "null")
        return true;   /* (no page: a tool on this computer; a page opened from a file) */
    if (o == "https://swtdr34mz-afk.github.io")
        return true;
    for (const char *host : {"localhost", "127.0.0.1", "[::1]"})
        for (const char *scheme : {"http://", "https://"}) {
            const std::string base = std::string(scheme) + host;
            if (o == base || (o.rfind(base + ":", 0) == 0 && o.find_first_not_of("0123456789", base.size() + 1) == std::string::npos))
                return true;
        }
    return false;
}

inline std::string handshakeResponse(const std::string &key)
{
    return "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
           sha1Base64(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11") + "\r\n\r\n";
}
inline std::string forbiddenResponse() { return "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; }

/* ---------------------------------------------------------------- frames */
struct WsMessage {
    int opcode = 0;   /* 1 text, 2 binary, 8 close, 9 ping, 10 pong */
    std::string payload;
};

/* the browser's frames, as the bytes come in (pieces of frames, several frames at once) */
class FrameReader
{
public:
    static constexpr size_t kMax = 1 << 20;   /* a message larger than this: the connection is closed */
    bool tooBig = false;
    void feed(const char *d, size_t n)
    {
        buf.append(d, n);
        if (buf.size() > kMax * 2)
            tooBig = true;
    }
    bool next(WsMessage &m)
    {
        for (;;) {
            if (buf.size() < 2)
                return false;
            const unsigned char b0 = (unsigned char)buf[0], b1 = (unsigned char)buf[1];
            const bool fin = b0 & 0x80;
            const int op = b0 & 0x0f;
            const bool masked = b1 & 0x80;
            uint64_t len = b1 & 0x7f;
            size_t at = 2;
            if (len == 126) {
                if (buf.size() < 4)
                    return false;
                len = (uint64_t)(unsigned char)buf[2] << 8 | (unsigned char)buf[3];
                at = 4;
            } else if (len == 127) {
                if (buf.size() < 10)
                    return false;
                len = 0;
                for (int i = 0; i < 8; ++i)
                    len = len << 8 | (unsigned char)buf[2 + (size_t)i];
                at = 10;
            }
            if (len > kMax) {
                tooBig = true;
                return false;
            }
            const size_t need = at + (masked ? 4 : 0) + (size_t)len;
            if (buf.size() < need)
                return false;
            unsigned char mask[4] = {0, 0, 0, 0};
            if (masked)
                for (int i = 0; i < 4; ++i)
                    mask[i] = (unsigned char)buf[at + (size_t)i];
            const size_t p0 = at + (masked ? 4 : 0);
            std::string data = buf.substr(p0, (size_t)len);
            if (masked)
                for (size_t i = 0; i < data.size(); ++i)
                    data[i] = (char)(data[i] ^ mask[i % 4]);
            buf.erase(0, need);
            if (op == 0) {   /* a continuation */
                partial += data;
                if (fin) {
                    m.opcode = partialOp;
                    m.payload.swap(partial);
                    partial.clear();
                    return true;
                }
                continue;
            }
            if (!fin && op < 8) {
                partialOp = op;
                partial = data;
                continue;
            }
            m.opcode = op;
            m.payload.swap(data);
            return true;
        }
    }

private:
    std::string buf, partial;
    int partialOp = 1;
};

inline std::string encodeFrame(int opcode, const std::string &payload)
{
    std::string f;
    f += (char)(0x80 | (opcode & 0x0f));
    const uint64_t n = payload.size();
    if (n < 126)
        f += (char)n;
    else if (n < 65536) {
        f += (char)126;
        f += (char)(n >> 8);
        f += (char)(n & 255);
    } else {
        f += (char)127;
        for (int i = 7; i >= 0; --i)
            f += (char)((n >> (i * 8)) & 255);
    }
    return f + payload;
}
inline std::string encodeText(const std::string &s) { return encodeFrame(1, s); }

/* ---------------------------------------------------------------- the hands' JSON
 * {"type":"frame","t":123,"aspect":1.78,"hands":[{"side":"L","x":..,"y":..,"dist":..,"fist":..,"fingers":3,
 *  "lm":[x0,y0,x1,y1,...]}, ...]}   - a small parser for just this, which skips whatever else there is */
struct Parsed {
    Frame frame;
    float aspect = 16.0f / 9.0f;
    std::array<std::array<float, 42>, 2> lm{};
    std::array<int, 2> lmCount{};   /* points (pairs) */
};

class Json
{
public:
    Json(const char *d, size_t n) : p(d), e(d + n) {}
    const char *p, *e;
    bool bad = false;
    void ws()
    {
        while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t'))
            ++p;
    }
    bool eat(char c)
    {
        ws();
        if (p < e && *p == c) {
            ++p;
            return true;
        }
        return false;
    }
    bool str(std::string &out)
    {
        ws();
        if (p >= e || *p != '"')
            return bad = true, false;
        ++p;
        out.clear();
        while (p < e && *p != '"') {
            if (*p == '\\' && p + 1 < e)
                ++p;
            out += *p++;
            if (out.size() > 64)
                return bad = true, false;
        }
        if (p >= e)
            return bad = true, false;
        ++p;
        return true;
    }
    bool num(double &v)
    {
        ws();
        char tmp[48];
        size_t k = 0;
        while (p < e && k < sizeof tmp - 1 && (std::isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E'))
            tmp[k++] = *p++;
        tmp[k] = 0;
        if (k == 0)
            return bad = true, false;
        v = std::strtod(tmp, nullptr);
        if (!std::isfinite(v))
            v = v > 0 ? 1e9 : -1e9;
        return true;
    }
    /* any value, skipped */
    void skip(int depth = 0)
    {
        ws();
        if (p >= e || depth > 16) {
            bad = true;
            return;
        }
        if (*p == '"') {
            ++p;
            while (p < e && *p != '"') {
                if (*p == '\\')
                    ++p;
                ++p;
            }
            if (p < e)
                ++p;
        } else if (*p == '{' || *p == '[') {
            const char close = *p == '{' ? '}' : ']';
            const bool obj = *p == '{';
            ++p;
            if (eat(close))
                return;
            do {
                if (obj) {
                    std::string k;
                    if (!str(k) || !eat(':'))
                        return void(bad = true);
                }
                skip(depth + 1);
                if (bad)
                    return;
            } while (eat(','));
            if (!eat(close))
                bad = true;
        } else if (e - p >= 4 && std::strncmp(p, "true", 4) == 0)
            p += 4;
        else if (e - p >= 5 && std::strncmp(p, "false", 5) == 0)
            p += 5;
        else if (e - p >= 4 && std::strncmp(p, "null", 4) == 0)
            p += 4;
        else {
            double v;
            num(v);
        }
    }
};

inline bool parseFrame(const char *data, size_t n, Parsed &out)
{
    Json j(data, n);
    out = Parsed();
    if (!j.eat('{'))
        return false;
    bool isFrame = false;
    if (j.eat('}'))
        return false;
    do {
        std::string k;
        if (!j.str(k) || !j.eat(':'))
            return false;
        if (k == "type") {
            std::string v;
            if (!j.str(v))
                return false;
            isFrame = v == "frame";
        } else if (k == "aspect") {
            double v;
            if (!j.num(v))
                return false;
            out.aspect = (float)std::max(0.3, std::min(4.0, v));
        } else if (k == "hands") {
            if (!j.eat('['))
                return false;
            if (!j.eat(']')) {
                do {
                    const int hi = out.frame.n;
                    Hand tmp;
                    Hand &h = hi < 2 ? out.frame.hands[(size_t)hi] : tmp;
                    h.valid = true;
                    if (!j.eat('{'))
                        return false;
                    if (!j.eat('}')) {
                        do {
                            std::string hk;
                            if (!j.str(hk) || !j.eat(':'))
                                return false;
                            double v = 0;
                            if (hk == "side") {
                                std::string s;
                                if (!j.str(s))
                                    return false;
                                h.side = !s.empty() && (s[0] == 'L' || s[0] == 'l') ? 'L' : 'R';
                            } else if (hk == "x" || hk == "y" || hk == "dist" || hk == "fist") {
                                if (!j.num(v))
                                    return false;
                                v = clamp01(v);
                                (hk == "x" ? h.x : hk == "y" ? h.y : hk == "dist" ? h.dist : h.fist) = v;
                            } else if (hk == "fingers") {
                                if (!j.num(v))
                                    return false;
                                h.fingers = (int)std::max(0.0, std::min(5.0, std::floor(v + 0.5)));
                            } else if (hk == "lm") {
                                if (!j.eat('['))
                                    return false;
                                int c = 0;
                                if (!j.eat(']')) {
                                    do {
                                        if (!j.num(v))
                                            return false;
                                        if (hi < 2 && c < 42)
                                            out.lm[(size_t)hi][(size_t)c] = (float)std::max(-0.5, std::min(1.5, v));
                                        ++c;
                                    } while (j.eat(','));
                                    if (!j.eat(']'))
                                        return false;
                                }
                                if (hi < 2)
                                    out.lmCount[(size_t)hi] = std::min(c, 42) / 2;
                            } else {
                                j.skip();
                                if (j.bad)
                                    return false;
                            }
                        } while (j.eat(','));
                        if (!j.eat('}'))
                            return false;
                    }
                    if (hi < 2)
                        out.frame.n = hi + 1;
                } while (j.eat(','));
                if (!j.eat(']'))
                    return false;
            }
        } else {
            j.skip();
            if (j.bad)
                return false;
        }
    } while (j.eat(','));
    return isFrame && j.eat('}');
}
} // namespace h4nd::link

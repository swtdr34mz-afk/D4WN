/* Dawn's clips: the pack (res/dawn_clips.bin, made by tools/addclips.py) and the reader of its AV1 pictures.
   No JUCE in here, so tests/clips_test.cpp can check the real pack. */
#pragma once
#include <dav1d/dav1d.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace holo
{
    struct ClipPack
    {
        struct Picture { const uint8_t* data; int size; bool key; };
        struct Clip { int pool = 0; std::vector<Picture> frames; };
        int fps = 10, w = 0, h = 0; float x0 = 0, x1 = 1, y1 = 1;
        std::vector<Clip> clips;

        /* d has to stay where it is as long as the pack is used */
        bool open (const uint8_t* d, size_t size)
        {
            clips.clear();
            if (d == nullptr || size < 24 || std::memcmp (d, "HOL2", 4) != 0) return false;
            auto u16 = [d] (size_t at) { return (int) (d[at] | (d[at + 1] << 8)); };
            auto u32 = [d] (size_t at) { return (uint32_t) d[at] | ((uint32_t) d[at + 1] << 8) | ((uint32_t) d[at + 2] << 16) | ((uint32_t) d[at + 3] << 24); };
            auto f32 = [&] (size_t at) { const uint32_t v = u32 (at); float f; std::memcpy (&f, &v, 4); return f; };
            const int n = u16 (4); fps = u16 (6); w = u16 (8); h = u16 (10);
            x0 = f32 (12); x1 = f32 (16); y1 = f32 (20);
            size_t at = 24;
            std::vector<std::vector<uint32_t>> sizes;
            for (int i = 0; i < n; ++i)
            {
                if (at + 8 > size) { clips.clear(); return false; }
                Clip c; c.pool = u16 (at + 2); const size_t fr = u32 (at + 4); at += 8;
                if (fr > (size - at) / 4) { clips.clear(); return false; }
                std::vector<uint32_t> sz; for (size_t f = 0; f < fr; ++f, at += 4) sz.push_back (u32 (at));
                clips.push_back (c); sizes.push_back (sz);
            }
            for (size_t i = 0; i < clips.size(); ++i)
                for (auto z : sizes[i])
                {
                    const size_t len = z & 0x7fffffffu;
                    if (len == 0 || len > size - at) { clips.clear(); return false; }   /* cut off: no clips rather than broken ones */
                    clips[i].frames.push_back ({ d + at, (int) len, (z >> 31) != 0 });
                    at += len;
                }
            return true;
        }
    };

    /* One picture after the other is cheap; a jump starts at the key picture before it (one every second) */
    class ClipReader
    {
    public:
        ClipReader() = default;
        ~ClipReader() { if (ctx != nullptr) dav1d_close (&ctx); }
        ClipReader (const ClipReader&) = delete;
        ClipReader& operator= (const ClipReader&) = delete;

        /* rgb: w * h * 3 bytes. false: not readable, rgb is black then */
        bool read (const ClipPack& p, int clip, int frame, std::vector<uint8_t>& rgb)
        {
            rgb.assign ((size_t) (p.w * p.h * 3), 0);
            if (clip < 0 || clip >= (int) p.clips.size()) return false;
            const auto& f = p.clips[(size_t) clip].frames;
            if (frame < 0 || frame >= (int) f.size()) return false;
            if (ctx == nullptr)
            {
                Dav1dSettings s; dav1d_default_settings (&s);
                s.n_threads = 1; s.max_frame_delay = 1;   /* a picture in, a picture out */
                if (dav1d_open (&ctx, &s) != 0) { ctx = nullptr; return false; }
            }
            int key = frame; while (key > 0 && ! f[(size_t) key].key) --key;
            int from = key;
            if (clip == atClip && atFrame < frame && atFrame + 1 >= key) from = atFrame + 1;   /* just go on */
            else dav1d_flush (ctx);
            atClip = -1;
            for (int i = from; i <= frame; ++i)
            {
                Dav1dData d {};
                auto* to = dav1d_data_create (&d, (size_t) f[(size_t) i].size);
                if (to == nullptr) return false;
                std::memcpy (to, f[(size_t) i].data, (size_t) f[(size_t) i].size);
                if (dav1d_send_data (ctx, &d) != 0) { dav1d_data_unref (&d); return false; }
                Dav1dPicture pic {};
                if (dav1d_get_picture (ctx, &pic) != 0) return false;
                const bool fits = pic.p.w == p.w && pic.p.h == p.h && pic.p.bpc == 8 && pic.p.layout == DAV1D_PIXEL_LAYOUT_I420;
                if (i == frame && fits) toRgb (pic, rgb);
                dav1d_picture_unref (&pic);
                if (! fits) return false;
            }
            atClip = clip; atFrame = frame;
            return true;
        }

    private:
        Dav1dContext* ctx = nullptr;
        int atClip = -1, atFrame = -1;

        /* full range BT.601; the colour planes have half the size, so they are blended between their points */
        static void toRgb (const Dav1dPicture& pic, std::vector<uint8_t>& rgb)
        {
            const int w = pic.p.w, h = pic.p.h, cw = (w + 1) / 2, ch = (h + 1) / 2;
            std::vector<int> u ((size_t) cw), v ((size_t) cw);
            const auto clip8 = [] (int x) { return (uint8_t) std::clamp (x, 0, 255); };
            auto* o = rgb.data();
            for (int y = 0; y < h; ++y)
            {
                const int c0 = y / 2, c1 = std::clamp (c0 + ((y & 1) ? 1 : -1), 0, ch - 1);
                const auto row = [&] (int plane, int r) { return (const uint8_t*) pic.data[plane] + pic.stride[1] * r; };
                const auto *u0 = row (1, c0), *u1 = row (1, c1), *v0 = row (2, c0), *v1 = row (2, c1);
                for (int x = 0; x < cw; ++x) { u[(size_t) x] = 3 * u0[x] + u1[x] - 512; v[(size_t) x] = 3 * v0[x] + v1[x] - 512; }
                const auto* py = (const uint8_t*) pic.data[0] + pic.stride[0] * y;
                for (int x = 0; x < w; ++x, o += 3)
                {
                    const int a = x / 2, b = std::clamp (a + ((x & 1) ? 1 : -1), 0, cw - 1);
                    const int cu = 3 * u[(size_t) a] + u[(size_t) b], cv = 3 * v[(size_t) a] + v[(size_t) b];   /* times 16 */
                    const int l = (py[x] << 16) + 32768;
                    o[0] = clip8 ((l + 5743 * cv) >> 16);
                    o[1] = clip8 ((l - 1410 * cu - 2925 * cv) >> 16);
                    o[2] = clip8 ((l + 7258 * cu) >> 16);
                }
            }
        }
    };
}

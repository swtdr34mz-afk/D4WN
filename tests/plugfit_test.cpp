/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/PluginFit.h"
#include <cstdio>
static int bad = 0;
static void ok (bool c, const char* what) { if (! c) { ++bad; std::printf ("FAILED: %s\n", what); } }
int main()
{
    /* the crash: a picture rounded up, its memory rounded down */
    auto lines = [] (float base, float scale) { return (int) std::ceil (base * scale) - (int) std::floor (base * scale); };
    ok (lines (1450, 0.8519f) == 1, "0.8519: up and down are not the same");
    int fits = 0, none = 0, grown = 0;
    for (float native : { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.25f, 3.0f })
        for (int bw = 300; bw < 1900; bw += 7) for (int bh : { 200, 333, 432, 600, 725, 864, 1000 })
            for (float room : { 500.0f, 736.0f, 900.0f, 1300.0f })
            {
                const int w = (int) std::lround (bw * native), h = (int) std::lround (bh * native);
                const auto f = plugfit::into (w, h, native, room * 2.2f, room);
                if (f.user == 1.0f) { ok (w <= room * 2.2f && h <= room, "full size only when it fits"); continue; }
                if (f.user == 0.0f) { ++none; if (f.needH > 0) { ++grown; ok (f.needH > room, "more room means more"); ok (plugfit::into (w, h, native, room * 2.2f, f.needH).user > 0.0f, "with that height it fits"); } continue; }
                ++fits;
                const float e = native * f.user, x = (float) w / native * e, y = (float) h / native * e;
                ok (e == std::round (e * 8.0f) / 8.0f, "an exact eighth");
                ok (x <= room * 2.2f + 0.01f && y <= room + 0.01f, "inside the room");
                ok (std::abs (x - std::round (x)) < 0.01f && std::abs (y - std::round (y)) < 0.01f, "whole pixels");
            }
    /* Addictive Drums 2 on a screen at 200 %, in the panel it crashed in */
    const auto ad = plugfit::into (2900, 1728, 2.0f, 2600.0f, 736.0f);
    ok (ad.user == 0.0f && ad.needH == 864.0f, "AD2: no odd scale, but 864 pixels of height");
    ok (2.0f * plugfit::into (2900, 1728, 2.0f, 2600.0f, 864.0f).user == 1.0f, "AD2: there it is drawn at 100 %");
    ok (plugfit::into (1000, 600, 1.0f, 900.0f, 460.0f).user == 0.75f, "a laptop: three quarters");
    std::printf ("plugfit: %d smaller, %d not (%d with more height): %s\n", fits, none, grown, bad ? "FAILED" : "good");
    return bad != 0;
}

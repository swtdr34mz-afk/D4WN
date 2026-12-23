/* light graphics: on after three heavy seconds, not for one peak, back when it is easy again, later each time */
#include "../src/ui/LightJudge.h"
#include <cstdio>
int main()
{
    int bad = 0; auto expect = [&] (bool ok, const char* what) { if (! ok) { ++bad; std::printf ("FAIL: %s\n", what); } };
    light::Judge j;
    auto run = [&] (double a, double d, int s) { bool r = j.on; for (int i = 0; i < s; ++i) r = j (a, d); return r; };
    expect (! run (0.2, 0.3, 100), "an ordinary song keeps the show");
    expect (! run (0.9, 0.1, 2) && ! run (0.2, 0.1, 1), "one peak is no reason");
    expect (run (0.7, 0.1, 3), "the sound needs the processor: on");
    expect (run (0.5, 0.1, 200), "in between: it stays as it is");
    expect (run (0.2, 0.1, 24), "not back at once");
    expect (! run (0.2, 0.1, 1), "back when there is room");
    expect (run (0.1, 0.8, 3), "the drawing alone eats a core: on");
    expect (run (0.1, 0.1, 49) && ! run (0.1, 0.1, 1), "the second time it waits longer");
    for (int i = 0; i < 20; ++i) { run (0.9, 0, 3); run (0, 0, 4000); }
    expect (j.patience <= 1600 && ! j.on, "but never for ever");
    std::printf (bad == 0 ? "light: ok\n" : "light: %d failed\n", bad);
    return bad;
}

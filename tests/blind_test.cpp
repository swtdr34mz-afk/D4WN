/* BL1ND: fair order, honest verdict */
#include "../src/Blind.h"
#include <cstdio>
static int bad = 0;
static void expect (bool ok, const char* what) { if (! ok) { std::printf ("FAILED: %s\n", what); ++bad; } }
int main()
{
    int orders = 0; std::string lastOrder;
    for (uint32_t seed = 1; seed <= 200; ++seed)
    {
        BlindGame left (seed), fan (seed);
        std::string o;
        while (! left.over()) { o += (char) ('0' + left.behind (0)); expect (left.behind (0) != left.behind (1), "two different mixes"); left.pick (BlindGame::first); }
        expect (left.winner() < 0 && left.luck() == 1.0 && ! left.clear(), "always the left one: a draw");
        if (o != lastOrder) ++orders;
        lastOrder = o;
        while (! fan.over()) fan.pick (fan.behind (0) == 1 ? BlindGame::first : BlindGame::second);
        expect (fan.votes[1] == 6 && fan.votes[0] == 0 && fan.winner() == 1 && fan.clear(), "always B: B wins");
        expect (std::abs (fan.luck() - 2.0 / 64) < 1e-9 && fan.verdict().find ("once in 32") != std::string::npos, "6 of 6 is luck once in 32");
        fan.pick (BlindGame::first); expect (fan.votes[0] + fan.votes[1] == 6, "over is over");
        fan.more(); expect (! fan.over() && fan.rounds() == 12 && fan.round() == 6, "six more go on top");
    }
    expect (orders > 150, "a new order every time");
    BlindGame g (3);
    for (int i = 0; i < 5; ++i) g.pick (g.behind (0) == 0 ? BlindGame::first : BlindGame::second);
    g.pick (g.behind (0) == 1 ? BlindGame::first : BlindGame::second);
    expect (g.votes[0] == 5 && g.votes[1] == 1 && ! g.clear() && g.verdict().find ("lean towards A") != std::string::npos, "5 to 1 is only a lean");
    BlindGame d (4); while (! d.over()) d.pick (BlindGame::same);
    expect (d.draws == 6 && d.winner() < 0 && d.verdict().find ("no difference") != std::string::npos, "no difference is an answer");
    std::printf (bad ? "%d failed\n" : "blind: ok\n", bad);
    return bad != 0;
}

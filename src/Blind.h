/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BL1ND: the game behind the blind comparison. Plain C++ (tests/blind_test.cpp).
 * Every round hides the two mixes behind 1 and 2. Over a set of six each mix is 1 as often as it is 2, in a new order
 * every time, so always picking the left one gives a draw. The verdict says how likely the result is by pure luck. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

struct BlindGame
{
    static constexpr int SET = 6;
    enum Pick { first, second, same };
    explicit BlindGame (uint32_t seed) : rng (seed) { more(); }

    void more()                                                 /* another six rounds on top */
    {
        std::vector<int> set;
        for (int i = 0; i < SET; ++i) set.push_back (i % 2);
        for (int i = SET - 1; i > 0; --i) std::swap (set[(size_t) i], set[rng() % (uint32_t) (i + 1)]);
        order.insert (order.end(), set.begin(), set.end());
    }
    int round() const { return done; }
    int rounds() const { return (int) order.size(); }
    bool over() const { return done >= rounds(); }
    int behind (int button) const { return over() ? 0 : order[(size_t) done] ^ button; }   /* which mix (0 A, 1 B) is behind button 0 / 1 */
    void pick (Pick p)
    {
        if (over()) return;
        if (p == same) ++draws; else ++votes[behind (p == second ? 1 : 0)];
        ++done;
    }

    int votes[2] { 0, 0 }, draws = 0;
    int winner() const { return votes[0] == votes[1] ? -1 : votes[0] > votes[1] ? 0 : 1; }
    /* how likely is it that somebody who only guesses gets a result at least this clear (either way)? */
    double luck() const
    {
        const int n = votes[0] + votes[1], top = std::max (votes[0], votes[1]);
        if (n == 0 || votes[0] == votes[1]) return 1.0;
        double sum = 0.0;
        for (int k = top; k <= n; ++k) sum += std::exp (std::lgamma (n + 1.0) - std::lgamma (k + 1.0) - std::lgamma (n - k + 1.0) - n * std::log (2.0));
        return std::min (1.0, 2.0 * sum);
    }
    bool clear() const { return winner() >= 0 && luck() < 0.05; }
    std::string verdict() const
    {
        const int w = winner();
        const std::string name = w == 0 ? "A" : "B";
        if (votes[0] + votes[1] == 0) return "You heard no difference in any round. Keep the one that is less work.";
        if (w < 0) return "A draw: at the same loudness your ears don't favour either one.";
        if (clear()) return "That is no accident: guessing gets this only about once in " + std::to_string ((int) std::lround (1.0 / luck())) + " tries. " + name + " is your mix.";
        return "A lean towards " + name + ", but guessing gets this about once in " + std::to_string (std::max (2, (int) std::lround (1.0 / luck()))) + " tries. SIX MORE makes it clearer.";
    }

private:
    std::mt19937 rng;
    std::vector<int> order;
    int done = 0;
};

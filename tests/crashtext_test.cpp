/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "../src/CrashText.h"
#include <cstdio>
static int fails = 0;
static void ok (bool good, const char* what) { std::printf ("%s %s\n", good ? "ok  " : "FAIL", what); if (! good) ++fails; }
int main()
{
    const std::string mac =
        "CRASH 14.5\n"
        "0   D4WN                                0x0000000103226d24 _ZN4juce11SystemStats17getStackBacktraceEv + 72\n"
        "1   D4WN                                0x0000000102b92754 _ZZN7D4wnApp10initialiseERKN4juce6StringEENKUlPvE_clES4_ + 96\n"
        "3   D4WN                                0x0000000103226fa8 _ZN4juceL11handleCrashEi + 24\n"
        "4   libsystem_platform.dylib            0x0000000196807144 _sigtramp + 56\n"
        "5   libsystem_pthread.dylib             0x00000001917a9960 pthread_kill + 296\n"
        "10  N4 Stage                            0x00000001331cba68 _ZN4juce17SimpleValueSource8setValueERKNS_3varE + 72\n";
    const auto m = crashtext::shorter (mac);
    ok (m == "CRASH 14.5\nlibsystem_pthread.dylib pthread_kill + 296\nN4 Stage _ZN4juce17SimpleValueSource8setValueERKNS_3varE + 72\n", "macOS: module and symbol, the handler's frames gone");
    const auto l = crashtext::shorter ("CRASH 14.5 - uncaught exception: bad 12 things\n/opt/x.so(_ZN3fooEv+0x12) [0x7f0012345678]\n");
    ok (l == "CRASH 14.5 - uncaught exception: bad 12 things\n/opt/x.so(_ZN3fooEv+0x12)\n", "Linux: the address gone, the exception's words kept");
    const auto w = crashtext::shorter ("0: juce::Component::repaint + 0x1f\n1: " + std::string (300, 'x') + " + 0x2\n");
    ok (w.find ("juce::Component::repaint") == 0 && w.size() < 130, "Windows: a long symbol is cut");
    ok (crashtext::shorter ("").empty(), "nothing stays nothing");
    return fails;
}

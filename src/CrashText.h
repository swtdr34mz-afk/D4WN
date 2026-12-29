/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include <sstream>
#include <string>

/* A crash's stack for the bug report, short: the report holds about 1200 letters, and the frames that tell what was
   going on come late (issue 489 ended right before them). Each line keeps its module and its symbol; the frame's number,
   the address and the crash handler's own frames go. crash.txt itself stays as it was written. */
namespace crashtext
{
inline std::string shorter (const std::string& report, size_t symbolLetters = 72)
{
    std::istringstream in (report);
    std::string line, out;
    while (std::getline (in, line))
    {
        std::istringstream words (line);
        std::string w, kept;
        bool frame = false, first = true;
        while (words >> w)
        {
            const bool number = w.find_first_not_of ("0123456789:") == std::string::npos;
            const bool address = w.compare (0, 2, "0x") == 0 || w.compare (0, 3, "[0x") == 0;
            if (first && number) { frame = true; first = false; continue; }
            first = false;
            if (address) { frame = true; continue; }
            if (w.size() > symbolLetters) w = w.substr (0, symbolLetters) + "~";
            kept += (kept.empty() ? "" : " ") + w;
        }
        if (! frame) { out += line + "\n"; continue; }        /* (the version, an exception's words) */
        bool own = false;
        for (const char* s : { "getStackBacktrace", "handleCrash", "D4wnApp10initialise", "_sigtramp" }) own = own || kept.find (s) != std::string::npos;
        if (! own && ! kept.empty()) out += kept + "\n";
    }
    return out;
}
}

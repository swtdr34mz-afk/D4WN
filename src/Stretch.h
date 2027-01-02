/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include <tracktion_engine/tracktion_engine.h>

namespace stretch
{
/* every clip that is stretched, warped or follows the tempo goes through StretchDsp.h instead of the engine's own */
void install();
/* the hits between two places of a recording, in seconds (read in pieces of twenty seconds) */
std::vector<double> listen (juce::AudioFormatReader&, double from, double to);
}

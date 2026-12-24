/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SAY IT, the hands: looks at the song for Say.h, and does what was understood - with D4WN's own functions, as one undo step. */
#pragma once
#include "Say.h"
#include "Session.h"

namespace say
{
Song look (Session&);
/* the tracks are the ones look() saw: call it right after */
void run (Session&, const std::vector<Action>&, const String& preview);
}
